#pragma once

// qCC_db
#include <ccHObject.h>

#include <QString>

namespace gugik
{
	//! Hint text drawn at the top of a view, for as long as it is in the view's own DB
	/** Add it with ccGLWindowInterface::addToOwnDB(); remove it with removeFromOwnDB() and
	    delete it (the view doesn't own it).

	    The text is centred in the free space left of the scalar field colour scale (the whole
	    width if no scale is shown) and word-wrapped to it at every redraw, so it follows
	    resizing and the scale being shown or hidden.
	    Each line is drawn in the view's text colour on a half-transparent box of the inverted
	    colour, so it stays readable on any background.

	    Why not ccGLWindowInterface::displayNewMessage(): CloudCompare draws one message per line
	    and only the first one in the text colour. renderText() leaves the current OpenGL colour
	    set to white, and drawForeground() sets the text colour only once before all messages.
	**/
	class ViewHint : public ccHObject
	{
	public:
		explicit ViewHint( const QString& text );

	protected:
		//! Draws only in the 2D foreground pass (not when picking)
		void drawMeOnly( CC_DRAW_CONTEXT& context ) override;

	private:
		QString m_text;
	};
} // namespace gugik
