#include "ui/AlbumTrackDelegate.h"

#include <QAbstractItemView>
#include <QEvent>
#include <QHash>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>

#include <algorithm>
#include <cmath>

#include "library/CoverCache.h"
#include "library/Track.h"
#include "ui/TrackListModel.h"

namespace {

constexpr int kOuterPadX = 28;
constexpr int kTopPadding = 20;
constexpr int kHeaderHeight = 42;
constexpr int kHeaderGap = 14;
constexpr int kCoverSize = 136;
constexpr int kCoverRadius = 8;
constexpr int kCoverGap = 24;
constexpr int kTrackHeight = 28;
constexpr int kBottomPadding = 22;
constexpr int kTrackNoWidth = 36;
constexpr int kRatingWidth = 88;
constexpr int kDurationWidth = 58;
constexpr int kStarSize = 12;
constexpr int kStarGap = 5;
constexpr int kStarMarginX = 4;
constexpr int kMaxContentWidth = 1100;

int bodyHeight(const AlbumGroup &album)
{
    return std::max(kCoverSize, static_cast<int>(album.tracks.size()) * kTrackHeight);
}

int itemHeight(const AlbumGroup &album)
{
    return kTopPadding + kHeaderHeight + kHeaderGap + bodyHeight(album) + kBottomPadding;
}

QRect contentRect(const QRect &optionRect)
{
    const int width = std::min(optionRect.width(), kMaxContentWidth);
    const int left = optionRect.left() + (optionRect.width() - width) / 2;
    return QRect(left, optionRect.top(), width, optionRect.height());
}

QRect coverRect(const QRect &optionRect)
{
    const QRect content = contentRect(optionRect);
    return QRect(
        content.left() + kOuterPadX,
        optionRect.top() + kTopPadding + kHeaderHeight + kHeaderGap,
        kCoverSize,
        kCoverSize);
}

QRect trackRowRect(const QRect &optionRect, int trackIndex)
{
    const QRect content = contentRect(optionRect);
    const int x = content.left() + kOuterPadX + kCoverSize + kCoverGap;
    const int y = optionRect.top() + kTopPadding + kHeaderHeight + kHeaderGap + trackIndex * kTrackHeight;
    const int width = content.right() - kOuterPadX - x + 1;
    return QRect(x, y, width, kTrackHeight);
}

QRect trackNoRect(const QRect &rowRect)
{
    return QRect(rowRect.left() + 8, rowRect.top(), kTrackNoWidth - 12, rowRect.height());
}

QRect durationRect(const QRect &rowRect)
{
    return QRect(rowRect.right() - kDurationWidth - 6, rowRect.top(), kDurationWidth, rowRect.height());
}

QRect ratingRect(const QRect &rowRect)
{
    return QRect(durationRect(rowRect).left() - kRatingWidth, rowRect.top(), kRatingWidth, rowRect.height());
}

QRect titleRect(const QRect &rowRect)
{
    const int left = rowRect.left() + kTrackNoWidth + 6;
    const int right = ratingRect(rowRect).left() - 10;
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
    const qreal innerRadius = outerRadius * 0.44;
    const qreal pi = 3.14159265358979323846;
    for (int i = 0; i < 10; ++i) {
        const qreal radius = (i % 2 == 0) ? outerRadius : innerRadius;
        const qreal angle = -pi / 2.0 + i * pi / 5.0;
        polygon << QPointF(center.x() + std::cos(angle) * radius,
                           center.y() + std::sin(angle) * radius);
    }
    return polygon;
}

QFont makeUiFont(qreal pointSize, QFont::Weight weight, qreal letterSpacing = 0.0)
{
    QFont font;
    font.setFamilies({QStringLiteral("Inter"), QStringLiteral("Noto Sans"), QStringLiteral("Sans Serif")});
    font.setPointSizeF(pointSize);
    font.setWeight(weight);
    if (letterSpacing != 0.0)
        font.setLetterSpacing(QFont::AbsoluteSpacing, letterSpacing);
    return font;
}

QFont makeDisplayFont(qreal pointSize, QFont::Weight weight)
{
    QFont font;
    font.setFamilies({QStringLiteral("Inter Display"), QStringLiteral("Inter"), QStringLiteral("Noto Sans")});
    font.setPointSizeF(pointSize);
    font.setWeight(weight);
    font.setLetterSpacing(QFont::AbsoluteSpacing, -0.2);
    return font;
}

QFont makeMonoFont(qreal pointSize, QFont::Weight weight = QFont::Normal)
{
    QFont font;
    font.setFamilies({QStringLiteral("JetBrains Mono"), QStringLiteral("Liberation Mono"), QStringLiteral("Monospace")});
    font.setPointSizeF(pointSize);
    font.setWeight(weight);
    return font;
}

struct AlbumPaintStyle
{
    QFont metaFont;
    QFont yearFont;
    QFont eyebrowFont;
    QFont albumFont;
    QFont noteFont;
    QFont trackFont;
    QFont playingTrackFont;
    QFont numberFont;
    QFont durationFont;
    QFontMetrics metaMetrics;
    QFontMetrics yearMetrics;
    QFontMetrics eyebrowMetrics;
    QFontMetrics albumMetrics;
    QFontMetrics trackMetrics;
    QFontMetrics playingMetrics;

    QColor background;
    QColor yearPillBorder;
    QColor yearPillBackground;
    QColor yearText;
    QColor countText;
    QColor accent;
    QColor albumTitle;
    QColor hairline;
    QColor coverPlaceholder;
    QColor noteGlyph;
    QColor shadowStrong;
    QColor shadowSoft;
    QColor coverBorderMuted;
    QColor coverBorder;
    QColor playingRow;
    QColor selectedRow;
    QColor hoveredRow;
    QColor numberHovered;
    QColor numberNormal;
    QColor playingTitle;
    QColor activeTitle;
    QColor title;
    QColor starHovered;
    QColor starNormal;
    QColor durationHovered;
    QColor durationNormal;

    AlbumPaintStyle()
        : metaFont(makeMonoFont(8.0, QFont::Normal))
        , yearFont(makeMonoFont(8.0, QFont::Medium))
        , eyebrowFont(makeUiFont(7.25, QFont::Bold, 1.35))
        , albumFont(makeDisplayFont(15.0, QFont::Bold))
        , noteFont(makeDisplayFont(30.0, QFont::Normal))
        , trackFont(makeUiFont(9.5, QFont::Normal))
        , playingTrackFont(makeUiFont(9.5, QFont::DemiBold))
        , numberFont(makeMonoFont(8.25, QFont::Normal))
        , durationFont(makeMonoFont(8.5, QFont::Normal))
        , metaMetrics(metaFont)
        , yearMetrics(yearFont)
        , eyebrowMetrics(eyebrowFont)
        , albumMetrics(albumFont)
        , trackMetrics(trackFont)
        , playingMetrics(playingTrackFont)
        , background(QStringLiteral("#16191f"))
        , yearPillBorder(QStringLiteral("#2a303c"))
        , yearPillBackground(QStringLiteral("#1d2129"))
        , yearText(QStringLiteral("#c2c9d6"))
        , countText(QStringLiteral("#646c7e"))
        , accent(QStringLiteral("#e06c4e"))
        , albumTitle(QStringLiteral("#f1f3f8"))
        , hairline(QStringLiteral("#232833"))
        , coverPlaceholder(QStringLiteral("#1d2129"))
        , noteGlyph(QStringLiteral("#3c4352"))
        , shadowStrong(0, 0, 0, 68)
        , shadowSoft(0, 0, 0, 42)
        , coverBorderMuted(255, 255, 255, 14)
        , coverBorder(255, 255, 255, 24)
        , playingRow(224, 108, 78, 28)
        , selectedRow(QStringLiteral("#242934"))
        , hoveredRow(QStringLiteral("#1d212a"))
        , numberHovered(QStringLiteral("#8e96a6"))
        , numberNormal(QStringLiteral("#596070"))
        , playingTitle(QStringLiteral("#ffffff"))
        , activeTitle(QStringLiteral("#eff2f7"))
        , title(QStringLiteral("#d5dae4"))
        , starHovered(QStringLiteral("#5d687d"))
        , starNormal(QStringLiteral("#434c5f"))
        , durationHovered(QStringLiteral("#b4bccb"))
        , durationNormal(QStringLiteral("#7b8396"))
    {
    }
};

const AlbumPaintStyle &albumPaintStyle()
{
    static const AlbumPaintStyle style;
    return style;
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

    const AlbumPaintStyle &style = albumPaintStyle();

    painter->save();
    painter->fillRect(option.rect, style.background);
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRect content = contentRect(option.rect);
    const QRect headerRect(
        content.left() + kOuterPadX,
        content.top() + kTopPadding,
        std::max(0, content.width() - 2 * kOuterPadX),
        kHeaderHeight);

    qint64 totalAlbumSec = 0;
    for (const Track &t : album->tracks)
        totalAlbumSec += t.durationSec;

    int rightEdge = headerRect.right();
    if (album->year) {
        const QString yearText = QString::number(*album->year);
        const int pillWidth = style.yearMetrics.horizontalAdvance(yearText) + 16;
        const int pillHeight = 20;
        const QRect pillRect(rightEdge - pillWidth, headerRect.bottom() - pillHeight - 5, pillWidth, pillHeight);
        painter->setPen(style.yearPillBorder);
        painter->setBrush(style.yearPillBackground);
        painter->drawRoundedRect(pillRect, 5.0, 5.0);
        painter->setFont(style.yearFont);
        painter->setPen(style.yearText);
        painter->drawText(pillRect, Qt::AlignCenter, yearText);
        rightEdge = pillRect.left() - 12;
    }

    const QString countText = QStringLiteral("%1 %2 \u00b7 %3")
        .arg(album->tracks.size())
        .arg(album->tracks.size() == 1 ? QStringLiteral("track") : QStringLiteral("tracks"))
        .arg(formatDuration(totalAlbumSec));
    const int countWidth = style.metaMetrics.horizontalAdvance(countText) + 4;
    if (rightEdge - countWidth > headerRect.left() + 180) {
        const QRect countRect(rightEdge - countWidth, headerRect.bottom() - 24, countWidth, 18);
        painter->setFont(style.metaFont);
        painter->setPen(style.countText);
        painter->drawText(countRect, Qt::AlignRight | Qt::AlignVCenter, countText);
        rightEdge = countRect.left() - 16;
    }

    const int titleAvailWidth = std::max(0, rightEdge - headerRect.left());
    const QString artistText = (album->displayArtist.isEmpty()
                                    ? QStringLiteral("UNKNOWN ARTIST")
                                    : album->displayArtist.toUpper());
    const QString albumTitle = album->album.isEmpty()
        ? QStringLiteral("Unknown Album")
        : album->album;

    const QRect eyebrowRect(headerRect.left(), headerRect.top(), titleAvailWidth, 14);
    painter->setFont(style.eyebrowFont);
    painter->setPen(style.accent);
    painter->drawText(eyebrowRect,
                      Qt::AlignLeft | Qt::AlignVCenter,
                      style.eyebrowMetrics.elidedText(artistText, Qt::ElideRight, eyebrowRect.width()));

    const QRect albumRect(headerRect.left(), headerRect.top() + 13, titleAvailWidth, 25);
    painter->setFont(style.albumFont);
    painter->setPen(style.albumTitle);
    painter->drawText(albumRect,
                      Qt::AlignLeft | Qt::AlignVCenter,
                      style.albumMetrics.elidedText(albumTitle, Qt::ElideRight, albumRect.width()));

    const int hairlineY = headerRect.bottom() + 4;
    painter->setPen(style.hairline);
    painter->drawLine(headerRect.left(), hairlineY, headerRect.right(), hairlineY);

    const QRect cover = coverRect(option.rect);
    painter->setPen(Qt::NoPen);
    painter->setBrush(style.shadowStrong);
    painter->drawRoundedRect(QRectF(cover.adjusted(-1, 2, 1, 5)), kCoverRadius + 1, kCoverRadius + 1);
    painter->setBrush(style.shadowSoft);
    painter->drawRoundedRect(QRectF(cover.adjusted(-3, 5, 3, 9)), kCoverRadius + 3, kCoverRadius + 3);

    QPainterPath clipPath;
    clipPath.addRoundedRect(QRectF(cover), kCoverRadius, kCoverRadius);
    const QPixmap pixmap = m_covers
        ? m_covers->lookupOrRequest(album->dirPath, album->sampleTrackPath, album->trackPaths)
        : QPixmap();
    painter->save();
    painter->setClipPath(clipPath);
    if (!pixmap.isNull()) {
        const QSize fitted = pixmap.size().scaled(cover.size(), Qt::KeepAspectRatioByExpanding);
        const QRect target(
            cover.left() + (cover.width() - fitted.width()) / 2,
            cover.top() + (cover.height() - fitted.height()) / 2,
            fitted.width(),
            fitted.height());
        painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter->drawPixmap(target, pixmap);
    } else {
        painter->fillRect(cover, style.coverPlaceholder);
        painter->setFont(style.noteFont);
        painter->setPen(style.noteGlyph);
        painter->drawText(cover, Qt::AlignCenter, QStringLiteral("\u266a"));
    }
    painter->restore();

    painter->setBrush(Qt::NoBrush);
    painter->setPen(pixmap.isNull() ? style.coverBorderMuted : style.coverBorder);
    painter->drawRoundedRect(QRectF(cover).adjusted(0.5, 0.5, -0.5, -0.5), kCoverRadius, kCoverRadius);

    QHash<qint64, int> totalTrackOccurrences;
    for (const Track &track : album->tracks)
        ++totalTrackOccurrences[track.id];
    QHash<qint64, int> trackOccurrences;
    for (int i = 0; i < album->tracks.size(); ++i) {
        const Track &track = album->tracks.at(i);
        const int occurrence = trackOccurrences[track.id]++;
        const QRect row = trackRowRect(option.rect, i);
        const bool isPlaying = track.id == m_playingTrackId
            && (occurrence == m_playingOccurrence
                || totalTrackOccurrences.value(track.id) == 1);
        const bool isSelected = track.id == m_selectedTrackId;
        const bool isHovered = track.id == m_hoveredTrackId;

        if (isPlaying) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(style.playingRow);
            painter->drawRoundedRect(row, 6.0, 6.0);
            painter->setBrush(style.accent);
            painter->drawRoundedRect(QRectF(row.left(), row.top() + 6, 2.5, row.height() - 12), 1.25, 1.25);
        } else if (isSelected) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(style.selectedRow);
            painter->drawRoundedRect(row, 6.0, 6.0);
        } else if (isHovered) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(style.hoveredRow);
            painter->drawRoundedRect(row, 6.0, 6.0);
        }

        const QRect numRect = trackNoRect(row);
        if (isPlaying) {
            const qreal cy = numRect.center().y() + 0.5;
            const qreal rx = numRect.right() - 1.5;
            QPolygonF playGlyph;
            playGlyph << QPointF(rx - 7.5, cy - 4.5)
                      << QPointF(rx, cy)
                      << QPointF(rx - 7.5, cy + 4.5);
            painter->setPen(Qt::NoPen);
            painter->setBrush(style.accent);
            painter->drawPolygon(playGlyph);
        } else {
            painter->setFont(style.numberFont);
            painter->setPen(isHovered ? style.numberHovered : style.numberNormal);
            const QString numText = track.trackNo
                ? QStringLiteral("%1").arg(*track.trackNo, 2, 10, QLatin1Char('0'))
                : QString();
            painter->drawText(numRect, Qt::AlignRight | Qt::AlignVCenter, numText);
        }

        painter->setFont(isPlaying ? style.playingTrackFont : style.trackFont);
        painter->setPen(isPlaying ? style.playingTitle
                                  : (isHovered || isSelected ? style.activeTitle : style.title));
        const QString rawTitle = track.title.isEmpty() ? track.fileName : track.title;
        const QRect title = titleRect(row);
        const QFontMetrics &fm = isPlaying ? style.playingMetrics : style.trackMetrics;
        painter->drawText(
            title,
            Qt::AlignLeft | Qt::AlignVCenter,
            fm.elidedText(rawTitle, Qt::ElideRight, title.width()));

        for (int star = 0; star < 5; ++star) {
            const QRect slot = starSlotRect(row, star);
            const QPointF center(slot.center().x() + 0.5, slot.center().y() + 0.5);
            painter->setPen(Qt::NoPen);
            if (star < track.rating) {
                painter->setBrush(style.accent);
                painter->drawPolygon(starPolygon(center, kStarSize / 2.0));
            } else {
                painter->setBrush(isHovered ? style.starHovered : style.starNormal);
                painter->drawEllipse(center, 1.9, 1.9);
            }
        }

        painter->setFont(style.durationFont);
        painter->setPen(isPlaying ? style.accent
                                  : (isHovered ? style.durationHovered : style.durationNormal));
        painter->drawText(
            durationRect(row),
            Qt::AlignRight | Qt::AlignVCenter,
            formatDuration(track.durationSec));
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
    Q_UNUSED(model);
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
            int occurrence = 0;
            for (int i = 0; i < trackIndex; ++i) {
                if (album->tracks.at(i).id == track.id)
                    ++occurrence;
            }
            emit trackActivated(track.path, track.id, occurrence);
            return true;
        }
        return false;
    }

    return false;
}

void AlbumTrackDelegate::setPlayingTrackId(qint64 trackId, int occurrence)
{
    m_playingTrackId = trackId;
    m_playingOccurrence = occurrence;
}

void AlbumTrackDelegate::clearHover()
{
    m_hoveredTrackId = -1;
}

QRect AlbumTrackDelegate::trackRowVisualRect(const QRect &itemRect, int trackIndex) const
{
    return trackRowRect(itemRect, trackIndex);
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
