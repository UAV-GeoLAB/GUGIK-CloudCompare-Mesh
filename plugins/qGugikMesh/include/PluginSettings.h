#pragma once

#include <QColor>
#include <QVector>

namespace gugik
{
    //! A breakpoint of the absolute score colour scale
    struct ScoreBreakpoint
    {
        double value = 0.0;
        QColor color;
    };

    //! Plugin settings (Plugins > GUGIK mesh > Settings), stored in CloudCompare's own settings in
    //! the qGugikMesh/Settings group. Read by the tools each time they start, so a change applies
    //! to the next build / conversion / Open workspace.
    struct PluginSettings
    {
        //! Fast previews: several tiles converted at the same time (else one at a time)
        bool parallelProcessing = true;
        //! Fast previews: number of tiles converted at the same time (= CloudCompare processes)
        //! when parallelProcessing is on: 2 .. MaxProcessCount()
        int processCount = 2;
        //! Workspace table: hide the tile id (Kafel), bounding box and ZIP path columns
        bool limitedColumns = true;
        //! Open workspace: check which tiles without a BIN have their ZIP (slow on remote storage).
        //! Off: every tile without a BIN is assumed to have one.
        bool checkZipExists = true;
        //! Load tiles by selection: asks for confirmation when more tiles than this would be loaded
        //! (converted ones included): 1 .. MaxConfirmLoadThreshold
        int confirmLoadThreshold = 10;
        //! Breakpoints of the "GUGiK Score (absolute)" colour scale, sorted by value, at least 2,
        //! first value < last value (default: 0 green, 50 yellow, 100 red)
        QVector<ScoreBreakpoint> scoreBreakpoints;
    };

    //! Whether breakpoints make a valid scale: at least 2, sorted, first value < last value
    bool AreValidBreakpoints( const QVector<ScoreBreakpoint>& breakpoints );

    constexpr int MaxConfirmLoadThreshold = 100000;

    //! Default values (processCount: half the logical cores, 2 .. 4, as each process can take a
    //! few GB of memory for a large tile)
    PluginSettings DefaultSettings();

    //! Saved settings; defaults for the ones never saved
    PluginSettings LoadSettings();

    void SaveSettings( const PluginSettings& settings );

    //! Removes the whole qGugikMesh/Settings group (also "Do not ask again" before converting and
    //! the colour scale breakpoints)
    void ResetSettings();

    //! Highest number of processes: the number of logical cores (at least 2)
    int MaxProcessCount();

    //! Tiles converted at the same time: 1 without parallel processing, else processCount
    //! (limited to 2 .. MaxProcessCount())
    int ConversionProcessCount( const PluginSettings& settings );

    //! "Do not ask again" of the question before converting tiles on demand
    bool DoNotAskBeforeConverting();
    void SetDoNotAskBeforeConverting( bool doNotAsk );
}
