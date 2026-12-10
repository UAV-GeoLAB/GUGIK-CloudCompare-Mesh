#include "TileComments.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSet>

namespace
{
    const QString CommentFileName = QString( "comments.csv" );
    const QChar Separator( ';' );
    const QChar Quote( '"' );
    const char* const LineEnd = "\r\n"; // RFC 4180

    namespace Column
    {
        const QString Id = gugik::CsvColumn::Id();      // key: same column name as in the tile CSV
        const QString Label = gugik::CsvColumn::Name(); // human-readable label, as in the tile CSV
        const QString Inspected = QString( "inspected" );
        const QString Comment = QString( "comment" );
    }

    //! A field quoted if needed (RFC 4180)
    QString FormatField( const QString& value )
    {
        if ( !value.contains( Separator ) && !value.contains( Quote ) && !value.contains( '\r' ) && !value.contains( '\n' ) )
        {
            return value;
        }
        QString quoted = value;
        quoted.replace( Quote, QString( "\"\"" ) );
        return Quote + quoted + Quote;
    }

    bool ParseInspected( const QString& text )
    {
        static const QStringList TrueValues{ "1", "true", "yes", "tak", "x" };
        return TrueValues.contains( text.trimmed().toLower() );
    }

    //! Comments are kept with LF line breaks (as a text box gives them)
    QString NormalizeLineBreaks( QString text )
    {
        text.replace( QString( "\r\n" ), QString( "\n" ) );
        text.replace( '\r', '\n' );
        return text;
    }
}

QString gugik::CommentFilePath( const QString& workspacePath )
{
    return QDir( workspacePath ).filePath( CommentFileName );
}

bool gugik::IsCommentFile( const QString& path )
{
    return QFileInfo( path ).fileName().compare( CommentFileName, Qt::CaseInsensitive ) == 0;
}

bool gugik::CheckTilesMatchCommentFile( const QString& commentPath, const QVector<TileRecord>& tiles, QString& error )
{
    if ( !QFileInfo::exists( commentPath ) )
    {
        return true; // first tile list of the workspace: it creates the comment file
    }

    TileComments comments;
    if ( !comments.load( commentPath, error ) )
    {
        return false;
    }

    // listed by label (Nazwa kafla), more readable than the ids (Kafel); by id without a label
    QSet<QString> tileIds;
    QStringList   missing; // tiles without a comment row
    for ( const TileRecord& tile : tiles )
    {
        tileIds.insert( tile.id );
        if ( !comments.contains( tile.id ) )
        {
            missing << ( tile.name.isEmpty() ? tile.id : tile.name );
        }
    }
    QStringList extra; // comment rows without a tile
    for ( const QString& id : comments.ids() )
    {
        if ( !tileIds.contains( id ) )
        {
            const QString label = comments.label( id );
            extra << ( label.isEmpty() ? id : label );
        }
    }
    if ( tiles.size() == comments.size() && missing.isEmpty() && extra.isEmpty() )
    {
        return true;
    }

    const auto list = []( const QStringList& ids ) {
        constexpr int MaxListedIds = 5; // inside the lambda: MSVC v141 won't use an uncaptured local
        QString text = ids.mid( 0, MaxListedIds ).join( QString( ", " ) );
        if ( ids.size() > MaxListedIds )
        {
            text += QString( ", ... (%1 in total)" ).arg( ids.size() );
        }
        return text;
    };
    QStringList details;
    details << QString( "%1 valid tiles in the CSV, %2 rows in %3" ).arg( tiles.size() ).arg( comments.size() ).arg( QDir::toNativeSeparators( commentPath ) );
    if ( !missing.isEmpty() )
    {
        details << QString( "not in the comment file: %1" ).arg( list( missing ) );
    }
    if ( !extra.isEmpty() )
    {
        details << QString( "not in the CSV: %1" ).arg( list( extra ) );
    }
    error = QString( "The CSV doesn't list the same tiles as the workspace (every CSV of a workspace must have the same '%1' values).\n%2" )
                .arg( CsvColumn::Id(), details.join( QString( "\n" ) ) );
    return false;
}

bool gugik::TileComments::load( const QString& path, QString& error )
{
    m_path = path;
    m_fileExisted = false;
    m_warnings.clear();
    m_entries.clear();
    m_index.clear();

    QFile file( path );
    if ( !file.exists() )
    {
        return true;
    }
    if ( !file.open( QIODevice::ReadOnly ) ) // binary: line breaks inside quoted fields are kept as they are
    {
        error = QString( "Can't open the comment file '%1': %2" ).arg( QDir::toNativeSeparators( path ), file.errorString() );
        return false;
    }
    m_fileExisted = true;

    QString text = QString::fromUtf8( file.readAll() );
    if ( text.startsWith( QChar( 0xFEFF ) ) ) // BOM
    {
        text.remove( 0, 1 );
    }

    QVector<QStringList> records;
    QVector<int> lineNumbers;
    if ( !ParseCsvRecords( text, records, lineNumbers, error ) )
    {
        error = QString( "Can't read the comment file '%1': %2" ).arg( QDir::toNativeSeparators( path ), error );
        return false;
    }
    if ( records.isEmpty() )
    {
        return true; // empty file: written again with a header by save()
    }

    // --- header ---------------------------------------------------------------------------
    QHash<QString, int> columnIndex;
    const QStringList& header = records.front();
    for ( int i = 0; i < header.size(); ++i )
    {
        columnIndex.insert( header[i].trimmed().toLower(), i );
    }
    const int idIndex = columnIndex.value( Column::Id.toLower(), -1 );
    const int labelIndex = columnIndex.value( Column::Label.toLower(), -1 );
    const int inspectedIndex = columnIndex.value( Column::Inspected, -1 );
    const int commentIndex = columnIndex.value( Column::Comment, -1 );
    if ( idIndex < 0 )
    {
        error = QString( "The comment file '%1' has no '%2' column (columns must be separated with '%3')" )
                    .arg( QDir::toNativeSeparators( path ), Column::Id, Separator );
        return false;
    }

    // --- rows -----------------------------------------------------------------------------
    const auto fieldAt = []( const QStringList& fields, int index ) {
        return ( index >= 0 && index < fields.size() ) ? fields[index] : QString();
    };
    for ( int r = 1; r < records.size(); ++r )
    {
        const QStringList& fields = records[r];
        if ( fields.size() == 1 && fields.front().trimmed().isEmpty() )
        {
            continue; // empty line
        }

        Entry entry;
        entry.id = fieldAt( fields, idIndex ).trimmed();
        entry.label = fieldAt( fields, labelIndex ).trimmed();
        entry.inspected = ParseInspected( fieldAt( fields, inspectedIndex ) );
        entry.comment = NormalizeLineBreaks( fieldAt( fields, commentIndex ) );

        if ( entry.id.isEmpty() )
        {
            m_warnings << QString( "line %1: no '%2', row ignored" ).arg( lineNumbers[r] ).arg( Column::Id );
            continue;
        }
        if ( m_index.contains( entry.id ) )
        {
            m_warnings << QString( "line %1: '%2' value '%3' already used by an earlier row, row ignored" ).arg( lineNumbers[r] ).arg( Column::Id, entry.id );
            continue;
        }
        m_index.insert( entry.id, m_entries.size() );
        m_entries.push_back( entry );
    }
    return true;
}

bool gugik::TileComments::save( QString& error ) const
{
    QString text = FormatField( Column::Id ) + Separator + FormatField( Column::Label ) + Separator + Column::Inspected + Separator + Column::Comment + LineEnd;
    for ( const Entry& entry : m_entries )
    {
        text += FormatField( entry.id ) + Separator + FormatField( entry.label ) + Separator + ( entry.inspected ? QChar( '1' ) : QChar( '0' ) )
                + Separator + FormatField( entry.comment ) + LineEnd;
    }

    QSaveFile file( m_path );
    if ( !file.open( QIODevice::WriteOnly ) )
    {
        error = QString( "Can't write the comment file '%1': %2" ).arg( QDir::toNativeSeparators( m_path ), file.errorString() );
        return false;
    }
    file.write( "\xEF\xBB\xBF" ); // UTF-8 BOM: Excel then reads Polish characters correctly
    file.write( text.toUtf8() );
    if ( !file.commit() )
    {
        error = QString( "Can't write the comment file '%1': %2" ).arg( QDir::toNativeSeparators( m_path ), file.errorString() );
        return false;
    }
    return true;
}

int gugik::TileComments::addMissing( const QVector<TileRecord>& tiles )
{
    int added = 0;
    for ( const TileRecord& tile : tiles )
    {
        if ( !tile.id.isEmpty() && !m_index.contains( tile.id ) )
        {
            findOrAdd( tile.id ).label = tile.name;
            ++added;
        }
    }
    return added;
}

int gugik::TileComments::updateLabels( const QVector<TileRecord>& tiles )
{
    int changed = 0;
    for ( const TileRecord& tile : tiles )
    {
        const auto it = m_index.constFind( tile.id );
        if ( it != m_index.constEnd() && m_entries[it.value()].label != tile.name )
        {
            m_entries[it.value()].label = tile.name;
            ++changed;
        }
    }
    return changed;
}

QStringList gugik::TileComments::ids() const
{
    QStringList result;
    result.reserve( m_entries.size() );
    for ( const Entry& entry : m_entries )
    {
        result << entry.id;
    }
    return result;
}

QString gugik::TileComments::label( const QString& id ) const
{
    const Entry* entry = find( id );
    return ( entry != nullptr ) ? entry->label : QString();
}

bool gugik::TileComments::inspected( const QString& id ) const
{
    const Entry* entry = find( id );
    return entry != nullptr && entry->inspected;
}

QString gugik::TileComments::comment( const QString& id ) const
{
    const Entry* entry = find( id );
    return ( entry != nullptr ) ? entry->comment : QString();
}

void gugik::TileComments::setInspected( const QString& id, bool inspected )
{
    findOrAdd( id ).inspected = inspected;
}

void gugik::TileComments::setComment( const QString& id, const QString& comment )
{
    findOrAdd( id ).comment = NormalizeLineBreaks( comment );
}

const gugik::TileComments::Entry* gugik::TileComments::find( const QString& id ) const
{
    const auto it = m_index.constFind( id );
    return ( it != m_index.constEnd() ) ? &m_entries[it.value()] : nullptr;
}

gugik::TileComments::Entry& gugik::TileComments::findOrAdd( const QString& id )
{
    const auto it = m_index.constFind( id );
    if ( it != m_index.constEnd() )
    {
        return m_entries[it.value()];
    }
    Entry entry;
    entry.id = id;
    m_index.insert( id, m_entries.size() );
    m_entries.push_back( entry );
    return m_entries.back();
}

gugik::CommentFileStatus gugik::UpdateCommentFile( const QString& path, const QVector<TileRecord>& tiles, TileComments& comments, QString& report, QString& error )
{
    if ( !comments.load( path, error ) )
    {
        return CommentFileStatus::LoadFailed;
    }

    const int relabeled = comments.updateLabels( tiles ); // before addMissing: counts only existing rows
    const int added = comments.addMissing( tiles );
    const QString nativePath = QDir::toNativeSeparators( path );
    if ( comments.fileExisted() && added == 0 && relabeled == 0 )
    {
        report = QString( "%1 (%2 rows, up to date)" ).arg( nativePath ).arg( comments.size() );
        return CommentFileStatus::Ok;
    }

    report = comments.fileExisted() ? QString( "%1: %2 row(s) added for new tiles, %3 label(s) updated (%4 rows)" )
                                          .arg( nativePath )
                                          .arg( added )
                                          .arg( relabeled )
                                          .arg( comments.size() )
                                    : QString( "%1 created (%2 rows)" ).arg( nativePath ).arg( comments.size() );
    if ( !comments.save( error ) )
    {
        return CommentFileStatus::SaveFailed;
    }
    return CommentFileStatus::Ok;
}
