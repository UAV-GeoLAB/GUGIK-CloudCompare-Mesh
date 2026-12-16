#include "tools/BuildFastPreviews.h"
#include "tools/BuildFastPreviewsProgressDialog.h"

#include "TileComments.h"

#include "ui_build_fast_previews_options.h"

// CCPluginAPI
#include <ccMainAppInterface.h>

// qCC_db
#include <ccLog.h>

#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMainWindow>
#include <QMessageBox>
#include <QPointer>
#include <QSettings>


namespace
{
    const QString LogPrefix = QString( "[GUGIK] Build fast previews" );

    //! Progress dialog of the last started process (null once it has been closed)
    QPointer<gugik::BuildFastPreviewsProgressDialog> LastProgressDialog;

    QString PathOrEmpty( const QString& path )
    {
        return path.isEmpty() ? QString( "<empty>" ) : path;
    }

    void LogOptions( const gugik::BuildFastPreviewsOptions& options )
    {
        ccLog::Print( LogPrefix + QString( " - selected options:" ) );
        ccLog::Print( QString( "    input CSV:         %1" ).arg( PathOrEmpty( options.inputCsvPath ) ) );
        ccLog::Print( QString( "    input ZIP folder:  %1" )
                          .arg( options.inputZipDirectory.isEmpty() ? QString( "<paths from the CSV>" ) : options.inputZipDirectory ) );
        ccLog::Print( QString( "    output workspace:  %1" ).arg( PathOrEmpty( options.outputWorkspacePath ) ) );
        ccLog::Print( QString( "    min score:         %1" )
                          .arg( options.useMinScore ? QString::number( options.minScore ) : QString( "off" ) ) );
        ccLog::Print( QString( "    max CSV rows:      %1" )
                          .arg( options.useMaxRows ? QString::number( options.maxRows ) : QString( "off" ) ) );
        ccLog::Print( QString( "    force overwrite:   %1" )
                          .arg( options.forceOverwrite ? QString( "yes" ) : QString( "no" ) ) );
    }

    //! Checks the paths entered in the dialog
    /** Shows a warning and focuses the wrong field if a path is invalid. The ZIP directory is
        optional: empty = the ZIP paths written in the CSV.
        \return true if all the paths are valid
    **/
    bool ValidatePaths( QWidget* dialog, const Ui::buildFastPreviewsDialog& ui )
    {
        const auto fail = [dialog]( QLineEdit* field, const QString& message ) {
            QMessageBox::warning( dialog, QObject::tr( "Build fast previews" ), message );
            field->setFocus();
            field->selectAll();
            return false;
        };

        const QString csvPath = ui.inputCsvLineEdit->text().trimmed();
        if ( csvPath.isEmpty() )
        {
            return fail( ui.inputCsvLineEdit, QObject::tr( "Please select the input data CSV file." ) );
        }
        const QFileInfo csvInfo( csvPath );
        if ( !csvInfo.exists() )
        {
            return fail( ui.inputCsvLineEdit, QObject::tr( "Input data CSV does not exist:\n%1" ).arg( csvPath ) );
        }
        if ( !csvInfo.isFile() )
        {
            return fail( ui.inputCsvLineEdit, QObject::tr( "Input data CSV is not a file:\n%1" ).arg( csvPath ) );
        }
        if ( gugik::IsCommentFile( csvPath ) )
        {
            return fail( ui.inputCsvLineEdit,
                         QObject::tr( "This is a workspace's comment file (comments.csv), not a tile list:\n%1" ).arg( csvPath ) );
        }

        const QString zipDirectory = ui.inputZipDirectoryLineEdit->text().trimmed();
        if ( !zipDirectory.isEmpty() )
        {
            const QFileInfo zipInfo( zipDirectory );
            if ( !zipInfo.isAbsolute() )
            {
                return fail( ui.inputZipDirectoryLineEdit,
                             QObject::tr( "Input ZIP directory must be an absolute path:\n%1" ).arg( zipDirectory ) );
            }
            if ( !zipInfo.exists() )
            {
                return fail( ui.inputZipDirectoryLineEdit, QObject::tr( "Input ZIP directory does not exist:\n%1" ).arg( zipDirectory ) );
            }
            if ( !zipInfo.isDir() )
            {
                return fail( ui.inputZipDirectoryLineEdit,
                             QObject::tr( "Input ZIP directory is not a directory:\n%1" ).arg( zipDirectory ) );
            }
        }

        const QString outputPath = ui.outputWorkspaceLineEdit->text().trimmed();
        if ( outputPath.isEmpty() )
        {
            return fail( ui.outputWorkspaceLineEdit, QObject::tr( "Please select the output workspace location." ) );
        }
        const QFileInfo outputInfo( outputPath );
        if ( !outputInfo.exists() )
        {
            return fail( ui.outputWorkspaceLineEdit,
                         QObject::tr( "Output workspace location does not exist:\n%1" ).arg( outputPath ) );
        }
        if ( !outputInfo.isDir() )
        {
            return fail( ui.outputWorkspaceLineEdit,
                         QObject::tr( "Output workspace location is not a directory:\n%1" ).arg( outputPath ) );
        }

        return true;
    }

    //! Checks that the input CSV can be read, that its ZIPs can be taken from the ZIP directory
    //! (if one is given) and, if the workspace already has a comment file (an earlier CSV was
    //! imported there), that it lists the same tiles
    /** Shows an error dialog if not. Paths must have been checked by ValidatePaths.
        \return true if the CSV can be imported into the workspace
    **/
    bool ValidateAgainstWorkspace( QWidget* dialog, const Ui::buildFastPreviewsDialog& ui )
    {
        const QString csvPath = ui.inputCsvLineEdit->text().trimmed();
        const QString zipDirectory = ui.inputZipDirectoryLineEdit->text().trimmed();
        const QString workspacePath = ui.outputWorkspaceLineEdit->text().trimmed();

        QApplication::setOverrideCursor( Qt::WaitCursor ); // a large CSV takes a moment to read
        gugik::TileCsv csv;
        QString error;
        bool ok = gugik::ReadTileCsv( csvPath, csv, error );
        if ( ok )
        {
            ok = gugik::ApplyZipDirectory( csv.tiles, zipDirectory, error );
        }
        if ( ok )
        {
            ok = gugik::CheckTilesMatchCommentFile( gugik::CommentFilePath( workspacePath ), csv.tiles, error );
        }
        QApplication::restoreOverrideCursor();

        if ( !ok )
        {
            QMessageBox::critical( dialog,
                                   QObject::tr( "Build fast previews" ),
                                   QObject::tr( "Can't import %1 into the workspace %2:\n\n%3" )
                                       .arg( QDir::toNativeSeparators( csvPath ), QDir::toNativeSeparators( workspacePath ), error ) );
            ccLog::Warning( LogPrefix + QString( " - import refused: " ) + error );
        }
        return ok;
    }

    // Last used values: stored in CloudCompare's own settings (QSettings with the organization and
    // application names set by CloudCompare), in this group.
    const QString SettingsGroup = QString( "qGugikMesh/BuildFastPreviews" );

    namespace SettingsKey
    {
        const QString InputCsvPath = QString( "inputCsvPath" );
        const QString InputZipDirectory = QString( "inputZipDirectory" );
        const QString OutputWorkspacePath = QString( "outputWorkspacePath" );
        const QString UseMinScore = QString( "useMinScore" );
        const QString MinScore = QString( "minScore" );
        const QString UseMaxRows = QString( "useMaxRows" );
        const QString MaxRows = QString( "maxRows" );
        const QString ForceOverwrite = QString( "forceOverwrite" );
    }

    //! Fills the dialog with the last used values (values from the .ui are the defaults)
    void LoadLastUsedValues( const Ui::buildFastPreviewsDialog& ui )
    {
        QSettings settings;
        settings.beginGroup( SettingsGroup );

        ui.inputCsvLineEdit->setText( settings.value( SettingsKey::InputCsvPath, ui.inputCsvLineEdit->text() ).toString() );
        ui.inputZipDirectoryLineEdit->setText(
            settings.value( SettingsKey::InputZipDirectory, ui.inputZipDirectoryLineEdit->text() ).toString() );
        ui.outputWorkspaceLineEdit->setText(
            settings.value( SettingsKey::OutputWorkspacePath, ui.outputWorkspaceLineEdit->text() ).toString() );
        ui.minimumScoreSpinbox->setValue(
            settings.value( SettingsKey::MinScore, ui.minimumScoreSpinbox->value() ).toDouble() );
        ui.maximumRowsSpinbox->setValue( settings.value( SettingsKey::MaxRows, ui.maximumRowsSpinbox->value() ).toInt() );
        // checkboxes after the spinboxes: their toggled() signal enables/disables the spinboxes
        ui.minimumScoreCheckbox->setChecked(
            settings.value( SettingsKey::UseMinScore, ui.minimumScoreCheckbox->isChecked() ).toBool() );
        ui.maximumRowsCheckbox->setChecked(
            settings.value( SettingsKey::UseMaxRows, ui.maximumRowsCheckbox->isChecked() ).toBool() );
        ui.forceOverwriteCheckbox->setChecked(
            settings.value( SettingsKey::ForceOverwrite, ui.forceOverwriteCheckbox->isChecked() ).toBool() );

        settings.endGroup();
    }

    //! Stores the options accepted by the user as the last used values
    void SaveLastUsedValues( const gugik::BuildFastPreviewsOptions& options )
    {
        QSettings settings;
        settings.beginGroup( SettingsGroup );

        settings.setValue( SettingsKey::InputCsvPath, options.inputCsvPath );
        settings.setValue( SettingsKey::InputZipDirectory, options.inputZipDirectory );
        settings.setValue( SettingsKey::OutputWorkspacePath, options.outputWorkspacePath );
        settings.setValue( SettingsKey::UseMinScore, options.useMinScore );
        settings.setValue( SettingsKey::MinScore, options.minScore );
        settings.setValue( SettingsKey::UseMaxRows, options.useMaxRows );
        settings.setValue( SettingsKey::MaxRows, options.maxRows );
        settings.setValue( SettingsKey::ForceOverwrite, options.forceOverwrite );

        settings.endGroup();
    }
}

std::unique_ptr<gugik::BuildFastPreviewsOptions> gugik::GetOptionsWithDialog( QWidget* parent )
{
    QDialog dialog( parent );
    Ui::buildFastPreviewsDialog ui;
    ui.setupUi( &dialog );
    LoadLastUsedValues( ui );

    QObject::connect( ui.inputCsvButton, &QToolButton::clicked, &dialog, [&dialog, &ui]() {
        const QString path = QFileDialog::getOpenFileName( &dialog,
                                                           QObject::tr( "Select input data CSV" ),
                                                           ui.inputCsvLineEdit->text(),
                                                           QObject::tr( "CSV files (*.csv);;All files (*)" ) );
        if ( !path.isEmpty() )
        {
            ui.inputCsvLineEdit->setText( path );
        }
    } );

    QObject::connect( ui.inputZipDirectoryButton, &QToolButton::clicked, &dialog, [&dialog, &ui]() {
        // start in the given folder, or else in the CSV's one (the ZIPs are often next to it)
        QString start = ui.inputZipDirectoryLineEdit->text().trimmed();
        if ( start.isEmpty() && !ui.inputCsvLineEdit->text().trimmed().isEmpty() )
        {
            start = QFileInfo( ui.inputCsvLineEdit->text().trimmed() ).absolutePath();
        }
        const QString path = QFileDialog::getExistingDirectory( &dialog, QObject::tr( "Select input ZIP directory" ), start );
        if ( !path.isEmpty() )
        {
            ui.inputZipDirectoryLineEdit->setText( QDir::toNativeSeparators( path ) );
        }
    } );

    QObject::connect( ui.outputWorkspaceButton, &QToolButton::clicked, &dialog, [&dialog, &ui]() {
        const QString path = QFileDialog::getExistingDirectory( &dialog,
                                                                QObject::tr( "Select output workspace location" ),
                                                                ui.outputWorkspaceLineEdit->text() );
        if ( !path.isEmpty() )
        {
            ui.outputWorkspaceLineEdit->setText( path );
        }
    } );

    // The .ui connects OK (accepted) directly to QDialog::accept(). Replace that connection so the
    // paths and the CSV are checked first and the dialog stays open while one is invalid. uic connects with the
    // string-based syntax, so it must be disconnected with the same syntax.
    QObject::disconnect( ui.buttonBox, SIGNAL( accepted() ), &dialog, SLOT( accept() ) );
    QObject::connect( ui.buttonBox, &QDialogButtonBox::accepted, &dialog, [&dialog, &ui]() {
        if ( ValidatePaths( &dialog, ui ) && ValidateAgainstWorkspace( &dialog, ui ) )
        {
            dialog.accept();
        }
    } );

    if ( dialog.exec() != QDialog::Accepted )
    {
        return nullptr;
    }

    auto options = std::make_unique<BuildFastPreviewsOptions>();
    options->inputCsvPath = ui.inputCsvLineEdit->text().trimmed();
    options->inputZipDirectory = ui.inputZipDirectoryLineEdit->text().trimmed();
    options->outputWorkspacePath = ui.outputWorkspaceLineEdit->text().trimmed();
    options->useMinScore = ui.minimumScoreCheckbox->isChecked();
    options->minScore = ui.minimumScoreSpinbox->value();
    options->useMaxRows = ui.maximumRowsCheckbox->isChecked();
    options->maxRows = ui.maximumRowsSpinbox->value();
    options->forceOverwrite = ui.forceOverwriteCheckbox->isChecked();

    SaveLastUsedValues( *options );
    return options;
}

void gugik::RunBuildProcessWithProgressDialog( const BuildFastPreviewsOptions& options, QWidget* parent )
{
    auto* dialog = new BuildFastPreviewsProgressDialog( options, parent );
    dialog->setAttribute( Qt::WA_DeleteOnClose );
    // blocks input to CloudCompare's main window while the dialog is open; the event loop keeps
    // running (the main window still repaints, the dialog keeps updating)
    dialog->setWindowModality( Qt::WindowModal );
    LastProgressDialog = dialog;

    dialog->show();
    dialog->start();
}

bool gugik::StartTileConversion( const QVector<TileRecord>& tiles,
                                 const QVector<TileRecord>& allTiles,
                                 const GlobalShift& globalShift,
                                 const QString& outputDir,
                                 QWidget* parent,
                                 QObject* context,
                                 std::function<void( const QVector<int>& )> onFinished )
{
    // one process at a time: a second one could write to the same outputs
    if ( LastProgressDialog != nullptr && LastProgressDialog->isRunning() )
    {
        ccLog::Warning( LogPrefix + QString( " - already running" ) );
        LastProgressDialog->raise();
        LastProgressDialog->activateWindow();
        return false;
    }

    auto* dialog = new BuildFastPreviewsProgressDialog( tiles, allTiles, globalShift, outputDir, parent );
    dialog->setAttribute( Qt::WA_DeleteOnClose );
    dialog->setWindowModality( Qt::WindowModal );
    // before start(): conversionFinished may be emitted inside it (e.g. output folder error)
    QObject::connect( dialog, &BuildFastPreviewsProgressDialog::conversionFinished, context, std::move( onFinished ), Qt::QueuedConnection );
    LastProgressDialog = dialog;

    dialog->show();
    dialog->start();
    return true;
}

void gugik::BuildFastPreviews( ccMainAppInterface* app )
{
    QWidget* parent = ( app != nullptr ) ? app->getMainWindow() : nullptr;

    // one process at a time: a second one would write to the same outputs
    if ( LastProgressDialog != nullptr && LastProgressDialog->isRunning() )
    {
        ccLog::Warning( LogPrefix + QString( " - already running" ) );
        LastProgressDialog->raise();
        LastProgressDialog->activateWindow();
        return;
    }

    auto options = GetOptionsWithDialog( parent );
    if ( options == nullptr ) // User clicked cancel
    {
        ccLog::Print( LogPrefix + QString( " - cancelled by user" ) );
        return;
    }

    LogOptions( *options );

    RunBuildProcessWithProgressDialog( *options, parent );
}
