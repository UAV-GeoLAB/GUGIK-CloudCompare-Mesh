#pragma once

#include <QString>

#include <memory>

class ccMainAppInterface;

namespace gugik {

    class Workspace;

    //! Plugins > GUGIK > Open workspace
    /** Asks for the workspace folder made by "Build fast mesh previews" (remembered for next
        time), then loads it with LoadWorkspace, from its first CSV in alphabetical order.

        \param workspace current workspace (replaced on success, reset if the old one was removed)
        Errors go to the console.
    **/
    void OpenWorkspace( ccMainAppInterface* app, std::unique_ptr<Workspace>& workspace );

    //! Loads a workspace folder, with one of its CSVs as the tile list
    /** Workspace folder (written by Build fast mesh previews):
        - one or more CSV tile lists, all listing the same tiles (e.g. 03_Jakosc_kafli.csv and
          04_Styki_kafli.csv): the ranking shown is the chosen one's
        - comments.csv: inspected flags and comments, shared by the CSVs
        - mesh_tiles subfolder: the converted tiles (BIN files)

        1. reads the CSV and checks it lists the same tiles as comments.csv (error dialog if not)
        2. removes the previous workspace's entities (if any)
        3. closes all 3D views, opens two new ones side by side
        4. builds the workspace: models in the left view, tile index in the right view, table
           panel on the right

        Nothing is changed if step 1 fails.
        \param workspace current workspace (replaced on success, reset if the old one was removed)
        \param csvName file name of the CSV in the workspace folder; empty: the first one in
               alphabetical order
        \return true if the new workspace is open
        Errors other than a tile list mismatch go to the console.
    **/
    bool LoadWorkspace( ccMainAppInterface* app, std::unique_ptr<Workspace>& workspace, const QString& workspacePath, const QString& csvName );

};
