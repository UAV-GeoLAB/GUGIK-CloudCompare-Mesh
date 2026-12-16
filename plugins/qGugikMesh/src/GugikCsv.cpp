#include "GugikCsv.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>

#include <algorithm>
#include <cassert>


namespace
{
    const QChar Separator( ';' );
    const QChar Quote( '"' );

    //! Parses a number written with '.' as decimal separator
    bool ParseDouble( const QString& text, double& value )
    {
        bool ok = false;
        value = text.trimmed().toDouble( &ok ); // QString::toDouble always uses the C locale
        return ok;
    }
}

// Polish characters as UTF-16 escapes (\u takes exactly 4 hex digits), independent of the
// compiler's source and execution character sets
QString gugik::CsvColumn::Id() { return QStringLiteral( "Kafel" ); }
QString gugik::CsvColumn::Name() { return QStringLiteral( "Nazwa kafla" ); }
QString gugik::CsvColumn::ZipPath() { return QString::fromUtf16( u"\u015Acie\u017Cka \u017Ar\u00F3d\u0142owa" ); } // Sciezka zrodlowa
QString gugik::CsvColumn::XMin() { return QStringLiteral( "X min. [m]" ); }
QString gugik::CsvColumn::XMax() { return QStringLiteral( "X maks. [m]" ); }
QString gugik::CsvColumn::YMin() { return QStringLiteral( "Y min. [m]" ); }
QString gugik::CsvColumn::YMax() { return QStringLiteral( "Y maks. [m]" ); }
QString gugik::CsvColumn::Score() { return QStringLiteral( "Punkty" ); }

bool gugik::ParseCsvRecords( const QString& text, QVector<QStringList>& records, QVector<int>& lineNumbers, QString& error )
{
    records.clear();
    lineNumbers.clear();

    QStringList record;
    QString field;
    bool inQuotes = false;
    int line = 1;
    int recordLine = 1;
    int quoteLine = 0;

    const auto endRecord = [&]() {
        record << field;
        field.clear();
        records << record;
        lineNumbers << recordLine;
        record.clear();
    };

    const int length = text.size();
    for ( int i = 0; i < length; ++i )
    {
        const QChar c = text[i];
        if ( inQuotes )
        {
            if ( c == Quote )
            {
                if ( i + 1 < length && text[i + 1] == Quote )
                {
                    field += Quote; // "" = one quote
                    ++i;
                }
                else
                {
                    inQuotes = false;
                }
            }
            else
            {
                if ( c == '\n' )
                {
                    ++line;
                }
                field += c;
            }
        }
        else if ( c == Quote && field.isEmpty() )
        {
            inQuotes = true;
            quoteLine = line;
        }
        else if ( c == Separator )
        {
            record << field;
            field.clear();
        }
        else if ( c == '\r' || c == '\n' )
        {
            if ( c == '\r' && i + 1 < length && text[i + 1] == '\n' )
            {
                ++i;
            }
            endRecord();
            ++line;
            recordLine = line;
        }
        else
        {
            field += c;
        }
    }

    if ( inQuotes )
    {
        error = QString( "quoted field starting on line %1 is not closed" ).arg( quoteLine );
        return false;
    }
    if ( !field.isEmpty() || !record.isEmpty() )
    {
        endRecord(); // last line without a line end
    }
    return true;
}

bool gugik::ReadTileCsv( const QString& path, TileCsv& csv, QString& error )
{
    csv = TileCsv();

    QFile file( path );
    if ( !file.open( QIODevice::ReadOnly ) ) // binary: line ends are handled by ParseCsvRecords
    {
        error = QString( "Can't open CSV file '%1': %2" ).arg( path, file.errorString() );
        return false;
    }

    QString text = QString::fromUtf8( file.readAll() );
    file.close();
    if ( text.startsWith( QChar( 0xFEFF ) ) ) // BOM
    {
        text.remove( 0, 1 );
    }

    QVector<QStringList> records;
    QVector<int> lineNumbers;
    if ( !ParseCsvRecords( text, records, lineNumbers, error ) )
    {
        error = QString( "Can't read CSV file '%1': %2" ).arg( path, error );
        return false;
    }
    text.clear(); // the file can be large: free it before building the tiles

    if ( records.isEmpty() )
    {
        error = QString( "CSV file '%1' is empty" ).arg( path );
        return false;
    }

    // --- header ---------------------------------------------------------------------------
    QHash<QString, int> columnIndex; // lower case name -> index (the first column of that name)
    const QStringList& headerFields = records.front();
    for ( int i = 0; i < headerFields.size(); ++i )
    {
        const QString name = headerFields[i].trimmed();
        csv.columns << name;
        if ( !columnIndex.contains( name.toLower() ) )
        {
            columnIndex.insert( name.toLower(), i );
        }
    }
    const auto indexOf = [&columnIndex]( const QString& column ) { return columnIndex.value( column.toLower(), -1 ); };

    const QString idColumn = CsvColumn::Id();
    const QString nameColumn = CsvColumn::Name();
    const QString zipColumn = CsvColumn::ZipPath();
    const QString scoreColumn = CsvColumn::Score();
    const QStringList requiredColumns{ idColumn, nameColumn, zipColumn, CsvColumn::XMin(), CsvColumn::YMin(), CsvColumn::XMax(), CsvColumn::YMax(), scoreColumn };
    QStringList missingColumns;
    for ( const QString& column : requiredColumns )
    {
        if ( indexOf( column ) < 0 )
        {
            missingColumns << column;
        }
    }
    if ( !missingColumns.isEmpty() )
    {
        error = QString( "CSV file '%1' has no column(s): %2 (columns must be separated with '%3')" )
                    .arg( path, missingColumns.join( ", " ), Separator );
        return false;
    }

    const int idIndex = indexOf( idColumn );
    const int nameIndex = indexOf( nameColumn );
    const int zipIndex = indexOf( zipColumn );
    const int xMinIndex = indexOf( CsvColumn::XMin() );
    const int yMinIndex = indexOf( CsvColumn::YMin() );
    const int xMaxIndex = indexOf( CsvColumn::XMax() );
    const int yMaxIndex = indexOf( CsvColumn::YMax() );
    const int scoreIndex = indexOf( scoreColumn );
    const int requiredFieldCount = 1 + std::max( { idIndex, nameIndex, zipIndex, xMinIndex, yMinIndex, xMaxIndex, yMaxIndex, scoreIndex } );

    // The id is the key of the comment file: every row needs one, and only one row may use it.
    // Same for the OBJ name, whose base name names the BIN (case ignored, as by Windows).
    // Checked on every row with enough fields, also the ones skipped for another reason.
    QHash<QString, int> idFirstLine;
    QHash<QString, int> binFirstLine; // lower-case BIN base name -> line
    QStringList idErrors;

    // --- rows -----------------------------------------------------------------------------
    for ( int r = 1; r < records.size(); ++r )
    {
        const QStringList& fields = records[r];
        const int lineNumber = lineNumbers[r];
        if ( fields.size() == 1 && fields.front().trimmed().isEmpty() )
        {
            continue; // empty line
        }

        if ( fields.size() < requiredFieldCount )
        {
            csv.warnings << QString( "line %1: %2 fields, expected at least %3" ).arg( lineNumber ).arg( fields.size() ).arg( requiredFieldCount );
            continue;
        }

        TileRecord tile;
        tile.lineNumber = lineNumber;
        tile.id = fields[idIndex].trimmed();
        if ( tile.id.isEmpty() )
        {
            idErrors << QString( "line %1: empty '%2'" ).arg( lineNumber ).arg( idColumn );
            continue;
        }
        const auto firstLine = idFirstLine.constFind( tile.id );
        if ( firstLine != idFirstLine.constEnd() )
        {
            idErrors << QString( "line %1: '%2' value '%3' already used on line %4" ).arg( lineNumber ).arg( idColumn, tile.id ).arg( firstLine.value() );
            continue;
        }
        idFirstLine.insert( tile.id, lineNumber );

        tile.name = fields[nameIndex].trimmed();
        const QString binName = TileBaseName( tile ).toLower();
        if ( binName.isEmpty() )
        {
            idErrors << QString( "line %1: empty '%2'" ).arg( lineNumber ).arg( nameColumn );
            continue;
        }
        const auto binLine = binFirstLine.constFind( binName );
        if ( binLine != binFirstLine.constEnd() )
        {
            idErrors << QString( "line %1: '%2' value '%3' gives the same BIN name as line %4" ).arg( lineNumber ).arg( nameColumn, tile.name ).arg( binLine.value() );
            continue;
        }
        binFirstLine.insert( binName, lineNumber );

        tile.zipPath = fields[zipIndex].trimmed();
        if ( tile.zipPath.isEmpty() )
        {
            csv.warnings << QString( "line %1: empty '%2'" ).arg( lineNumber ).arg( zipColumn );
            continue;
        }
        if ( !ParseDouble( fields[xMinIndex], tile.xMin ) || !ParseDouble( fields[yMinIndex], tile.yMin )
             || !ParseDouble( fields[xMaxIndex], tile.xMax ) || !ParseDouble( fields[yMaxIndex], tile.yMax ) )
        {
            csv.warnings << QString( "line %1: invalid bounding box value" ).arg( lineNumber );
            continue;
        }
        if ( tile.xMin > tile.xMax || tile.yMin > tile.yMax )
        {
            csv.warnings << QString( "line %1: X/Y min. greater than X/Y maks." ).arg( lineNumber );
            continue;
        }
        if ( !ParseDouble( fields[scoreIndex], tile.score ) )
        {
            csv.warnings << QString( "line %1: invalid '%2' value '%3'" ).arg( lineNumber ).arg( scoreColumn, fields[scoreIndex].trimmed() );
            continue;
        }

        tile.fields.reserve( fields.size() );
        for ( const QString& field : fields )
        {
            tile.fields << field.trimmed();
        }

        csv.tiles.push_back( tile );
    }

    if ( !idErrors.isEmpty() )
    {
        constexpr int MaxReportedIdErrors = 10;
        QStringList reported = idErrors.mid( 0, MaxReportedIdErrors );
        if ( idErrors.size() > MaxReportedIdErrors )
        {
            reported << QString( "... %1 in total" ).arg( idErrors.size() );
        }
        error = QString( "CSV file '%1': '%2' and '%3' must be unique and not empty (%4)" ).arg( path, idColumn, nameColumn, reported.join( "; " ) );
        csv = TileCsv();
        return false;
    }

    return true;
}

bool gugik::ApplyZipDirectory( QVector<TileRecord>& tiles, const QString& zipDirectory, QString& error )
{
    if ( zipDirectory.isEmpty() )
    {
        return true;
    }
    const QDir directory( zipDirectory );

    // ZIP file name (lower case) -> first CSV line with it and its path there (cleaned, lower case):
    // the same file name in two different paths would make two ZIPs one
    struct FirstUse
    {
        int lineNumber;
        QString pathKey;
    };
    QHash<QString, FirstUse> firstUse;

    QStringList newPaths;
    newPaths.reserve( tiles.size() );
    for ( const TileRecord& tile : tiles )
    {
        const QString csvPath = QDir::cleanPath( QDir::fromNativeSeparators( tile.zipPath ) );
        const QString fileName = csvPath.section( QChar( '/' ), -1 );
        if ( fileName.isEmpty() )
        {
            error = QString( "line %1: no ZIP file name in '%2'" ).arg( tile.lineNumber ).arg( tile.zipPath );
            return false;
        }

        const QString nameKey = fileName.toLower();
        const auto first = firstUse.constFind( nameKey );
        if ( first == firstUse.constEnd() )
        {
            firstUse.insert( nameKey, FirstUse{ tile.lineNumber, csvPath.toLower() } );
        }
        else if ( first.value().pathKey != csvPath.toLower() )
        {
            error = QString( "lines %1 and %2 of the CSV name two different ZIPs with the same file name '%3': they can't both be in the ZIP directory %4" )
                        .arg( first.value().lineNumber )
                        .arg( tile.lineNumber )
                        .arg( fileName, QDir::toNativeSeparators( zipDirectory ) );
            return false;
        }

        newPaths << QDir::toNativeSeparators( directory.filePath( fileName ) );
    }

    for ( int i = 0; i < tiles.size(); ++i )
    {
        tiles[i].zipPath = newPaths[i];
    }
    return true;
}

gugik::TileExtent gugik::ComputeExtent( const QVector<TileRecord>& tiles )
{
    assert( !tiles.isEmpty() );

    TileExtent extent;
    if ( tiles.isEmpty() )
    {
        return extent;
    }

    extent.xMin = tiles.front().xMin;
    extent.yMin = tiles.front().yMin;
    extent.xMax = tiles.front().xMax;
    extent.yMax = tiles.front().yMax;
    for ( const TileRecord& tile : tiles )
    {
        extent.xMin = std::min( extent.xMin, tile.xMin );
        extent.yMin = std::min( extent.yMin, tile.yMin );
        extent.xMax = std::max( extent.xMax, tile.xMax );
        extent.yMax = std::max( extent.yMax, tile.yMax );
    }
    return extent;
}

QString gugik::TileBaseName( const TileRecord& tile )
{
    return QFileInfo( tile.name ).completeBaseName(); // name is a file name: no folder to strip
}
