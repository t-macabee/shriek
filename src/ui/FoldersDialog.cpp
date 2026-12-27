#include "ui/FoldersDialog.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

FoldersDialog::FoldersDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Music Folders"));
    setModal(true);
    resize(460, 280);

    auto *layout = new QVBoxLayout(this);

    m_list = new QListWidget(this);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    layout->addWidget(m_list, 1);

    auto *buttonRow = new QHBoxLayout;
    auto *addButton = new QPushButton(tr("Add Folder..."), this);
    m_removeButton = new QPushButton(tr("Remove"), this);
    auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttonRow->addWidget(addButton);
    buttonRow->addWidget(m_removeButton);
    buttonRow->addStretch();
    buttonRow->addWidget(buttonBox);
    layout->addLayout(buttonRow);

    connect(addButton, &QPushButton::clicked, this, &FoldersDialog::addFolder);
    connect(m_removeButton, &QPushButton::clicked, this, &FoldersDialog::removeSelectedFolder);
    connect(m_list, &QListWidget::itemSelectionChanged, this, &FoldersDialog::updateRemoveButton);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    updateRemoveButton();
}

void FoldersDialog::setFolders(const QStringList &folders)
{
    m_list->clear();
    m_list->addItems(folders);
    updateRemoveButton();
}

void FoldersDialog::addFolder()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Add Music Folder"));
    if (dir.isEmpty())
        return;

    const QString cleaned = QDir::cleanPath(dir);
    for (int i = 0; i < m_list->count(); ++i) {
        if (QDir::cleanPath(m_list->item(i)->text()) == cleaned)
            return;
    }

    emit folderAdded(cleaned);
    m_list->addItem(cleaned);
}

void FoldersDialog::removeSelectedFolder()
{
    QListWidgetItem *item = m_list->currentItem();
    if (!item)
        return;

    const QString dir = item->text();
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        tr("Remove Folder"),
        tr("Remove \"%1\" from the library?\n\nTracks from this folder will be removed from the library unless they are covered by another configured folder.").arg(dir),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    emit folderRemoved(dir);
    delete m_list->takeItem(m_list->row(item));
    updateRemoveButton();
}

void FoldersDialog::updateRemoveButton()
{
    m_removeButton->setEnabled(m_list->currentItem() != nullptr);
}
