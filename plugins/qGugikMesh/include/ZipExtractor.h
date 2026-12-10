#pragma once

#include <QString>

#include <atomic>

namespace gugik
{
    //! Extracts every file of a ZIP archive into a folder (minizip; safe to call from any thread)
    /** Paths inside the archive are kept (sub-folders are created). Entries with an absolute path
        or a ".." component are refused, so nothing can be written outside destinationDir.
        File paths may contain any Unicode characters (the archive is read through QFile).
        \param zipPath ZIP file
        \param destinationDir existing folder to extract into
        \param[out] error what went wrong (when returning false)
        \param abortRequested if not null, extraction stops (returns false) once it becomes true
        \return true if every entry was extracted
    **/
    bool ExtractZip( const QString& zipPath,
                     const QString& destinationDir,
                     QString& error,
                     const std::atomic<bool>* abortRequested = nullptr );
}
