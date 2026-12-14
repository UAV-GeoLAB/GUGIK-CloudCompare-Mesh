#pragma once

#include "GugikCsv.h"
#include "tools/BuildFastPreviews.h"
#include "tools/MeshTileConverter.h"

#include <QDialog>
#include <QElapsedTimer>
#include <QSet>
#include <QStringList>
#include <QThreadPool>
#include <QTimer>
#include <QVector>

#include <atomic>
#include <memory>

namespace Ui
{
    class BuildFastPreviewsProgressDialog;
}

namespace gugik
{
    //! Dialog that converts the CSV's tile ZIPs into BINs in the background
    /** Reads the CSV, computes the common global shift (centre of the XY extent of all CSV rows),
        then converts the selected tiles on worker threads. A ZIP may hold several tiles (OBJs,
        e.g. height levels): the selected tiles are grouped by ZIP, and each ZIP is one job that
        extracts it once and converts all its OBJs, one BIN each, with headless CloudCompare
        processes (see ConvertZipPerObj). This dialog only shows the progress and the logs.
        Abort (and closing the window or Esc while running) stops the running CloudCompare
        processes and skips the ZIPs not started yet. Once everything has stopped, the button
        becomes Close.

        Second use (conversion on demand, e.g. by Open workspace): converts a given list of tiles
        with a given shift into a given folder (no CSV reading, filtering or copy), emits
        conversionFinished() and closes itself if every tile was converted.
    **/
    class BuildFastPreviewsProgressDialog : public QDialog
    {
        Q_OBJECT

    public:
        //! Build fast mesh previews: reads options.inputCsvPath, converts into the workspace
        explicit BuildFastPreviewsProgressDialog( BuildFastPreviewsOptions options, QWidget* parent = nullptr );
        //! Conversion on demand: these tiles, with this shift, into outputDir (BINs not overwritten)
        //! \param allTiles all the workspace's tiles: their BIN names are never written by OBJs of other ZIPs
        BuildFastPreviewsProgressDialog( QVector<TileRecord> tiles,
                                         const QVector<TileRecord>& allTiles,
                                         GlobalShift globalShift,
                                         QString outputDir,
                                         QWidget* parent = nullptr );
        //! Asks the workers to stop and waits for them (they use this object)
        ~BuildFastPreviewsProgressDialog() override;

        //! Starts the process (only the first call does anything)
        void start();

        //! Whether the process is running (until the dialog has handled its end)
        bool isRunning() const { return m_running; }

        //! While running: requests abort instead of closing (Abort button, Esc, window close)
        /** Already a slot in QDialog (the .ui connects the button box to it); called virtually. **/
        void reject() override;

    signals:
        //! Emitted by a worker thread when a ZIP is done; delivered to the GUI thread (queued)
        /** \param jobIndex index in m_jobs
            \param status TileConversionResult::Status, as int
            \param writtenBins base names of the BINs written
        **/
        void jobFinished( int jobIndex, int status, const QString& message, const QStringList& details, const QStringList& writtenBins );

        //! Conversion on demand only: everything has stopped (also after an abort or an error)
        /** \param convertedTiles indexes, in the tiles given to the constructor, of the tiles that
            now have a BIN (converted, or skipped because the BIN already existed)
        **/
        void conversionFinished( const QVector<int>& convertedTiles );

    private:
        //! One ZIP to convert, and the tiles to convert that it holds
        struct ZipJob
        {
            QString zipPath;
            QVector<int> tiles;           //!< indexes in m_tiles
            QStringList requiredBinNames; //!< BIN names of all the tiles of this ZIP (not only the selected ones)
        };

        void init(); //!< common part of the constructors
        //! Reads the CSV and selects the tiles; returns false (and logs why) on error
        bool prepare();
        //! Groups m_tiles by ZIP into m_jobs, and fills m_reservedBinNames from allTiles
        void buildJobs( const QVector<TileRecord>& allTiles );
        void processJob( int jobIndex ); //!< runs on a worker thread
        void onJobFinished( int jobIndex, int status, const QString& message, const QStringList& details, const QStringList& writtenBins );
        void finish();
        void requestAbort();
        void updateProgressDescription();
        void appendLog( const QString& line );

        std::unique_ptr<Ui::BuildFastPreviewsProgressDialog> m_ui;

        // read by the worker threads: set before they start, not changed afterwards
        const BuildFastPreviewsOptions m_options;
        const bool m_onDemand = false; //!< conversion on demand (second constructor)
        QVector<TileRecord> m_tiles; //!< tiles to convert (after filtering)
        QVector<ZipJob> m_jobs;      //!< m_tiles grouped by ZIP
        QSet<QString> m_reservedBinNames; //!< lower-case BIN names of all the tiles (ZipConversionJob::reservedBinNames)
        GlobalShift m_globalShift;
        QString m_outputDir;         //!< {workspace}/mesh_tiles
        QString m_cloudCompareExe;

        QVector<int> m_convertedTiles; //!< indexes in m_tiles of the tiles that now have a BIN

        QThreadPool m_threadPool; //!< own pool, so CloudCompare's global pool is not occupied
        std::atomic<bool> m_abortRequested{ false };

        bool m_started = false;
        bool m_running = false;
        int m_finishedCount = 0;  //!< ZIPs done, including the ones skipped by abort
        int m_processedCount = 0; //!< ZIPs actually processed (converted, skipped or failed)
        int m_skippedJobCount = 0; //!< processed ZIPs skipped as all their BINs existed (left out of the time estimate)
        int m_convertedCount = 0; //!< tiles whose BIN was written
        int m_skippedCount = 0;   //!< tiles whose BIN already existed
        int m_failedCount = 0;    //!< tiles still without a BIN (failed ZIP)
        QElapsedTimer m_elapsed;
        QTimer m_refreshTimer; //!< refreshes the elapsed time between tiles
    };
}
