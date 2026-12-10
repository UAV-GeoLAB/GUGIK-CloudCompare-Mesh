#pragma once

// Only Qt and minizip here (no CloudCompare libraries).

#include <QSet>
#include <QString>
#include <QStringList>

#include <atomic>
#include <cstdint>

namespace gugik
{
    //! Global shift applied on load: shifted = original + shift (CloudCompare's convention)
    struct GlobalShift
    {
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;
    };

    //! One ZIP (with one or more OBJs) to convert into one BIN (ConvertTile)
    struct TileConversionJob
    {
        QString zipPath;         //!< absolute path of the input ZIP
        QString outputBinPath;   //!< final BIN path (its folder must exist)
        GlobalShift globalShift; //!< stored in the BIN
        bool overwrite = false;  //!< replace an existing BIN (otherwise the tile is skipped)
        QString logCopyPath;     //!< if set: CloudCompare's full log is copied there (whatever the outcome)
    };

    //! Outcome of one conversion
    struct TileConversionResult
    {
        enum class Status : std::uint8_t
        {
            Converted,
            Skipped,
            Failed,
            Aborted
        };

        Status status = Status::Failed;
        QString message;     //!< one line: what was done, or why it failed
        QStringList details; //!< extra lines for failures (e.g. the end of CloudCompare's log)
    };

    //! Converts the OBJs of a ZIP into a single BIN, with a headless CloudCompare process
    /** Runs on a worker thread (blocking). Steps: extract the ZIP into a temporary folder, run
        'CloudCompare -SILENT' to load every OBJ (with the global shift) and save all meshes into
        one BIN, then move the BIN to job.outputBinPath. The temporary folder is always removed.
        CloudCompare only gets paths inside the temporary folder: its command line is read in the
        ANSI code page and its FILE option splits names on spaces.
        \param job what to convert
        \param cloudCompareExe CloudCompare executable (QCoreApplication::applicationFilePath())
        \param abortRequested checked between steps and while CloudCompare runs (the process is killed)
    **/
    TileConversionResult ConvertTile( const TileConversionJob& job,
                                      const QString& cloudCompareExe,
                                      const std::atomic<bool>& abortRequested );

    //! One ZIP to convert into one BIN per OBJ (ConvertZipPerObj)
    struct ZipConversionJob
    {
        QString zipPath;               //!< absolute path of the input ZIP
        QString outputDir;             //!< folder of the BINs (must exist): <OBJ base name>.bin
        GlobalShift globalShift;       //!< stored in the BINs
        bool overwrite = false;        //!< convert again OBJs whose BIN exists (otherwise they are left as they are)
        //! BIN base names the caller needs from this ZIP (its CSV rows). Without overwrite, nothing
        //! is done if they all exist; one still missing at the end makes the conversion fail.
        QStringList requiredBinNames;
        //! Lower-case BIN base names of all the tiles, of any ZIP (one set shared by all the jobs).
        //! An OBJ whose name is in it but not in requiredBinNames belongs to a tile of another ZIP:
        //! it is not converted, so that tile's BIN is never overwritten.
        QSet<QString> reservedBinNames;
    };

    //! Outcome of ConvertZipPerObj
    struct ZipConversionResult
    {
        TileConversionResult::Status status = TileConversionResult::Status::Failed;
        QString message;         //!< one line: what was done, or why it failed
        QStringList details;     //!< extra lines (skipped OBJs, failed OBJs, end of CloudCompare's log)
        QStringList writtenBins; //!< base names of the BINs written (also on failure: the ones that worked)
    };

    //! Converts each OBJ of a ZIP into its own BIN, with headless CloudCompare processes
    /** Runs on a worker thread (blocking). The ZIP is extracted once into a temporary folder;
        every OBJ in it is converted (also OBJs without a CSV row), except the excluded ones and,
        without overwrite, the ones whose BIN exists. One CloudCompare process loads and saves
        the OBJs one after the other (-O, -SAVE_MESHES ALL_AT_ONCE, -CLEAR); a ZIP with very many
        OBJs is split into several processes to stay below Windows' command line length limit.
        Fails (and writes nothing) if two OBJs of the ZIP have the same base name.
        \param job what to convert
        \param cloudCompareExe CloudCompare executable (QCoreApplication::applicationFilePath())
        \param abortRequested checked between steps and while CloudCompare runs (the process is killed)
    **/
    ZipConversionResult ConvertZipPerObj( const ZipConversionJob& job,
                                          const QString& cloudCompareExe,
                                          const std::atomic<bool>& abortRequested );
}
