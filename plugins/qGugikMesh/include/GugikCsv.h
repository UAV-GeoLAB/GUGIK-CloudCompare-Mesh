#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace gugik
{
    //! Names of the GUGIK CSV columns the plugin uses (found case-insensitively)
    /** Shared by the GUGIK reports (03_Jakosc_kafli.csv, 04_Styki_kafli.csv, ...). Functions, not
        constants, so they can be used to initialize static data in any translation unit.
        Names with Polish characters are built from UTF-16 escapes: the source stays ASCII.
    **/
    namespace CsvColumn
    {
        QString Id();      //!< "Kafel": unique tile id (zip://<ZIP path>|<OBJ path in the ZIP>), key of the comment file
        QString Name();    //!< "Nazwa kafla": OBJ file name (e.g. 6712_5810.obj), the human-readable label; names the BIN
        QString ZipPath(); //!< "Sciezka zrodlowa" (with Polish characters): absolute path of the tile's ZIP
        QString XMin();    //!< "X min. [m]"
        QString XMax();    //!< "X maks. [m]"
        QString YMin();    //!< "Y min. [m]"
        QString YMax();    //!< "Y maks. [m]"
        QString Score();   //!< "Punkty"
    }

    //! One row (tile) of a GUGIK tile CSV
    struct TileRecord
    {
        int lineNumber = 0;  //!< line in the CSV file (1 = header)
        QString id;          //!< CsvColumn::Id: unique, not empty (key of the comment file)
        QString name;        //!< CsvColumn::Name: OBJ file name, not empty; its base name is unique (BIN name)
        QString zipPath;     //!< CsvColumn::ZipPath, as written in the CSV (expected to be absolute)
        double xMin = 0.0;   //!< CsvColumn::XMin (EPSG:2180 easting, same axis as the OBJ vertices)
        double yMin = 0.0;   //!< CsvColumn::YMin (northing)
        double xMax = 0.0;   //!< CsvColumn::XMax
        double yMax = 0.0;   //!< CsvColumn::YMax
        double score = 0.0;  //!< CsvColumn::Score
        QStringList fields;  //!< all the fields of the row, trimmed (may be fewer than TileCsv::columns)
    };

    //! Contents of a GUGIK tile CSV
    struct TileCsv
    {
        QStringList columns;       //!< header: column names as written, trimmed
        QVector<TileRecord> tiles; //!< valid rows, in file order
        QStringList warnings;      //!< rows that were skipped, and why
    };

    //! XY extent of a set of tiles
    struct TileExtent
    {
        double xMin = 0.0;
        double yMin = 0.0;
        double xMax = 0.0;
        double yMax = 0.0;

        double centerX() const { return ( xMin + xMax ) / 2.0; }
        double centerY() const { return ( yMin + yMax ) / 2.0; }
    };

    //! Splits ';' separated RFC 4180 text into records of fields
    /** Quoted fields may contain the separator, line breaks and doubled quotes (""). Lenient
        with what RFC 4180 doesn't allow: a quote inside an unquoted field is kept as it is, and
        characters after a closing quote are added to the field. Lines may end with CRLF or LF.
        \param text whole file contents (without a BOM)
        \param[out] records fields of each record (an empty line gives one empty field)
        \param[out] lineNumbers first line of each record (1 = first line of the file)
        \param[out] error where the unclosed quoted field starts (when returning false)
        \return false if a quoted field isn't closed
    **/
    bool ParseCsvRecords( const QString& text, QVector<QStringList>& records, QVector<int>& lineNumbers, QString& error );

    //! Reads a GUGIK tile CSV
    /** Format: ';' separated RFC 4180 (quoted fields are fine), UTF-8 (a BOM is fine), first
        line = header. Columns are found by their header names (case ignored), so their order
        does not matter and other columns may be present. Required: the CsvColumn columns.
        Rows that can't be read are skipped and reported in TileCsv::warnings.
        The CsvColumn::Id column must be unique and not empty on every row (also rows skipped for
        another reason), and so must the base names of CsvColumn::Name (they name the BINs):
        otherwise the whole file is refused.
        \param path CSV file
        \param[out] csv rows read
        \param[out] error why the file could not be read at all (when returning false)
        \return false if the file can't be opened or parsed, a required column is missing, or an
                id or a BIN name is empty or used twice
    **/
    bool ReadTileCsv( const QString& path, TileCsv& csv, QString& error );

    //! Takes the tiles' ZIPs from another folder: keeps the file name of each TileRecord::zipPath
    //! and replaces its folder with zipDirectory (e.g. the CSV was written on another computer)
    /** Only TileRecord::zipPath changes; the tile ids (CsvColumn::Id, which contain the ZIP path
        as written in the CSV) and TileRecord::fields stay as they are, so comments still match.
        \param zipDirectory folder holding all the ZIPs; empty: nothing changes
        \param[out] error why it failed (when returning false); tiles are then unchanged
        \return false if two different ZIP paths of the CSV have the same file name (they can't
                both be in one folder)
    **/
    bool ApplyZipDirectory( QVector<TileRecord>& tiles, const QString& zipDirectory, QString& error );

    //! XY extent (bounding box) of all the tiles; tiles must not be empty
    TileExtent ComputeExtent( const QVector<TileRecord>& tiles );

    //! Base name of the tile's OBJ (CsvColumn::Name without .obj): also the name of its BIN in a
    //! workspace (<name>.bin). A ZIP may hold several OBJs (e.g. height levels): one BIN each.
    QString TileBaseName( const TileRecord& tile );
}
