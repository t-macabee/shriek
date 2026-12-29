#pragma once

#include <QMainWindow>
#include <QStringList>

#include <optional>

#include "app/Settings.h"
#include "audio/PlaybackQueue.h"
#include "library/LibraryDb.h"
#include "ui/LibraryTreeModel.h"

class AlbumTrackDelegate;
class AudioPlayer;
class CoverCache;
class LibraryScanner;
class MprisService;
class QAction;
class QCloseEvent;
class QDragEnterEvent;
class QDropEvent;
class QLabel;
class QLineEdit;
class QListView;
class QMenu;
class QModelIndex;
class QProgressBar;
class QShortcut;
class QSplitter;
class QStackedWidget;
class QTimer;
class QToolButton;
class PlaylistTracksModel;
class SidebarTreeView;
class TrackListModel;
class TransportBar;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    void raiseToFront();

public slots:
    void openExternalFiles(const QStringList &paths);

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void openFileDialog();
    void addLibraryFolderPath(const QString &folderPath, bool confirm);
    void showAbout();
    void loadFile(const QString &filePath, qint64 trackId = -1);
    void playTrack(const Track &track);
    void updateActiveTrackUi(const Track &track);
    void syncNextQueuedFile();
    void applyCurrentView();
    void jumpToPlayingTrack();
    void addToPlaylistSubmenu(QMenu *menu, const Track &track);
    void refreshNowPlayingIfActive();
    QVector<LibraryTreeModel::FilterSelection> expandedSidebarSelections() const;
    void restoreSidebarExpansion(const QVector<LibraryTreeModel::FilterSelection> &selections);
    void selectSidebarIndex(const QModelIndex &index);
    void applyPlayingTrackId(qint64 trackId);
    void updateMprisCapabilities();
    void setOpenEnabled(bool enabled);
    void addLibraryFolder();
    void manageLibraryFolders();
    void startScan();
    void reloadLibraryView();
    void reloadPlaylists(std::optional<qint64> selectPlaylistId = std::nullopt);
    void updateLibraryActions(bool forceIdle = false);
    void updateStatusBarVisibility(bool hasMessage);
    void createPlaylistInteractive(std::optional<Track> trackToAdd = std::nullopt,
                                   bool selectCreated = true);
    void renamePlaylistInteractive(qint64 playlistId);
    void deletePlaylistInteractive(qint64 playlistId);
    void addTrackToPlaylist(qint64 playlistId, const QString &playlistName, const Track &track);
    void removeSelectedPlaylistTrack(int row);

    AudioPlayer *m_player = nullptr;
    TransportBar *m_transportBar = nullptr;
    QMenu *m_mainMenu = nullptr;
    QLabel *m_statsLabel = nullptr;
    QToolButton *m_searchScopeButton = nullptr;
    QLineEdit *m_searchInput = nullptr;
    QTimer *m_searchTimer = nullptr;
    QShortcut *m_playPauseShortcut = nullptr;
    QAction *m_jumpAction = nullptr;
    QSplitter *m_splitter = nullptr;
    SidebarTreeView *m_sidebarView = nullptr;
    LibraryTreeModel *m_treeModel = nullptr;
    QStackedWidget *m_viewStack = nullptr;
    QListView *m_tracksView = nullptr;
    QListView *m_playlistView = nullptr;
    TrackListModel *m_trackModel = nullptr;
    PlaylistTracksModel *m_playlistModel = nullptr;
    AlbumTrackDelegate *m_trackDelegate = nullptr;
    CoverCache *m_coverCache = nullptr;
    MprisService *m_mpris = nullptr;
    QProgressBar *m_scanProgress = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_addFolderAction = nullptr;
    QAction *m_manageFoldersAction = nullptr;
    QAction *m_rescanAction = nullptr;
    LibraryScanner *m_scanner = nullptr;
    LibraryDb m_db;
    Settings m_settings;
    PlaybackQueue m_queue;
    QVector<Track> m_allTracks;
    QVector<Playlist> m_playlists;
    std::optional<LibraryTreeModel::FilterSelection> m_currentSelection;
    QString m_searchScope = QStringLiteral("All");
    QString m_searchQuery;
};
