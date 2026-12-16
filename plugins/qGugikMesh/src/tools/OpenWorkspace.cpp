#include "tools/OpenWorkspace.h"

#include "GugikCsv.h"
#include "TileComments.h"
#include "WorkspaceSettings.h"
#include "workspace/ViewLayout.h"
#include "workspace/Workspace.h"

// CCPluginAPI
#include <ccMainAppInterface.h>

#include <QDir>
#include <QFileDialog>
#include <QMainWindow>
#include <QMessageBox>
#include <QSettings>

#include <algorithm>

namespace
{
    constexpr int MaxReportedWarnings = 10;

    const QString SettingsGroup = QString( "qGugikMesh/OpenWorkspace" );
    const QString WorkspaceKey = QString( "workspacePath" );

    //! Last value of "Build fast mesh previews": the start value until Open workspace has its own
    const QString BuildSettingsGroup = QString( "qGugikMesh/BuildFastPreviews" );
    const QString BuildWorkspaceKey = QString( "outputWorkspacePath" );

    //! Subfolder of the workspace with the BINs (written by Build fast mesh previews)
    const QString BinSubfolder = QString( "mesh_tiles" );

    void Error( ccMainAppInterface& app, const QString& message )
    {
        app.dispToConsole( QString( "[GUGIK] Open workspace: " ) + message, ccMainAppInterface::ERR_CONSOLE_MESSAGE );
    }

    //! Last workspace of Open workspace, or else of Build fast mesh previews
    QString LastWorkspacePath()
    {
        QSettings settings;
        const QString value = settings.value( SettingsGroup + '/' + WorkspaceKey ).toString();
        return value.isEmpty() ? settings.value( BuildSettingsGroup + '/' + BuildWorkspaceKey ).toString() : value;
    }

    //! The workspace's tile lists: its *.csv files (copied there by Build fast mesh previews),
    //! not counting the comment file, in alphabetical order (case ignored)
    QStringList ListWorkspaceCsvs( const QString& workspacePath )
    {
        QStringList csvFiles = QDir( workspacePath ).entryList( { QString( "*.csv" ) }, QDir::Files, QDir::Name | QDir::IgnoreCase );
        csvFiles.erase( std::remove_if( csvFiles.begin(), csvFiles.end(), []( const QString& name ) { return gugik::IsCommentFile( name ); } ),
                        csvFiles.end() );
        return csvFiles;
    }
}

void gugik::OpenWorkspace( ccMainAppInterface* app, std::unique_ptr<Workspace>& workspace )
{
    if ( app == nullptr )
    {
        return;
    }
    QMainWindow* mainWindow = app->getMainWindow();

    // --- 1. Workspace folder (remembered in CloudCompare's settings): <workspace>/*.csv
    //        and <workspace>/mesh_tiles/*.bin, both written by Build fast mesh previews ----------
    const QString workspacePath = QFileDialog::getExistingDirectory( mainWindow, QString( "GUGIK: workspace folder" ), LastWorkspacePath() );
    if ( workspacePath.isEmpty() )
    {
        return; // cancelled
    }

    QSettings settings;
    settings.beginGroup( SettingsGroup );
    settings.setValue( WorkspaceKey, workspacePath );
    settings.endGroup();

    LoadWorkspace( app, workspace, workspacePath, QString() );
}

bool gugik::LoadWorkspace( ccMainAppInterface* app, std::unique_ptr<Workspace>& workspace, const QString& workspacePath, const QString& csvName )
{
    if ( app == nullptr )
    {
        return false;
    }

    const QString binDirectory = QDir( workspacePath ).filePath( BinSubfolder );
    if ( !QDir( binDirectory ).exists() )
    {
        Error( *app, QString( "no '%1' folder in %2. Run 'Build fast mesh previews' into this workspace first." )
                         .arg( BinSubfolder, QDir::toNativeSeparators( workspacePath ) ) );
        return false;
    }

    const QStringList csvNames = ListWorkspaceCsvs( workspacePath );
    if ( csvNames.isEmpty() )
    {
        Error( *app, QString( "no CSV in %1. Run 'Build fast mesh previews' into this workspace (it copies the CSV there)." )
                         .arg( QDir::toNativeSeparators( workspacePath ) ) );
        return false;
    }
    const QString chosenName = csvName.isEmpty() ? csvNames.front() : csvName;
    if ( !csvNames.contains( chosenName, Qt::CaseInsensitive ) )
    {
        Error( *app, QString( "no CSV '%1' in %2." ).arg( chosenName, QDir::toNativeSeparators( workspacePath ) ) );
        return false;
    }
    const QString csvPath = QDir( workspacePath ).filePath( chosenName );

    // --- 2. Tile list (before touching the current views, so a bad CSV changes nothing) ----
    QString error;
    TileCsv csv;
    if ( !ReadTileCsv( csvPath, csv, error ) )
    {
        Error( *app, error );
        return false;
    }
    for ( int i = 0; i < csv.warnings.size() && i < MaxReportedWarnings; ++i )
    {
        app->dispToConsole( QString( "[GUGIK] Tile list: skipped " ) + csv.warnings[i], ccMainAppInterface::WRN_CONSOLE_MESSAGE );
    }
    if ( csv.warnings.size() > MaxReportedWarnings )
    {
        app->dispToConsole( QString( "[GUGIK] Tile list: ... %1 skipped rows in total." ).arg( csv.warnings.size() ), ccMainAppInterface::WRN_CONSOLE_MESSAGE );
    }
    if ( csv.tiles.isEmpty() )
    {
        Error( *app, QString( "no valid tile in '%1'." ).arg( QDir::toNativeSeparators( csvPath ) ) );
        return false;
    }

    // ZIPs (for tiles not converted yet): the folder chosen in Build fast mesh previews, if any,
    // else the CSV's paths
    QString zipDirectory;
    if ( !LoadWorkspaceZipDirectory( workspacePath, zipDirectory, error ) || !ApplyZipDirectory( csv.tiles, zipDirectory, error ) )
    {
        Error( *app, error );
        return false;
    }
    if ( !zipDirectory.isEmpty() )
    {
        app->dispToConsole( QString( "[GUGIK] Tile list: ZIPs from %1" ).arg( QDir::toNativeSeparators( zipDirectory ) ), ccMainAppInterface::STD_CONSOLE_MESSAGE );
    }

    // --- 3. Comment file, shared by the workspace's CSVs: this CSV must list the same tiles.
    //        Created if missing, rows added for new tiles. Not readable: refused, as saving would
    //        overwrite it. ------------------------------------------------------------------------
    const QString commentPath = CommentFilePath( workspacePath );
    if ( !CheckTilesMatchCommentFile( commentPath, csv.tiles, error ) )
    {
        Error( *app, error );
        QMessageBox::critical( app->getMainWindow(),
                               QString( "GUGIK: open workspace" ),
                               QString( "Can't open %1:\n\n%2" ).arg( QDir::toNativeSeparators( csvPath ), error ) );
        return false;
    }

    TileComments comments;
    QString commentReport;
    const CommentFileStatus commentStatus = UpdateCommentFile( commentPath, csv.tiles, comments, commentReport, error );
    for ( int i = 0; i < comments.warnings().size() && i < MaxReportedWarnings; ++i )
    {
        app->dispToConsole( QString( "[GUGIK] Comment file: " ) + comments.warnings()[i], ccMainAppInterface::WRN_CONSOLE_MESSAGE );
    }
    switch ( commentStatus )
    {
    case CommentFileStatus::LoadFailed:
        Error( *app, error + QString( ". Fix or remove that file (it is created again)." ) );
        return false;
    case CommentFileStatus::SaveFailed:
        app->dispToConsole( QString( "[GUGIK] Comment file: " ) + error + QString( ". Changes to inspected flags and comments may not be saved." ),
                            ccMainAppInterface::WRN_CONSOLE_MESSAGE );
        break;
    case CommentFileStatus::Ok:
        app->dispToConsole( QString( "[GUGIK] Comment file: " ) + commentReport, ccMainAppInterface::STD_CONSOLE_MESSAGE );
        break;
    }

    // --- 4. Replace the previous workspace and the views -------------------------------------
    if ( workspace )
    {
        workspace->removeEntities();
        workspace.reset();
    }

    const QList<QMdiSubWindow*> views = ResetViews( *app, 2 );
    if ( views.size() != 2 )
    {
        return false; // ResetViews reported the error
    }

    // --- 5. Workspace: right = tile index, left = loaded tiles' models -----------------------
    auto newWorkspace = std::make_unique<Workspace>( *app, csvPath, csvNames, std::move( csv.columns ), std::move( csv.tiles ), std::move( comments ), binDirectory, views[0], views[1] );
    if ( !newWorkspace->build() )
    {
        newWorkspace->removeEntities();
        return false;
    }
    workspace = std::move( newWorkspace );
    return true;
}
