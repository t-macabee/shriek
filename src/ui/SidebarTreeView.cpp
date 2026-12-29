#include "ui/SidebarTreeView.h"

#include <QEvent>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QStyledItemDelegate>

#include <algorithm>

namespace {

constexpr int kSidebarEdgePad = 10;
constexpr qreal kChevronRightMargin = 8.0;

struct SidebarRowVisual
{
    QRect background;
    QRectF pill;
};

int sidebarRowTopGap(const QModelIndex &index)
{
    const bool isSection = !index.parent().isValid();
    return (isSection && index.row() > 0) ? 10 : 0;
}

SidebarRowVisual sidebarRowVisual(const QRect &rowRect, int viewportWidth)
{
    const int fullLeft = kSidebarEdgePad;
    const int fullRight = viewportWidth - kSidebarEdgePad;
    const QRect background(fullLeft,
                           rowRect.top() + 1,
                           std::max(0, fullRight - fullLeft),
                           rowRect.height() - 2);
    const QRectF pill(static_cast<qreal>(fullLeft) + 0.5,
                      background.top() + 5,
                      3.0,
                      std::max(4, background.height() - 10));
    return {background, pill};
}

void drawSidebarRowBackground(QPainter *painter,
                              const QRect &rowRect,
                              int viewportWidth,
                              bool isSelected,
                              bool isHovered)
{
    if (!isSelected && !isHovered)
        return;

    const SidebarRowVisual visual = sidebarRowVisual(rowRect, viewportWidth);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(isSelected ? QStringLiteral("#20252f")
                                        : QStringLiteral("#1a1e26")));
    painter->drawRoundedRect(visual.background, 6.0, 6.0);
    if (isSelected) {
        painter->setBrush(QColor(QStringLiteral("#e06c4e")));
        painter->drawRoundedRect(visual.pill, 1.5, 1.5);
    }
    painter->restore();
}

class SidebarItemDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        if (!painter || !index.isValid())
            return;

        const auto *view = qobject_cast<const SidebarTreeView *>(option.widget);
        const bool isSection = !index.parent().isValid();
        const bool isSelected = option.state & QStyle::State_Selected;
        const bool isHovered = view ? view->isIndexHovered(index)
                                    : (option.state & QStyle::State_MouseOver);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        const QRect rowRect = option.rect.adjusted(0, sidebarRowTopGap(index), 0, 0);

        if (view) {
            drawSidebarRowBackground(painter,
                                     rowRect,
                                     view->viewport()->width(),
                                     isSelected,
                                     isHovered);
        }

        const QString text = index.data(Qt::DisplayRole).toString();
        QFont font = index.data(Qt::FontRole).value<QFont>();
        if (isSection) {
            painter->setPen(QColor(isSelected ? QStringLiteral("#f2f4f8")
                                              : QStringLiteral("#697183")));
        } else if (isSelected) {
            font.setWeight(QFont::DemiBold);
            painter->setPen(QColor(QStringLiteral("#f5f7fa")));
        } else if (isHovered) {
            painter->setPen(QColor(QStringLiteral("#eaedf3")));
        } else {
            painter->setPen(QColor(QStringLiteral("#bec5d2")));
        }

        painter->setFont(font);
        const QFontMetrics fm(font);
        const QRect textRect = rowRect.adjusted(6, 0, -10, 0);
        painter->drawText(textRect,
                          Qt::AlignLeft | Qt::AlignVCenter,
                          fm.elidedText(text, Qt::ElideRight, textRect.width()));

        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override
    {
        Q_UNUSED(option);
        const bool isSection = !index.parent().isValid();
        const int baseHeight = isSection ? 26 : 27;
        return QSize(160, baseHeight + sidebarRowTopGap(index));
    }
};

}

SidebarTreeView::SidebarTreeView(QWidget *parent)
    : QTreeView(parent)
{
    setMouseTracking(true);
    setItemDelegate(new SidebarItemDelegate(this));
}

bool SidebarTreeView::isIndexHovered(const QModelIndex &index) const
{
    return index.isValid() && m_hoveredIndex.isValid() && m_hoveredIndex == index;
}

bool SidebarTreeView::viewportEvent(QEvent *event)
{
    if (event) {
        if (event->type() == QEvent::MouseMove) {
            const auto *mouse = static_cast<QMouseEvent *>(event);
            updateHoveredIndex(mouse->position().toPoint());
        } else if (event->type() == QEvent::Leave) {
            updateHoveredIndex(QPoint(-1, -1));
        }
    }
    return QTreeView::viewportEvent(event);
}

void SidebarTreeView::updateHoveredIndex(const QPoint &pos)
{
    const QModelIndex index = (pos.x() >= 0 && pos.y() >= 0) ? indexAt(pos) : QModelIndex();
    if (index == m_hoveredIndex)
        return;
    m_hoveredIndex = index;
    if (viewport())
        viewport()->update();
}

void SidebarTreeView::drawBranches(QPainter *painter, const QRect &rect, const QModelIndex &index) const
{
    if (!painter || !model() || !index.isValid() || index.column() != 0)
        return;

    const QRect rowRect = rect.adjusted(0, sidebarRowTopGap(index), 0, 0);
    const bool isSelected = selectionModel() && selectionModel()->isSelected(index);
    const bool isHovered = isIndexHovered(index);
    drawSidebarRowBackground(painter, rowRect, viewport()->width(), isSelected, isHovered);

    if (!model()->hasChildren(index))
        return;

    const bool expanded = isExpanded(index);
    const QColor color(expanded ? QStringLiteral("#a7b0c0") : QStringLiteral("#5f6778"));
    const QPen pen(color, 1.35, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);

    const qreal cx = rect.right() - kChevronRightMargin;
    const qreal cy = rowRect.center().y() + 0.5;
    const qreal half = 2.4;

    QPolygonF chevron;
    if (expanded) {
        chevron << QPointF(cx - half, cy - half * 0.55)
                << QPointF(cx, cy + half * 0.55)
                << QPointF(cx + half, cy - half * 0.55);
    } else {
        chevron << QPointF(cx - half * 0.55, cy - half)
                << QPointF(cx + half * 0.55, cy)
                << QPointF(cx - half * 0.55, cy + half);
    }
    painter->drawPolyline(chevron);
    painter->restore();
}
