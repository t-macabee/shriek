#pragma once

#include <QTreeView>

class SidebarTreeView final : public QTreeView
{
    Q_OBJECT

public:
    explicit SidebarTreeView(QWidget *parent = nullptr);

protected:
    void drawBranches(QPainter *painter, const QRect &rect, const QModelIndex &index) const override;
};
