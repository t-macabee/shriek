#pragma once

#include <QDialog>
#include <QStringList>

class QListWidget;
class QPushButton;

class FoldersDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit FoldersDialog(QWidget *parent = nullptr);

    void setFolders(const QStringList &folders);

signals:
    void folderAdded(const QString &folder);
    void folderRemoved(const QString &folder);

private:
    void addFolder();
    void removeSelectedFolder();
    void updateRemoveButton();

    QListWidget *m_list = nullptr;
    QPushButton *m_removeButton = nullptr;
};
