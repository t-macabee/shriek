#pragma once

#include <QAbstractItemModel>
#include <QString>
#include <QStringList>
#include <QVector>

#include <memory>
#include <vector>

#include "library/Track.h"

class LibraryTreeModel final : public QAbstractItemModel
{
    Q_OBJECT

public:
    enum class NodeKind {
        NowPlaying,
        ArtistsRoot,
        Artist,
        ArtistAlbum,
        GenresRoot,
        Genre,
        FoldersRoot,
        Folder
    };

    struct FilterSelection
    {
        NodeKind kind = NodeKind::ArtistsRoot;
        QString artist;
        QString album;
        QString genre;
        QString folderPath;
    };

    explicit LibraryTreeModel(QObject *parent = nullptr);
    ~LibraryTreeModel() override;

    QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    void populate(const QVector<Track> &tracks, const QStringList &libraryRoots);
    FilterSelection selectionForIndex(const QModelIndex &index) const;
    QModelIndex nowPlayingIndex() const;
    QModelIndex artistsRootIndex() const;

private:
    struct Node
    {
        NodeKind kind = NodeKind::ArtistsRoot;
        QString label;
        QString artist;
        QString album;
        QString genre;
        QString folderPath;
        Node *parent = nullptr;
        int row = 0;
        std::vector<std::unique_ptr<Node>> children;
    };

    Node *nodeFromIndex(const QModelIndex &index) const;
    Node *addChild(Node *parent, NodeKind kind, const QString &label);

    std::unique_ptr<Node> m_root;
};
