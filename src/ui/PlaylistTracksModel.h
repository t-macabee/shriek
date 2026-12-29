#pragma once

#include <QAbstractListModel>
#include <QVector>

#include "library/Track.h"

class PlaylistTracksModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    explicit PlaylistTracksModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    Qt::DropActions supportedDropActions() const override;
    QStringList mimeTypes() const override;
    QMimeData *mimeData(const QModelIndexList &indexes) const override;
    bool canDropMimeData(const QMimeData *data, Qt::DropAction action,
                         int row, int column, const QModelIndex &parent) const override;
    bool dropMimeData(const QMimeData *data, Qt::DropAction action,
                      int row, int column, const QModelIndex &parent) override;

    void setTracks(const QVector<Track> &tracks);
    const QVector<Track> &tracks() const { return m_tracks; }
    void setPlayingTrackId(qint64 trackId, int occurrence = 0);
    void updateTrackRating(qint64 trackId, int rating);
    void removeRowAt(int row);
    QVector<qint64> trackIds() const;
    LibraryStats stats() const;

signals:
    void orderChanged(const QVector<qint64> &trackIds);

private:
    bool isPlayingRow(int row) const;

    QVector<Track> m_tracks;
    qint64 m_playingTrackId = -1;
    int m_playingOccurrence = 0;
};
