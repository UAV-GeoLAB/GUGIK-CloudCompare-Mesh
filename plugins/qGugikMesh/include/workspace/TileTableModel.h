#pragma once

#include "GugikCsv.h"

#include <QAbstractTableModel>
#include <QStringList>

#include <vector>

namespace gugik
{
	//! Table of tiles with a "Load" checkbox column. Sort it with a QSortFilterProxyModel using SortRole.
	/** Columns: Load, Name (OBJ base name), the CSV columns in file order (except CsvColumn::Name),
	    BIN, Inspected, Comment.
	    Checking/unchecking a box in the view emits tileCheckToggled(); the owner loads or
	    unloads the model and reports the actual state back with setTileChecked().
	    "Inspected" checkbox: emits tileInspectedToggled(), every tile has one. "Comment": empty
	    without a comment, else the beginning of its first line (tooltip: the whole comment). The owner reacts to clicks on the
	    comment cell and sets the new text with setTileComment().
	**/
	class TileTableModel : public QAbstractTableModel
	{
		Q_OBJECT

	public:
		enum FixedColumn
		{
			LoadedColumn   = 0, //!< checkbox: model loaded in the model view
			NameColumn     = 1, //!< OBJ base name (also the BIN name)
			FirstCsvColumn = 2  //!< then the CSV columns, BIN, Inspected and Comment
		};

		//! Raw values (numbers, not formatted text) for sorting
		static constexpr int SortRole = Qt::UserRole + 1;

		//! \param tiles must outlive the model
		//! \param csvColumns the CSV header (TileCsv::columns): TileRecord::fields follow it
		//! \param hasBin one flag per tile: whether its BIN file exists
		//! \param canConvert one flag per tile: whether its ZIP exists (it can be converted on demand)
		//! \param inspected one flag per tile: inspected
		//! \param comments one comment per tile (empty: none)
		//! Tiles with a BIN or a ZIP get a checkbox; the others are greyed out.
		TileTableModel( const QVector<TileRecord>& tiles,
		                const QStringList&         csvColumns,
		                std::vector<bool>          hasBin,
		                std::vector<bool>          canConvert,
		                std::vector<bool>          inspected,
		                QStringList                comments,
		                QObject*                   parent = nullptr );

		int binColumn() const { return FirstCsvColumn + static_cast<int>( m_csvColumns.size() ); }
		int inspectedColumn() const { return binColumn() + 1; }
		int commentColumn() const { return binColumn() + 2; }
		//! Table column of a CSV column (name, case ignored); -1 if the table doesn't show it
		int csvColumn( const QString& name ) const;
		//! Table columns left out of the limited column set: the tile id, the bounding box and the ZIP path
		std::vector<int> detailColumns() const;

		//! Sets a checkbox without emitting tileCheckToggled() (to report the actual load state)
		void setTileChecked( int tileIndex, bool checked );
		bool isTileChecked( int tileIndex ) const;
		//! The tile's BIN now exists (converted on demand)
		void setTileHasBin( int tileIndex );
		QString tileComment( int tileIndex ) const;
		//! Sets a tile's comment (empty: none)
		void setTileComment( int tileIndex, const QString& comment );

		int           rowCount( const QModelIndex& parent = QModelIndex() ) const override;
		int           columnCount( const QModelIndex& parent = QModelIndex() ) const override;
		QVariant      data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
		bool          setData( const QModelIndex& index, const QVariant& value, int role = Qt::EditRole ) override;
		Qt::ItemFlags flags( const QModelIndex& index ) const override;
		QVariant      headerData( int section, Qt::Orientation orientation, int role = Qt::DisplayRole ) const override;

	Q_SIGNALS:
		//! The user checked/unchecked a tile's box in the view
		void tileCheckToggled( int tileIndex, bool checked );
		//! The user checked/unchecked a tile's "Inspected" box in the view
		void tileInspectedToggled( int tileIndex, bool inspected );

	private:
		//! A CSV column shown in the table
		struct CsvColumn
		{
			int     field;   //!< index in TileRecord::fields
			QString name;    //!< header, as written
			bool    numeric; //!< every non-empty value is a number: sorted as numbers
		};

		bool isValidTile( int tileIndex ) const;
		//! Has a BIN, or a ZIP to convert: gets a checkbox
		bool isLoadable( size_t row ) const { return m_hasBin[row] || m_canConvert[row]; }
		//! The CSV column at this table column, or nullptr
		const CsvColumn* csvColumnAt( int column ) const;

		const QVector<TileRecord>& m_tiles;
		std::vector<CsvColumn>     m_csvColumns;
		std::vector<bool>          m_hasBin;
		std::vector<bool>          m_canConvert;
		std::vector<bool>          m_checked;
		std::vector<bool>          m_inspected;
		QStringList                m_comments;
	};
} // namespace gugik
