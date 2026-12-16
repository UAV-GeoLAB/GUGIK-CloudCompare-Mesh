#pragma once

#include "GugikCsv.h"
#include "tools/MeshTileConverter.h"

#include <QString>
#include <QVector>

#include <functional>
#include <memory>

class ccMainAppInterface;
class QObject;
class QWidget;

namespace gugik
{
    //! Options chosen by the user in the "Build fast previews" dialog
    struct BuildFastPreviewsOptions
    {
        QString inputCsvPath;
        QString inputZipDirectory;  //!< folder with all the tiles' ZIPs (see ApplyZipDirectory); empty: the CSV's ZIP paths
        QString outputWorkspacePath;

        bool useMinScore = false;   //!< whether minScore filters CSV rows
        double minScore = 0.0;      //!< only tiles with score >= minScore are processed

        bool useMaxRows = false;    //!< whether maxRows limits CSV rows
        int maxRows = 0;

        bool forceOverwrite = false; //!< overwrite BIN files that already exist
    };

    //! Shows the options dialog (modal) and waits until it is closed
    /** \param parent parent widget of the dialog (CloudCompare's main window)
        \return chosen options, or nullptr if the user cancelled
    **/
    std::unique_ptr<BuildFastPreviewsOptions> GetOptionsWithDialog( QWidget* parent );

    //! Opens the (window-modal) progress dialog and starts the conversion in the background
    /** Returns immediately; the dialog deletes itself when closed.
        \param options options from GetOptionsWithDialog (copied)
        \param parent parent widget of the dialog (CloudCompare's main window)
    **/
    void RunBuildProcessWithProgressDialog( const BuildFastPreviewsOptions& options, QWidget* parent );

    void BuildFastPreviews( ccMainAppInterface* app );

    //! Converts tiles on demand (e.g. from Open workspace) with the build's progress dialog
    /** One process at a time, shared with Build fast mesh previews: if one is running, it is
        raised and nothing starts. Otherwise the (window-modal) dialog opens and converts the
        tiles' ZIPs in the background into outputDir (every OBJ of each ZIP, one BIN each;
        existing BINs are kept), then calls onFinished and closes itself if every tile was
        converted (it stays open with its log otherwise).
        \param allTiles all the workspace's tiles: OBJs of a ZIP never overwrite their BINs
        \param onFinished called once, queued, in context's thread (not if context was deleted),
               with the indexes in 'tiles' of the tiles that now have a BIN
        \return false if another process is running (onFinished is not called)
    **/
    bool StartTileConversion( const QVector<TileRecord>& tiles,
                              const QVector<TileRecord>& allTiles,
                              const GlobalShift& globalShift,
                              const QString& outputDir,
                              QWidget* parent,
                              QObject* context,
                              std::function<void( const QVector<int>& )> onFinished );
}
