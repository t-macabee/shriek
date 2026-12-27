#include "ui/PlaylistTracksModel.h"

#include <QColor>
#include <QFont>
#include <QMimeData>
#include <QSize>

namespace {

const QString kMimeType = QStringLiteral("application/x-shriek-playlist-row");

QString formatDuration(int seconds)
{
    if (seconds < 0)
        seconds = 0;
    const int hours = seconds / 3600;
    const int minutes = (seconds % 3600) / 60;
    const int secs = seconds % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes)
        .arg(secs, 2, 10, QLatin1Char('0'));
}

}

PlaylistTracksModel::PlaylistTracksModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int PlaylistTracksModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_tracks.size();
}

QVariant PlaylistTracksModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_tracks.size())
        return QVariant();

    const Track &track = m_tracks.at(index.row());
    switch (role) {
    case Qt::DisplayRole: {
        const QString artist = !track.albumArtist.isEmpty() ? track.albumArtist : track.artist;
        const QString title = !track.title.isEmpty() ? track.title : track.fileName;
        const QString label = artist.isEmpty() ? title : (artist + QStringLiteral(" - ") + title);
        return QStringLiteral("%1. %2  (%3)")
            .arg(index.row() + 1)
            .arg(label, formatDuration(track.durationSec));
    }
    case Qt::FontRole: {
        QFont font;
        font.setBold(track.id == m_playingTrackId);
        return font;
    }
    case Qt::ForegroundRole:
        return QColor(track.id == m_playingTrackId ? QStringLiteral("#f2f2f2")
                                                   : QStringLiteral("#e2e2e2"));
    case Qt::SizeHintRole:
        return QSize(0, 30);
    default:
        return QVariant();
    }
}

Qt::ItemFlags PlaylistTracksModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::ItemIsDropEnabled;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled;
}

Qt::DropActions PlaylistTracksModel::supportedDropActions() const
{
    return Qt::MoveAction;
}

QStringList PlaylistTracksModel::mimeTypes() const
{
    return {kMimeType};
}

QMimeData *PlaylistTracksModel::mimeData(const QModelIndexList &indexes) const
{
    if (indexes.isEmpty() || !indexes.first().isValid())
        return nullptr;
    auto *mime = new QMimeData();
    mime->setData(kMimeType, QByteArray::number(indexes.first().row()));
    return mime;
}

bool PlaylistTracksModel::canDropMimeData(const QMimeData *data, Qt::DropAction action,
                                          int row, int column, const QModelIndex &parent) const
{
    Q_UNUSED(row);
    Q_UNUSED(column);
    Q_UNUSED(parent);
    return action == Qt::MoveAction && data && data->hasFormat(kMimeType);
}

bool PlaylistTracksModel::dropMimeData(const QMimeData *data, Qt::DropAction action,
                                       int row, int column, const QModelIndex &parent)
{
    Q_UNUSED(column);
    if (action != Qt::MoveAction || !data || !data->hasFormat(kMimeType))
        return false;

    bool ok = false;
    const int sourceRow = data->data(kMimeType).toInt(&ok);
    if (!ok || sourceRow < 0 || sourceRow >= m_tracks.size())
        return false;

    int targetRow = m_tracks.size();
    if (row != -1)
        targetRow = row;
    else if (parent.isValid())
        targetRow = parent.row();

    if (targetRow == sourceRow || targetRow == sourceRow + 1)
        return false;

    targetRow = qBound(0, targetRow, m_tracks.size());
    const int destIndex = (targetRow > sourceRow) ? targetRow - 1 : targetRow;

    beginResetModel();
    Track moved = m_tracks.takeAt(sourceRow);
    m_tracks.insert(destIndex, moved);
    endResetModel();
    emit orderChanged(trackIds());
    return true;
}

void PlaylistTracksModel::setTracks(const QVector<Track> &tracks)
{
    beginResetModel();
    m_tracks = tracks;
    endResetModel();
}

void PlaylistTracksModel::setPlayingTrackId(qint64 trackId)
{
    if (m_playingTrackId == trackId)
        return;
    m_playingTrackId = trackId;
    if (!m_tracks.isEmpty()) {
        emit dataChanged(index(0), index(m_tracks.size() - 1), {Qt::FontRole, Qt::ForegroundRole});
    }
}

void PlaylistTracksModel::updateTrackRating(qint64 trackId, int rating)
{
    bool changed = false;
    for (int i = 0; i < m_tracks.size(); ++i) {
        if (m_tracks.at(i).id == trackId) {
            m_tracks[i].rating = rating;
            changed = true;
        }
    }
    if (changed)
        emit dataChanged(index(0), index(m_tracks.size() - 1));
}

void PlaylistTracksModel::removeRowAt(int row)
{
    if (row < 0 || row >= m_tracks.size())
        return;
    beginResetModel();
    m_tracks.removeAt(row);
    endResetModel();
}

QVector<qint64> PlaylistTracksModel::trackIds() const
{
    QVector<qint64> ids;
    ids.reserve(m_tracks.size());
    for (const Track &track : m_tracks)
        ids.append(track.id);
    return ids;
}

LibraryStats PlaylistTracksModel::stats() const
{
    LibraryStats result;
    for (const Track &track : m_tracks) {
        ++result.trackCount;
        result.totalDurationSec += track.durationSec;
        result.totalSizeBytes += track.fileSize;
    }
    return result;
}
