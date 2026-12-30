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
    enum class NodeKind : qint32 {
        NowPlaying = 0,
        ArtistsRoot = 1,
        Artist = 2,
        ArtistAlbum = 3,
        GenresRoot = 4,
        Genre = 5,
        FoldersRoot = 6,
        Folder = 7,
        PlaylistsRoot = 8,
        Playlist = 9
    };

    struct FilterSelection
    {
        NodeKind kind = NodeKind::ArtistsRoot;
        QString artist;
        QString album;
        QString genre;
        QString folderPath;
        qint64 playlistId = -1;
    };

    explicit LibraryTreeModel(QObject *parent = nullptr);
    ~LibraryTreeModel() override;

    QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    void populate(const QVector<Track> &tracks,
                  const QStringList &libraryRoots,
                  const QVector<Playlist> &playlists);
    FilterSelection selectionForIndex(const QModelIndex &index) const;
    QModelIndex findIndex(const FilterSelection &selection) const;
    QModelIndex artistsRootIndex() const;
    QModelIndex playlistsRootIndex() const;
    QModelIndex playlistIndex(qint64 playlistId) const;

private:
    struct Node
    {
        NodeKind kind = NodeKind::ArtistsRoot;
        QString label;
        QString artist;
        QString album;
        QString genre;
        QString folderPath;
        qint64 playlistId = -1;
        Node *parent = nullptr;
        int row = 0;
        std::vector<std::unique_ptr<Node>> children;
    };

    Node *nodeFromIndex(const QModelIndex &index) const;
    Node *addChild(Node *parent, NodeKind kind, const QString &label);

    std::unique_ptr<Node> m_root;
};
