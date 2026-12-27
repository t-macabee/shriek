#pragma once

#include <QMetaType>
#include <QString>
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
    int rating = 0;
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
    QVector<Track> tracks;
};

struct Playlist
{
    qint64 id = 0;
    QString name;
    int sortOrder = 0;
    qint64 createdAt = 0;
};

Q_DECLARE_METATYPE(ScanSummary)
