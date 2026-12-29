#include "ui/SidebarTreeView.h"

#include <QCursor>
#include <QFontMetrics>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QStyledItemDelegate>

#include <algorithm>

namespace {

constexpr int kSidebarEdgePad = 10;
constexpr qreal kChevronRightMargin = 8.0;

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

        const bool isSection = !index.parent().isValid();
        const bool isSelected = option.state & QStyle::State_Selected;
        const bool isHovered = option.state & QStyle::State_MouseOver;

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        const int topGap = (isSection && index.row() > 0) ? 10 : 0;
        const QRect rowRect = option.rect.adjusted(0, topGap, 0, 0);

        if (const auto *view = qobject_cast<const QTreeView *>(option.widget)) {
            const int fullLeft = kSidebarEdgePad;
            const int fullRight = view->viewport()->width() - kSidebarEdgePad;
            const QRect bgRect(fullLeft, rowRect.top() + 1, std::max(0, fullRight - fullLeft), rowRect.height() - 2);
            if (isSelected) {
                painter->setPen(Qt::NoPen);
                painter->setBrush(QColor(QStringLiteral("#20252f")));
                painter->drawRoundedRect(bgRect, 6.0, 6.0);

                const QRectF pill(fullLeft, bgRect.top() + 5, 3.0, std::max(4, bgRect.height() - 10));
                painter->setBrush(QColor(QStringLiteral("#e06c4e")));
                painter->drawRoundedRect(pill, 1.5, 1.5);
            } else if (isHovered) {
                painter->setPen(Qt::NoPen);
                painter->setBrush(QColor(QStringLiteral("#1a1e26")));
                painter->drawRoundedRect(bgRect, 6.0, 6.0);
            }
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
        const int topGap = (isSection && index.row() > 0) ? 10 : 0;
        return QSize(160, baseHeight + topGap);
    }
};

}

SidebarTreeView::SidebarTreeView(QWidget *parent)
    : QTreeView(parent)
{
    setMouseTracking(true);
    setItemDelegate(new SidebarItemDelegate(this));
}

void SidebarTreeView::drawBranches(QPainter *painter, const QRect &rect, const QModelIndex &index) const
{
    if (!painter || !model() || !index.isValid() || index.column() != 0)
        return;

    const bool isSection = !index.parent().isValid();
    const int topGap = (isSection && index.row() > 0) ? 10 : 0;
    const QRect rowRect = rect.adjusted(0, topGap, 0, 0);

    const bool isSelected = selectionModel() && selectionModel()->isSelected(index);
    const bool isHovered = !isSelected && viewport()->underMouse()
        && indexAt(viewport()->mapFromGlobal(QCursor::pos())) == index;
    if (isSelected || isHovered) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        const int fullLeft = kSidebarEdgePad;
        const int fullRight = viewport()->width() - kSidebarEdgePad;
        const QRect bgRect(fullLeft, rowRect.top() + 1, std::max(0, fullRight - fullLeft), rowRect.height() - 2);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(isSelected ? QStringLiteral("#20252f")
                                            : QStringLiteral("#1a1e26")));
        painter->drawRoundedRect(bgRect, 6.0, 6.0);

        if (isSelected) {
            const QRectF pill(fullLeft, bgRect.top() + 5, 3.0, std::max(4, bgRect.height() - 10));
            painter->setBrush(QColor(QStringLiteral("#e06c4e")));
            painter->drawRoundedRect(pill, 1.5, 1.5);
        }
        painter->restore();
    }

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
    const qreal half = 2.8;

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
