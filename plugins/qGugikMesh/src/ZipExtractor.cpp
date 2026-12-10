#include "ZipExtractor.h"

#include <unzip.h> // minizip (zlib contrib)

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <vector>


namespace
{
    // ---- minizip file I/O through QFile ----------------------------------------------------
    // minizip's default I/O takes a char* path (ANSI code page on Windows). Reading through
    // QFile accepts any Unicode path. 'filename' is a pointer to the QString given to unzOpen2_64.

    voidpf ZCALLBACK QFileOpen( voidpf /*opaque*/, const void* filename, int mode )
    {
        if ( filename == nullptr || ( mode & ZLIB_FILEFUNC_MODE_READWRITEFILTER ) != ZLIB_FILEFUNC_MODE_READ )
        {
            return nullptr; // we only read archives
        }

        auto* file = new QFile( *static_cast<const QString*>( filename ) );
        if ( !file->open( QIODevice::ReadOnly ) )
        {
            delete file;
            return nullptr;
        }
        return file;
    }

    uLong ZCALLBACK QFileRead( voidpf /*opaque*/, voidpf stream, void* buffer, uLong size )
    {
        const qint64 read = static_cast<QFile*>( stream )->read( static_cast<char*>( buffer ), static_cast<qint64>( size ) );
        return read > 0 ? static_cast<uLong>( read ) : 0;
    }

    uLong ZCALLBACK QFileWrite( voidpf /*opaque*/, voidpf /*stream*/, const void* /*buffer*/, uLong /*size*/ )
    {
        return 0; // read-only
    }

    ZPOS64_T ZCALLBACK QFileTell( voidpf /*opaque*/, voidpf stream )
    {
        return static_cast<ZPOS64_T>( static_cast<QFile*>( stream )->pos() );
    }

    long ZCALLBACK QFileSeek( voidpf /*opaque*/, voidpf stream, ZPOS64_T offset, int origin )
    {
        auto* file = static_cast<QFile*>( stream );
        qint64 position = 0;
        switch ( origin )
        {
        case ZLIB_FILEFUNC_SEEK_SET:
            position = static_cast<qint64>( offset );
            break;
        case ZLIB_FILEFUNC_SEEK_CUR:
            position = file->pos() + static_cast<qint64>( offset );
            break;
        case ZLIB_FILEFUNC_SEEK_END:
            position = file->size() + static_cast<qint64>( offset );
            break;
        default:
            return -1;
        }
        return file->seek( position ) ? 0 : -1;
    }

    int ZCALLBACK QFileClose( voidpf /*opaque*/, voidpf stream )
    {
        delete static_cast<QFile*>( stream );
        return 0;
    }

    int ZCALLBACK QFileError( voidpf /*opaque*/, voidpf stream )
    {
        return static_cast<QFile*>( stream )->error() != QFileDevice::NoError ? 1 : 0;
    }

    zlib_filefunc64_def QFileFunctions()
    {
        zlib_filefunc64_def functions{};
        functions.zopen64_file = QFileOpen;
        functions.zread_file = QFileRead;
        functions.zwrite_file = QFileWrite;
        functions.ztell64_file = QFileTell;
        functions.zseek64_file = QFileSeek;
        functions.zclose_file = QFileClose;
        functions.zerror_file = QFileError;
        functions.opaque = nullptr;
        return functions;
    }

    // ------------------------------------------------------------------------------------------

    //! Closes the archive when leaving the scope
    struct ZipCloser
    {
        unzFile zip;
        ~ZipCloser() { unzClose( zip ); }
    };

    constexpr uLong Utf8NameFlag = 0x800; //!< general purpose bit 11: name is UTF-8 encoded

    //! Name of the current archive entry, with '/' separators
    bool CurrentEntryName( unzFile zip, unz_file_info64& info, QString& name )
    {
        if ( unzGetCurrentFileInfo64( zip, &info, nullptr, 0, nullptr, 0, nullptr, 0 ) != UNZ_OK )
        {
            return false;
        }
        std::vector<char> buffer( info.size_filename + 1, '\0' );
        if ( unzGetCurrentFileInfo64( zip, &info, buffer.data(), static_cast<uLong>( buffer.size() ), nullptr, 0, nullptr, 0 ) != UNZ_OK )
        {
            return false;
        }

        const QByteArray rawName( buffer.data(), static_cast<int>( info.size_filename ) );
        name = ( info.flag & Utf8NameFlag ) ? QString::fromUtf8( rawName ) : QString::fromLocal8Bit( rawName );
        name = QDir::fromNativeSeparators( name ); // some archivers write '\'
        return true;
    }

    //! Whether an entry name stays inside the destination folder
    bool IsSafeEntryName( const QString& name )
    {
        if ( name.isEmpty() || name.startsWith( '/' ) || name.contains( ':' ) || QDir::isAbsolutePath( name ) )
        {
            return false;
        }
        const QStringList parts = name.split( '/', Qt::SkipEmptyParts );
        return !parts.contains( QString( ".." ) );
    }
}

bool gugik::ExtractZip( const QString& zipPath, const QString& destinationDir, QString& error, const std::atomic<bool>* abortRequested )
{
    const auto aborted = [abortRequested]() { return abortRequested != nullptr && abortRequested->load(); };

    zlib_filefunc64_def functions = QFileFunctions();
    unzFile zip = unzOpen2_64( &zipPath, &functions );
    if ( zip == nullptr )
    {
        error = QString( "can't open ZIP '%1' (missing, unreadable or not a ZIP archive)" ).arg( zipPath );
        return false;
    }
    const ZipCloser closer{ zip };

    const QDir destination( destinationDir );
    std::vector<char> buffer( 1 << 20 ); // 1 MiB

    int result = unzGoToFirstFile( zip );
    while ( result == UNZ_OK )
    {
        if ( aborted() )
        {
            error = QString( "aborted" );
            return false;
        }

        unz_file_info64 info{};
        QString entryName;
        if ( !CurrentEntryName( zip, info, entryName ) )
        {
            error = QString( "can't read an entry name in '%1'" ).arg( zipPath );
            return false;
        }
        if ( !IsSafeEntryName( entryName ) )
        {
            error = QString( "refusing ZIP entry with an unsafe path: '%1'" ).arg( entryName );
            return false;
        }

        const QString targetPath = destination.filePath( QDir::cleanPath( entryName ) );
        if ( entryName.endsWith( '/' ) ) // folder entry
        {
            if ( !QDir().mkpath( targetPath ) )
            {
                error = QString( "can't create folder '%1'" ).arg( targetPath );
                return false;
            }
        }
        else
        {
            if ( !QDir().mkpath( QFileInfo( targetPath ).absolutePath() ) )
            {
                error = QString( "can't create folder for '%1'" ).arg( targetPath );
                return false;
            }

            QFile output( targetPath );
            if ( !output.open( QIODevice::WriteOnly ) )
            {
                error = QString( "can't create '%1': %2" ).arg( targetPath, output.errorString() );
                return false;
            }
            if ( unzOpenCurrentFile( zip ) != UNZ_OK )
            {
                error = QString( "can't read '%1' from the ZIP (encrypted or unsupported compression?)" ).arg( entryName );
                return false;
            }

            int read = 0;
            while ( ( read = unzReadCurrentFile( zip, buffer.data(), static_cast<unsigned>( buffer.size() ) ) ) > 0 )
            {
                if ( output.write( buffer.data(), read ) != read )
                {
                    unzCloseCurrentFile( zip );
                    error = QString( "can't write '%1': %2" ).arg( targetPath, output.errorString() );
                    return false;
                }
                if ( aborted() )
                {
                    unzCloseCurrentFile( zip );
                    error = QString( "aborted" );
                    return false;
                }
            }

            // also checks the CRC of the entry
            const int closeResult = unzCloseCurrentFile( zip );
            if ( read < 0 || closeResult != UNZ_OK )
            {
                error = QString( "'%1' in the ZIP is corrupted (error %2)" ).arg( entryName ).arg( read < 0 ? read : closeResult );
                return false;
            }
        }

        result = unzGoToNextFile( zip );
    }

    if ( result != UNZ_END_OF_LIST_OF_FILE )
    {
        error = QString( "ZIP '%1' is corrupted (error %2)" ).arg( zipPath ).arg( result );
        return false;
    }
    return true;
}
