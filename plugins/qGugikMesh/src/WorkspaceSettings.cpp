#include "WorkspaceSettings.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>


namespace
{
    const QString SettingsFileName = QString( "workspace.json" );
    const QString ZipDirectoryKey = QString( "zipDirectory" );

    //! Reads the settings file into 'settings' (empty object if the file doesn't exist)
    bool LoadSettings( const QString& path, QJsonObject& settings, QString& error )
    {
        settings = QJsonObject();

        QFile file( path );
        if ( !file.exists() )
        {
            return true;
        }
        if ( !file.open( QIODevice::ReadOnly ) )
        {
            error = QString( "can't open the workspace settings %1" ).arg( QDir::toNativeSeparators( path ) );
            return false;
        }

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson( file.readAll(), &parseError );
        if ( parseError.error != QJsonParseError::NoError )
        {
            error = QString( "can't read the workspace settings %1 (%2 at offset %3)" )
                        .arg( QDir::toNativeSeparators( path ), parseError.errorString() )
                        .arg( parseError.offset );
            return false;
        }
        if ( !document.isObject() )
        {
            error = QString( "the workspace settings %1 are not a JSON object" ).arg( QDir::toNativeSeparators( path ) );
            return false;
        }
        settings = document.object();
        return true;
    }
}

QString gugik::WorkspaceSettingsPath( const QString& workspacePath )
{
    return QDir( workspacePath ).filePath( SettingsFileName );
}

bool gugik::LoadWorkspaceZipDirectory( const QString& workspacePath, QString& zipDirectory, QString& error )
{
    zipDirectory.clear();

    QJsonObject settings;
    if ( !LoadSettings( WorkspaceSettingsPath( workspacePath ), settings, error ) )
    {
        return false;
    }
    zipDirectory = settings.value( ZipDirectoryKey ).toString().trimmed();
    return true;
}

bool gugik::SaveWorkspaceZipDirectory( const QString& workspacePath, const QString& zipDirectory, QString& error )
{
    const QString path = WorkspaceSettingsPath( workspacePath );

    QJsonObject settings;
    if ( !LoadSettings( path, settings, error ) )
    {
        return false;
    }
    if ( zipDirectory.isEmpty() )
    {
        if ( !settings.contains( ZipDirectoryKey ) )
        {
            return true; // nothing to remove (and no file to create)
        }
        settings.remove( ZipDirectoryKey );
    }
    else
    {
        settings.insert( ZipDirectoryKey, QDir::toNativeSeparators( zipDirectory ) );
    }

    // written to a temporary file first: a failure leaves the previous file as it was
    QSaveFile file( path );
    if ( !file.open( QIODevice::WriteOnly ) || file.write( QJsonDocument( settings ).toJson( QJsonDocument::Indented ) ) < 0 || !file.commit() )
    {
        error = QString( "can't write the workspace settings %1" ).arg( QDir::toNativeSeparators( path ) );
        return false;
    }
    return true;
}
