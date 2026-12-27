#include "app/Settings.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

namespace {

const QString kLibraryFoldersKey = QStringLiteral("library/folders");

}

QStringList Settings::libraryFolders() const
{
    QSettings settings;
    return settings.value(kLibraryFoldersKey).toStringList();
}

void Settings::setLibraryFolders(const QStringList &folders)
{
    QSettings settings;
    settings.setValue(kLibraryFoldersKey, folders);
}

bool Settings::addLibraryFolder(const QString &folder)
{
    const QString normalized = QDir::cleanPath(folder);
    if (normalized.isEmpty() || !QFileInfo(normalized).isDir())
        return false;

    QStringList folders = libraryFolders();
    if (folders.contains(normalized))
        return false;

    folders.append(normalized);
    setLibraryFolders(folders);
    return true;
}
