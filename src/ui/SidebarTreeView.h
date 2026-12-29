#pragma once

#include <QPersistentModelIndex>
#include <QTreeView>

class QEvent;

class SidebarTreeView final : public QTreeView
{
    Q_OBJECT

public:
    explicit SidebarTreeView(QWidget *parent = nullptr);
    bool isIndexHovered(const QModelIndex &index) const;

protected:
    void drawBranches(QPainter *painter, const QRect &rect, const QModelIndex &index) const override;
    bool viewportEvent(QEvent *event) override;

private:
    void updateHoveredIndex(const QPoint &pos);

    QPersistentModelIndex m_hoveredIndex;
};
