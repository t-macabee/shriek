#include "ui/AlbumTrackDelegate.h"

#include <QAbstractItemView>
#include <QEvent>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPolygonF>

#include <algorithm>
#include <cmath>

#include "library/CoverCache.h"
#include "library/Track.h"
#include "ui/TrackListModel.h"

namespace {

constexpr int kOuterPadX = 18;
constexpr int kTopPadding = 12;
constexpr int kHeaderHeight = 26;
constexpr int kHeaderGap = 8;
constexpr int kCoverSize = 120;
constexpr int kCoverGap = 20;
constexpr int kTrackHeight = 24;
constexpr int kBottomPadding = 14;
constexpr int kTrackNoWidth = 28;
constexpr int kRatingWidth = 84;
constexpr int kDurationWidth = 50;
constexpr int kStarSize = 12;
constexpr int kStarGap = 4;
constexpr int kStarMarginX = 4;

int bodyHeight(const AlbumGroup &album)
{
    return std::max(kCoverSize, static_cast<int>(album.tracks.size()) * kTrackHeight);
}

int itemHeight(const AlbumGroup &album)
{
    return kTopPadding + kHeaderHeight + kHeaderGap + bodyHeight(album) + kBottomPadding;
}

QRect coverRect(const QRect &optionRect)
{
    return QRect(
        optionRect.left() + kOuterPadX,
        optionRect.top() + kTopPadding + kHeaderHeight + kHeaderGap,
        kCoverSize,
        kCoverSize);
}

QRect trackRowRect(const QRect &optionRect, int trackIndex)
{
    const int x = optionRect.left() + kOuterPadX + kCoverSize + kCoverGap;
    const int y = optionRect.top() + kTopPadding + kHeaderHeight + kHeaderGap + trackIndex * kTrackHeight;
    const int width = optionRect.right() - kOuterPadX - x + 1;
    return QRect(x, y, width, kTrackHeight);
}

QRect trackNoRect(const QRect &rowRect)
{
    return QRect(rowRect.left(), rowRect.top(), kTrackNoWidth - 8, rowRect.height());
}

QRect durationRect(const QRect &rowRect)
{
    return QRect(rowRect.right() - kDurationWidth + 1, rowRect.top(), kDurationWidth, rowRect.height());
}

QRect ratingRect(const QRect &rowRect)
{
    return QRect(durationRect(rowRect).left() - kRatingWidth, rowRect.top(), kRatingWidth, rowRect.height());
}

QRect titleRect(const QRect &rowRect)
{
    const int left = rowRect.left() + kTrackNoWidth;
    const int right = ratingRect(rowRect).left() - 8;
    return QRect(left, rowRect.top(), std::max(0, right - left), rowRect.height());
}

QRect starSlotRect(const QRect &rowRect, int starIndex)
{
    const QRect rating = ratingRect(rowRect);
    const int x = rating.left() + kStarMarginX + starIndex * (kStarSize + kStarGap);
    const int y = rowRect.top() + (kTrackHeight - kStarSize) / 2;
    return QRect(x, y, kStarSize, kStarSize);
}

bool trackIndexAtPoint(const QRect &optionRect, const AlbumGroup &album, const QPoint &pos, int *trackIndex)
{
    for (int i = 0; i < album.tracks.size(); ++i) {
        const QRect row = trackRowRect(optionRect, i);
        if (row.contains(pos)) {
            if (trackIndex)
                *trackIndex = i;
            return true;
        }
    }
    return false;
}

QPolygonF starPolygon(const QPointF &center, qreal outerRadius)
{
    QPolygonF polygon;
    const qreal innerRadius = outerRadius * 0.45;
    const qreal pi = 3.14159265358979323846;
    for (int i = 0; i < 10; ++i) {
        const qreal radius = (i % 2 == 0) ? outerRadius : innerRadius;
        const qreal angle = -pi / 2.0 + i * pi / 5.0;
        polygon << QPointF(center.x() + std::cos(angle) * radius,
                           center.y() + std::sin(angle) * radius);
    }
    return polygon;
}

QString formatTrackDuration(int seconds)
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

QString albumHeaderText(const AlbumGroup &album)
{
    if (!album.displayArtist.isEmpty() && !album.album.isEmpty())
        return album.displayArtist + QStringLiteral(" - ") + album.album;
    if (!album.album.isEmpty())
        return album.album;
    if (!album.displayArtist.isEmpty())
        return album.displayArtist;
    return QStringLiteral("Unknown Album");
}

void repaintView(const QStyleOptionViewItem &option)
{
    QWidget *widget = const_cast<QWidget *>(option.widget);
    if (!widget)
        return;
    if (auto *view = qobject_cast<QAbstractItemView *>(widget))
        view->viewport()->update();
    else
        widget->update();
}

}

AlbumTrackDelegate::AlbumTrackDelegate(TrackListModel *model, CoverCache *covers, QObject *parent)
    : QStyledItemDelegate(parent)
    , m_model(model)
    , m_covers(covers)
{
}

void AlbumTrackDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const AlbumGroup *album = m_model ? m_model->albumAt(index.row()) : nullptr;
    if (!album)
        return;

    painter->save();
    painter->fillRect(option.rect, QColor(QStringLiteral("#2c2c2c")));
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRect headerRect(
        option.rect.left() + kOuterPadX,
        option.rect.top() + kTopPadding,
        std::max(0, option.rect.width() - 2 * kOuterPadX),
        kHeaderHeight);

    QFont headerFont = option.font;
    if (headerFont.pointSizeF() > 0.0)
        headerFont.setPointSizeF(headerFont.pointSizeF() + 1.5);
    else
        headerFont.setPixelSize(14);

    const int yearWidth = album->year ? 64 : 0;
    const QRect headerTextRect = headerRect.adjusted(0, 0, -yearWidth, 0);
    const QFontMetrics headerMetrics(headerFont);
    painter->setFont(headerFont);
    painter->setPen(QColor(QStringLiteral("#e2e2e2")));
    painter->drawText(
        headerTextRect,
        Qt::AlignLeft | Qt::AlignVCenter,
        headerMetrics.elidedText(albumHeaderText(*album), Qt::ElideRight, headerTextRect.width()));

    if (album->year) {
        painter->setPen(QColor(QStringLiteral("#9a9a9a")));
        const QRect yearRect(headerRect.right() - yearWidth + 1, headerRect.top(), yearWidth, headerRect.height());
        painter->drawText(yearRect, Qt::AlignRight | Qt::AlignVCenter, QString::number(*album->year));
    }

    const int hairlineY = option.rect.top() + kTopPadding + kHeaderHeight - 2;
    painter->setPen(QColor(QStringLiteral("#3d3d3d")));
    painter->drawLine(option.rect.left() + kOuterPadX, hairlineY, option.rect.right() - kOuterPadX, hairlineY);

    const QRect cover = coverRect(option.rect);
    const QPixmap pixmap = m_covers
        ? m_covers->lookupOrRequest(album->dirPath, album->sampleTrackPath)
        : QPixmap();
    if (!pixmap.isNull()) {
        const QPixmap scaled = pixmap.scaled(cover.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        const int dx = cover.left() + (cover.width() - scaled.width()) / 2;
        const int dy = cover.top() + (cover.height() - scaled.height()) / 2;
        painter->drawPixmap(dx, dy, scaled);
    } else {
        painter->fillRect(cover, QColor(QStringLiteral("#383838")));
        QFont noteFont = option.font;
        noteFont.setPixelSize(34);
        painter->setFont(noteFont);
        painter->setPen(QColor(QStringLiteral("#767676")));
        painter->drawText(cover, Qt::AlignCenter, QStringLiteral("\u266a"));
    }
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QColor(pixmap.isNull() ? QStringLiteral("#464646") : QStringLiteral("#444444")));
    painter->drawRect(cover.adjusted(0, 0, -1, -1));

    QFont trackFont = option.font;
    QFont boldTrackFont = trackFont;
    boldTrackFont.setBold(true);

    for (int i = 0; i < album->tracks.size(); ++i) {
        const Track &track = album->tracks.at(i);
        const QRect row = trackRowRect(option.rect, i);

        if (track.id == m_selectedTrackId)
            painter->fillRect(row, QColor(QStringLiteral("#3f3f3f")));
        else if (track.id == m_hoveredTrackId)
            painter->fillRect(row, QColor(QStringLiteral("#343434")));
        else if (track.id == m_playingTrackId)
            painter->fillRect(row, QColor(QStringLiteral("#363636")));

        painter->setFont(trackFont);
        painter->setPen(QColor(QStringLiteral("#9a9a9a")));
        painter->drawText(
            trackNoRect(row),
            Qt::AlignRight | Qt::AlignVCenter,
            track.trackNo ? QString::number(*track.trackNo) : QString());

        const bool isPlaying = track.id == m_playingTrackId;
        const QFont titleFont = isPlaying ? boldTrackFont : trackFont;
        painter->setFont(titleFont);
        painter->setPen(QColor(isPlaying ? QStringLiteral("#f2f2f2") : QStringLiteral("#e2e2e2")));
        const QString rawTitle = track.title.isEmpty() ? track.fileName : track.title;
        const QFontMetrics titleMetrics(titleFont);
        const QRect title = titleRect(row);
        painter->drawText(
            title,
            Qt::AlignLeft | Qt::AlignVCenter,
            titleMetrics.elidedText(rawTitle, Qt::ElideRight, title.width()));

        for (int star = 0; star < 5; ++star) {
            const QRect slot = starSlotRect(row, star);
            const QPointF center(slot.center().x() + 0.5, slot.center().y() + 0.5);
            if (star < track.rating) {
                painter->setPen(Qt::NoPen);
                painter->setBrush(QColor(QStringLiteral("#d0d0d0")));
                painter->drawPolygon(starPolygon(center, kStarSize / 2.0));
            } else {
                painter->setPen(Qt::NoPen);
                painter->setBrush(QColor(QStringLiteral("#5c5c5c")));
                painter->drawEllipse(center, 1.7, 1.7);
            }
        }

        painter->setFont(trackFont);
        painter->setPen(QColor(QStringLiteral("#9a9a9a")));
        painter->drawText(
            durationRect(row),
            Qt::AlignRight | Qt::AlignVCenter,
            formatTrackDuration(track.durationSec));
    }

    painter->restore();
}

QSize AlbumTrackDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const AlbumGroup *album = m_model ? m_model->albumAt(index.row()) : nullptr;
    if (!album)
        return QStyledItemDelegate::sizeHint(option, index);
    const int width = option.rect.width() > 0 ? option.rect.width() : 500;
    return QSize(width, itemHeight(*album));
}

bool AlbumTrackDelegate::editorEvent(QEvent *event, QAbstractItemModel *model,
                                     const QStyleOptionViewItem &option, const QModelIndex &index)
{
    if (!event || !m_model || !index.isValid())
        return false;
    const AlbumGroup *album = m_model->albumAt(index.row());
    if (!album)
        return false;

    const QEvent::Type type = event->type();

    if (type == QEvent::MouseMove) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        const QPoint pos = mouse->position().toPoint();
        int trackIndex = -1;
        qint64 hoveredId = -1;
        if (trackIndexAtPoint(option.rect, *album, pos, &trackIndex))
            hoveredId = album->tracks.at(trackIndex).id;
        if (hoveredId != m_hoveredTrackId) {
            m_hoveredTrackId = hoveredId;
            repaintView(option);
        }
        return false;
    }

    if (type == QEvent::MouseButtonPress) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() != Qt::LeftButton)
            return false;
        const QPoint pos = mouse->position().toPoint();
        int trackIndex = -1;
        if (!trackIndexAtPoint(option.rect, *album, pos, &trackIndex))
            return false;
        const Track &track = album->tracks.at(trackIndex);
        const QRect row = trackRowRect(option.rect, trackIndex);
        if (ratingRect(row).contains(pos))
            return true;
        if (row.contains(pos)) {
            m_selectedTrackId = track.id;
            repaintView(option);
            return true;
        }
        return false;
    }

    if (type == QEvent::MouseButtonRelease) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() != Qt::LeftButton)
            return false;
        const QPoint pos = mouse->position().toPoint();
        int trackIndex = -1;
        if (!trackIndexAtPoint(option.rect, *album, pos, &trackIndex))
            return false;
        const Track &track = album->tracks.at(trackIndex);
        const QRect row = trackRowRect(option.rect, trackIndex);
        const QRect rating = ratingRect(row);
        if (!rating.contains(pos))
            return false;
        const int offset = pos.x() - (rating.left() + kStarMarginX);
        const int star = std::clamp(offset / (kStarSize + kStarGap) + 1, 1, 5);
        const int newRating = (star == track.rating) ? 0 : star;
        emit ratingChanged(track.id, newRating);
        return true;
    }

    if (type == QEvent::MouseButtonDblClick) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() != Qt::LeftButton)
            return false;
        const QPoint pos = mouse->position().toPoint();
        int trackIndex = -1;
        if (!trackIndexAtPoint(option.rect, *album, pos, &trackIndex))
            return false;
        const Track &track = album->tracks.at(trackIndex);
        const QRect row = trackRowRect(option.rect, trackIndex);
        if (ratingRect(row).contains(pos))
            return true;
        if (row.contains(pos)) {
            emit trackActivated(track.path, track.id);
            return true;
        }
        return false;
    }

    return false;
}

void AlbumTrackDelegate::setPlayingTrackId(qint64 trackId)
{
    m_playingTrackId = trackId;
}

void AlbumTrackDelegate::clearHover()
{
    m_hoveredTrackId = -1;
}

std::optional<Track> AlbumTrackDelegate::trackAtPoint(const QRect &optionRect,
                                                      const QModelIndex &index,
                                                      const QPoint &pos) const
{
    if (!m_model || !index.isValid())
        return std::nullopt;
    const AlbumGroup *album = m_model->albumAt(index.row());
    if (!album)
        return std::nullopt;
    int trackIndex = -1;
    if (!trackIndexAtPoint(optionRect, *album, pos, &trackIndex))
        return std::nullopt;
    if (trackIndex < 0 || trackIndex >= album->tracks.size())
        return std::nullopt;
    return album->tracks.at(trackIndex);
}
