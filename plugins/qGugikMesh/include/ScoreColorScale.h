#pragma once

#include "PluginSettings.h"

namespace gugik
{
    //! Adds (or replaces) the "GUGiK Score (absolute)" colour scale in CloudCompare's colour scale
    //! list, so that it can be chosen for the tile index scalar field (Properties > colour scale)
    /** Absolute, from the first to the last breakpoint value; the breakpoint values are the
        labels of the colour bar. Locked, so it can only be edited in the plugin settings.
        CloudCompare doesn't store locked scales: the plugin registers it again at each start
        (breakpoints from the plugin settings).
        Invalid breakpoints (see AreValidBreakpoints) are ignored.
    **/
    void RegisterScoreColorScale( const QVector<ScoreBreakpoint>& breakpoints );
}
