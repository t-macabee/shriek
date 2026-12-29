#include "ui/TrackListModel.h"

#include <QHash>

TrackListModel::TrackListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int TrackListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_albums.size();
}

QVariant TrackListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || role != Qt::DisplayRole)
        return QVariant();
    const AlbumGroup *album = albumAt(index.row());
    if (!album)
        return QVariant();
    if (!album->displayArtist.isEmpty() && !album->album.isEmpty())
        return album->displayArtist + QStringLiteral(" - ") + album->album;
    if (!album->album.isEmpty())
        return album->album;
    if (!album->displayArtist.isEmpty())
        return album->displayArtist;
    return QStringLiteral("Unknown Album");
}

void TrackListModel::setTracks(const QVector<Track> &tracks)
{
    beginResetModel();

    m_albums.clear();

    QHash<QString, int> rowByKey;
    QVector<QHash<int, int>> yearCounts;
    for (const Track &track : tracks) {
        const QString displayArtist = !track.albumArtist.isEmpty() ? track.albumArtist : track.artist;
        const QString albumName = track.album;
        const QString key = !albumName.isEmpty()
            ? displayArtist.toLower() + QLatin1Char('\n') + albumName.toLower()
            : displayArtist.toLower() + QStringLiteral("\n\n") + track.dirPath;

        int row = rowByKey.value(key, -1);
        if (row < 0) {
            row = m_albums.size();
            rowByKey.insert(key, row);
            AlbumGroup album;
            album.key = key;
            album.displayArtist = displayArtist;
            album.album = albumName;
            album.dirPath = track.dirPath;
            album.sampleTrackPath = track.path;
            m_albums.append(album);
            yearCounts.append(QHash<int, int>());
        }
        AlbumGroup &album = m_albums[row];
        if (track.year && *track.year > 0) {
            const int count = ++yearCounts[row][*track.year];
            if (!album.year || count > yearCounts[row].value(*album.year, 0))
                album.year = track.year;
        }
        album.trackPaths.append(track.path);
        album.tracks.append(track);
    }

    endResetModel();
}

const AlbumGroup *TrackListModel::albumAt(int row) const
{
    if (row < 0 || row >= m_albums.size())
        return nullptr;
    return &m_albums.at(row);
}

void TrackListModel::updateTrackRating(qint64 trackId, int rating)
{
    for (int row = 0; row < m_albums.size(); ++row) {
        bool changed = false;
        for (Track &track : m_albums[row].tracks) {
            if (track.id == trackId && track.rating != rating) {
                track.rating = rating;
                changed = true;
            }
        }
        if (changed) {
            const QModelIndex modelIndex = index(row);
            emit dataChanged(modelIndex, modelIndex);
        }
    }
}

QVector<Track> TrackListModel::flattenedTracks() const
{
    QVector<Track> tracks;
    for (const AlbumGroup &album : m_albums)
        tracks += album.tracks;
    return tracks;
}

LibraryStats TrackListModel::stats() const
{
    LibraryStats result;
    for (const AlbumGroup &album : m_albums) {
        for (const Track &track : album.tracks) {
            ++result.trackCount;
            result.totalDurationSec += track.durationSec;
            result.totalSizeBytes += track.fileSize;
        }
    }
    return result;
}
