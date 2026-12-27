#include "ui/SidebarTreeView.h"

#include <QPainter>
#include <QPen>
#include <QPolygonF>

SidebarTreeView::SidebarTreeView(QWidget *parent)
    : QTreeView(parent)
{
}

void SidebarTreeView::drawBranches(QPainter *painter, const QRect &rect, const QModelIndex &index) const
{
    if (!painter || !model() || !index.isValid() || index.column() != 0)
        return;
    if (!model()->hasChildren(index))
        return;

    const bool expanded = isExpanded(index);
    const QColor color(expanded ? QStringLiteral("#c8c8c8") : QStringLiteral("#9a9a9a"));
    const QPen pen(color, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);

    const qreal cx = rect.right() - 7.0;
    const qreal cy = rect.center().y() + 0.5;
    const qreal half = 3.0;

    QPolygonF chevron;
    if (expanded) {
        chevron << QPointF(cx - half, cy - half * 0.6)
                << QPointF(cx, cy + half * 0.6)
                << QPointF(cx + half, cy - half * 0.6);
    } else {
        chevron << QPointF(cx - half * 0.6, cy - half)
                << QPointF(cx + half * 0.6, cy)
                << QPointF(cx - half * 0.6, cy + half);
    }
    painter->drawPolyline(chevron);
    painter->restore();
}
