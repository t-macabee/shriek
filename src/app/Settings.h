#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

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

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);
};
