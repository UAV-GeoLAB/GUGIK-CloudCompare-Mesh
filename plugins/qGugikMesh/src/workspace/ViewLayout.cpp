#include "workspace/ViewLayout.h"

// CCPluginAPI
#include <ccMainAppInterface.h>

// qCC_glWindow
#include <ccGLWindowInterface.h>

#include <QAction>
#include <QMainWindow>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QTimer>

namespace
{
	// objectName of the "3D Views > New" action (qCC/ui_templates/mainWindow.ui).
	// The plugin API has no "create 3D view" call. ccMainAppInterface::createGLWindow only
	// creates a bare window, without MainWindow's wiring (selection, picking, closing, scene DB).
	// So we trigger CloudCompare's own action instead.
	const char* const c_newViewActionName = "actionNew3DView";

	void Error( ccMainAppInterface& app, const QString& message )
	{
		app.dispToConsole( QStringLiteral( "[GUGIK] Open workspace: " ) + message, ccMainAppInterface::ERR_CONSOLE_MESSAGE );
	}
} // namespace

ccGLWindowInterface* gugik::GLWindowOf( QMdiSubWindow* view )
{
	return ( view != nullptr && view->widget() != nullptr ) ? ccGLWindowInterface::FromWidget( view->widget() ) : nullptr;
}

QList<QMdiSubWindow*> gugik::ResetViews( ccMainAppInterface& app, int count )
{
	QMainWindow* mainWindow = app.getMainWindow();
	if ( mainWindow == nullptr )
	{
		Error( app, QStringLiteral( "no main window." ) );
		return {};
	}

	// The 3D views are sub-windows of the MDI area, which is MainWindow's central widget
	QMdiArea* mdiArea = qobject_cast<QMdiArea*>( mainWindow->centralWidget() );
	QAction*  newView = mainWindow->findChild<QAction*>( QString::fromLatin1( c_newViewActionName ) );
	if ( mdiArea == nullptr || newView == nullptr )
	{
		Error( app, QStringLiteral( "3D view area or '3D Views > New' action not found (unsupported CloudCompare version?)." ) );
		return {};
	}

	// 1. Close all 3D views (same as 3D Views > Close all). Closed sub-windows leave
	//    subWindowList() right away, even though Qt deletes them later.
	mdiArea->closeAllSubWindows();
	if ( !mdiArea->subWindowList().isEmpty() )
	{
		Error( app, QStringLiteral( "%1 3D view(s) could not be closed. Finish the active tool and try again." )
		                .arg( mdiArea->subWindowList().size() ) );
		return {};
	}

	// 2. Create the new views (same as 3D Views > New)
	if ( !newView->isEnabled() )
	{
		Error( app, QStringLiteral( "'3D Views > New' is currently disabled." ) );
		return {};
	}
	for ( int i = 0; i < count; ++i )
	{
		newView->trigger();
	}

	const QList<QMdiSubWindow*> views = mdiArea->subWindowList( QMdiArea::CreationOrder );
	if ( views.size() != count )
	{
		Error( app, QStringLiteral( "expected %1 new 3D views, got %2." ).arg( count ).arg( views.size() ) );
		return {};
	}

	// 3. Tile (same as 3D Views > Tile). Qt's tiler puts 2 windows in 1 row x 2 columns.
	//    Then tile again once the event loop has run, because new views open maximized and
	//    may finish their show/resize handling only then.
	mdiArea->setActiveSubWindow( views.first() );
	mdiArea->tileSubWindows();
	QTimer::singleShot( 0, mdiArea, [mdiArea]() {
		mdiArea->tileSubWindows();
		const QList<QMdiSubWindow*> windows = mdiArea->subWindowList( QMdiArea::CreationOrder );
		if ( !windows.isEmpty() )
		{
			mdiArea->setActiveSubWindow( windows.first() );
		}
	} );

	return views;
}
