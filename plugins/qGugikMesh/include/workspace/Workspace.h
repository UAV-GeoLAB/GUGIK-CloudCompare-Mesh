#pragma once

#include "GugikCsv.h"
#include "TileComments.h"

// CCCoreLib
#include <CCGeom.h>

#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QSet>
#include <QString>

#include <map>
#include <vector>

class ccGLWindowInterface;
class ccHObject;
class ccMainAppInterface;
class ccPolyline;
class QComboBox;
class QDockWidget;
class QMdiSubWindow;
class QModelIndex;
class QRect;
class QSortFilterProxyModel;
class QTableView;
class QToolButton;

namespace gugik
{
	class TileTableModel;
	class ViewHint;

	//! The workspace created by Plugins > GUGIK > Open workspace
	/** - left 3D view: models of the loaded tiles, from <BIN directory>/<OBJ base name>.bin (one BIN per OBJ; a ZIP may hold several)
	    - right 3D view: tile index (top view, orthographic), coloured by score
	    - "GUGIK tiles" panel (right dock area, layout in ui/gugik_tiles_dock.ui): sortable table
	      of tiles with "Load" checkboxes

	    - tiles without a BIN but with a ZIP are converted on demand (after a question that can be
	      turned off), with the progress dialog of Build fast mesh previews, then loaded
	    - checking / unchecking a tile's box loads / unloads its model (several can be loaded)
	    - clicking a tile in the right view only selects (highlights) its row in the table.
	      Selecting a row in the table loads nothing either.
	    - "Load tiles by selection" (toggle): while on, dragging a rectangle in the right view
	      loads the tiles it touches and unloads the others; with Shift held on release, they
	      are added to the loaded tiles instead. Clicking tiles is off in this mode.
	    - "Clear view": unloads all the tiles (models, outlines, checkboxes)
	    - "Inspected" checkbox and "Comment" (click opens a text dialog) columns: saved to the
	      workspace's comment file (comments.csv, shared by its CSVs) at each change
	    - "Active ranking" combo box: the workspace's CSVs; choosing another one emits
	      csvChangeRequested() (the owner then loads the workspace again from that CSV)
	    Loaded tiles are outlined in the right view. Loaded models are moved to the
	    workspace's global shift so that neighbouring tiles line up.

	    DB tree: the index mesh and the outlines go in a "Tile index" group, the loaded models in
	    a "Loaded tiles" group. Both are created by build() and created again on the next load
	    if the user deleted them.
	**/
	class Workspace : public QObject
	{
		Q_OBJECT

	public:
		//! \param csvPath the CSV the tiles come from (in the workspace folder)
		//! \param csvNames file names of all the workspace's CSVs (csvPath's included), for the
		//!        "Active ranking" combo box
		//! \param csvColumns the CSV header (TileCsv::columns)
		//! \param comments the workspace's comment file, loaded (saved again by the workspace at each change)
		Workspace( ccMainAppInterface& app,
		           QString             csvPath,
		           QStringList         csvNames,
		           QStringList         csvColumns,
		           QVector<TileRecord> tiles,
		           TileComments        comments,
		           QString             binDirectory,
		           QMdiSubWindow*      indexView,
		           QMdiSubWindow*      modelView );

		//! Deletes the table panel. Doesn't touch the DB tree: at application shutdown it may
		//! already be gone. Call removeEntities() first when replacing a workspace.
		~Workspace() override;

		//! Creates the tile index, configures the right view and creates the table panel
		bool build();

		//! Removes the entities this workspace added to the DB tree (groups, index, outlines, models)
		void removeEntities();

		//! Selects this workspace's CSV in the "Active ranking" combo box again (without emitting
		//! csvChangeRequested), e.g. after loading another CSV failed
		void showActiveCsv();

	Q_SIGNALS:
		//! Another CSV was chosen in the "Active ranking" combo box. Connect with a queued
		//! connection: the receiver replaces this workspace (and its panel, with the combo box).
		//! \param workspacePath the workspace folder
		//! \param csvName file name of the chosen CSV in that folder
		void csvChangeRequested( const QString& workspacePath, const QString& csvName );

	private:
		//! DB entities of a loaded tile
		struct LoadedTile
		{
			unsigned modelID;
			unsigned outlineID;
		};

		void onItemPicked( ccHObject* entity, unsigned itemIndex );
		void onTableClicked( const QModelIndex& proxyIndex );
		void onTileCheckToggled( int tileIndex, bool checked );
		void onClearView();
		//! "Inspected" box checked/unchecked: saves the comment file
		void onTileInspectedToggled( int tileIndex, bool inspected );
		//! Comment cell clicked: text dialog; OK saves the comment file (empty text: no comment)
		void editComment( int tileIndex );
		//! Writes the comment file; on failure, tells the user (the table keeps the change)
		void saveComments();

		//! "Load tiles by selection" toggled: switches the right view between the normal mode
		//! (pan/zoom, click a tile) and the rectangle selection mode (pan with the right button)
		void onLoadBySelectionToggled( bool enabled );
		//! Rectangle selection in the right view (only emitted in the selection mode)
		void onSelectionPressed( int x, int y );
		void onSelectionMoved( int x, int y, Qt::MouseButtons buttons );
		void onSelectionReleased();
		//! Removes the rectangle drawn in the right view (if any)
		void removeSelectionRectangle();
		//! Removes the "Load tiles by selection" hint from the right view (if any)
		void removeHint();
		//! Tiles whose bounding box intersects a rectangle of the right view (widget pixels)
		std::vector<int> tilesInViewRect( const QRect& rect ) const;
		//! Loads these tiles (converting the ones without a BIN); unless addToLoaded, unloads the
		//! other loaded tiles first. Asks first when more tiles than Settings > "Confirm loading by
		//! selection above" would be loaded or converted (then not again before converting).
		void loadTiles( const std::vector<int>& tiles, bool addToLoaded );
		//! "N tiles selected: ... Load them?" question; true = load
		bool confirmLoadBySelection( int selectedCount, int toLoadCount, int toConvertCount, int unavailableCount, int toUnloadCount );

		//! Converts these tiles (no BIN, but a ZIP) in the background, then loads them. Asks first if
		//! askFirst, unless the user chose "Do not ask again". Unchecks the tiles that end up not loaded.
		void convertThenLoad( const std::vector<int>& tiles, bool askFirst = true );
		//! "Convert N tiles?" question; true = convert
		bool confirmConversion( int tileCount );
		//! End of a conversion started by convertThenLoad
		/** \param requested the tiles given to convertThenLoad
		    \param converted indexes in 'requested' of the tiles that now have a BIN
		**/
		void onTilesConverted( const std::vector<int>& requested, const QVector<int>& converted );

		//! Shows only this tile: unloads the others, loads it if needed, selects its table row.
		//! Not used at the moment: a click in the right view only selects the row (kept for a
		//! possible "load on click" mode).
		void showOnlyTile( int tileIndex );
		//! Loads the tile's model in the left view and outlines the tile (checks its box)
		bool loadTile( int tileIndex );
		//! Removes the tile's model and outline (unchecks its box)
		void unloadTile( int tileIndex );
		void unloadAllTiles();
		//! Whether the tile's model is loaded and still in the DB tree
		bool isLoaded( int tileIndex ) const;

		//! Moves a loaded model to the workspace's global shift (BIN files may each have their own)
		void alignToWorkspaceShift( ccHObject* model, const TileRecord& tile );

		void selectTableRow( int tileIndex );
		void createTableDock();
		bool hasBin( int tileIndex ) const;
		//! No BIN yet, but a ZIP to convert
		bool canConvert( int tileIndex ) const;
		QString binPath( int tileIndex ) const;

		ccGLWindowInterface* indexWindow() const;
		ccGLWindowInterface* modelWindow() const;

		//! Finds an entity we added by its unique ID (nullptr if the user deleted it)
		ccHObject* findEntity( unsigned uniqueID ) const;
		//! Removes an entity we added from the DB tree (if still there) and resets the ID
		void removeEntity( unsigned& uniqueID );
		//! Group of the DB tree root: the existing one, or a new one (added to the DB tree, ID stored
		//! in groupID) if it doesn't exist yet or the user deleted it
		ccHObject* ensureGroup( unsigned& groupID, const QString& name, ccGLWindowInterface* window );

		ccMainAppInterface& m_app;
		QString             m_csvPath;
		QStringList         m_csvNames; //!< file names of the workspace's CSVs, for the combo box
		QStringList         m_csvColumns; //!< CSV header: TileRecord::fields follow it
		QVector<TileRecord> m_tiles; //!< valid CSV rows, in file order (table row = tile index)
		TileComments        m_comments; //!< inspected flags and comments, by tile id (CsvColumn::Id)
		QString             m_binDirectory;
		QSet<QString>       m_binNames; //!< lower-case base names of the *.bin files (updated after conversions)
		std::vector<bool>   m_zipExists; //!< per tile: its ZIP exists (checked once, by build(); all true if the check is off in the settings)
		bool                m_limitedColumns = true; //!< Settings > "Show limited column set", read by build()
		CCVector3d          m_globalShift;

		QPointer<QMdiSubWindow> m_indexView;
		QPointer<QMdiSubWindow> m_modelView;

		unsigned                  m_indexGroupID; //!< "Tile index" group: index mesh and outlines
		unsigned                  m_tilesGroupID; //!< "Loaded tiles" group: models
		unsigned                  m_indexMeshID;
		std::map<int, LoadedTile> m_loaded; //!< tile index -> entities

		QPointer<QDockWidget>  m_dock;
		QTableView*            m_table = nullptr; // owned by m_dock
		TileTableModel*        m_model = nullptr; // owned by m_table
		QSortFilterProxyModel* m_proxy = nullptr; // owned by m_table
		QToolButton*           m_loadBySelectionButton = nullptr; // owned by m_dock
		QComboBox*             m_csvCombo = nullptr; // "Active ranking", owned by m_dock

		//! Rectangle being dragged: 2D polyline in the right view's own DB (owned here), or nullptr
		ccPolyline* m_selectionRect = nullptr;
		QPoint      m_selectionStart; //!< widget pixels
		QPoint      m_selectionEnd;

		//! "Load tiles by selection" hint: in the right view's own DB (owned here) while the
		//! mode is on, or nullptr
		ViewHint* m_hint = nullptr;
	};
} // namespace gugik
