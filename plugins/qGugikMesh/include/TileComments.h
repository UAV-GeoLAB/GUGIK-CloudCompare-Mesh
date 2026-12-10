#pragma once

#include "GugikCsv.h"

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

namespace gugik
{
    //! Comment file of a workspace: <workspace>/comments.csv, shared by all the workspace's CSVs
    QString CommentFilePath( const QString& workspacePath );

    //! Whether this file name / path is a comment file (comments.csv, case ignored)
    bool IsCommentFile( const QString& path );

    //! Inspected flag and comment of each tile, stored in a workspace's comment file
    /** Format: RFC 4180 with ';' as separator, UTF-8 with a BOM, CRLF line ends.
        Header: Kafel;Nazwa kafla;inspected;comment. Kafel is the tile id (key), as in the tile
        CSV's CsvColumn::Id column; Nazwa kafla is its human-readable label (CsvColumn::Name),
        kept up to date from the CSV and not used to find rows. inspected is 0 or 1 (1, true, yes,
        tak and x are read as inspected). Columns are found by their header names (case ignored);
        only Kafel is required.
        Rows keep their file order; rows of ids that are no longer in the CSV are kept.
        Other columns are not kept when the file is saved.
    **/
    class TileComments
    {
    public:
        //! Reads the file; a missing file gives no rows (and fileExisted() == false)
        /** Rows without an id, and repeated ids (the first row is kept), are reported in warnings().
            \return false if the file exists but can't be read (error says why); nothing is loaded
        **/
        bool load( const QString& path, QString& error );

        //! Writes all the rows to the path given to load(). Written to a temporary file first, so a
        //! failure leaves the previous file as it was.
        bool save( QString& error ) const;

        //! Adds a row (not inspected, no comment) for each tile whose id has none
        /** \return number of rows added **/
        int addMissing( const QVector<TileRecord>& tiles );

        //! Sets the label of each tile's row (if it has one) to the tile's name
        /** \return number of rows whose label changed **/
        int updateLabels( const QVector<TileRecord>& tiles );

        const QString&     path() const { return m_path; }
        bool               fileExisted() const { return m_fileExisted; }
        const QStringList& warnings() const { return m_warnings; }
        int                size() const { return m_entries.size(); }
        bool               contains( const QString& id ) const { return m_index.contains( id ); }
        //! Ids of all the rows, in file order
        QStringList        ids() const;

        bool    inspected( const QString& id ) const;
        //! The row's label (CsvColumn::Name); empty if unknown
        QString label( const QString& id ) const;
        QString comment( const QString& id ) const;
        //! Adds the row if the id has none
        void setInspected( const QString& id, bool inspected );
        //! Adds the row if the id has none
        void setComment( const QString& id, const QString& comment );

    private:
        struct Entry
        {
            QString id;
            QString label; //!< human-readable name (CsvColumn::Name), not a key
            bool    inspected = false;
            QString comment;
        };

        const Entry* find( const QString& id ) const;
        Entry&       findOrAdd( const QString& id );

        QString            m_path;
        bool               m_fileExisted = false;
        QStringList        m_warnings;
        QVector<Entry>     m_entries; //!< file order
        QHash<QString, int> m_index;  //!< id -> m_entries index
    };

    enum class CommentFileStatus
    {
        Ok,
        LoadFailed, //!< the file exists but can't be read: comments is empty, the file wasn't touched
        SaveFailed  //!< comments is loaded, but the missing rows couldn't be written
    };

    //! Loads a comment file, adds a row for each tile it doesn't have yet, updates the labels, and
    //! saves it if it was missing or anything changed
    /** \param[out] comments the file's contents (plus the added rows)
        \param[out] report what was done (when not failing to load), e.g. "created ... (625 rows)"
        \param[out] error why it failed
    **/
    CommentFileStatus UpdateCommentFile( const QString& path, const QVector<TileRecord>& tiles, TileComments& comments, QString& report, QString& error );

    //! Checks that a tile list belongs to the workspace of this comment file
    /** Every CSV of a workspace must list the same tiles: as many valid tiles as the comment file
        has rows, with the same ids. A missing comment file is fine (the first CSV creates it).
        \param[out] error why not (counts, and the first ids missing on either side), or why the
                   comment file can't be read
        \return true if the file is missing or matches
    **/
    bool CheckTilesMatchCommentFile( const QString& commentPath, const QVector<TileRecord>& tiles, QString& error );
}
