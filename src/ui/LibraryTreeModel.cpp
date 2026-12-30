#include "ui/LibraryTreeModel.h"

#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QHash>
#include <QMap>
#include <QSet>

#include <algorithm>

namespace {

void sortLabelsCaseInsensitive(QStringList &labels)
{
    std::sort(labels.begin(), labels.end(), [](const QString &a, const QString &b) {
        const int cmp = QString::compare(a, b, Qt::CaseInsensitive);
        return cmp != 0 ? cmp < 0 : a < b;
    });
}

QString rootPrefix(const QString &root)
{
    return root.endsWith(QLatin1Char('/')) ? root : root + QLatin1Char('/');
}

const QFont &sectionFont()
{
    static const QFont font = []() {
        QFont result;
        result.setFamilies({QStringLiteral("Inter"), QStringLiteral("Noto Sans"), QStringLiteral("Sans Serif")});
        result.setPointSizeF(7.75);
        result.setWeight(QFont::Bold);
        result.setLetterSpacing(QFont::AbsoluteSpacing, 1.4);
        return result;
    }();
    return font;
}

const QFont &itemFont()
{
    static const QFont font = []() {
        QFont result;
        result.setFamilies({QStringLiteral("Inter"), QStringLiteral("Noto Sans"), QStringLiteral("Sans Serif")});
        result.setPointSizeF(9.25);
        result.setWeight(QFont::Normal);
        return result;
    }();
    return font;
}

}

LibraryTreeModel::LibraryTreeModel(QObject *parent)
    : QAbstractItemModel(parent)
{
}

LibraryTreeModel::~LibraryTreeModel() = default;

QModelIndex LibraryTreeModel::index(int row, int column, const QModelIndex &parent) const
{
    if (column != 0 || row < 0)
        return QModelIndex();
    Node *parentNode = nodeFromIndex(parent);
    if (!parentNode || row >= static_cast<int>(parentNode->children.size()))
        return QModelIndex();
    Node *child = parentNode->children.at(row).get();
    if (child->parent != parentNode)
        return QModelIndex();
    return createIndex(row, column, child);
}

QModelIndex LibraryTreeModel::parent(const QModelIndex &child) const
{
    Node *node = nodeFromIndex(child);
    if (!node || !node->parent || node->parent == m_root.get())
        return QModelIndex();
    Node *parentNode = node->parent;
    return createIndex(parentNode->row, 0, parentNode);
}

int LibraryTreeModel::rowCount(const QModelIndex &parent) const
{
    if (parent.column() > 0)
        return 0;
    Node *node = nodeFromIndex(parent);
    if (!node)
        return 0;
    return static_cast<int>(node->children.size());
}

int LibraryTreeModel::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return 1;
}

QVariant LibraryTreeModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return QVariant();
    Node *node = nodeFromIndex(index);
    if (!node)
        return QVariant();

    if (role == Qt::DisplayRole)
        return node->label;

    if (role == Qt::FontRole)
        return node->parent == m_root.get() ? sectionFont() : itemFont();

    return QVariant();
}

void LibraryTreeModel::populate(const QVector<Track> &tracks,
                                const QStringList &libraryRoots,
                                const QVector<Playlist> &playlists)
{
    beginResetModel();
    m_root = std::make_unique<Node>();

    addChild(m_root.get(), NodeKind::NowPlaying, QStringLiteral("NOW PLAYING"));
    Node *artistsRoot = addChild(m_root.get(), NodeKind::ArtistsRoot, QStringLiteral("ARTISTS"));
    Node *genresRoot = addChild(m_root.get(), NodeKind::GenresRoot, QStringLiteral("GENRES"));
    Node *foldersRoot = addChild(m_root.get(), NodeKind::FoldersRoot, QStringLiteral("FOLDERS"));
    Node *playlistsRoot = addChild(m_root.get(), NodeKind::PlaylistsRoot, QStringLiteral("PLAYLISTS"));

    for (const Playlist &playlist : playlists) {
        Node *playlistNode = addChild(playlistsRoot, NodeKind::Playlist, playlist.name);
        playlistNode->playlistId = playlist.id;
    }

    QMap<QString, QString> artistLabels;
    QHash<QString, QMap<QString, QString>> albumsByArtist;
    QMap<QString, QString> genreLabels;

    QSet<QString> uniqueDirs;
    for (const Track &track : tracks) {
        const QString artist = effectiveArtist(track);
        const QString album = effectiveAlbum(track);
        const QString artistKey = artist.toLower();
        const QString albumKey = album.toLower();

        if (!artistLabels.contains(artistKey))
            artistLabels.insert(artistKey, artist);
        auto &albumMap = albumsByArtist[artistKey];
        if (!albumMap.contains(albumKey))
            albumMap.insert(albumKey, album);
        for (const QString &genre : trackGenreList(track)) {
            const QString genreKey = genre.toLower();
            if (!genreLabels.contains(genreKey))
                genreLabels.insert(genreKey, genre);
        }

        if (!track.dirPath.isEmpty())
            uniqueDirs.insert(track.dirPath);
    }

    {
        QStringList artistList = artistLabels.values();
        sortLabelsCaseInsensitive(artistList);
        for (const QString &artist : artistList) {
            Node *artistNode = addChild(artistsRoot, NodeKind::Artist, artist);
            artistNode->artist = artist;

            QStringList albumList = albumsByArtist.value(artist.toLower()).values();
            sortLabelsCaseInsensitive(albumList);
            for (const QString &album : albumList) {
                Node *albumNode = addChild(artistNode, NodeKind::ArtistAlbum, album);
                albumNode->artist = artist;
                albumNode->album = album;
            }
        }
    }

    {
        QStringList genreList = genreLabels.values();
        sortLabelsCaseInsensitive(genreList);
        for (const QString &genre : genreList) {
            Node *genreNode = addChild(genresRoot, NodeKind::Genre, genre);
            genreNode->genre = genre;
        }
    }

    QStringList cleanedRoots;
    for (const QString &raw : libraryRoots) {
        const QString cleaned = QDir::cleanPath(raw);
        if (!cleaned.isEmpty() && cleaned != QStringLiteral(".") && !cleanedRoots.contains(cleaned))
            cleanedRoots.append(cleaned);
    }

    QHash<QString, Node *> pathNodes;
    QStringList dirList = uniqueDirs.values();
    for (const QString &dirPath : dirList) {
        QString matchedRoot;
        for (const QString &root : cleanedRoots) {
            if (dirPath == root || dirPath.startsWith(rootPrefix(root))) {
                if (root.length() > matchedRoot.length())
                    matchedRoot = root;
            }
        }

        if (matchedRoot.isEmpty()) {
            Node *folderNode = addChild(foldersRoot, NodeKind::Folder, dirPath);
            folderNode->folderPath = dirPath;
            continue;
        }

        Node *rootNode = pathNodes.value(matchedRoot, nullptr);
        if (!rootNode) {
            QString label = QFileInfo(matchedRoot).fileName();
            if (label.isEmpty())
                label = matchedRoot;
            rootNode = addChild(foldersRoot, NodeKind::Folder, label);
            rootNode->folderPath = matchedRoot;
            pathNodes.insert(matchedRoot, rootNode);
        }

        if (dirPath == matchedRoot)
            continue;

        const QString prefix = rootPrefix(matchedRoot);
        if (!dirPath.startsWith(prefix))
            continue;

        const QString relative = dirPath.mid(prefix.length());
        const QStringList segments = relative.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        Node *currentNode = rootNode;
        QString currentPath = matchedRoot;
        for (const QString &segment : segments) {
            currentPath = currentPath.endsWith(QLatin1Char('/'))
                ? currentPath + segment
                : currentPath + QLatin1Char('/') + segment;
            Node *child = pathNodes.value(currentPath, nullptr);
            if (!child) {
                child = addChild(currentNode, NodeKind::Folder, segment);
                child->folderPath = currentPath;
                pathNodes.insert(currentPath, child);
            }
            currentNode = child;
        }
    }

    const auto sortFolderTree = [](auto &&self, Node *node) -> void {
        std::sort(node->children.begin(), node->children.end(),
                  [](const std::unique_ptr<Node> &a, const std::unique_ptr<Node> &b) {
                      const int cmp = QString::compare(a->label, b->label, Qt::CaseInsensitive);
                      return cmp != 0 ? cmp < 0 : a->label < b->label;
                  });
        for (int i = 0; i < static_cast<int>(node->children.size()); ++i) {
            node->children.at(i)->row = i;
            self(self, node->children.at(i).get());
        }
    };
    sortFolderTree(sortFolderTree, foldersRoot);

    endResetModel();
}

LibraryTreeModel::FilterSelection LibraryTreeModel::selectionForIndex(const QModelIndex &index) const
{
    FilterSelection selection;
    Node *node = nodeFromIndex(index);
    if (!node)
        return selection;

    switch (node->kind) {
    case NodeKind::NowPlaying:
        selection.kind = NodeKind::NowPlaying;
        break;
    case NodeKind::ArtistsRoot:
        selection.kind = NodeKind::ArtistsRoot;
        break;
    case NodeKind::Artist:
        selection.kind = NodeKind::Artist;
        selection.artist = node->artist;
        break;
    case NodeKind::ArtistAlbum:
        selection.kind = NodeKind::ArtistAlbum;
        selection.artist = node->artist;
        selection.album = node->album;
        break;
    case NodeKind::GenresRoot:
        selection.kind = NodeKind::GenresRoot;
        break;
    case NodeKind::Genre:
        selection.kind = NodeKind::Genre;
        selection.genre = node->genre;
        break;
    case NodeKind::FoldersRoot:
        selection.kind = NodeKind::FoldersRoot;
        break;
    case NodeKind::Folder:
        selection.kind = NodeKind::Folder;
        selection.folderPath = node->folderPath;
        break;
    case NodeKind::PlaylistsRoot:
        selection.kind = NodeKind::PlaylistsRoot;
        break;
    case NodeKind::Playlist:
        selection.kind = NodeKind::Playlist;
        selection.playlistId = node->playlistId;
        break;
    }
    return selection;
}

QModelIndex LibraryTreeModel::findIndex(const FilterSelection &selection) const
{
    if (!m_root)
        return QModelIndex();

    const auto findRecursive = [&selection, this](auto &&self, Node *parent) -> QModelIndex {
        for (int i = 0; i < static_cast<int>(parent->children.size()); ++i) {
            Node *node = parent->children.at(i).get();
            bool match = false;
            if (node->kind == selection.kind) {
                switch (node->kind) {
                case NodeKind::NowPlaying:
                case NodeKind::ArtistsRoot:
                case NodeKind::GenresRoot:
                case NodeKind::FoldersRoot:
                case NodeKind::PlaylistsRoot:
                    match = true;
                    break;
                case NodeKind::Artist:
                    match = node->artist.compare(selection.artist, Qt::CaseInsensitive) == 0;
                    break;
                case NodeKind::ArtistAlbum:
                    match = node->artist.compare(selection.artist, Qt::CaseInsensitive) == 0
                        && node->album.compare(selection.album, Qt::CaseInsensitive) == 0;
                    break;
                case NodeKind::Genre:
                    match = node->genre.compare(selection.genre, Qt::CaseInsensitive) == 0;
                    break;
                case NodeKind::Folder:
                    match = node->folderPath == selection.folderPath;
                    break;
                case NodeKind::Playlist:
                    match = node->playlistId == selection.playlistId;
                    break;
                }
            }
            if (match)
                return createIndex(i, 0, node);
            const QModelIndex childMatch = self(self, node);
            if (childMatch.isValid())
                return childMatch;
        }
        return QModelIndex();
    };
    return findRecursive(findRecursive, m_root.get());
}

QModelIndex LibraryTreeModel::artistsRootIndex() const
{
    if (!m_root)
        return QModelIndex();
    for (int i = 0; i < static_cast<int>(m_root->children.size()); ++i) {
        if (m_root->children.at(i)->kind == NodeKind::ArtistsRoot)
            return createIndex(i, 0, m_root->children.at(i).get());
    }
    return QModelIndex();
}

QModelIndex LibraryTreeModel::playlistsRootIndex() const
{
    if (!m_root)
        return QModelIndex();
    for (int i = 0; i < static_cast<int>(m_root->children.size()); ++i) {
        if (m_root->children.at(i)->kind == NodeKind::PlaylistsRoot)
            return createIndex(i, 0, m_root->children.at(i).get());
    }
    return QModelIndex();
}

QModelIndex LibraryTreeModel::playlistIndex(qint64 playlistId) const
{
    if (!m_root)
        return QModelIndex();
    for (int i = 0; i < static_cast<int>(m_root->children.size()); ++i) {
        Node *node = m_root->children.at(i).get();
        if (node->kind != NodeKind::PlaylistsRoot)
            continue;
        for (int j = 0; j < static_cast<int>(node->children.size()); ++j) {
            Node *child = node->children.at(j).get();
            if (child->kind == NodeKind::Playlist && child->playlistId == playlistId)
                return createIndex(j, 0, child);
        }
    }
    return QModelIndex();
}

LibraryTreeModel::Node *LibraryTreeModel::nodeFromIndex(const QModelIndex &index) const
{
    if (!index.isValid())
        return m_root.get();
    return static_cast<Node *>(index.internalPointer());
}

LibraryTreeModel::Node *LibraryTreeModel::addChild(Node *parent, NodeKind kind, const QString &label)
{
    auto child = std::make_unique<Node>();
    child->kind = kind;
    child->label = label;
    child->parent = parent;
    child->row = static_cast<int>(parent->children.size());
    Node *pointer = child.get();
    parent->children.push_back(std::move(child));
    return pointer;
}
