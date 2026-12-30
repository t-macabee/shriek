#include "ui/PlaylistTracksModel.h"

#include <QColor>
#include <QFont>
#include <QMimeData>
#include <QSize>

namespace {

const QString kMimeType = QStringLiteral("application/x-shriek-playlist-row");

const QFont &trackFont(bool playing)
{
    static const QFont normalFont = []() {
        QFont font;
        font.setFamilies({QStringLiteral("Inter"), QStringLiteral("Noto Sans"), QStringLiteral("Sans Serif")});
        font.setPointSizeF(9.5);
        font.setWeight(QFont::Normal);
        return font;
    }();
    static const QFont playingFont = []() {
        QFont font = normalFont;
        font.setWeight(QFont::DemiBold);
        return font;
    }();
    return playing ? playingFont : normalFont;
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
        const QString artist = !track.artist.isEmpty() ? track.artist : track.albumArtist;
        const QString title = !track.title.isEmpty() ? track.title : track.fileName;
        const QString label = artist.isEmpty() ? title : (artist + QStringLiteral("  \u2014  ") + title);
        return QStringLiteral("%1   %2   \u00b7   %3")
            .arg(index.row() + 1, 2, 10, QLatin1Char('0'))
            .arg(label, formatDuration(track.durationSec));
    }
    case Qt::FontRole:
        return trackFont(isPlayingRow(index.row()));
    case Qt::ForegroundRole:
        return QColor(isPlayingRow(index.row()) ? QStringLiteral("#e06c4e")
                                                : QStringLiteral("#dce0e8"));
    case Qt::SizeHintRole:
        return QSize(0, 36);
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
    if (!beginMoveRows(QModelIndex(), sourceRow, sourceRow, QModelIndex(), targetRow))
        return false;

    // Rows are moved in-place here; removeRows() is intentionally not implemented,
    // so Qt's InternalMove cleanup cannot delete the moved row again.
    const int destIndex = (targetRow > sourceRow) ? targetRow - 1 : targetRow;
    Track moved = m_tracks.takeAt(sourceRow);
    m_tracks.insert(destIndex, moved);
    endMoveRows();
    emit orderChanged(trackIds());
    return true;
}

void PlaylistTracksModel::setTracks(const QVector<Track> &tracks)
{
    beginResetModel();
    m_tracks = tracks;
    endResetModel();
}

void PlaylistTracksModel::setPlayingTrackId(qint64 trackId, int occurrence)
{
    if (m_playingTrackId == trackId && m_playingOccurrence == occurrence)
        return;
    m_playingTrackId = trackId;
    m_playingOccurrence = occurrence;
    if (!m_tracks.isEmpty()) {
        emit dataChanged(index(0), index(m_tracks.size() - 1), {Qt::FontRole, Qt::ForegroundRole});
    }
}

bool PlaylistTracksModel::isPlayingRow(int row) const
{
    if (row < 0 || row >= m_tracks.size())
        return false;
    const qint64 trackId = m_tracks.at(row).id;
    if (trackId != m_playingTrackId)
        return false;
    int occurrence = 0;
    int total = 0;
    for (int i = 0; i < m_tracks.size(); ++i) {
        if (m_tracks.at(i).id != trackId)
            continue;
        if (i < row)
            ++occurrence;
        ++total;
    }
    return total == 1 || occurrence == m_playingOccurrence;
}

void PlaylistTracksModel::removeRowAt(int row)
{
    if (row < 0 || row >= m_tracks.size())
        return;
    beginRemoveRows(QModelIndex(), row, row);
    m_tracks.removeAt(row);
    endRemoveRows();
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
