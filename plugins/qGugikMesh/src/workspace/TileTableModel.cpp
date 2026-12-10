#include "workspace/TileTableModel.h"

#include <QBrush>
#include <QColor>
#include <QTextDocument> // Qt::convertFromPlainText

#include <limits>

namespace
{
	//! Comment column: at most this many characters of the comment are shown
	constexpr int c_commentPreviewLength = 60;

	//! Text of the comment cell: empty without a comment, else the beginning of its first line,
	//! with an ellipsis (U+2026) when the comment goes on (longer line or more lines)
	QString CommentPreview( const QString& comment )
	{
		const QString trimmed   = comment.trimmed();
		const int     lineEnd   = trimmed.indexOf( QChar( '\n' ) );
		QString       preview   = ( lineEnd < 0 ) ? trimmed : trimmed.left( lineEnd ).trimmed();
		bool          truncated = ( lineEnd >= 0 );
		if ( preview.size() > c_commentPreviewLength )
		{
			preview   = preview.left( c_commentPreviewLength ).trimmed();
			truncated = true;
		}
		return truncated ? preview + QChar( 0x2026 ) : preview;
	}

	//! CSV columns never shown: the table's Name (OBJ base name) shows the tile name instead
	const QStringList& HiddenCsvColumns()
	{
		static const QStringList columns{ gugik::CsvColumn::Name() };
		return columns;
	}
	//! CSV columns left out of the limited column set: the tile id, the bounding box and the ZIP path
	const QStringList& DetailCsvColumns()
	{
		static const QStringList columns{ gugik::CsvColumn::Id(),   gugik::CsvColumn::XMin(), gugik::CsvColumn::YMin(),
		                                  gugik::CsvColumn::XMax(), gugik::CsvColumn::YMax(), gugik::CsvColumn::ZipPath() };
		return columns;
	}

	const QString& FieldAt( const gugik::TileRecord& tile, int field )
	{
		static const QString empty;
		return ( field >= 0 && field < tile.fields.size() ) ? tile.fields[field] : empty;
	}
} // namespace

gugik::TileTableModel::TileTableModel( const QVector<TileRecord>& tiles,
                                       const QStringList&         csvColumns,
                                       std::vector<bool>          hasBin,
                                       std::vector<bool>          canConvert,
                                       std::vector<bool>          inspected,
                                       QStringList                comments,
                                       QObject*                   parent )
	: QAbstractTableModel( parent )
	, m_tiles( tiles )
	, m_hasBin( std::move( hasBin ) )
	, m_canConvert( std::move( canConvert ) )
	, m_checked( static_cast<size_t>( tiles.size() ), false )
	, m_inspected( std::move( inspected ) )
	, m_comments( std::move( comments ) )
{
	m_hasBin.resize( static_cast<size_t>( m_tiles.size() ), false );
	m_canConvert.resize( static_cast<size_t>( m_tiles.size() ), false );
	m_inspected.resize( static_cast<size_t>( m_tiles.size() ), false );
	while ( m_comments.size() < m_tiles.size() )
	{
		m_comments.push_back( QString() );
	}

	// CSV columns, in file order; numeric if every non-empty value is a number
	for ( int field = 0; field < csvColumns.size(); ++field )
	{
		const QString& name = csvColumns[field];
		if ( HiddenCsvColumns().contains( name, Qt::CaseInsensitive ) )
		{
			continue;
		}
		bool numeric  = true;
		bool hasValue = false;
		for ( const TileRecord& tile : m_tiles )
		{
			const QString& value = FieldAt( tile, field );
			if ( value.isEmpty() )
			{
				continue;
			}
			hasValue = true;
			bool ok  = false;
			value.toDouble( &ok ); // C locale: '.' as decimal separator
			if ( !ok )
			{
				numeric = false;
				break;
			}
		}
		m_csvColumns.push_back( { field, name, numeric && hasValue } );
	}
}

int gugik::TileTableModel::csvColumn( const QString& name ) const
{
	for ( size_t i = 0; i < m_csvColumns.size(); ++i )
	{
		if ( m_csvColumns[i].name.compare( name, Qt::CaseInsensitive ) == 0 )
		{
			return FirstCsvColumn + static_cast<int>( i );
		}
	}
	return -1;
}

std::vector<int> gugik::TileTableModel::detailColumns() const
{
	std::vector<int> columns;
	for ( size_t i = 0; i < m_csvColumns.size(); ++i )
	{
		if ( DetailCsvColumns().contains( m_csvColumns[i].name, Qt::CaseInsensitive ) )
		{
			columns.push_back( FirstCsvColumn + static_cast<int>( i ) );
		}
	}
	return columns;
}

const gugik::TileTableModel::CsvColumn* gugik::TileTableModel::csvColumnAt( int column ) const
{
	const int i = column - FirstCsvColumn;
	return ( i >= 0 && i < static_cast<int>( m_csvColumns.size() ) ) ? &m_csvColumns[static_cast<size_t>( i )] : nullptr;
}

QString gugik::TileTableModel::tileComment( int tileIndex ) const
{
	return isValidTile( tileIndex ) ? m_comments[tileIndex] : QString();
}

void gugik::TileTableModel::setTileComment( int tileIndex, const QString& comment )
{
	if ( !isValidTile( tileIndex ) || m_comments[tileIndex] == comment )
	{
		return;
	}
	m_comments[tileIndex]   = comment;
	const QModelIndex cell = index( tileIndex, commentColumn() );
	Q_EMIT dataChanged( cell, cell );
}

void gugik::TileTableModel::setTileHasBin( int tileIndex )
{
	if ( !isValidTile( tileIndex ) || m_hasBin[static_cast<size_t>( tileIndex )] )
	{
		return;
	}
	m_hasBin[static_cast<size_t>( tileIndex )] = true;
	Q_EMIT dataChanged( index( tileIndex, 0 ), index( tileIndex, columnCount() - 1 ) ); // BIN column, tooltips, sorting
}

bool gugik::TileTableModel::isValidTile( int tileIndex ) const
{
	return tileIndex >= 0 && tileIndex < m_tiles.size();
}

void gugik::TileTableModel::setTileChecked( int tileIndex, bool checked )
{
	if ( !isValidTile( tileIndex ) || m_checked[static_cast<size_t>( tileIndex )] == checked )
	{
		return;
	}
	m_checked[static_cast<size_t>( tileIndex )] = checked;
	const QModelIndex cell                      = index( tileIndex, LoadedColumn );
	Q_EMIT dataChanged( cell, cell, { Qt::CheckStateRole, SortRole } );
}

bool gugik::TileTableModel::isTileChecked( int tileIndex ) const
{
	return isValidTile( tileIndex ) && m_checked[static_cast<size_t>( tileIndex )];
}

int gugik::TileTableModel::rowCount( const QModelIndex& parent ) const
{
	return parent.isValid() ? 0 : m_tiles.size();
}

int gugik::TileTableModel::columnCount( const QModelIndex& parent ) const
{
	return parent.isValid() ? 0 : commentColumn() + 1;
}

Qt::ItemFlags gugik::TileTableModel::flags( const QModelIndex& index ) const
{
	if ( !index.isValid() )
	{
		return Qt::NoItemFlags;
	}
	Qt::ItemFlags itemFlags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
	if ( ( index.column() == LoadedColumn && isLoadable( static_cast<size_t>( index.row() ) ) ) || index.column() == inspectedColumn() )
	{
		itemFlags |= Qt::ItemIsUserCheckable;
	}
	return itemFlags;
}

QVariant gugik::TileTableModel::data( const QModelIndex& index, int role ) const
{
	if ( !index.isValid() || !isValidTile( index.row() ) )
	{
		return {};
	}

	const size_t      row       = static_cast<size_t>( index.row() );
	const int         column    = index.column();
	const TileRecord& tile      = m_tiles[index.row()];
	const CsvColumn*  csv       = csvColumnAt( column ); // nullptr: not a CSV column
	const bool        hasBin    = m_hasBin[row];
	const bool        loadable  = isLoadable( row ); // BIN, or ZIP to convert on demand
	const bool        checked   = m_checked[row];
	const bool        inspected = m_inspected[row];
	const QString&    comment   = m_comments[index.row()];

	switch ( role )
	{
	case Qt::CheckStateRole:
		// only tiles with a model, or a ZIP to convert, get a "Load" checkbox
		if ( column == LoadedColumn && loadable )
		{
			return checked ? Qt::Checked : Qt::Unchecked;
		}
		if ( column == inspectedColumn() )
		{
			return inspected ? Qt::Checked : Qt::Unchecked;
		}
		return {};

	case Qt::DisplayRole:
		if ( column == NameColumn )
		{
			return TileBaseName( tile ); // also the BIN base name
		}
		if ( csv != nullptr )
		{
			return FieldAt( tile, csv->field ); // as written in the CSV
		}
		if ( column == binColumn() )
		{
			return hasBin ? QStringLiteral( "yes" ) : ( loadable ? QStringLiteral( "not converted" ) : QStringLiteral( "no ZIP" ) );
		}
		if ( column == commentColumn() )
		{
			return CommentPreview( comment );
		}
		return {};

	case SortRole:
		if ( column == LoadedColumn )
		{
			return checked ? 3 : ( hasBin ? 2 : ( loadable ? 1 : 0 ) ); // loaded, BIN, ZIP only, nothing
		}
		if ( column == NameColumn )
		{
			return TileBaseName( tile );
		}
		if ( csv != nullptr )
		{
			const QString& value = FieldAt( tile, csv->field );
			if ( !csv->numeric )
			{
				return value;
			}
			return value.isEmpty() ? std::numeric_limits<double>::lowest() : value.toDouble(); // empty values first
		}
		if ( column == binColumn() )
		{
			return hasBin ? 2 : ( loadable ? 1 : 0 );
		}
		if ( column == inspectedColumn() )
		{
			return inspected ? 1 : 0;
		}
		if ( column == commentColumn() )
		{
			return comment; // no comment first, then alphabetically
		}
		return {};

	case Qt::TextAlignmentRole:
		// numbers on the right; text, checkboxes and the comment (last column, stretched by the
		// view) on the left
		if ( csv != nullptr && csv->numeric )
		{
			return QVariant::fromValue( Qt::Alignment( Qt::AlignRight | Qt::AlignVCenter ) );
		}
		return QVariant::fromValue( Qt::Alignment( Qt::AlignLeft | Qt::AlignVCenter ) );

	case Qt::ForegroundRole:
		// tiles without a BIN nor a ZIP can't be opened: grey them out (inspected and comment
		// still work for them)
		if ( column == inspectedColumn() || column == commentColumn() )
		{
			return {};
		}
		return loadable ? QVariant() : QVariant( QBrush( QColor( Qt::gray ) ) );

	case Qt::ToolTipRole:
		if ( column == commentColumn() )
		{
			// rich text: wraps long comments, keeps line breaks, shows '<' as it is
			return comment.isEmpty() ? QStringLiteral( "Click to add a comment" ) : Qt::convertFromPlainText( comment, Qt::WhiteSpaceNormal );
		}
		if ( column == inspectedColumn() )
		{
			return QStringLiteral( "Check once the tile has been inspected" );
		}
		if ( !loadable )
		{
			return QStringLiteral( "No %1.bin in the BIN directory, and its ZIP is missing: %2" ).arg( TileBaseName( tile ), tile.zipPath );
		}
		if ( !hasBin )
		{
			return QStringLiteral( "Not converted yet: loading it converts its ZIP into a BIN first" );
		}
		if ( column == LoadedColumn )
		{
			return QStringLiteral( "Check to load the model in the right view (several tiles can be loaded)" );
		}
		return {};

	default:
		return {};
	}
}

bool gugik::TileTableModel::setData( const QModelIndex& index, const QVariant& value, int role )
{
	if ( role != Qt::CheckStateRole || !index.isValid() || !isValidTile( index.row() ) )
	{
		return false;
	}
	const bool checked = ( static_cast<Qt::CheckState>( value.toInt() ) == Qt::Checked );

	if ( index.column() == inspectedColumn() )
	{
		if ( m_inspected[static_cast<size_t>( index.row() )] != checked )
		{
			m_inspected[static_cast<size_t>( index.row() )] = checked;
			Q_EMIT dataChanged( index, index, { Qt::CheckStateRole, SortRole } );
			Q_EMIT tileInspectedToggled( index.row(), checked );
		}
		return true;
	}

	if ( index.column() != LoadedColumn || !isLoadable( static_cast<size_t>( index.row() ) ) )
	{
		return false;
	}
	if ( m_checked[static_cast<size_t>( index.row() )] == checked )
	{
		return true;
	}
	m_checked[static_cast<size_t>( index.row() )] = checked;
	Q_EMIT dataChanged( index, index, { Qt::CheckStateRole, SortRole } );
	Q_EMIT tileCheckToggled( index.row(), checked );
	return true;
}

QVariant gugik::TileTableModel::headerData( int section, Qt::Orientation orientation, int role ) const
{
	if ( orientation != Qt::Horizontal || ( role != Qt::DisplayRole && role != Qt::ToolTipRole ) )
	{
		return QAbstractTableModel::headerData( section, orientation, role );
	}
	const bool tooltip = ( role == Qt::ToolTipRole );

	if ( section == LoadedColumn )
	{
		return tooltip ? QStringLiteral( "Loaded in the right view" ) : QStringLiteral( "Load" );
	}
	if ( section == NameColumn )
	{
		return tooltip ? QStringLiteral( "OBJ file name without .obj (also the BIN file name)" ) : QStringLiteral( "Name" );
	}
	if ( const CsvColumn* csv = csvColumnAt( section ) )
	{
		return tooltip ? QStringLiteral( "CSV column %1" ).arg( csv->name ) : csv->name;
	}
	if ( section == binColumn() )
	{
		return tooltip ? QStringLiteral( "BIN file in the workspace's mesh_tiles folder" ) : QStringLiteral( "BIN" );
	}
	if ( section == inspectedColumn() )
	{
		return tooltip ? QStringLiteral( "Tile inspected (saved in the workspace's comment file)" ) : QStringLiteral( "Inspected" );
	}
	if ( section == commentColumn() )
	{
		return tooltip ? QStringLiteral( "Click a cell to add or edit the tile's comment (saved in the workspace's comment file)" )
		               : QStringLiteral( "Comment" );
	}
	return {};
}
