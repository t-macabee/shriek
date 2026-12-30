#pragma once

#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtGlobal>

#include <optional>

struct Track
{
    qint64 id = 0;
    QString path;
    QString dirPath;
    QString fileName;
    qint64 fileSize = 0;
    qint64 mtimeSec = 0;
    QString title;
    QString artist;
    QString albumArtist;
    QString album;
    QString genre;
    std::optional<int> trackNo;
    std::optional<int> discNo;
    std::optional<int> year;
    int durationSec = 0;
    qint64 addedAt = 0;
};

struct LibraryStats
{
    qint64 trackCount = 0;
    qint64 totalDurationSec = 0;
    qint64 totalSizeBytes = 0;
};

struct ScanSummary
{
    int added = 0;
    int updated = 0;
    int unchanged = 0;
    int removed = 0;
    int errors = 0;
    bool canceled = false;
};

struct AlbumGroup
{
    QString key;
    QString displayArtist;
    QString album;
    std::optional<int> year;
    QString dirPath;
    QString sampleTrackPath;
    QStringList trackPaths;
    QVector<Track> tracks;
};

struct Playlist
{
    qint64 id = 0;
    QString name;
    int sortOrder = 0;
    qint64 createdAt = 0;
};

inline QString formatDuration(qint64 seconds, bool forceHours = false)
{
    if (seconds < 0)
        seconds = 0;
    const qint64 hours = seconds / 3600;
    const qint64 minutes = (seconds % 3600) / 60;
    const qint64 secs = seconds % 60;
    if (forceHours || hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes)
        .arg(secs, 2, 10, QLatin1Char('0'));
}

inline QString effectiveArtist(const Track &track)
{
    const QString artist = !track.albumArtist.isEmpty() ? track.albumArtist : track.artist;
    return artist.isEmpty() ? QStringLiteral("Unknown Artist") : artist;
}

inline QString effectiveAlbum(const Track &track)
{
    return track.album.isEmpty() ? QStringLiteral("Unknown Album") : track.album;
}

inline QString albumKeyForTrack(const Track &track)
{
    const QString displayArtist = !track.albumArtist.isEmpty() ? track.albumArtist : track.artist;
    if (!track.album.isEmpty())
        return displayArtist.toLower() + QLatin1Char('\n') + track.album.toLower();
    return displayArtist.toLower() + QStringLiteral("\n\n") + track.dirPath;
}

inline QStringList trackGenreList(const Track &track)
{
    const QString raw = track.genre.trimmed();
    if (raw.isEmpty())
        return {QStringLiteral("Unknown Genre")};

    QStringList genres;
    const QStringList parts = raw.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString trimmed = part.trimmed();
        if (!trimmed.isEmpty() && !genres.contains(trimmed, Qt::CaseInsensitive))
            genres.append(trimmed);
    }
    if (genres.isEmpty())
        genres.append(raw);
    return genres;
}

Q_DECLARE_METATYPE(ScanSummary)
