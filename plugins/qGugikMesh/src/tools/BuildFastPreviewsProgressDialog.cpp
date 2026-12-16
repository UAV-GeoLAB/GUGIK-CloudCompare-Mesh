#include "tools/BuildFastPreviewsProgressDialog.h"

#include "tools/MeshTileConverter.h"

#include "PluginSettings.h"
#include "TileComments.h"
#include "WorkspaceSettings.h"

#include "ui_build_fast_previews_progress.h"

// qCC_db
#include <ccLog.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QPushButton>
#include <QSet>

#include <algorithm>
#include <exception>


namespace
{
    using Status = gugik::TileConversionResult::Status;

    const QString LogPrefix = QString( "[GUGIK] Build fast previews" );
    const QString OutputSubfolder = QString( "mesh_tiles" );

    constexpr int MaxCsvWarningsShown = 10;

    //! Key of a ZIP path, to group tiles by ZIP (case and separators ignored, as by Windows)
    QString ZipKey( const QString& zipPath )
    {
        return QDir::cleanPath( QDir::fromNativeSeparators( zipPath ) ).toLower();
    }

    //! "m:ss", or "h:mm:ss" from one hour
    QString FormatDuration( qint64 milliseconds )
    {
        const qint64 totalSeconds = milliseconds / 1000;
        const qint64 hours = totalSeconds / 3600;
        const qint64 minutes = ( totalSeconds / 60 ) % 60;
        const qint64 seconds = totalSeconds % 60;

        if ( hours > 0 )
        {
            return QString( "%1:%2:%3" ).arg( hours ).arg( minutes, 2, 10, QChar( '0' ) ).arg( seconds, 2, 10, QChar( '0' ) );
        }
        return QString( "%1:%2" ).arg( minutes ).arg( seconds, 2, 10, QChar( '0' ) );
    }

    QString Coordinate( double value )
    {
        return QString::number( value, 'f', 3 );
    }

    //! Copies the input CSV into the workspace folder (same file name, replacing a CSV of that name)
    /** A workspace may hold several CSVs (e.g. 03_Jakosc_kafli.csv and 04_Styki_kafli.csv): they
        must list the same tiles, as checked against the comment file before this is called.
        \param[out] copiedPath path of the CSV in the workspace
        \param[out] error why the copy failed
    **/
    bool CopyCsvToWorkspace( const QString& csvPath, const QString& workspacePath, QString& copiedPath, QString& error )
    {
        const QDir workspaceDir( workspacePath );
        const QString csvName = QFileInfo( csvPath ).fileName();
        copiedPath = workspaceDir.filePath( csvName );

        // input CSV already in the workspace: nothing to copy
        const QFileInfo sourceInfo( csvPath );
        const QFileInfo targetInfo( copiedPath );
        if ( targetInfo.exists() && sourceInfo.canonicalFilePath().compare( targetInfo.canonicalFilePath(), Qt::CaseInsensitive ) == 0 )
        {
            return true;
        }

        // QFile::copy doesn't overwrite
        if ( targetInfo.exists() && !QFile::remove( copiedPath ) )
        {
            error = QObject::tr( "Can't replace %1" ).arg( QDir::toNativeSeparators( copiedPath ) );
            return false;
        }
        if ( !QFile::copy( csvPath, copiedPath ) )
        {
            error = QObject::tr( "Can't copy the CSV to %1" ).arg( QDir::toNativeSeparators( copiedPath ) );
            return false;
        }
        return true;
    }
}

gugik::BuildFastPreviewsProgressDialog::BuildFastPreviewsProgressDialog( BuildFastPreviewsOptions options, QWidget* parent )
    : QDialog( parent )
    , m_ui( new Ui::BuildFastPreviewsProgressDialog )
    , m_options( std::move( options ) )
{
    init();
}

gugik::BuildFastPreviewsProgressDialog::BuildFastPreviewsProgressDialog( QVector<TileRecord> tiles,
                                                                         const QVector<TileRecord>& allTiles,
                                                                         GlobalShift globalShift,
                                                                         QString outputDir,
                                                                         QWidget* parent )
    : QDialog( parent )
    , m_ui( new Ui::BuildFastPreviewsProgressDialog )
    , m_onDemand( true )
    , m_tiles( std::move( tiles ) )
    , m_globalShift( globalShift )
    , m_outputDir( std::move( outputDir ) )
{
    init();
    buildJobs( allTiles );
}

void gugik::BuildFastPreviewsProgressDialog::init()
{
    m_ui->setupUi( this );

    // Tiles converted at the same time (= CloudCompare processes): from the plugin settings, read
    // when the dialog is created (a change doesn't affect a running build)
    m_threadPool.setMaxThreadCount( ConversionProcessCount( LoadSettings() ) );

    // emitted on worker threads, so Qt delivers it to this (GUI thread) object as a queued call
    connect( this, &BuildFastPreviewsProgressDialog::jobFinished, this, &BuildFastPreviewsProgressDialog::onJobFinished );

    m_refreshTimer.setInterval( 1000 );
    connect( &m_refreshTimer, &QTimer::timeout, this, &BuildFastPreviewsProgressDialog::updateProgressDescription );
}

gugik::BuildFastPreviewsProgressDialog::~BuildFastPreviewsProgressDialog()
{
    m_abortRequested = true;
    m_threadPool.waitForDone(); // running conversions kill their CloudCompare process and return
}

void gugik::BuildFastPreviewsProgressDialog::start()
{
    if ( m_started )
    {
        return;
    }
    m_started = true;
    m_running = true;

    m_ui->progressBar->setValue( 0 );
    m_ui->logsPlainTextEdit->clear();
    m_elapsed.start();

    if ( !prepare() || m_jobs.isEmpty() )
    {
        finish();
        return;
    }

    m_ui->progressBar->setRange( 0, m_jobs.size() );
    m_refreshTimer.start();
    updateProgressDescription();

    for ( int i = 0; i < m_jobs.size(); ++i )
    {
        m_threadPool.start( [this, i]() { processJob( i ); } );
    }
}

void gugik::BuildFastPreviewsProgressDialog::buildJobs( const QVector<TileRecord>& allTiles )
{
    // BIN names of all the tiles of each ZIP (a ZIP is skipped only if they all exist), and of
    // all the tiles (OBJs of a ZIP never overwrite another ZIP's tiles)
    QHash<QString, QStringList> zipBinNames;
    m_reservedBinNames.clear();
    for ( const TileRecord& tile : allTiles )
    {
        zipBinNames[ZipKey( tile.zipPath )] << TileBaseName( tile );
        m_reservedBinNames.insert( TileBaseName( tile ).toLower() );
    }

    m_jobs.clear();
    QHash<QString, int> jobOfZip;
    for ( int i = 0; i < m_tiles.size(); ++i )
    {
        const QString key = ZipKey( m_tiles[i].zipPath );
        auto job = jobOfZip.constFind( key );
        if ( job == jobOfZip.constEnd() )
        {
            ZipJob newJob;
            newJob.zipPath = m_tiles[i].zipPath;
            newJob.requiredBinNames = zipBinNames.value( key );
            if ( newJob.requiredBinNames.isEmpty() ) // tile not in allTiles: at least its own BIN
            {
                newJob.requiredBinNames << TileBaseName( m_tiles[i] );
            }
            job = jobOfZip.insert( key, m_jobs.size() );
            m_jobs.push_back( newJob );
        }
        m_jobs[job.value()].tiles.push_back( i );
    }
}

bool gugik::BuildFastPreviewsProgressDialog::prepare()
{
    QString error;

    // --- conversion on demand: tiles, shift and output folder given by the caller ----------
    if ( m_onDemand )
    {
        if ( !QDir().mkpath( m_outputDir ) )
        {
            error = tr( "Can't create the output folder %1" ).arg( m_outputDir );
            appendLog( error );
            ccLog::Warning( LogPrefix + QString( " - " ) + error );
            return false;
        }
        m_cloudCompareExe = QCoreApplication::applicationFilePath();
        appendLog( tr( "Global shift: (%1; %2; %3)" )
                       .arg( Coordinate( m_globalShift.x ), Coordinate( m_globalShift.y ), Coordinate( m_globalShift.z ) ) );
        appendLog( tr( "Tiles to convert: %1 in %2 ZIP(s), every OBJ of a ZIP into its own BIN (into %3), %4 ZIP(s) at a time" )
                       .arg( m_tiles.size() )
                       .arg( m_jobs.size() )
                       .arg( QDir::toNativeSeparators( m_outputDir ) )
                       .arg( m_threadPool.maxThreadCount() ) );
        return true;
    }

    // --- CSV ------------------------------------------------------------------------------
    TileCsv csv;
    if ( !ReadTileCsv( m_options.inputCsvPath, csv, error ) )
    {
        appendLog( error );
        ccLog::Warning( LogPrefix + QString( " - " ) + error );
        return false;
    }

    appendLog( tr( "CSV: %1 tiles read from %2" ).arg( csv.tiles.size() ).arg( m_options.inputCsvPath ) );
    if ( !csv.warnings.isEmpty() )
    {
        appendLog( tr( "CSV: %1 row(s) skipped:" ).arg( csv.warnings.size() ) );
        for ( int i = 0; i < std::min( MaxCsvWarningsShown, static_cast<int>( csv.warnings.size() ) ); ++i )
        {
            appendLog( QString( "    " ) + csv.warnings[i] );
        }
        if ( csv.warnings.size() > MaxCsvWarningsShown )
        {
            appendLog( tr( "    ... and %1 more" ).arg( csv.warnings.size() - MaxCsvWarningsShown ) );
        }
    }
    if ( csv.tiles.isEmpty() )
    {
        appendLog( tr( "Nothing to convert: no valid tile in the CSV." ) );
        return false;
    }

    // --- ZIPs: from the CSV's paths, or (ZIP directory given) the same file names in that folder
    if ( !ApplyZipDirectory( csv.tiles, m_options.inputZipDirectory, error ) )
    {
        appendLog( error );
        ccLog::Warning( LogPrefix + QString( " - " ) + error );
        return false;
    }
    if ( m_options.inputZipDirectory.isEmpty() )
    {
        appendLog( tr( "ZIPs: paths from the CSV" ) );
    }
    else
    {
        appendLog( tr( "ZIPs: from %1 (file names from the CSV)" ).arg( QDir::toNativeSeparators( m_options.inputZipDirectory ) ) );
    }

    // --- global shift: centre of the extent of ALL CSV rows (not only the selected ones), so
    //     every BIN built from this CSV gets the same shift and the tiles line up
    const TileExtent extent = ComputeExtent( csv.tiles );
    m_globalShift.x = -extent.centerX();
    m_globalShift.y = -extent.centerY();
    m_globalShift.z = 0.0;
    appendLog( tr( "CSV extent: X %1 .. %2, Y %3 .. %4" )
                   .arg( Coordinate( extent.xMin ), Coordinate( extent.xMax ), Coordinate( extent.yMin ), Coordinate( extent.yMax ) ) );
    appendLog( tr( "Global shift: (%1; %2; %3)" )
                   .arg( Coordinate( m_globalShift.x ), Coordinate( m_globalShift.y ), Coordinate( m_globalShift.z ) ) );

    // --- row filtering: minimum score first, then the number of rows (in file order). The
    //     ZIPs of the rows kept are converted in full (all their OBJs). --------------------------
    for ( const TileRecord& tile : csv.tiles )
    {
        if ( m_options.useMinScore && tile.score < m_options.minScore ) // keep score >= minScore
        {
            continue;
        }
        if ( m_options.useMaxRows && m_tiles.size() >= m_options.maxRows )
        {
            break;
        }
        m_tiles.push_back( tile );
    }
    buildJobs( csv.tiles );

    // --- same tiles as the workspace's other CSVs (already checked by the options dialog; checked
    //     again here, right before the workspace is changed) ------------------------------------
    const QString commentPath = CommentFilePath( m_options.outputWorkspacePath );
    if ( !CheckTilesMatchCommentFile( commentPath, csv.tiles, error ) )
    {
        appendLog( error );
        ccLog::Warning( LogPrefix + QString( " - " ) + error );
        return false;
    }

    // --- CSV copy in the workspace (before any BIN is written) ------------------------------
    QString workspaceCsvPath;
    if ( !CopyCsvToWorkspace( m_options.inputCsvPath, m_options.outputWorkspacePath, workspaceCsvPath, error ) )
    {
        appendLog( error );
        ccLog::Warning( LogPrefix + QString( " - " ) + error );
        return false;
    }
    appendLog( tr( "CSV in the workspace: %1" ).arg( QDir::toNativeSeparators( workspaceCsvPath ) ) );

    // --- the ZIP directory, for Open workspace and the conversions on demand (they read the
    //     workspace's CSV copy, whose ZIP paths are as written in the original) -------------------
    if ( !SaveWorkspaceZipDirectory( m_options.outputWorkspacePath, m_options.inputZipDirectory, error ) )
    {
        appendLog( error );
        ccLog::Warning( LogPrefix + QString( " - " ) + error );
        return false;
    }

    // --- the workspace's comment file: created by its first CSV, a row for every valid CSV row
    //     (not only the converted ones); an existing file keeps its rows, even with "force
    //     overwrite" ---------------------------------------------------------------------------
    TileComments comments;
    QString commentReport;
    const CommentFileStatus commentStatus = UpdateCommentFile( commentPath, csv.tiles, comments, commentReport, error );
    for ( int i = 0; i < std::min( MaxCsvWarningsShown, static_cast<int>( comments.warnings().size() ) ); ++i )
    {
        appendLog( tr( "Comment file: " ) + comments.warnings()[i] );
    }
    if ( commentStatus != CommentFileStatus::Ok )
    {
        appendLog( error );
        ccLog::Warning( LogPrefix + QString( " - " ) + error );
        return false;
    }
    appendLog( tr( "Comment file: %1" ).arg( commentReport ) );

    // --- output folder ---------------------------------------------------------------------
    m_outputDir = QDir( m_options.outputWorkspacePath ).filePath( OutputSubfolder );
    if ( !QDir().mkpath( m_outputDir ) )
    {
        error = tr( "Can't create the output folder %1" ).arg( m_outputDir );
        appendLog( error );
        ccLog::Warning( LogPrefix + QString( " - " ) + error );
        return false;
    }

    m_cloudCompareExe = QCoreApplication::applicationFilePath();

    appendLog( tr( "Tiles to convert: %1 in %2 ZIP(s), every OBJ of a ZIP into its own BIN (into %3), %4 ZIP(s) at a time" )
                   .arg( m_tiles.size() )
                   .arg( m_jobs.size() )
                   .arg( QDir::toNativeSeparators( m_outputDir ) )
                   .arg( m_threadPool.maxThreadCount() ) );
    return true;
}

void gugik::BuildFastPreviewsProgressDialog::processJob( int jobIndex )
{
    const ZipJob& zipJob = m_jobs[jobIndex];

    if ( m_abortRequested )
    {
        emit jobFinished( jobIndex, static_cast<int>( Status::Aborted ), QString( "not started (aborted)" ), QStringList(), QStringList() );
        return;
    }

    ZipConversionJob job;
    job.zipPath = zipJob.zipPath;
    job.outputDir = m_outputDir;
    job.globalShift = m_globalShift;
    job.overwrite = m_options.forceOverwrite; // false for conversions on demand (default options)
    job.requiredBinNames = zipJob.requiredBinNames;
    job.reservedBinNames = m_reservedBinNames; // implicitly shared: no copy

    ZipConversionResult result;
    try
    {
        result = ConvertZipPerObj( job, m_cloudCompareExe, m_abortRequested );
    }
    catch ( const std::exception& e )
    {
        result.status = Status::Failed;
        result.message = QString( "unexpected error: %1" ).arg( QString::fromLocal8Bit( e.what() ) );
    }
    catch ( ... )
    {
        result.status = Status::Failed;
        result.message = QString( "unexpected error" );
    }

    emit jobFinished( jobIndex, static_cast<int>( result.status ), result.message, result.details, result.writtenBins );
}

void gugik::BuildFastPreviewsProgressDialog::onJobFinished( int jobIndex, int status, const QString& message, const QStringList& details, const QStringList& writtenBins )
{
    ++m_finishedCount;

    const auto jobStatus = static_cast<Status>( status );
    if ( jobStatus != Status::Aborted )
    {
        ++m_processedCount;
    }
    if ( jobStatus == Status::Skipped )
    {
        ++m_skippedJobCount;
    }

    QString statusText;
    switch ( jobStatus )
    {
    case Status::Converted:
        statusText = tr( "OK" );
        break;
    case Status::Skipped:
        statusText = tr( "SKIPPED" );
        break;
    case Status::Failed:
        statusText = tr( "FAILED" );
        break;
    case Status::Aborted:
        statusText = tr( "ABORTED" );
        break;
    }

    // Per tile: a BIN now (written by this job, or already there) is usable; checked on disk, as
    // a failed ZIP may still have converted some of its OBJs
    QSet<QString> written;
    for ( const QString& name : writtenBins )
    {
        written.insert( name.toLower() );
    }
    const ZipJob& zipJob = m_jobs[jobIndex];
    QStringList tilesWithoutBin;
    for ( int tileIndex : zipJob.tiles )
    {
        const QString name = TileBaseName( m_tiles[tileIndex] );
        if ( written.contains( name.toLower() ) )
        {
            ++m_convertedCount;
            m_convertedTiles.push_back( tileIndex );
        }
        else if ( jobStatus != Status::Aborted && QFileInfo::exists( QDir( m_outputDir ).filePath( name + QString( ".bin" ) ) ) )
        {
            ++m_skippedCount;
            m_convertedTiles.push_back( tileIndex ); // the BIN already exists: usable as well
        }
        else
        {
            if ( jobStatus != Status::Aborted )
            {
                ++m_failedCount;
            }
            tilesWithoutBin << QString( "%1 (CSV line %2)" ).arg( name ).arg( m_tiles[tileIndex].lineNumber );
        }
    }

    const QString zipName = QFileInfo( zipJob.zipPath ).fileName();
    const QString line = QString( "[%1/%2] %3: %4 - %5" ).arg( m_finishedCount ).arg( m_jobs.size() ).arg( zipName, statusText, message );
    appendLog( line );
    for ( const QString& detail : details )
    {
        appendLog( QString( "        " ) + detail );
    }
    if ( jobStatus != Status::Aborted && !tilesWithoutBin.isEmpty() )
    {
        appendLog( QString( "        " ) + tr( "tiles without a BIN: %1" ).arg( tilesWithoutBin.join( QString( ", " ) ) ) );
    }
    if ( jobStatus == Status::Failed )
    {
        ccLog::Warning( LogPrefix + QString( " - %1: %2" ).arg( zipName, message ) );
    }

    if ( !m_abortRequested ) // emptied on abort: jobs still finishing must not fill it again
    {
        m_ui->progressBar->setValue( m_processedCount );
    }
    updateProgressDescription();

    if ( m_finishedCount == m_jobs.size() )
    {
        finish();
    }
}

void gugik::BuildFastPreviewsProgressDialog::finish()
{
    m_running = false;
    m_refreshTimer.stop();
    updateProgressDescription();

    const QString duration = FormatDuration( m_elapsed.elapsed() );
    QString summary = tr( "tiles converted %1, already converted %2, failed %3 of %4 (%5 ZIP(s)) in %6" )
                          .arg( m_convertedCount )
                          .arg( m_skippedCount )
                          .arg( m_failedCount )
                          .arg( m_tiles.size() )
                          .arg( m_jobs.size() )
                          .arg( duration );
    if ( m_abortRequested )
    {
        summary = tr( "Aborted: %1 (%2 ZIP(s) not processed)" ).arg( summary ).arg( m_jobs.size() - m_processedCount );
    }
    else
    {
        summary = tr( "Finished: %1" ).arg( summary );
    }
    appendLog( summary );
    if ( m_failedCount > 0 || m_abortRequested )
    {
        ccLog::Warning( LogPrefix + QString( " - " ) + summary );
    }
    else
    {
        ccLog::Print( LogPrefix + QString( " - " ) + summary );
    }

    // Close has the reject role: reject() closes the dialog now that nothing is running
    m_ui->buttonBox->setStandardButtons( QDialogButtonBox::Close );

    if ( m_onDemand )
    {
        // receivers should use a queued connection: this may run inside start()
        emit conversionFinished( m_convertedTiles );

        // all converted: nothing to read in the log, close (and delete, see WA_DeleteOnClose)
        if ( !m_tiles.isEmpty() && m_convertedTiles.size() == m_tiles.size() )
        {
            close();
        }
    }
}

void gugik::BuildFastPreviewsProgressDialog::reject()
{
    if ( m_running )
    {
        requestAbort();
        return;
    }
    QDialog::reject();
}

void gugik::BuildFastPreviewsProgressDialog::requestAbort()
{
    if ( m_abortRequested )
    {
        return;
    }
    m_abortRequested = true;

    // empty the bar and say so at once: running conversions may take a while to stop
    m_ui->progressBar->setValue( 0 );
    updateProgressDescription();

    if ( QPushButton* abortButton = m_ui->buttonBox->button( QDialogButtonBox::Abort ) )
    {
        abortButton->setEnabled( false );
    }
    appendLog( tr( "Aborting: stopping the running conversions..." ) );
}

void gugik::BuildFastPreviewsProgressDialog::updateProgressDescription()
{
    const int total = m_jobs.size();
    const int percent = ( total > 0 ) ? ( 100 * m_processedCount / total ) : 100;
    const qint64 elapsed = m_elapsed.isValid() ? m_elapsed.elapsed() : 0;

    if ( !m_running )
    {
        if ( m_abortRequested )
        {
            m_ui->progressDescription->setText( tr( "Stopped after %1" ).arg( FormatDuration( elapsed ) ) );
        }
        else
        {
            m_ui->progressDescription->setText( tr( "%1% done in %2" ).arg( percent ).arg( FormatDuration( elapsed ) ) );
        }
        return;
    }

    if ( m_abortRequested )
    {
        m_ui->progressDescription->setText( tr( "Aborting..." ) );
        return;
    }

    // remaining time: average time per ZIP so far, times the ZIPs left. Skipped ZIPs (all BINs
    // already there) take next to no time and are left out of the average; ZIPs left that will
    // be skipped can't be known yet, so the estimate is high at first and improves as they finish
    const int convertedJobs = m_processedCount - m_skippedJobCount;
    const QString left = ( convertedJobs > 0 ) ? FormatDuration( elapsed * ( total - m_processedCount ) / convertedJobs )
                                               : QString( "?" );
    m_ui->progressDescription->setText(
        tr( "%1% done, %2 elapsed, %3 left" ).arg( percent ).arg( FormatDuration( elapsed ), left ) );
}

void gugik::BuildFastPreviewsProgressDialog::appendLog( const QString& line )
{
    m_ui->logsPlainTextEdit->appendPlainText( line );
}
