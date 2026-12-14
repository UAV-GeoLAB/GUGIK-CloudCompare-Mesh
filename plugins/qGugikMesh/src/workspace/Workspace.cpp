#include "workspace/Workspace.h"

#include "workspace/TileIndexLayer.h"
#include "workspace/TileTableModel.h"
#include "workspace/ViewHint.h"
#include "workspace/ViewLayout.h"

#include "tools/BuildFastPreviews.h"

#include "PluginSettings.h"

#include "ui_gugik_tiles_dock.h"

// CCPluginAPI
#include <ccMainAppInterface.h>

// qCC_db
#include <ccGLMatrix.h>
#include <ccGenericPointCloud.h>
#include <ccHObject.h>
#include <ccHObjectCaster.h>
#include <ccMesh.h>
#include <ccPointCloud.h>
#include <ccPolyline.h>

// qCC_glWindow
#include <ccGLWindowInterface.h>
#include <ccGLWindowSignalEmitter.h>

// qCC_io
#include <FileIOFilter.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHeaderView>
#include <QInputDialog>
#include <QMainWindow>
#include <QMdiSubWindow>
#include <QMessageBox>
#include <QProgressDialog>
#include <QSettings>
#include <QSortFilterProxyModel>
#include <QTableView>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <set>
#include <vector>

namespace
{
	//! A rectangle smaller than this (pixels, either side) is a click, not a selection
	constexpr int c_minSelectionSize = 3;

	void Print( ccMainAppInterface& app, const QString& message )
	{
		app.dispToConsole( QStringLiteral( "[GUGIK] " ) + message, ccMainAppInterface::STD_CONSOLE_MESSAGE );
	}

	void Warn( ccMainAppInterface& app, const QString& message )
	{
		app.dispToConsole( QStringLiteral( "[GUGIK] " ) + message, ccMainAppInterface::WRN_CONSOLE_MESSAGE );
	}

	void Error( ccMainAppInterface& app, const QString& message )
	{
		app.dispToConsole( QStringLiteral( "[GUGIK] " ) + message, ccMainAppInterface::ERR_CONSOLE_MESSAGE );
	}

	//! Same shift as Build fast previews gives the BINs: centre of the extent of all CSV rows,
	//! not rounded (global = local - shift). Then BINs built from the same CSV need no move.
	CCVector3d WorkspaceShift( const QVector<gugik::TileRecord>& tiles )
	{
		const gugik::TileExtent extent = gugik::ComputeExtent( tiles );
		return { -extent.centerX(), -extent.centerY(), 0.0 };
	}
} // namespace

gugik::Workspace::Workspace( ccMainAppInterface& app,
                             QString             csvPath,
                             QStringList         csvNames,
                             QStringList         csvColumns,
                             QVector<TileRecord> tiles,
                             TileComments        comments,
                             QString             binDirectory,
                             QMdiSubWindow*      indexView,
                             QMdiSubWindow*      modelView )
	: m_app( app )
	, m_csvPath( std::move( csvPath ) )
	, m_csvNames( std::move( csvNames ) )
	, m_csvColumns( std::move( csvColumns ) )
	, m_tiles( std::move( tiles ) )
	, m_comments( std::move( comments ) )
	, m_binDirectory( std::move( binDirectory ) )
	, m_globalShift( WorkspaceShift( m_tiles ) )
	, m_indexView( indexView )
	, m_modelView( modelView )
	, m_indexGroupID( ccUniqueIDGenerator::InvalidUniqueID )
	, m_tilesGroupID( ccUniqueIDGenerator::InvalidUniqueID )
	, m_indexMeshID( ccUniqueIDGenerator::InvalidUniqueID )
{
}

gugik::Workspace::~Workspace()
{
	delete m_dock; // QPointer: null if the main window already deleted it
}

bool gugik::Workspace::build()
{
	ccGLWindowInterface* indexWin = indexWindow();
	ccGLWindowInterface* modelWin = modelWindow();
	if ( indexWin == nullptr || modelWin == nullptr )
	{
		Error( m_app, QStringLiteral( "Open workspace: the 3D views are missing." ) );
		return false;
	}

	// --- DB tree groups ----------------------------------------------------------------------
	ccHObject* indexGroup = ensureGroup( m_indexGroupID, QStringLiteral( "Tile index" ), indexWin );
	ensureGroup( m_tilesGroupID, QStringLiteral( "Loaded tiles" ), modelWin );

	// --- Available models -----------------------------------------------------------------
	const QStringList binFiles = QDir( m_binDirectory ).entryList( { QStringLiteral( "*.bin" ) }, QDir::Files );
	for ( const QString& file : binFiles )
	{
		m_binNames.insert( QFileInfo( file ).completeBaseName().toLower() );
	}
	// Tiles without a BIN can be converted on demand if their ZIP exists: checked once, here,
	// unless turned off in the settings (slow on remote storage); then every ZIP is assumed to
	// exist, and a missing one shows up as a failed conversion
	const PluginSettings settings = LoadSettings();
	m_limitedColumns              = settings.limitedColumns;
	m_zipExists.assign( static_cast<size_t>( m_tiles.size() ), false );
	int tilesWithBin     = 0;
	int tilesConvertible = 0;

	// The ZIP check can take a while (remote storage): a modal progress dialog keeps CloudCompare
	// repainting (setValue processes events) instead of looking frozen. Only shown if the loop
	// lasts longer than minimumDuration, so not when the check is off. No cancel button.
	QProgressDialog progress( QStringLiteral( "Loading workspace..." ), QString(), 0, m_tiles.size(), m_app.getMainWindow() );
	progress.setWindowTitle( QStringLiteral( "GUGIK: open workspace" ) );
	progress.setWindowModality( Qt::WindowModal );
	progress.setMinimumDuration( 500 );
	progress.setCancelButton( nullptr );

	for ( int i = 0; i < m_tiles.size(); ++i )
	{
		progress.setValue( i );
		if ( hasBin( i ) )
		{
			++tilesWithBin;
		}
		else if ( !settings.checkZipExists || QFileInfo::exists( m_tiles[i].zipPath ) )
		{
			m_zipExists[static_cast<size_t>( i )] = true;
			++tilesConvertible;
		}
	}
	progress.setValue( m_tiles.size() ); // maximum: closes the dialog (autoClose)

	// --- Tile index in the right view ------------------------------------------------------
	ccMesh* indexMesh = CreateTileIndexMesh( m_tiles, m_globalShift );
	if ( indexMesh == nullptr )
	{
		Error( m_app, QStringLiteral( "Open workspace: not enough memory for the tile index." ) );
		return false;
	}
	indexMesh->setDisplay_recursive( indexWin );
	indexGroup->addChild( indexMesh ); // addToDB inserts an entity with a parent under that parent
	m_app.addToDB( indexMesh, false, false, false, true );
	m_indexMeshID = indexMesh->getUniqueID();

	// Top view, orthographic, pan & zoom only (no rotation): a 2D map
	indexWin->setPerspectiveState( false, true );
	indexWin->setView( CC_TOP_VIEW, false );
	indexWin->setInteractionMode( ccGLWindowInterface::MODE_PAN_ONLY );

	// Clicking picks a triangle of the index -> tile. The picking mode is locked because
	// CloudCompare's picking hub resets a view to the default (entity) picking whenever
	// another view becomes active.
	indexWin->setPickingMode( ccGLWindowInterface::TRIANGLE_PICKING );
	indexWin->lockPickingMode( true );
	connect( indexWin->signalEmitter(), &ccGLWindowSignalEmitter::itemPicked, this, &Workspace::onItemPicked );

	// Rectangle selection ("Load tiles by selection"): the view only emits these signals while
	// onLoadBySelectionToggled() has set the matching interaction flags
	connect( indexWin->signalEmitter(), &ccGLWindowSignalEmitter::leftButtonClicked, this, &Workspace::onSelectionPressed );
	connect( indexWin->signalEmitter(), &ccGLWindowSignalEmitter::mouseMoved, this, &Workspace::onSelectionMoved );
	connect( indexWin->signalEmitter(), &ccGLWindowSignalEmitter::buttonReleased, this, &Workspace::onSelectionReleased );

	indexWin->zoomGlobal();
	// Zoom again once the views have been tiled (ResetViews tiles them again in the event loop)
	QTimer::singleShot( 0, this, [this]() {
		if ( ccGLWindowInterface* win = indexWindow() )
		{
			win->zoomGlobal();
		}
	} );

	// --- Table panel ------------------------------------------------------------------------
	createTableDock();

	Print( m_app, QStringLiteral( "Open workspace: %1 tiles from %2, %3 with a BIN file in %4, %5 more can be converted on demand (%6)." )
	                  .arg( m_tiles.size() )
	                  .arg( QDir::toNativeSeparators( m_csvPath ) )
	                  .arg( tilesWithBin )
	                  .arg( QDir::toNativeSeparators( m_binDirectory ) )
	                  .arg( tilesConvertible )
	                  .arg( settings.checkZipExists ? QStringLiteral( "ZIP found" ) : QStringLiteral( "ZIP files not checked, see Settings" ) ) );
	Print( m_app, QStringLiteral( "Open workspace: global shift = (%1; %2; %3). Check tiles in the table, or use 'Load tiles by selection', to load their models (clicking a tile in the right view finds it in the table)." )
	                  .arg( m_globalShift.x, 0, 'f', 0 )
	                  .arg( m_globalShift.y, 0, 'f', 0 )
	                  .arg( m_globalShift.z, 0, 'f', 0 ) );
	return true;
}

void gugik::Workspace::showActiveCsv()
{
	if ( m_csvCombo == nullptr || m_dock == nullptr )
	{
		return;
	}
	const QSignalBlocker blocker( m_csvCombo );
	m_csvCombo->setCurrentIndex( m_csvCombo->findText( QFileInfo( m_csvPath ).fileName(), Qt::MatchFixedString ) );
}

void gugik::Workspace::removeEntities()
{
	removeSelectionRectangle();
	removeHint();
	unloadAllTiles();
	removeEntity( m_indexMeshID );
	removeEntity( m_tilesGroupID );
	removeEntity( m_indexGroupID );
}

// --- User actions --------------------------------------------------------------------------

void gugik::Workspace::onItemPicked( ccHObject* entity, unsigned itemIndex )
{
	if ( entity == nullptr || entity->getUniqueID() != m_indexMeshID )
	{
		return; // clicked next to the tiles
	}

	const int tileIndex = TileFromTriangle( itemIndex );
	if ( tileIndex < 0 || tileIndex >= m_tiles.size() )
	{
		return;
	}

	// Only highlights the tile's row in the table: models are loaded with the "Load" checkboxes
	// or "Load tiles by selection"
	selectTableRow( tileIndex );
}

void gugik::Workspace::onTableClicked( const QModelIndex& proxyIndex )
{
	// Only the comment cell reacts to clicks. Selecting a row doesn't load anything: models are
	// loaded with the "Load" checkboxes (onTileCheckToggled), the inspected flags are saved by
	// onTileInspectedToggled.
	if ( !proxyIndex.isValid() || m_model == nullptr || proxyIndex.column() != m_model->commentColumn() )
	{
		return;
	}
	const QModelIndex sourceIndex = m_proxy->mapToSource( proxyIndex );
	if ( sourceIndex.isValid() )
	{
		// Opened right away (modal): a second click of a double click then goes to the dialog,
		// not to the table
		editComment( sourceIndex.row() );
	}
}

// --- Inspected flags and comments ----------------------------------------------------------

void gugik::Workspace::onTileInspectedToggled( int tileIndex, bool inspected )
{
	m_comments.setInspected( m_tiles[tileIndex].id, inspected );
	saveComments();
}

void gugik::Workspace::editComment( int tileIndex )
{
	if ( m_model == nullptr || m_dock == nullptr )
	{
		return;
	}
	const QString current = m_model->tileComment( tileIndex );

	QInputDialog dialog( m_app.getMainWindow() );
	dialog.setWindowTitle( QStringLiteral( "GUGIK: comment" ) );
	dialog.setLabelText( QStringLiteral( "Comment for tile %1:" ).arg( TileBaseName( m_tiles[tileIndex] ) ) );
	dialog.setInputMode( QInputDialog::TextInput );
	dialog.setOption( QInputDialog::UsePlainTextEditForTextInput ); // multi-line
	dialog.setTextValue( current );
	dialog.resize( 480, 280 );
	if ( dialog.exec() != QDialog::Accepted )
	{
		return;
	}

	QString comment = dialog.textValue();
	if ( comment.trimmed().isEmpty() )
	{
		comment.clear(); // only spaces / line breaks: no comment (empty cell again)
	}
	if ( comment == current )
	{
		return;
	}
	m_model->setTileComment( tileIndex, comment );
	m_comments.setComment( m_tiles[tileIndex].id, comment );
	saveComments();
}

void gugik::Workspace::saveComments()
{
	QString error;
	if ( m_comments.save( error ) )
	{
		return;
	}
	Error( m_app, error );
	QMessageBox::warning( m_app.getMainWindow(),
	                      QStringLiteral( "GUGIK: comments" ),
	                      QStringLiteral( "%1\n\nThe change is kept in the table; the file is written again at the next change "
	                                      "(close it if it is open in another program)." )
	                          .arg( error ) );
}

void gugik::Workspace::onTileCheckToggled( int tileIndex, bool checked )
{
	if ( checked )
	{
		if ( isLoaded( tileIndex ) )
		{
			return;
		}
		if ( canConvert( tileIndex ) )
		{
			convertThenLoad( { tileIndex } ); // unchecks the box if it ends up not loaded
		}
		else
		{
			loadTile( tileIndex ); // unchecks the box again if it fails
		}
	}
	else
	{
		unloadTile( tileIndex );
	}
}

void gugik::Workspace::showOnlyTile( int tileIndex )
{
	std::vector<int> others;
	for ( const auto& entry : m_loaded )
	{
		if ( entry.first != tileIndex )
		{
			others.push_back( entry.first );
		}
	}
	for ( int other : others )
	{
		unloadTile( other );
	}

	selectTableRow( tileIndex );

	if ( !isLoaded( tileIndex ) )
	{
		if ( canConvert( tileIndex ) )
		{
			convertThenLoad( { tileIndex } );
		}
		else
		{
			loadTile( tileIndex );
		}
	}
	else if ( ccGLWindowInterface* modelWin = modelWindow() )
	{
		modelWin->zoomGlobal(); // the remaining model fills the view again
	}
}

void gugik::Workspace::onClearView()
{
	unloadAllTiles(); // models (left view), outlines (right view), checkboxes (table)

	if ( m_table != nullptr && m_dock != nullptr )
	{
		m_table->clearSelection();
	}
	if ( ccGLWindowInterface* indexWin = indexWindow() )
	{
		indexWin->redraw();
	}
}

// --- Rectangle selection ("Load tiles by selection") ---------------------------------------

void gugik::Workspace::onLoadBySelectionToggled( bool enabled )
{
	removeSelectionRectangle();

	ccGLWindowInterface* indexWin = indexWindow();
	if ( indexWin == nullptr )
	{
		return;
	}

	// The picking mode is locked (see build()): unlock it to change it
	indexWin->lockPickingMode( false );
	if ( enabled )
	{
		// Left button: rectangle (signals), right button: pan, wheel: zoom. No picking, so that a
		// click without dragging doesn't load a single tile.
		indexWin->setInteractionMode( ccGLWindowInterface::INTERACT_PAN | ccGLWindowInterface::INTERACT_ZOOM_CAMERA
		                              | ccGLWindowInterface::INTERACT_SIG_LB_CLICKED | ccGLWindowInterface::INTERACT_SIG_MOUSE_MOVED
		                              | ccGLWindowInterface::INTERACT_SIG_BUTTON_RELEASED );
		indexWin->setPickingMode( ccGLWindowInterface::NO_PICKING, Qt::CrossCursor );
		// Shown while the mode is on (removed when it is switched off)
		removeHint();
		m_hint = new ViewHint( QStringLiteral( "Drag a rectangle to load the tiles it touches (hold Shift to add them to the loaded tiles)" ) );
		indexWin->addToOwnDB( m_hint ); // no dependency: removeHint() deletes it
	}
	else
	{
		indexWin->setInteractionMode( ccGLWindowInterface::MODE_PAN_ONLY );
		indexWin->setPickingMode( ccGLWindowInterface::TRIANGLE_PICKING );
		removeHint();
	}
	indexWin->lockPickingMode( true );
	indexWin->redraw( true, false );
}

void gugik::Workspace::onSelectionPressed( int x, int y )
{
	ccGLWindowInterface* indexWin = indexWindow();
	if ( indexWin == nullptr || m_loadBySelectionButton == nullptr || !m_loadBySelectionButton->isChecked() )
	{
		return;
	}
	removeSelectionRectangle();
	m_selectionStart = m_selectionEnd = QPoint( x, y );

	// Same as CloudCompare's own rectangular selection: a closed 2D polyline in the view's own
	// DB, in centered GL coordinates. 4 times the start point; corners B, C, D follow the mouse.
	ccPointCloud* vertices = new ccPointCloud( QStringLiteral( "Selection rectangle vertices" ) );
	ccPolyline*   rect     = new ccPolyline( vertices );
	rect->addChild( vertices );
	if ( !vertices->reserve( 4 ) || !rect->addPointIndex( 0, 4 ) )
	{
		delete rect; // deletes the vertices too
		return;
	}
	const QPointF   start = indexWin->toCenteredGLCoordinates( x, y );
	const CCVector3 A( static_cast<PointCoordinateType>( start.x() ), static_cast<PointCoordinateType>( start.y() ), 0 );
	for ( int i = 0; i < 4; ++i )
	{
		vertices->addPoint( A );
	}
	rect->setClosed( true );
	rect->set2DMode( true );
	rect->setForeground( true );
	rect->setColor( ccColor::greenRGB );
	rect->showColors( true );

	indexWin->addToOwnDB( rect ); // no dependency: removeSelectionRectangle() deletes it
	m_selectionRect = rect;
}

void gugik::Workspace::onSelectionMoved( int x, int y, Qt::MouseButtons buttons )
{
	ccGLWindowInterface* indexWin = indexWindow();
	if ( m_selectionRect == nullptr || indexWin == nullptr || !( buttons & Qt::LeftButton ) )
	{
		return;
	}
	m_selectionEnd = QPoint( x, y );

	// The cloud only gives const access to its points: same const_cast as CloudCompare's own code
	CCCoreLib::GenericIndexedCloudPersist* vertices = m_selectionRect->getAssociatedCloud();
	CCVector3* B = const_cast<CCVector3*>( vertices->getPointPersistentPtr( 1 ) ); // (end x, start y)
	CCVector3* C = const_cast<CCVector3*>( vertices->getPointPersistentPtr( 2 ) ); // end
	CCVector3* D = const_cast<CCVector3*>( vertices->getPointPersistentPtr( 3 ) ); // (start x, end y)
	const QPointF corner = indexWin->toCenteredGLCoordinates( x, y );
	B->x = C->x = static_cast<PointCoordinateType>( corner.x() );
	C->y = D->y = static_cast<PointCoordinateType>( corner.y() );

	indexWin->redraw( true, false );
}

void gugik::Workspace::onSelectionReleased()
{
	if ( m_selectionRect == nullptr )
	{
		return; // not a rectangle drag (e.g. the right button after panning)
	}

	const QRect rect        = QRect( m_selectionStart, m_selectionEnd ).normalized();
	const bool  addToLoaded = QGuiApplication::keyboardModifiers().testFlag( Qt::ShiftModifier );
	removeSelectionRectangle();

	if ( rect.width() < c_minSelectionSize || rect.height() < c_minSelectionSize )
	{
		return; // a click
	}

	const std::vector<int> tiles = tilesInViewRect( rect );
	// Leave the 3D view's mouse handling before loading (each load shows a progress dialog)
	QTimer::singleShot( 0, this, [this, tiles, addToLoaded]() { loadTiles( tiles, addToLoaded ); } );
}

void gugik::Workspace::removeSelectionRectangle()
{
	if ( m_selectionRect == nullptr )
	{
		return;
	}
	if ( ccGLWindowInterface* indexWin = indexWindow() )
	{
		indexWin->removeFromOwnDB( m_selectionRect );
		indexWin->redraw( true, false );
	}
	delete m_selectionRect;
	m_selectionRect = nullptr;
}

void gugik::Workspace::removeHint()
{
	if ( m_hint == nullptr )
	{
		return;
	}
	if ( ccGLWindowInterface* indexWin = indexWindow() )
	{
		indexWin->removeFromOwnDB( m_hint );
		indexWin->redraw( true, false );
	}
	delete m_hint;
	m_hint = nullptr;
}

std::vector<int> gugik::Workspace::tilesInViewRect( const QRect& rect ) const
{
	std::vector<int>     tiles;
	ccGLWindowInterface* indexWin = indexWindow();
	if ( indexWin == nullptr )
	{
		return tiles;
	}

	// Widget pixels -> global XY. The right view is a top orthographic view, so a pixel's X/Y
	// don't depend on the depth (z = 0 is the near plane).
	ccGLCameraParameters camera;
	indexWin->getGLCameraParameters( camera );
	const auto toGlobal = [&]( int x, int y, CCVector3d& P ) {
		const QPointF gl = indexWin->toCornerGLCoordinates( x, y );
		if ( !camera.unproject( CCVector3d( gl.x(), gl.y(), 0.0 ), P ) )
		{
			return false;
		}
		P -= m_globalShift; // global = local - shift
		return true;
	};

	CCVector3d A;
	CCVector3d B;
	if ( !toGlobal( rect.left(), rect.top(), A ) || !toGlobal( rect.right(), rect.bottom(), B ) )
	{
		return tiles;
	}
	const double xMin = std::min( A.x, B.x );
	const double xMax = std::max( A.x, B.x );
	const double yMin = std::min( A.y, B.y );
	const double yMax = std::max( A.y, B.y );

	// tiles whose bounding box intersects the rectangle (touching is enough)
	for ( int i = 0; i < m_tiles.size(); ++i )
	{
		const TileRecord& tile = m_tiles[i];
		if ( tile.xMax >= xMin && tile.xMin <= xMax && tile.yMax >= yMin && tile.yMin <= yMax )
		{
			tiles.push_back( i );
		}
	}
	return tiles;
}

void gugik::Workspace::loadTiles( const std::vector<int>& tiles, bool addToLoaded )
{
	std::vector<int> loadable;  // BIN: loaded now
	std::vector<int> toConvert; // ZIP only: converted, then loaded
	int              unavailable = 0;
	for ( int tileIndex : tiles )
	{
		if ( hasBin( tileIndex ) )
		{
			loadable.push_back( tileIndex );
		}
		else if ( canConvert( tileIndex ) )
		{
			toConvert.push_back( tileIndex );
		}
		else
		{
			++unavailable;
		}
	}
	if ( loadable.empty() && toConvert.empty() )
	{
		// nothing changes, even without Shift: an empty rectangle doesn't clear the view
		Warn( m_app, QStringLiteral( "Load by selection: no tile with a BIN or a ZIP in the rectangle (%1 tile(s) without either)." ).arg( unavailable ) );
		return;
	}

	// Replace: the loaded tiles that are not selected get unloaded
	std::vector<int> toUnload;
	if ( !addToLoaded )
	{
		std::set<int> selected( loadable.begin(), loadable.end() );
		selected.insert( toConvert.begin(), toConvert.end() );
		for ( const auto& entry : m_loaded )
		{
			if ( selected.count( entry.first ) == 0 )
			{
				toUnload.push_back( entry.first );
			}
		}
	}

	// Many tiles: ask first (before changing anything). Counts only the tiles that would be
	// loaded or converted, not the ones already loaded.
	const int toLoad = static_cast<int>( toConvert.size() )
	                   + static_cast<int>( std::count_if( loadable.begin(), loadable.end(), [this]( int tileIndex ) { return !isLoaded( tileIndex ); } ) );
	const bool asked = ( toLoad > LoadSettings().confirmLoadThreshold );
	if ( asked && !confirmLoadBySelection( static_cast<int>( tiles.size() ), toLoad, static_cast<int>( toConvert.size() ), unavailable, static_cast<int>( toUnload.size() ) ) )
	{
		Print( m_app, QStringLiteral( "Load by selection: cancelled (%1 tile(s) to load)." ).arg( toLoad ) );
		return;
	}

	for ( int other : toUnload )
	{
		unloadTile( other );
	}

	int newlyLoaded   = 0;
	int alreadyLoaded = 0;
	int failed        = 0;
	for ( int tileIndex : loadable )
	{
		if ( isLoaded( tileIndex ) )
		{
			++alreadyLoaded;
		}
		else if ( loadTile( tileIndex ) )
		{
			++newlyLoaded;
		}
		else
		{
			++failed; // loadTile reported why
		}
	}

	if ( m_table != nullptr && m_dock != nullptr )
	{
		m_table->clearSelection();
	}

	Print( m_app, QStringLiteral( "Load by selection (%1): %2 tile(s) loaded, %3 already loaded, %4 failed, %5 to convert, %6 without a BIN or a ZIP." )
	                  .arg( addToLoaded ? QStringLiteral( "added" ) : QStringLiteral( "replaced" ) )
	                  .arg( newlyLoaded )
	                  .arg( alreadyLoaded )
	                  .arg( failed )
	                  .arg( toConvert.size() )
	                  .arg( unavailable ) );

	if ( !toConvert.empty() )
	{
		convertThenLoad( toConvert, !asked ); // the confirmation above already mentioned the conversion
	}
}

bool gugik::Workspace::confirmLoadBySelection( int selectedCount, int toLoadCount, int toConvertCount, int unavailableCount, int toUnloadCount )
{
	QString text = QStringLiteral( "%1 tile(s) selected: %2 will be loaded" ).arg( selectedCount ).arg( toLoadCount );
	if ( toConvertCount > 0 )
	{
		text += QStringLiteral( " (%1 of them converted first, which takes a while)" ).arg( toConvertCount );
	}
	const int alreadyLoaded = selectedCount - toLoadCount - unavailableCount;
	if ( alreadyLoaded > 0 )
	{
		text += QStringLiteral( ", %1 already loaded" ).arg( alreadyLoaded );
	}
	if ( unavailableCount > 0 )
	{
		text += QStringLiteral( ", %1 without a BIN or a ZIP" ).arg( unavailableCount );
	}
	text += QStringLiteral( "." );
	if ( toUnloadCount > 0 )
	{
		text += QStringLiteral( "\n%1 loaded tile(s) outside the selection will be unloaded." ).arg( toUnloadCount );
	}
	text += QStringLiteral( "\n\nLoad them?" );

	QMessageBox box( QMessageBox::Question, QStringLiteral( "GUGIK: load tiles by selection" ), text, QMessageBox::Yes | QMessageBox::No, m_app.getMainWindow() );
	box.setDefaultButton( QMessageBox::No ); // a big selection is often a mistake
	box.setInformativeText( QStringLiteral( "Asked above %1 tiles (Settings)." ).arg( LoadSettings().confirmLoadThreshold ) );
	return box.exec() == QMessageBox::Yes;
}

// --- Conversion on demand ------------------------------------------------------------------

void gugik::Workspace::convertThenLoad( const std::vector<int>& tiles, bool askFirst )
{
	const auto uncheckAll = [this, &tiles]() {
		if ( m_model != nullptr && m_dock != nullptr )
		{
			for ( int tileIndex : tiles )
			{
				m_model->setTileChecked( tileIndex, false );
			}
		}
	};

	if ( tiles.empty() )
	{
		return;
	}
	if ( askFirst && !confirmConversion( static_cast<int>( tiles.size() ) ) )
	{
		uncheckAll();
		return;
	}

	QVector<TileRecord> records;
	records.reserve( static_cast<int>( tiles.size() ) );
	for ( int tileIndex : tiles )
	{
		records.push_back( m_tiles[tileIndex] );
	}

	// Same shift as the workspace, which is the one Build fast mesh previews gave the other BINs
	GlobalShift shift;
	shift.x = m_globalShift.x;
	shift.y = m_globalShift.y;
	shift.z = m_globalShift.z;

	const bool started = StartTileConversion( records, m_tiles, shift, m_binDirectory, m_app.getMainWindow(), this, [this, tiles]( const QVector<int>& converted ) {
		onTilesConverted( tiles, converted );
	} );
	if ( !started )
	{
		Warn( m_app, QStringLiteral( "A conversion is already running: wait for it to finish, then load the tiles again." ) );
		uncheckAll();
	}
}

bool gugik::Workspace::confirmConversion( int tileCount )
{
	if ( DoNotAskBeforeConverting() )
	{
		return true;
	}

	QMessageBox box( QMessageBox::Question,
	                 QStringLiteral( "GUGIK: convert tiles" ),
	                 QStringLiteral( "%1 tile(s) have no BIN file yet.\n\n"
	                                 "Convert them now? Each tile takes a while: a CloudCompare process "
	                                 "extracts and converts its ZIP. They are loaded once converted." )
	                     .arg( tileCount ),
	                 QMessageBox::Yes | QMessageBox::No,
	                 m_app.getMainWindow() );
	box.setDefaultButton( QMessageBox::Yes );
	QCheckBox* doNotAsk = new QCheckBox( QStringLiteral( "Do not ask again" ), &box );
	box.setCheckBox( doNotAsk );

	if ( box.exec() != QMessageBox::Yes )
	{
		return false; // "Do not ask again" is only remembered with Yes: No must not become silent
	}
	if ( doNotAsk->isChecked() )
	{
		SetDoNotAskBeforeConverting( true ); // reset by Settings > Restore Defaults
	}
	return true;
}

void gugik::Workspace::onTilesConverted( const std::vector<int>& requested, const QVector<int>& converted )
{
	// A ZIP is converted in full: other tiles of the same ZIPs (e.g. other height levels) may have
	// a BIN now too. Read the BIN folder again and update their BIN column.
	m_binNames.clear();
	const QStringList binFiles = QDir( m_binDirectory ).entryList( { QStringLiteral( "*.bin" ) }, QDir::Files );
	for ( const QString& file : binFiles )
	{
		m_binNames.insert( QFileInfo( file ).completeBaseName().toLower() );
	}
	if ( m_model != nullptr && m_dock != nullptr )
	{
		for ( int tileIndex = 0; tileIndex < m_tiles.size(); ++tileIndex )
		{
			if ( hasBin( tileIndex ) )
			{
				m_model->setTileHasBin( tileIndex ); // no change for tiles that already had one
			}
		}
	}

	std::vector<bool> isConverted( requested.size(), false );
	for ( int position : converted )
	{
		if ( position >= 0 && static_cast<size_t>( position ) < requested.size() )
		{
			isConverted[static_cast<size_t>( position )] = true;
		}
	}

	int loadedCount = 0;
	for ( size_t i = 0; i < requested.size(); ++i )
	{
		const int tileIndex = requested[i];
		if ( !isConverted[i] )
		{
			// the progress dialog's log says why
			if ( m_model != nullptr && m_dock != nullptr )
			{
				m_model->setTileChecked( tileIndex, false );
			}
			continue;
		}

		// The BIN exists now: remember it, then load the tile
		m_binNames.insert( TileBaseName( m_tiles[tileIndex] ).toLower() );
		if ( m_model != nullptr && m_dock != nullptr )
		{
			m_model->setTileHasBin( tileIndex );
		}
		if ( isLoaded( tileIndex ) || loadTile( tileIndex ) )
		{
			++loadedCount;
		}
	}

	Print( m_app, QStringLiteral( "Conversion on demand: %1 of %2 tile(s) converted, %3 loaded." )
	                  .arg( converted.size() )
	                  .arg( requested.size() )
	                  .arg( loadedCount ) );
}

// --- Loading / unloading -------------------------------------------------------------------

void gugik::Workspace::unloadAllTiles()
{
	std::vector<int> loadedTiles;
	for ( const auto& entry : m_loaded )
	{
		loadedTiles.push_back( entry.first );
	}
	for ( int tileIndex : loadedTiles )
	{
		unloadTile( tileIndex );
	}
}

bool gugik::Workspace::isLoaded( int tileIndex ) const
{
	const auto it = m_loaded.find( tileIndex );
	return it != m_loaded.end() && findEntity( it->second.modelID ) != nullptr;
}

bool gugik::Workspace::loadTile( int tileIndex )
{
	unloadTile( tileIndex ); // clean up leftovers (e.g. the user deleted the model from the DB tree)

	const TileRecord&    tile     = m_tiles[tileIndex];
	const QString        name     = TileBaseName( tile );
	ccGLWindowInterface* modelWin = modelWindow();
	if ( modelWin == nullptr )
	{
		Warn( m_app, QStringLiteral( "The model view has been closed. Run Open workspace again." ) );
		return false;
	}
	if ( !hasBin( tileIndex ) )
	{
		Warn( m_app, QStringLiteral( "Tile %1 (score %2): no %3" ).arg( name ).arg( tile.score ).arg( QDir::toNativeSeparators( binPath( tileIndex ) ) ) );
		return false;
	}

	FileIOFilter::LoadParameters parameters;
	parameters.alwaysDisplayLoadDialog = false;
	parameters.shiftHandlingMode       = ccGlobalShiftManager::NO_DIALOG_AUTO_SHIFT; // BIN files store their own shift
	parameters.parentWidget            = m_app.getMainWindow();                      // shows a progress dialog

	QElapsedTimer timer;
	timer.start();

	CC_FILE_ERROR result = CC_FERR_NO_ERROR;
	ccHObject*    model  = FileIOFilter::LoadFromFile( binPath( tileIndex ), parameters, result );
	if ( model == nullptr )
	{
		Error( m_app, QStringLiteral( "Tile %1: failed to load %2 (error %3)." ).arg( name, QDir::toNativeSeparators( binPath( tileIndex ) ) ).arg( static_cast<int>( result ) ) );
		return false;
	}

	alignToWorkspaceShift( model, tile );

	model->setName( name );
	model->setDisplay_recursive( modelWin );
	ensureGroup( m_tilesGroupID, QStringLiteral( "Loaded tiles" ), modelWin )->addChild( model );
	m_app.addToDB( model, false, false, false, false );

	LoadedTile loaded{ model->getUniqueID(), ccUniqueIDGenerator::InvalidUniqueID };

	// Outline the tile in the index view, in the "Tile index" group
	if ( ccGLWindowInterface* indexWin = indexWindow() )
	{
		if ( ccPolyline* outline = CreateTileOutline( tile, m_globalShift ) )
		{
			outline->setDisplay_recursive( indexWin );
			ensureGroup( m_indexGroupID, QStringLiteral( "Tile index" ), indexWin )->addChild( outline );
			m_app.addToDB( outline, false, false, false, true );
			loaded.outlineID = outline->getUniqueID();
		}
	}

	m_loaded[tileIndex] = loaded;
	if ( m_model != nullptr )
	{
		m_model->setTileChecked( tileIndex, true );
	}

	modelWin->zoomGlobal(); // fits all loaded models; also redraws

	Print( m_app, QStringLiteral( "Tile %1 (score %2) loaded in %3 s." ).arg( name ).arg( tile.score ).arg( timer.elapsed() / 1000.0, 0, 'f', 2 ) );
	return true;
}

void gugik::Workspace::unloadTile( int tileIndex )
{
	const auto it = m_loaded.find( tileIndex );
	if ( it != m_loaded.end() )
	{
		removeEntity( it->second.modelID );
		removeEntity( it->second.outlineID );
		m_loaded.erase( it );

		if ( ccGLWindowInterface* modelWin = modelWindow() )
		{
			modelWin->redraw();
		}
	}

	if ( m_model != nullptr && m_dock != nullptr )
	{
		m_model->setTileChecked( tileIndex, false );
	}
}

void gugik::Workspace::alignToWorkspaceShift( ccHObject* model, const TileRecord& tile )
{
	ccHObject::Container clouds;
	model->filterChildren( clouds, true, CC_TYPES::POINT_CLOUD );
	if ( model->isKindOf( CC_TYPES::POINT_CLOUD ) )
	{
		clouds.push_back( model );
	}
	if ( clouds.empty() )
	{
		return;
	}

	ccGenericPointCloud* reference = ccHObjectCaster::ToGenericPointCloud( clouds.front() );
	if ( reference == nullptr )
	{
		return;
	}
	if ( reference->getGlobalScale() != 1.0 )
	{
		Warn( m_app, QStringLiteral( "Tile %1: the BIN has a global scale; it is not moved to the workspace's shift." ).arg( TileBaseName( tile ) ) );
		return;
	}

	// local = global + shift  ->  local' = local + (newShift - oldShift)
	const CCVector3d delta = m_globalShift - reference->getGlobalShift();
	if ( delta.norm2() == 0.0 )
	{
		return; // already on the workspace's shift
	}

	ccGLMatrix translation;
	translation.toIdentity();
	translation.setTranslation( delta );
	model->applyGLTransformation_recursive( &translation );

	for ( ccHObject* object : clouds )
	{
		if ( ccGenericPointCloud* cloud = ccHObjectCaster::ToGenericPointCloud( object ) )
		{
			cloud->setGlobalShift( cloud->getGlobalShift() + delta );
		}
	}
}

// --- Table panel ---------------------------------------------------------------------------

void gugik::Workspace::selectTableRow( int tileIndex )
{
	if ( m_table == nullptr || m_dock == nullptr )
	{
		return;
	}
	const QModelIndex proxyIndex = m_proxy->mapFromSource( m_model->index( tileIndex, TileTableModel::NameColumn ) );
	if ( proxyIndex.isValid() )
	{
		m_table->selectRow( proxyIndex.row() ); // doesn't emit clicked(): no feedback loop
		m_table->scrollTo( proxyIndex, QAbstractItemView::PositionAtCenter );
	}
}

void gugik::Workspace::createTableDock()
{
	QMainWindow* mainWindow = m_app.getMainWindow();

	// Layout and fixed properties (title, dock areas, table options): ui/gugik_tiles_dock.ui.
	// Its widget name is also the dock's objectName, needed by QMainWindow::saveState.
	m_dock = new QDockWidget( mainWindow );
	Ui::GugikTilesDock ui;
	ui.setupUi( m_dock );

	// "Load tiles by selection" is a toggle: on = rectangle selection mode in the right view
	m_loadBySelectionButton = ui.loadBySelectionButton;
	m_loadBySelectionButton->setCheckable( true );
	connect( m_loadBySelectionButton, &QToolButton::toggled, this, &Workspace::onLoadBySelectionToggled );
	connect( ui.clearViewButton, &QToolButton::clicked, this, &Workspace::onClearView );

	// "Active ranking": the workspace's CSVs (same tiles, other ranking); choosing another one
	// asks the owner to load the workspace again from it
	m_csvCombo = ui.activeRankingCombo;
	m_csvCombo->addItems( m_csvNames );
	m_csvCombo->setToolTip( QStringLiteral( "CSV of the workspace used for the scores, the tile index colours and the table" ) );
	showActiveCsv();
	connect( m_csvCombo, QOverload<int>::of( &QComboBox::currentIndexChanged ), this, [this]( int index ) {
		const QString csvName = m_csvCombo->itemText( index );
		if ( index >= 0 && csvName.compare( QFileInfo( m_csvPath ).fileName(), Qt::CaseInsensitive ) != 0 )
		{
			Q_EMIT csvChangeRequested( QFileInfo( m_csvPath ).absolutePath(), csvName );
		}
	} );

	std::vector<bool> binFlags( static_cast<size_t>( m_tiles.size() ) );
	std::vector<bool> convertFlags( static_cast<size_t>( m_tiles.size() ) );
	std::vector<bool> inspectedFlags( static_cast<size_t>( m_tiles.size() ) );
	QStringList       comments;
	comments.reserve( m_tiles.size() );
	for ( size_t i = 0; i < binFlags.size(); ++i )
	{
		const int tileIndex = static_cast<int>( i );
		binFlags[i]         = hasBin( tileIndex );
		convertFlags[i]     = canConvert( tileIndex );
		inspectedFlags[i]   = m_comments.inspected( m_tiles[tileIndex].id );
		comments.push_back( m_comments.comment( m_tiles[tileIndex].id ) );
	}

	m_table = ui.tileTableView;
	m_model = new TileTableModel( m_tiles, m_csvColumns, std::move( binFlags ), std::move( convertFlags ), std::move( inspectedFlags ), std::move( comments ), m_table );
	m_proxy = new QSortFilterProxyModel( m_table );
	m_proxy->setSourceModel( m_model );
	m_proxy->setSortRole( TileTableModel::SortRole );

	m_table->setModel( m_proxy );
	// Settings > "Show limited column set": hide the tile id, bounding box and ZIP path columns
	if ( m_limitedColumns )
	{
		for ( int column : m_model->detailColumns() )
		{
			m_table->setColumnHidden( column, true );
		}
	}
	// highest score first (the score is a required CSV column)
	m_table->sortByColumn( std::max( 0, m_model->csvColumn( CsvColumn::Score() ) ), Qt::DescendingOrder );
	m_table->verticalHeader()->setDefaultSectionSize( m_table->fontMetrics().height() + 6 ); // compact rows, from the font
	m_table->resizeColumnsToContents(); // only looks at the visible rows
	// A tile clicked in the right view selects its row while the 3D view keeps the focus: the
	// styles then draw the selection as "inactive" (barely visible next to the alternating row
	// colors; the Windows Vista style ignores the palette here). Same strong highlight whether or
	// not the table has the focus.
	m_table->setStyleSheet( QStringLiteral( "QTableView::item:selected { background-color: palette(highlight); color: palette(highlighted-text); }" ) );

	connect( m_table, &QTableView::clicked, this, &Workspace::onTableClicked );
	connect( m_table, &QTableView::activated, this, &Workspace::onTableClicked ); // Enter key on a comment cell
	// Queued: load/unload after the view has finished handling the click (loading shows a progress dialog)
	connect( m_model, &TileTableModel::tileCheckToggled, this, &Workspace::onTileCheckToggled, Qt::QueuedConnection );
	// Queued too: saving may show a message box
	connect( m_model, &TileTableModel::tileInspectedToggled, this, &Workspace::onTileInspectedToggled, Qt::QueuedConnection );

	mainWindow->addDockWidget( Qt::RightDockWidgetArea, m_dock );
	m_dock->show();
}

// --- Helpers -------------------------------------------------------------------------------

bool gugik::Workspace::hasBin( int tileIndex ) const
{
	return m_binNames.contains( TileBaseName( m_tiles[tileIndex] ).toLower() );
}

bool gugik::Workspace::canConvert( int tileIndex ) const
{
	return !hasBin( tileIndex ) && static_cast<size_t>( tileIndex ) < m_zipExists.size() && m_zipExists[static_cast<size_t>( tileIndex )];
}

QString gugik::Workspace::binPath( int tileIndex ) const
{
	return QDir( m_binDirectory ).filePath( TileBaseName( m_tiles[tileIndex] ) + QStringLiteral( ".bin" ) );
}

ccGLWindowInterface* gugik::Workspace::indexWindow() const
{
	return GLWindowOf( m_indexView );
}

ccGLWindowInterface* gugik::Workspace::modelWindow() const
{
	return GLWindowOf( m_modelView );
}

ccHObject* gugik::Workspace::findEntity( unsigned uniqueID ) const
{
	if ( uniqueID == ccUniqueIDGenerator::InvalidUniqueID )
	{
		return nullptr;
	}
	ccHObject* root = m_app.dbRootObject();
	return ( root != nullptr ) ? root->find( uniqueID ) : nullptr;
}

void gugik::Workspace::removeEntity( unsigned& uniqueID )
{
	if ( ccHObject* entity = findEntity( uniqueID ) )
	{
		m_app.removeFromDB( entity );
	}
	uniqueID = ccUniqueIDGenerator::InvalidUniqueID;
}

ccHObject* gugik::Workspace::ensureGroup( unsigned& groupID, const QString& name, ccGLWindowInterface* window )
{
	if ( ccHObject* existing = findEntity( groupID ) )
	{
		return existing;
	}

	ccHObject* group = new ccHObject( name );
	group->setDisplay( window );
	m_app.addToDB( group, false, false, false, false );
	groupID = group->getUniqueID();
	return group;
}
