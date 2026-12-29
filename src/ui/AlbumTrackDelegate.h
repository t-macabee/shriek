#pragma once

#include <QStyledItemDelegate>

#include <optional>

#include "library/Track.h"

class CoverCache;
class TrackListModel;

class AlbumTrackDelegate final : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit AlbumTrackDelegate(TrackListModel *model, CoverCache *covers, QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    bool editorEvent(QEvent *event, QAbstractItemModel *model,
                     const QStyleOptionViewItem &option, const QModelIndex &index) override;

    void setPlayingTrackId(qint64 trackId, int occurrence = 0);
    qint64 playingTrackId() const { return m_playingTrackId; }
    int playingTrackOccurrence() const { return m_playingOccurrence; }
    void clearHover();
    std::optional<Track> trackAtPoint(const QRect &optionRect,
                                      const QModelIndex &index,
                                      const QPoint &pos) const;
    QRect trackRowVisualRect(const QRect &itemRect, int trackIndex) const;

signals:
    void trackActivated(const QString &filePath, qint64 trackId, int occurrence);

private:
    TrackListModel *m_model = nullptr;
    CoverCache *m_covers = nullptr;
    qint64 m_playingTrackId = -1;
    int m_playingOccurrence = 0;
    qint64 m_selectedTrackId = -1;
    int m_selectedTrackOccurrence = 0;
    qint64 m_hoveredTrackId = -1;
    int m_hoveredTrackOccurrence = -1;
};
