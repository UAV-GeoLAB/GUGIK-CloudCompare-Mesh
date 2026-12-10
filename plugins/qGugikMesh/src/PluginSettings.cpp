#include "PluginSettings.h"

#include <QSettings>
#include <QStringList>
#include <QThread>

#include <algorithm>

namespace
{
    const QString Group = QString( "qGugikMesh/Settings" );

    namespace Key
    {
        const QString ParallelProcessing = QString( "parallelProcessing" );
        const QString ProcessCount = QString( "processCount" );
        const QString LimitedColumns = QString( "limitedColumns" );
        const QString CheckZipExists = QString( "checkZipExists" );
        const QString ConfirmLoadThreshold = QString( "confirmLoadThreshold" );
        //! List of "<value> <#rrggbb>" (CloudCompare doesn't store locked colour scales itself)
        const QString ScoreBreakpoints = QString( "scoreColorScale" );
        const QString DoNotAskBeforeConverting = QString( "doNotAskBeforeConverting" );
    }

    constexpr int MinProcessCount = 2;
    constexpr int MaxDefaultProcessCount = 4;

    int ClampProcessCount( int count )
    {
        return std::max( MinProcessCount, std::min( count, gugik::MaxProcessCount() ) );
    }

    int ClampConfirmLoadThreshold( int threshold )
    {
        return std::max( 1, std::min( threshold, gugik::MaxConfirmLoadThreshold ) );
    }

    QStringList BreakpointsToStrings( const QVector<gugik::ScoreBreakpoint>& breakpoints )
    {
        QStringList list;
        for ( const gugik::ScoreBreakpoint& breakpoint : breakpoints )
        {
            list << QString( "%1 %2" ).arg( breakpoint.value, 0, 'g', 17 ).arg( breakpoint.color.name() );
        }
        return list;
    }

    //! Empty if a value can't be read (then the defaults are used)
    QVector<gugik::ScoreBreakpoint> BreakpointsFromStrings( const QStringList& list )
    {
        QVector<gugik::ScoreBreakpoint> breakpoints;
        for ( const QString& item : list )
        {
            const QStringList parts = item.split( ' ', Qt::SkipEmptyParts );
            bool ok = false;
            gugik::ScoreBreakpoint breakpoint;
            breakpoint.value = ( parts.size() == 2 ) ? parts[0].toDouble( &ok ) : 0.0;
            breakpoint.color = ( parts.size() == 2 ) ? QColor( parts[1] ) : QColor();
            if ( !ok || !breakpoint.color.isValid() )
            {
                return {};
            }
            breakpoints.push_back( breakpoint );
        }
        return breakpoints;
    }
}

bool gugik::AreValidBreakpoints( const QVector<ScoreBreakpoint>& breakpoints )
{
    if ( breakpoints.size() < 2 || !( breakpoints.front().value < breakpoints.back().value ) )
    {
        return false;
    }
    for ( int i = 1; i < breakpoints.size(); ++i )
    {
        if ( breakpoints[i].value < breakpoints[i - 1].value || !breakpoints[i].color.isValid() )
        {
            return false;
        }
    }
    return breakpoints.front().color.isValid();
}

gugik::PluginSettings gugik::DefaultSettings()
{
    PluginSettings settings;
    settings.processCount = ClampProcessCount( std::min( MaxDefaultProcessCount, QThread::idealThreadCount() / 2 ) );
    settings.scoreBreakpoints = { { 0.0, QColor( Qt::green ) }, { 50.0, QColor( Qt::yellow ) }, { 100.0, QColor( Qt::red ) } };
    return settings;
}

gugik::PluginSettings gugik::LoadSettings()
{
    const PluginSettings defaults = DefaultSettings();

    QSettings stored;
    stored.beginGroup( Group );
    PluginSettings settings;
    settings.parallelProcessing = stored.value( Key::ParallelProcessing, defaults.parallelProcessing ).toBool();
    settings.processCount = ClampProcessCount( stored.value( Key::ProcessCount, defaults.processCount ).toInt() );
    settings.limitedColumns = stored.value( Key::LimitedColumns, defaults.limitedColumns ).toBool();
    settings.checkZipExists = stored.value( Key::CheckZipExists, defaults.checkZipExists ).toBool();
    settings.confirmLoadThreshold = ClampConfirmLoadThreshold( stored.value( Key::ConfirmLoadThreshold, defaults.confirmLoadThreshold ).toInt() );
    settings.scoreBreakpoints = BreakpointsFromStrings( stored.value( Key::ScoreBreakpoints ).toStringList() );
    if ( !AreValidBreakpoints( settings.scoreBreakpoints ) )
    {
        settings.scoreBreakpoints = defaults.scoreBreakpoints; // never saved, or edited by hand
    }
    stored.endGroup();
    return settings;
}

void gugik::SaveSettings( const PluginSettings& settings )
{
    QSettings stored;
    stored.beginGroup( Group );
    stored.setValue( Key::ParallelProcessing, settings.parallelProcessing );
    stored.setValue( Key::ProcessCount, ClampProcessCount( settings.processCount ) );
    stored.setValue( Key::LimitedColumns, settings.limitedColumns );
    stored.setValue( Key::CheckZipExists, settings.checkZipExists );
    stored.setValue( Key::ConfirmLoadThreshold, ClampConfirmLoadThreshold( settings.confirmLoadThreshold ) );
    if ( AreValidBreakpoints( settings.scoreBreakpoints ) )
    {
        stored.setValue( Key::ScoreBreakpoints, BreakpointsToStrings( settings.scoreBreakpoints ) );
    }
    stored.endGroup();
}

void gugik::ResetSettings()
{
    QSettings().remove( Group );
}

int gugik::MaxProcessCount()
{
    return std::max( MinProcessCount, QThread::idealThreadCount() );
}

int gugik::ConversionProcessCount( const PluginSettings& settings )
{
    return settings.parallelProcessing ? ClampProcessCount( settings.processCount ) : 1;
}

bool gugik::DoNotAskBeforeConverting()
{
    return QSettings().value( Group + '/' + Key::DoNotAskBeforeConverting, false ).toBool();
}

void gugik::SetDoNotAskBeforeConverting( bool doNotAsk )
{
    QSettings().setValue( Group + '/' + Key::DoNotAskBeforeConverting, doNotAsk );
}
