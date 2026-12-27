#include "app/Settings.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

#include <algorithm>

namespace {

const QString kLibraryFoldersKey = QStringLiteral("library/folders");
const QString kVolumeKey = QStringLiteral("audio/volume");
const QString kMutedKey = QStringLiteral("audio/muted");
const QString kShuffleKey = QStringLiteral("playback/shuffle");
const QString kRepeatKey = QStringLiteral("playback/repeat");
const QString kWindowGeometryKey = QStringLiteral("window/geometry");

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

bool Settings::removeLibraryFolder(const QString &folder)
{
    const QString normalized = QDir::cleanPath(folder);
    QStringList folders = libraryFolders();
    const qsizetype before = folders.size();
    folders.removeIf([&normalized](const QString &entry) {
        return QDir::cleanPath(entry) == normalized;
    });
    if (folders.size() == before)
        return false;

    setLibraryFolders(folders);
    return true;
}

int Settings::volume() const
{
    QSettings settings;
    return std::clamp(settings.value(kVolumeKey, 80).toInt(), 0, 100);
}

void Settings::setVolume(int volume)
{
    QSettings settings;
    settings.setValue(kVolumeKey, std::clamp(volume, 0, 100));
}

bool Settings::isMuted() const
{
    QSettings settings;
    return settings.value(kMutedKey, false).toBool();
}

void Settings::setMuted(bool muted)
{
    QSettings settings;
    settings.setValue(kMutedKey, muted);
}

bool Settings::isShuffle() const
{
    QSettings settings;
    return settings.value(kShuffleKey, false).toBool();
}

void Settings::setShuffle(bool enabled)
{
    QSettings settings;
    settings.setValue(kShuffleKey, enabled);
}

bool Settings::isRepeat() const
{
    QSettings settings;
    return settings.value(kRepeatKey, false).toBool();
}

void Settings::setRepeat(bool enabled)
{
    QSettings settings;
    settings.setValue(kRepeatKey, enabled);
}

QByteArray Settings::windowGeometry() const
{
    QSettings settings;
    return settings.value(kWindowGeometryKey).toByteArray();
}

void Settings::setWindowGeometry(const QByteArray &geometry)
{
    QSettings settings;
    settings.setValue(kWindowGeometryKey, geometry);
}
