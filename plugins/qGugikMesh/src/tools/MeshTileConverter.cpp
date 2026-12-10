#include "tools/MeshTileConverter.h"

#include "ZipExtractor.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QProcess>
#include <QTemporaryDir>
#include <QTextStream>
#include <QVector>



namespace
{
    using Result = gugik::TileConversionResult;
    using Status = gugik::TileConversionResult::Status;

    constexpr int ProcessPollMs = 250;   //!< how often a running CloudCompare is checked for abort
    constexpr int LogTailLines = 8;      //!< lines of CloudCompare's log shown on failure

    Result MakeResult( Status status, const QString& message, const QStringList& details = QStringList() )
    {
        Result result;
        result.status = status;
        result.message = message;
        result.details = details;
        return result;
    }

    //! Whether CloudCompare can receive this path on its command line (read as local 8-bit text)
    bool SurvivesLocal8Bit( const QString& path )
    {
        return QString::fromLocal8Bit( path.toLocal8Bit() ) == path;
    }

    //! All OBJ files below a folder, sorted
    QStringList FindObjFiles( const QString& folder )
    {
        QStringList objFiles;
        QDirIterator it( folder, QStringList{ "*.obj" }, QDir::Files, QDirIterator::Subdirectories );
        while ( it.hasNext() )
        {
            objFiles << QDir::toNativeSeparators( it.next() );
        }
        objFiles.sort( Qt::CaseInsensitive );
        return objFiles;
    }

    //! Last lines of a text file (CloudCompare's log)
    QStringList TailOfFile( const QString& path, int lineCount )
    {
        QFile file( path );
        if ( !file.open( QIODevice::ReadOnly | QIODevice::Text ) )
        {
            return { QString( "(no CloudCompare log)" ) };
        }
        QStringList lines;
        QTextStream stream( &file );
        while ( !stream.atEnd() )
        {
            lines << stream.readLine();
            if ( lines.size() > lineCount )
            {
                lines.removeFirst();
            }
        }
        return lines;
    }

    QString Number( double value )
    {
        return QString::number( value, 'f', 3 ); // C locale: '.' decimal separator
    }

    //! Moves a file, also across drives; replaces 'target' only once the new file is complete
    bool MoveFileReplacing( const QString& source, const QString& target, QString& error )
    {
        const QString partial = target + QString( ".part" );
        QFile::remove( partial );
        if ( !QFile::rename( source, partial ) && !QFile::copy( source, partial ) ) // copy: other drive
        {
            error = QString( "can't write '%1'" ).arg( partial );
            return false;
        }
        if ( QFile::exists( target ) && !QFile::remove( target ) )
        {
            QFile::remove( partial );
            error = QString( "can't replace '%1' (in use?)" ).arg( target );
            return false;
        }
        if ( !QFile::rename( partial, target ) )
        {
            QFile::remove( partial );
            error = QString( "can't rename '%1' to '%2'" ).arg( partial, target );
            return false;
        }
        return true;
    }
}

gugik::TileConversionResult gugik::ConvertTile( const TileConversionJob& job, const QString& cloudCompareExe, const std::atomic<bool>& abortRequested )
{
    // --- checks -----------------------------------------------------------------------------
    if ( !QDir::isAbsolutePath( QDir::fromNativeSeparators( job.zipPath ) ) )
    {
        return MakeResult( Status::Failed, QString( "ZIP path is not absolute: '%1'" ).arg( job.zipPath ) );
    }
    if ( !QFileInfo( job.zipPath ).isFile() )
    {
        return MakeResult( Status::Failed, QString( "ZIP not found: '%1'" ).arg( job.zipPath ) );
    }
    if ( !job.overwrite && QFileInfo::exists( job.outputBinPath ) )
    {
        return MakeResult( Status::Skipped, QString( "BIN already exists, skipped" ) );
    }
    if ( abortRequested )
    {
        return MakeResult( Status::Aborted, QString( "aborted" ) );
    }

    // --- extract ----------------------------------------------------------------------------
    QTemporaryDir tempDir( QDir::temp().filePath( QString( "gugik_mesh_XXXXXX" ) ) ); // removed at scope exit
    if ( !tempDir.isValid() )
    {
        return MakeResult( Status::Failed, QString( "can't create a temporary folder: %1" ).arg( tempDir.errorString() ) );
    }
    if ( !SurvivesLocal8Bit( tempDir.path() ) )
    {
        return MakeResult( Status::Failed,
                           QString( "temporary folder path has characters CloudCompare's command line can't take: '%1'" ).arg( tempDir.path() ) );
    }

    const QString extractDir = tempDir.filePath( QString( "zip" ) );
    QString error;
    if ( !QDir().mkpath( extractDir ) || !ExtractZip( job.zipPath, extractDir, error, &abortRequested ) )
    {
        if ( abortRequested )
        {
            return MakeResult( Status::Aborted, QString( "aborted" ) );
        }
        return MakeResult( Status::Failed, QString( "extraction failed: %1" ).arg( error.isEmpty() ? QString( "can't create folder" ) : error ) );
    }

    const QStringList objFiles = FindObjFiles( extractDir );
    if ( objFiles.isEmpty() )
    {
        return MakeResult( Status::Failed, QString( "no OBJ file in the ZIP" ) );
    }

    // --- headless CloudCompare: OBJs -> one BIN ---------------------------------------------
    const QString tempBin = QDir::toNativeSeparators( tempDir.filePath( QString( "out.bin" ) ) );
    const QString logFile = QDir::toNativeSeparators( tempDir.filePath( QString( "cloudcompare.log" ) ) );

    QStringList arguments{ "-SILENT", // must be the first argument
                           "-AUTO_SAVE", "OFF",
                           "-LOG_FILE", logFile,
                           "-M_EXPORT_FMT", "BIN" };
    for ( const QString& obj : objFiles )
    {
        arguments << "-O"
                  << "-GLOBAL_SHIFT" << Number( job.globalShift.x ) << Number( job.globalShift.y ) << Number( job.globalShift.z )
                  << obj;
    }
    // FILE splits its value on spaces unless the name is quoted inside the argument
    arguments << "-SAVE_MESHES" << "ALL_AT_ONCE" << "FILE" << QString( "\"%1\"" ).arg( tempBin );

    QProcess process;
    process.setProgram( cloudCompareExe );
    process.setArguments( arguments );
    process.setStandardOutputFile( QProcess::nullDevice() );
    process.setStandardErrorFile( QProcess::nullDevice() );
    process.start();
    if ( !process.waitForStarted() )
    {
        return MakeResult( Status::Failed, QString( "can't start CloudCompare '%1': %2" ).arg( cloudCompareExe, process.errorString() ) );
    }

    while ( !process.waitForFinished( ProcessPollMs ) && process.state() != QProcess::NotRunning )
    {
        if ( abortRequested )
        {
            process.kill();
            process.waitForFinished();
            return MakeResult( Status::Aborted, QString( "aborted" ) );
        }
    }

    if ( !job.logCopyPath.isEmpty() )
    {
        QFile::remove( job.logCopyPath );
        QFile::copy( logFile, job.logCopyPath ); // best effort: a missing log is reported by the caller
    }

    const QFileInfo binInfo( tempBin );
    if ( process.exitStatus() != QProcess::NormalExit )
    {
        return MakeResult( Status::Failed, QString( "CloudCompare crashed" ), TailOfFile( logFile, LogTailLines ) );
    }
    if ( process.exitCode() != 0 || !binInfo.isFile() || binInfo.size() == 0 )
    {
        return MakeResult( Status::Failed,
                           QString( "CloudCompare produced no BIN (exit code %1)" ).arg( process.exitCode() ),
                           TailOfFile( logFile, LogTailLines ) );
    }

    // --- move into place ----------------------------------------------------------------------
    if ( !MoveFileReplacing( tempBin, job.outputBinPath, error ) )
    {
        return MakeResult( Status::Failed, error );
    }

    return MakeResult( Status::Converted,
                       QString( "%1 OBJ -> %2 (%3 MB)" )
                           .arg( objFiles.size() )
                           .arg( QFileInfo( job.outputBinPath ).fileName() )
                           .arg( static_cast<double>( binInfo.size() ) / ( 1024.0 * 1024.0 ), 0, 'f', 1 ) );
}

namespace
{
    //! Windows limits a command line to 32767 characters: keep each CloudCompare call well below
    constexpr int MaxCommandLineChars = 28000;

    //! An OBJ of the ZIP to convert into its own BIN
    struct ObjToConvert
    {
        QString objPath;  //!< in the extraction folder (native separators)
        QString tempBin;  //!< written by CloudCompare (temporary folder, plain ASCII name)
        QString finalBin; //!< <outputDir>/<OBJ base name>.bin
        QString baseName; //!< OBJ base name = BIN base name
    };

    //! Runs CloudCompare until it exits, killing it if abort is requested
    /** \return false if it couldn't start (error set) or was aborted (aborted set) **/
    bool RunCloudCompare( const QString& exe, const QStringList& arguments, const std::atomic<bool>& abortRequested,
                          QProcess::ExitStatus& exitStatus, int& exitCode, bool& aborted, QString& error )
    {
        aborted = false;
        QProcess process;
        process.setProgram( exe );
        process.setArguments( arguments );
        process.setStandardOutputFile( QProcess::nullDevice() );
        process.setStandardErrorFile( QProcess::nullDevice() );
        process.start();
        if ( !process.waitForStarted() )
        {
            error = QString( "can't start CloudCompare '%1': %2" ).arg( exe, process.errorString() );
            return false;
        }
        while ( !process.waitForFinished( ProcessPollMs ) && process.state() != QProcess::NotRunning )
        {
            if ( abortRequested )
            {
                process.kill();
                process.waitForFinished();
                aborted = true;
                return false;
            }
        }
        exitStatus = process.exitStatus();
        exitCode = process.exitCode();
        return true;
    }

    //! Path relative to a folder, with '/' (for messages)
    QString RelativePath( const QString& folder, const QString& path )
    {
        return QDir( folder ).relativeFilePath( QDir::fromNativeSeparators( path ) );
    }
}

gugik::ZipConversionResult gugik::ConvertZipPerObj( const ZipConversionJob& job, const QString& cloudCompareExe, const std::atomic<bool>& abortRequested )
{
    ZipConversionResult result;
    const auto done = [&result]( Status status, const QString& message ) {
        result.status = status;
        result.message = message;
        return result;
    };
    const auto binPath = [&job]( const QString& baseName ) { return QDir( job.outputDir ).filePath( baseName + QString( ".bin" ) ); };

    // --- checks -----------------------------------------------------------------------------
    if ( !QDir::isAbsolutePath( QDir::fromNativeSeparators( job.zipPath ) ) )
    {
        return done( Status::Failed, QString( "ZIP path is not absolute: '%1'" ).arg( job.zipPath ) );
    }
    if ( !QFileInfo( job.zipPath ).isFile() )
    {
        return done( Status::Failed, QString( "ZIP not found: '%1'" ).arg( job.zipPath ) );
    }
    if ( !job.overwrite && !job.requiredBinNames.isEmpty() )
    {
        bool allExist = true;
        for ( const QString& name : job.requiredBinNames )
        {
            allExist = allExist && QFileInfo::exists( binPath( name ) );
        }
        if ( allExist )
        {
            return done( Status::Skipped, QString( "BIN(s) already exist, skipped" ) );
        }
    }
    if ( abortRequested )
    {
        return done( Status::Aborted, QString( "aborted" ) );
    }

    // --- extract ----------------------------------------------------------------------------
    QTemporaryDir tempDir( QDir::temp().filePath( QString( "gugik_mesh_XXXXXX" ) ) ); // removed at scope exit
    if ( !tempDir.isValid() )
    {
        return done( Status::Failed, QString( "can't create a temporary folder: %1" ).arg( tempDir.errorString() ) );
    }
    if ( !SurvivesLocal8Bit( tempDir.path() ) )
    {
        return done( Status::Failed, QString( "temporary folder path has characters CloudCompare's command line can't take: '%1'" ).arg( tempDir.path() ) );
    }
    const QString extractDir = tempDir.filePath( QString( "zip" ) );
    QString error;
    if ( !QDir().mkpath( extractDir ) || !ExtractZip( job.zipPath, extractDir, error, &abortRequested ) )
    {
        if ( abortRequested )
        {
            return done( Status::Aborted, QString( "aborted" ) );
        }
        return done( Status::Failed, QString( "extraction failed: %1" ).arg( error.isEmpty() ? QString( "can't create folder" ) : error ) );
    }

    const QStringList objFiles = FindObjFiles( extractDir );
    if ( objFiles.isEmpty() )
    {
        return done( Status::Failed, QString( "no OBJ file in the ZIP" ) );
    }

    // --- which OBJs: one BIN each, named after the OBJ ---------------------------------------
    QHash<QString, QString> objByBin; // lower-case base name -> OBJ path
    for ( const QString& obj : objFiles )
    {
        const QString key = QFileInfo( obj ).completeBaseName().toLower();
        const auto previous = objByBin.constFind( key );
        if ( previous != objByBin.constEnd() )
        {
            return done( Status::Failed, QString( "two OBJs of the ZIP would have the same BIN name: '%1' and '%2'" )
                                             .arg( RelativePath( extractDir, previous.value() ), RelativePath( extractDir, obj ) ) );
        }
        objByBin.insert( key, obj );
    }

    QStringList missingInZip; // required BINs with no OBJ in the ZIP
    QSet<QString> required;   // lower case
    for ( const QString& name : job.requiredBinNames )
    {
        required.insert( name.toLower() );
        if ( !objByBin.contains( name.toLower() ) )
        {
            missingInZip << name;
        }
    }

    QVector<ObjToConvert> toConvert;
    int alreadyThere = 0;
    for ( const QString& obj : objFiles )
    {
        ObjToConvert item;
        item.objPath = obj;
        item.baseName = QFileInfo( obj ).completeBaseName();
        item.finalBin = binPath( item.baseName );
        const QString key = item.baseName.toLower();
        if ( job.reservedBinNames.contains( key ) && !required.contains( key ) )
        {
            result.details << QString( "%1: not converted, its BIN name belongs to a tile of another ZIP" ).arg( RelativePath( extractDir, obj ) );
            continue;
        }
        if ( !job.overwrite && QFileInfo::exists( item.finalBin ) )
        {
            ++alreadyThere;
            continue;
        }
        item.tempBin = QDir::toNativeSeparators( tempDir.filePath( QString( "out_%1.bin" ).arg( toConvert.size(), 4, 10, QChar( '0' ) ) ) );
        toConvert.push_back( item );
    }

    if ( toConvert.isEmpty() )
    {
        if ( !missingInZip.isEmpty() )
        {
            return done( Status::Failed, QString( "no OBJ in the ZIP for: %1" ).arg( missingInZip.join( QString( ", " ) ) ) );
        }
        return done( Status::Skipped, QString( "BIN(s) already exist, skipped" ) );
    }

    // --- headless CloudCompare: each OBJ -> its own BIN, in as few processes as possible -------
    const QStringList baseArguments{ "-SILENT", // must be the first argument
                                     "-AUTO_SAVE", "OFF",
                                     "-M_EXPORT_FMT", "BIN" };
    QStringList failed;      // OBJs without a BIN at the end
    QStringList logTail;     // end of the log of the first process that failed
    int batchStart = 0;
    int batchNumber = 0;
    while ( batchStart < toConvert.size() )
    {
        const QString logFile = QDir::toNativeSeparators( tempDir.filePath( QString( "cloudcompare_%1.log" ).arg( batchNumber++ ) ) );
        QStringList arguments = baseArguments;
        arguments << "-LOG_FILE" << logFile;
        int length = cloudCompareExe.size();
        for ( const QString& argument : arguments )
        {
            length += argument.size() + 3; // separator and possible quotes
        }

        int batchEnd = batchStart;
        while ( batchEnd < toConvert.size() )
        {
            const ObjToConvert& item = toConvert[batchEnd];
            // FILE splits its value on spaces unless the name is quoted inside the argument
            const QStringList objArguments{ "-O", "-GLOBAL_SHIFT", Number( job.globalShift.x ), Number( job.globalShift.y ), Number( job.globalShift.z ),
                                            item.objPath, "-SAVE_MESHES", "ALL_AT_ONCE", "FILE", QString( "\"%1\"" ).arg( item.tempBin ), "-CLEAR" };
            int objLength = 0;
            for ( const QString& argument : objArguments )
            {
                objLength += argument.size() + 3;
            }
            if ( batchEnd > batchStart && length + objLength > MaxCommandLineChars )
            {
                break; // next process
            }
            arguments << objArguments;
            length += objLength;
            ++batchEnd;
        }

        QProcess::ExitStatus exitStatus = QProcess::NormalExit;
        int exitCode = 0;
        bool aborted = false;
        if ( !RunCloudCompare( cloudCompareExe, arguments, abortRequested, exitStatus, exitCode, aborted, error ) )
        {
            if ( aborted )
            {
                return done( Status::Aborted, QString( "aborted" ) );
            }
            return done( Status::Failed, error );
        }

        bool batchFailed = ( exitStatus != QProcess::NormalExit || exitCode != 0 );
        for ( int i = batchStart; i < batchEnd; ++i )
        {
            const ObjToConvert& item = toConvert[i];
            const QFileInfo tempInfo( item.tempBin );
            if ( !tempInfo.isFile() || tempInfo.size() == 0 )
            {
                failed << RelativePath( extractDir, item.objPath );
                batchFailed = true;
                continue;
            }
            if ( !MoveFileReplacing( item.tempBin, item.finalBin, error ) )
            {
                failed << QString( "%1 (%2)" ).arg( RelativePath( extractDir, item.objPath ), error );
                continue;
            }
            result.writtenBins << item.baseName;
        }
        if ( batchFailed && logTail.isEmpty() )
        {
            logTail = TailOfFile( logFile, LogTailLines );
            if ( exitStatus != QProcess::NormalExit )
            {
                logTail.prepend( QString( "CloudCompare crashed" ) );
            }
        }
        batchStart = batchEnd;
    }

    // --- outcome ------------------------------------------------------------------------------
    const QString existingNote = ( alreadyThere > 0 ) ? QString( ", %1 BIN(s) already there" ).arg( alreadyThere ) : QString();
    if ( failed.isEmpty() && missingInZip.isEmpty() )
    {
        qint64 bytes = 0;
        for ( const QString& name : result.writtenBins )
        {
            bytes += QFileInfo( binPath( name ) ).size();
        }
        return done( Status::Converted, QString( "%1 OBJ -> %1 BIN (%2 MB)%3" )
                                            .arg( result.writtenBins.size() )
                                            .arg( static_cast<double>( bytes ) / ( 1024.0 * 1024.0 ), 0, 'f', 1 )
                                            .arg( existingNote ) );
    }

    for ( const QString& obj : failed )
    {
        result.details << QString( "%1: no BIN produced" ).arg( obj );
    }
    if ( !missingInZip.isEmpty() )
    {
        result.details << QString( "no OBJ in the ZIP for: %1" ).arg( missingInZip.join( QString( ", " ) ) );
    }
    result.details << logTail;
    return done( Status::Failed, QString( "%1 of %2 OBJ converted%3" ).arg( result.writtenBins.size() ).arg( toConvert.size() ).arg( existingNote ) );
}
