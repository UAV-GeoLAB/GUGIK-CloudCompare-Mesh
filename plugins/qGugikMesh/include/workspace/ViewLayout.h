#pragma once

#include <QList>

class ccMainAppInterface;
class ccGLWindowInterface;
class QMdiSubWindow;

namespace gugik
{
	//! Closes all 3D views, opens 'count' new ones and tiles them (like 3D Views > Tile).
	//! With 2 views they end up side by side; the first (left) one is made active.
	/** \return the new views in creation order (left to right), or an empty list on error
	    (details go to the console)
	**/
	QList<QMdiSubWindow*> ResetViews( ccMainAppInterface& app, int count );

	//! 3D window shown in an MDI sub-window (nullptr if none)
	ccGLWindowInterface* GLWindowOf( QMdiSubWindow* view );
} // namespace gugik
