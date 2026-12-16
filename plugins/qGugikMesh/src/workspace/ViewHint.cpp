#include "workspace/ViewHint.h"

// qCC_db
#include <ccColorScale.h>
#include <ccGenericGLDisplay.h>
#include <ccScalarField.h>

// qCC_glWindow
#include <ccGLWindowInterface.h>

#include <QFont>
#include <QFontMetrics>
#include <QStringList>

#include <algorithm>
#include <cmath>

namespace
{
	//! Free space between the hint and the view's top and side edges (pixels)
	constexpr int c_edgeMargin = 10;
	//! Opacity of the box behind each line (same as CloudCompare's entity names)
	constexpr float c_backgroundAlpha = 0.75f;

	//! Splits text into lines no wider than maxWidth (pixels). Words are separated by spaces;
	//! a single word wider than maxWidth still gets its own line.
	QStringList WrapText( const QString& text, const QFontMetrics& metrics, int maxWidth )
	{
		QStringList lines;
		QString     line;
		for ( const QString& word : text.split( QLatin1Char( ' ' ), Qt::SkipEmptyParts ) )
		{
			const QString candidate = line.isEmpty() ? word : line + QLatin1Char( ' ' ) + word;
			if ( !line.isEmpty() && metrics.boundingRect( candidate ).width() > maxWidth )
			{
				lines.push_back( line );
				line = word;
			}
			else
			{
				line = candidate;
			}
		}
		if ( !line.isEmpty() )
		{
			lines.push_back( line );
		}
		return lines;
	}

	//! Left edge (pixels from the view's left side) of the scalar field colour scale that
	//! CloudCompare draws at the right side of the view, or the view's width if none is drawn
	/** Follows the layout of ccRenderingTools::DrawColorRamp() in CloudCompare 2.13.2 and 2.14.0
	    (update this if a newer CloudCompare draws the scale elsewhere): the ramp and its histogram at
	    the right edge, the value labels right-aligned to their left, the title centred above
	    the ramp. The widest label is estimated from the key values the labels start from (the
	    labels CloudCompare adds between them lie within their range, so they are not wider).
	**/
	int ColorScaleLeft( const CC_DRAW_CONTEXT& context, const QFont& font )
	{
		const ccScalarField* sf = context.sfColorScaleToDisplay;
		if ( sf == nullptr || !sf->getColorScale() || context.display == nullptr )
		{
			return context.glW;
		}
		// DrawColorRamp() makes the same cast: draw contexts come from ccGLWindowInterface
		const ccGLWindowInterface* win    = static_cast<const ccGLWindowInterface*>( context.display );
		const ccGui::ParamStruct&  params = win->getDisplayParameters();
		const float                zoom   = context.renderZoom;
		const QFontMetrics         metrics( font ); // DrawColorRamp() uses the view's text font too

		// Ramp: not drawn at all when the view is too low for it
		int yStart = 0;
		int yStop  = 0;
		win->computeColorRampAreaLimits( yStart, yStop );
		const int scaleWidth = static_cast<int>( params.colorScaleRampWidth * zoom );
		if ( yStop - yStart < scaleWidth )
		{
			return context.glW;
		}
		const bool                       logScale       = sf->logScale();
		const ccScalarField::Histogram&  histogram      = sf->getHistogram();
		const bool                       showHistogram  = params.colorScaleShowHistogram && !logScale && histogram.maxValue != 0 && histogram.size() > 1;
		const int                        histogramWidth = showHistogram ? scaleWidth / 2 : 0;
		const int                        rightMargin    = static_cast<int>( 20 * zoom );
		const int                        rampLeft       = context.glW - 1 - ( scaleWidth + histogramWidth + rightMargin );
		const int                        borderWidth    = static_cast<int>( 2 * zoom );
		const int                        tickSize       = static_cast<int>( 4 * zoom );

		// Labels: right-aligned at this x
		const int labelsRight = rampLeft - 2 * tickSize - borderWidth;
		const int precision   = static_cast<int>( params.displayedNumPrecision );
		int       labelWidth  = 0;
		auto      measure     = [&metrics, &labelWidth]( const QString& text ) { labelWidth = std::max( labelWidth, metrics.boundingRect( text ).width() ); };
		if ( logScale )
		{
			measure( QString::number( -1.0, 'E', precision ) ); // all the same width: -d.ddd...E+dd
		}
		const ccColorScale::LabelSet& customLabels = sf->getColorScale()->customLabels();
		if ( customLabels.size() >= 2 )
		{
			for ( const ccColorScale::Label& label : customLabels )
			{
				measure( !label.text.isEmpty() ? label.text : QString::number( label.value, 'f', precision ) );
			}
		}
		else if ( !logScale )
		{
			const ccScalarField::Range& displayed  = sf->displayRange();
			const ccScalarField::Range& saturation = sf->saturationRange();
			const double                values[]   = { displayed.min(),  displayed.start(),  displayed.stop(),  displayed.max(),
			                                           saturation.min(), saturation.start(), saturation.stop(), saturation.max(),
			                                           -saturation.max(), 0.0 };
			for ( const double value : values )
			{
				measure( std::isfinite( value ) ? QString::number( value, 'f', precision ) : QStringLiteral( "+Inf" ) );
			}
		}
		int left = labelsRight - labelWidth;

		// Title (the scalar field name, with CloudCompare's suffixes): centred above the ramp,
		// or right-aligned near the view's edge if it doesn't fit there
#if GUGIK_CC_VERSION >= 21400
		// 2.14: the name is a std::string, a field without one is titled "Unnamed", and the
		// [Shifted] suffix is gone
		const std::string& sfName   = sf->getName();
		const bool         hasTitle = true;
		QString            title    = sfName.empty() ? QStringLiteral( "Unnamed" ) : QString::fromStdString( sfName );
#else
		// 2.13: no title if the field has no name
		const bool hasTitle = ( sf->getName() != nullptr );
		QString    title;
		if ( hasTitle )
		{
			title = QString( sf->getName() );
			if ( sf->getGlobalShift() != 0 )
			{
				title += QStringLiteral( "[Shifted]" );
			}
		}
#endif
		if ( hasTitle )
		{
			if ( logScale )
			{
				title += QStringLiteral( "[Log scale]" );
			}
			const int titleWidth = metrics.boundingRect( title ).width();
			const int rampMiddle = rampLeft + scaleWidth / 2;
			const int sideMargin = static_cast<int>( 5 * zoom );
			const int titleLeft  = ( rampMiddle + titleWidth / 2 + sideMargin >= context.glW ) ? context.glW - 1 - sideMargin - titleWidth
			                                                                                   : rampMiddle - titleWidth / 2;
			left = std::min( left, titleLeft );
		}

		return std::max( 0, left );
	}
} // namespace

gugik::ViewHint::ViewHint( const QString& text )
    : ccHObject( QStringLiteral( "GUGIK hint" ) )
    , m_text( text )
{
	// ccHObject starts hidden with its visibility locked (as a group), and ccHObject::draw()
	// only calls drawMeOnly() for visible objects. Same as cc2DLabel's constructor.
	lockVisibility( false );
	setVisible( true );
}

void gugik::ViewHint::drawMeOnly( CC_DRAW_CONTEXT& context )
{
	if ( !MACRO_Draw2D( context ) || !MACRO_Foreground( context ) || MACRO_EntityPicking( context ) || context.display == nullptr )
	{
		return;
	}

	ccGenericGLDisplay* display = context.display;
	const QFont         font    = display->getTextDisplayFont(); // what displayText() uses by default
	const QFontMetrics  metrics( font );

	// Box around each line: same margin as ccGLWindowInterface::displayText() draws
	const int boxMargin = std::max( metrics.height() / 4, metrics.descent() + 1 );
	// Line pitch: the boxes of consecutive lines touch without overlapping (an overlap would
	// show as a darker band). displayText() puts the baseline at y and the box from
	// y - boxMargin to y + (glyph height above the baseline - descent) + boxMargin.
	const int lineStep = metrics.ascent() - metrics.descent() + 2 * boxMargin;

	// Free space: from the view's left side to the colour scale (if any) on the right side.
	// The hint is centred in it, with c_edgeMargin between its boxes and either end.
	const int         freeWidth = ColorScaleLeft( context, font );
	const int         maxWidth  = std::max( 1, freeWidth - 2 * ( c_edgeMargin + boxMargin ) );
	const QStringList lines     = WrapText( m_text, metrics, maxWidth );

	// displayText() takes OpenGL coordinates: y goes up from the bottom of the view
	int y = context.glH - c_edgeMargin - boxMargin - ( metrics.ascent() - metrics.descent() );
	for ( const QString& line : lines )
	{
		display->displayText( line,
		                      freeWidth / 2,
		                      y,
		                      ccGenericGLDisplay::ALIGN_HMIDDLE | ccGenericGLDisplay::ALIGN_VTOP,
		                      c_backgroundAlpha,
		                      nullptr, // the view's text colour
		                      &font );
		y -= lineStep;
	}
}
