#include "ScoreColorScale.h"

// qCC_db
#include <ccColorScale.h>
#include <ccColorScalesManager.h>
#include <ccLog.h>

#include <algorithm>

namespace
{
    //! Fixed, so that registering again replaces the scale
    const QString ScaleUuid = QString( "qGugikMesh-score-absolute" );
    const QString ScaleName = QString( "GUGiK Score (absolute)" );
}

void gugik::RegisterScoreColorScale( const QVector<ScoreBreakpoint>& breakpoints )
{
    ccColorScalesManager* manager = ccColorScalesManager::GetUniqueInstance();
    if ( manager == nullptr || !AreValidBreakpoints( breakpoints ) )
    {
        return;
    }

    const double minValue = breakpoints.front().value;
    const double maxValue = breakpoints.back().value;

    ccColorScale::Shared scale = ccColorScale::Create( ScaleName );
    scale->setUuid( ScaleUuid );

    ccColorScale::LabelSet labels;
    for ( const ScoreBreakpoint& breakpoint : breakpoints )
    {
        // relative position in the scale: 0 = first breakpoint, 1 = last one
        const double position = ( breakpoint.value - minValue ) / ( maxValue - minValue );
        scale->insert( ccColorScaleElement( std::max( 0.0, std::min( 1.0, position ) ), breakpoint.color ), false );
        labels.insert( ccColorScale::Label( breakpoint.value ) );
    }
    scale->setAbsolute( minValue, maxValue );
    scale->setCustomLabels( labels );
    scale->update();
    // after the steps: a locked (2.14: read-only) scale can't be changed
#if GUGIK_CC_VERSION >= 21400
    scale->setReadOnly( true );
#else
    scale->setLocked( true );
#endif

    manager->addScale( scale ); // replaces the previous version (same UUID)
    ccLog::PrintDebug( QString( "[GUGIK] Colour scale '%1' registered (%2 breakpoints, %3 .. %4)" )
                           .arg( ScaleName )
                           .arg( breakpoints.size() )
                           .arg( minValue )
                           .arg( maxValue ) );
}
