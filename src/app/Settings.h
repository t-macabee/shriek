#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <array>

#include "audio/PlaybackQueue.h"

class Settings final
{
public:
    QStringList libraryFolders() const;
    void setLibraryFolders(const QStringList &folders);
    bool addLibraryFolder(const QString &folder);
    bool removeLibraryFolder(const QString &folder);

    int volume() const;
    void setVolume(int volume);

    bool isMuted() const;
    void setMuted(bool muted);

    bool isShuffle() const;
    void setShuffle(bool enabled);

    bool isRepeat() const;
    void setRepeat(bool enabled);
    PlaybackQueue::RepeatMode repeatMode() const;
    void setRepeatMode(PlaybackQueue::RepeatMode mode);

    bool isEqualizerEnabled() const;
    void setEqualizerEnabled(bool enabled);

    double equalizerPreampDb() const;
    void setEqualizerPreampDb(double db);

    std::array<double, 10> equalizerGainsDb() const;
    void setEqualizerGainsDb(const std::array<double, 10> &gainsDb);

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);

    int sidebarWidth() const;
    void setSidebarWidth(int width);

    QString searchScope() const;
    void setSearchScope(const QString &scope);

    QByteArray sidebarSelectionState() const;
    void setSidebarSelectionState(const QByteArray &state);
};
