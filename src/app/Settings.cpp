#include "app/Settings.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QVariantList>

#include <algorithm>

namespace {

const QString kLibraryFoldersKey = QStringLiteral("library/folders");
const QString kVolumeKey = QStringLiteral("audio/volume");
const QString kMutedKey = QStringLiteral("audio/muted");
const QString kShuffleKey = QStringLiteral("playback/shuffle");
const QString kRepeatKey = QStringLiteral("playback/repeat");
const QString kEqualizerEnabledKey = QStringLiteral("audio/eq_enabled");
const QString kEqualizerPreampKey = QStringLiteral("audio/eq_preamp");
const QString kEqualizerBandsKey = QStringLiteral("audio/eq_bands");
const QString kWindowGeometryKey = QStringLiteral("window/geometry");
const QString kSidebarWidthKey = QStringLiteral("window/sidebar_width");
const QString kSearchScopeKey = QStringLiteral("search/scope");
const QString kSidebarSelectionKey = QStringLiteral("sidebar/selection");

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
    for (const QString &entry : folders) {
        if (QDir::cleanPath(entry) == normalized)
            return false;
    }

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

bool Settings::isEqualizerEnabled() const
{
    QSettings settings;
    return settings.value(kEqualizerEnabledKey, false).toBool();
}

void Settings::setEqualizerEnabled(bool enabled)
{
    QSettings settings;
    settings.setValue(kEqualizerEnabledKey, enabled);
}

double Settings::equalizerPreampDb() const
{
    QSettings settings;
    return std::clamp(settings.value(kEqualizerPreampKey, 0.0).toDouble(), -12.0, 12.0);
}

void Settings::setEqualizerPreampDb(double db)
{
    QSettings settings;
    settings.setValue(kEqualizerPreampKey, std::clamp(db, -12.0, 12.0));
}

std::array<double, 10> Settings::equalizerGainsDb() const
{
    QSettings settings;
    const QVariantList stored = settings.value(kEqualizerBandsKey).toList();
    std::array<double, 10> gains{};
    for (int i = 0; i < 10; ++i) {
        const double gain = i < stored.size() ? stored.at(i).toDouble() : 0.0;
        gains[static_cast<size_t>(i)] = std::clamp(gain, -12.0, 12.0);
    }
    return gains;
}

void Settings::setEqualizerGainsDb(const std::array<double, 10> &gainsDb)
{
    QVariantList stored;
    stored.reserve(10);
    for (const double gain : gainsDb)
        stored.append(std::clamp(gain, -12.0, 12.0));

    QSettings settings;
    settings.setValue(kEqualizerBandsKey, stored);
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

int Settings::sidebarWidth() const
{
    QSettings settings;
    return std::clamp(settings.value(kSidebarWidthKey, 230).toInt(), 160, 1200);
}

void Settings::setSidebarWidth(int width)
{
    QSettings settings;
    settings.setValue(kSidebarWidthKey, std::clamp(width, 160, 1200));
}

QString Settings::searchScope() const
{
    QSettings settings;
    return settings.value(kSearchScopeKey, QStringLiteral("All")).toString();
}

void Settings::setSearchScope(const QString &scope)
{
    QSettings settings;
    settings.setValue(kSearchScopeKey, scope);
}

QByteArray Settings::sidebarSelectionState() const
{
    QSettings settings;
    return settings.value(kSidebarSelectionKey).toByteArray();
}

void Settings::setSidebarSelectionState(const QByteArray &state)
{
    QSettings settings;
    settings.setValue(kSidebarSelectionKey, state);
}
