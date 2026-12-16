#pragma once

#include <QString>

namespace gugik
{
    //! Settings file of a workspace: <workspace>/workspace.json
    /** A JSON object (UTF-8), written by Build fast mesh previews and read by Open workspace.
        Missing file = default settings. Keys:
          - "zipDirectory": folder with all the tiles' ZIPs (see ApplyZipDirectory); missing or
            empty: the ZIP paths as written in the CSV
    **/
    QString WorkspaceSettingsPath( const QString& workspacePath );

    //! Reads the workspace's ZIP directory
    /** \param[out] zipDirectory the folder, or empty if not set (no settings file, or no key)
        \param[out] error why the settings file can't be read (when returning false)
        \return false if the settings file exists but can't be read or isn't a JSON object
    **/
    bool LoadWorkspaceZipDirectory( const QString& workspacePath, QString& zipDirectory, QString& error );

    //! Stores the workspace's ZIP directory (empty: removes it), keeping the file's other keys
    /** \param[out] error why the settings file can't be read or written (when returning false)
    **/
    bool SaveWorkspaceZipDirectory( const QString& workspacePath, const QString& zipDirectory, QString& error );
}
