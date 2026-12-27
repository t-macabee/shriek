#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QVector>

#include "library/Track.h"

class TrackListModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    explicit TrackListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    void setTracks(const QVector<Track> &tracks);
    const AlbumGroup *albumAt(int row) const;
    int albumRowForTrackId(qint64 trackId) const;
    void updateTrackRating(qint64 trackId, int rating);

private:
    QVector<AlbumGroup> m_albums;
    QHash<qint64, int> m_albumRowByTrackId;
};
