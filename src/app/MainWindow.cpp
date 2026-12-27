#include "app/MainWindow.h"

#include <QAction>
#include <QActionGroup>
#include <QCloseEvent>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QProgressBar>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <array>

#include <taglib/fileref.h>
#include <taglib/tag.h>

#include "app/Theme.h"
#include "audio/AudioPlayer.h"
#include "desktop/MprisService.h"
#include "library/CoverCache.h"
#include "library/LibraryScanner.h"
#include "ui/AlbumTrackDelegate.h"
#include "ui/EqualizerDialog.h"
#include "ui/FoldersDialog.h"
#include "ui/LibraryTreeModel.h"
#include "ui/PlaylistTracksModel.h"
#include "ui/SidebarTreeView.h"
#include "ui/TrackListModel.h"
#include "ui/TransportBar.h"

namespace {

QIcon makeSearchIcon(int logicalSize = 14)
{
    const int scale = 2;
    QPixmap pixmap(logicalSize * scale, logicalSize * scale);
    pixmap.setDevicePixelRatio(scale);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const qreal s = logicalSize;
    painter.setPen(QPen(QColor(QStringLiteral("#c0c0c0")), 1.4, Qt::SolidLine, Qt::RoundCap));
    painter.setBrush(Qt::NoBrush);
    const qreal radius = s * 0.30;
    const QPointF center(s * 0.42, s * 0.42);
    painter.drawEllipse(center, radius, radius);
    painter.drawLine(QPointF(s * 0.65, s * 0.65), QPointF(s * 0.86, s * 0.86));
    painter.end();
    return QIcon(pixmap);
}

QString formatTrackLabel(const QString &filePath)
{
    TagLib::FileRef ref(QFile::encodeName(filePath).constData());
    if (!ref.isNull() && ref.tag()) {
        TagLib::Tag *tag = ref.tag();
        const QString artist = QString::fromStdString(tag->artist().to8Bit(true)).trimmed();
        const QString title = QString::fromStdString(tag->title().to8Bit(true)).trimmed();
        if (!artist.isEmpty() && !title.isEmpty())
            return artist + QStringLiteral(" - ") + title;
        if (!title.isEmpty())
            return title;
    }
    return QFileInfo(filePath).fileName();
}

QString formatDuration(qint64 seconds)
{
    if (seconds < 0)
        seconds = 0;
    const qint64 hours = seconds / 3600;
    const qint64 minutes = (seconds % 3600) / 60;
    const qint64 secs = seconds % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes)
        .arg(secs, 2, 10, QLatin1Char('0'));
}

QString formatSizeMb(qint64 bytes)
{
    return QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0), 'f', 1);
}

QString effectiveArtist(const Track &track)
{
    const QString artist = !track.albumArtist.isEmpty() ? track.albumArtist : track.artist;
    return artist.isEmpty() ? QStringLiteral("Unknown Artist") : artist;
}

QString effectiveAlbum(const Track &track)
{
    return track.album.isEmpty() ? QStringLiteral("Unknown Album") : track.album;
}

QString effectiveGenre(const Track &track)
{
    return track.genre.isEmpty() ? QStringLiteral("Unknown Genre") : track.genre;
}

bool trackMatchesSearch(const Track &track, const QString &scope, const QString &query)
{
    const auto matches = [&query](const QString &value) {
        return value.contains(query, Qt::CaseInsensitive);
    };
    if (scope == QStringLiteral("Artist"))
        return matches(track.artist) || matches(track.albumArtist);
    if (scope == QStringLiteral("Album"))
        return matches(track.album);
    if (scope == QStringLiteral("Track"))
        return matches(track.title) || matches(track.fileName);
    return matches(track.title) || matches(track.artist) || matches(track.albumArtist)
        || matches(track.album) || matches(track.genre) || matches(track.fileName);
}

}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    Theme::apply(this);

    setWindowTitle(QStringLiteral("Shriek"));
    resize(980, 620);
    setMinimumSize(680, 420);
    const QByteArray geometry = m_settings.windowGeometry();
    if (!geometry.isEmpty())
        restoreGeometry(geometry);

    m_mainMenu = new QMenu(this);

    m_openAction = m_mainMenu->addAction(tr("&Open File..."));
    m_openAction->setShortcut(QKeySequence(QKeySequence::Open));
    connect(m_openAction, &QAction::triggered, this, &MainWindow::openFileDialog);

    m_addFolderAction = m_mainMenu->addAction(tr("&Add Folder..."));
    connect(m_addFolderAction, &QAction::triggered, this, &MainWindow::addLibraryFolder);

    m_manageFoldersAction = m_mainMenu->addAction(tr("&Manage Folders..."));
    connect(m_manageFoldersAction, &QAction::triggered, this, &MainWindow::manageLibraryFolders);

    m_rescanAction = m_mainMenu->addAction(tr("Rescan Library"));
    connect(m_rescanAction, &QAction::triggered, this, &MainWindow::startScan);

    m_mainMenu->addSeparator();

    QAction *quitAction = m_mainMenu->addAction(tr("&Quit"));
    quitAction->setShortcut(QKeySequence(QKeySequence::Quit));
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    addAction(m_openAction);
    addAction(quitAction);

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(150);
    connect(m_searchTimer, &QTimer::timeout, this, &MainWindow::applyCurrentView);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *topBar = new QWidget(central);
    topBar->setObjectName(QStringLiteral("topBar"));
    topBar->setAttribute(Qt::WA_StyledBackground, true);
    topBar->setFixedHeight(36);

    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(4, 0, 0, 0);
    topLayout->setSpacing(0);

    auto *menuButton = new QToolButton(topBar);
    menuButton->setObjectName(QStringLiteral("topMenuButton"));
    menuButton->setText(QStringLiteral("\u2630"));
    menuButton->setPopupMode(QToolButton::InstantPopup);
    menuButton->setMenu(m_mainMenu);
    menuButton->setToolTip(tr("Menu"));
    menuButton->setAccessibleName(tr("Menu"));
    topLayout->addWidget(menuButton, 0, Qt::AlignVCenter);

    m_searchScopeButton = new QToolButton(topBar);
    m_searchScopeButton->setObjectName(QStringLiteral("searchScopeButton"));
    m_searchScopeButton->setPopupMode(QToolButton::InstantPopup);
    m_searchScopeButton->setIcon(makeSearchIcon(13));
    m_searchScopeButton->setIconSize(QSize(13, 13));
    m_searchScopeButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_searchScopeButton->setFixedHeight(26);
    m_searchScopeButton->setToolTip(tr("Search scope"));
    auto *scopeMenu = new QMenu(m_searchScopeButton);
    m_searchScopeButton->setMenu(scopeMenu);
    auto *scopeGroup = new QActionGroup(this);
    scopeGroup->setExclusive(true);
    const QStringList scopes = {
        QStringLiteral("All"),
        QStringLiteral("Artist"),
        QStringLiteral("Album"),
        QStringLiteral("Track")
    };
    for (const QString &scope : scopes) {
        QAction *action = scopeMenu->addAction(scope);
        action->setCheckable(true);
        action->setChecked(scope == m_searchScope);
        scopeGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, scope]() {
            m_searchScope = scope;
            m_searchScopeButton->setText(QStringLiteral("%1 \u25BE").arg(scope));
            m_searchTimer->stop();
            applyCurrentView();
        });
    }
    m_searchScopeButton->setText(QStringLiteral("%1 \u25BE").arg(m_searchScope));
    topLayout->addWidget(m_searchScopeButton, 0, Qt::AlignVCenter);
    topLayout->addSpacing(4);

    m_searchInput = new QLineEdit(topBar);
    m_searchInput->setObjectName(QStringLiteral("searchInput"));
    m_searchInput->setPlaceholderText(tr("Search"));
    m_searchInput->setClearButtonEnabled(true);
    m_searchInput->setFixedWidth(220);
    m_searchInput->setFixedHeight(24);
    connect(m_searchInput, &QLineEdit::textChanged, this, [this](const QString &text) {
        if (text.isEmpty()) {
            m_searchTimer->stop();
            m_searchQuery.clear();
            applyCurrentView();
        } else {
            m_searchQuery = text;
            m_searchTimer->start();
        }
    });
    topLayout->addWidget(m_searchInput, 0, Qt::AlignVCenter);
    topLayout->addStretch();

    m_statsLabel = new QLabel(tr("0 tracks, 0:00 total time, 0.0 MB"), topBar);
    m_statsLabel->setObjectName(QStringLiteral("statsLabel"));
    topLayout->addWidget(m_statsLabel, 0, Qt::AlignVCenter);
    layout->addWidget(topBar);

    m_coverCache = new CoverCache(this);
    m_trackModel = new TrackListModel(this);
    m_playlistModel = new PlaylistTracksModel(this);
    m_treeModel = new LibraryTreeModel(this);
    m_trackDelegate = new AlbumTrackDelegate(m_trackModel, m_coverCache, this);

    m_splitter = new QSplitter(Qt::Horizontal, central);
    m_splitter->setObjectName(QStringLiteral("mainSplitter"));
    m_splitter->setHandleWidth(1);

    m_sidebarView = new SidebarTreeView(m_splitter);
    m_sidebarView->setObjectName(QStringLiteral("sidebarView"));
    m_sidebarView->setModel(m_treeModel);
    m_sidebarView->setHeaderHidden(true);
    m_sidebarView->setIndentation(14);
    m_sidebarView->setAnimated(false);
    m_sidebarView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_sidebarView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_sidebarView->setExpandsOnDoubleClick(false);
    m_sidebarView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_sidebarView->setMinimumWidth(160);

    m_viewStack = new QStackedWidget(m_splitter);

    m_tracksView = new QListView(m_viewStack);
    m_tracksView->setObjectName(QStringLiteral("trackListView"));
    m_tracksView->setModel(m_trackModel);
    m_tracksView->setItemDelegate(m_trackDelegate);
    m_tracksView->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_tracksView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_tracksView->setSelectionMode(QAbstractItemView::NoSelection);
    m_tracksView->setUniformItemSizes(false);
    m_tracksView->setResizeMode(QListView::Adjust);
    m_tracksView->viewport()->setMouseTracking(true);
    m_tracksView->setFrameShape(QFrame::NoFrame);
    m_tracksView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tracksView->viewport()->installEventFilter(this);

    m_playlistView = new QListView(m_viewStack);
    m_playlistView->setObjectName(QStringLiteral("playlistView"));
    m_playlistView->setModel(m_playlistModel);
    m_playlistView->setSelectionMode(QAbstractItemView::SingleSelection);
    m_playlistView->setDragEnabled(true);
    m_playlistView->setAcceptDrops(true);
    m_playlistView->setDropIndicatorShown(true);
    m_playlistView->setDragDropMode(QAbstractItemView::InternalMove);
    m_playlistView->setDefaultDropAction(Qt::MoveAction);
    m_playlistView->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_playlistView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_playlistView->setFrameShape(QFrame::NoFrame);
    m_playlistView->setContextMenuPolicy(Qt::CustomContextMenu);

    m_viewStack->addWidget(m_tracksView);
    m_viewStack->addWidget(m_playlistView);
    m_viewStack->setCurrentWidget(m_tracksView);

    m_splitter->addWidget(m_sidebarView);
    m_splitter->addWidget(m_viewStack);
    m_splitter->setSizes({210, 770});
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    layout->addWidget(m_splitter, 1);

    m_player = new AudioPlayer(this);
    m_transportBar = new TransportBar(m_player, central);
    layout->addWidget(m_transportBar);

    m_mpris = new MprisService(this);
    connect(m_mpris, &MprisService::raiseRequested, this, [this]() {
        showNormal();
        raise();
        activateWindow();
    });
    connect(m_mpris, &MprisService::quitRequested, this, &QWidget::close);
    connect(m_mpris, &MprisService::playRequested, m_player, &AudioPlayer::play);
    connect(m_mpris, &MprisService::pauseRequested, m_player, &AudioPlayer::pause);
    connect(m_mpris, &MprisService::playPauseRequested, m_player, &AudioPlayer::togglePlayPause);
    connect(m_mpris, &MprisService::stopRequested, m_player, &AudioPlayer::stop);
    connect(m_mpris, &MprisService::nextRequested, this, [this]() {
        if (auto next = m_queue.advanceNext())
            playTrack(*next);
    });
    connect(m_mpris, &MprisService::previousRequested, this, [this]() {
        if (m_player->positionSeconds() > 3.0) {
            m_player->seekSeconds(0.0);
        } else if (auto prev = m_queue.stepPrevious()) {
            playTrack(*prev);
        }
    });
    connect(m_mpris, &MprisService::seekRequested, this, [this](double offset) {
        const double target = std::max(0.0, m_player->positionSeconds() + offset);
        m_player->seekSeconds(target);
        m_mpris->notifySeeked(target);
    });
    connect(m_mpris, &MprisService::setPositionRequested, this, [this](double position) {
        m_player->seekSeconds(position);
        m_mpris->notifySeeked(position);
    });
    connect(m_mpris, &MprisService::volumeRequested, m_player, &AudioPlayer::setVolume);
    connect(m_mpris, &MprisService::shuffleRequested, this, [this](bool enabled) {
        m_transportBar->setShuffleChecked(enabled);
        m_queue.setShuffle(enabled);
        m_settings.setShuffle(enabled);
        syncNextQueuedFile();
        m_mpris->setShuffle(enabled);
    });
    connect(m_mpris, &MprisService::repeatRequested, this, [this](bool enabled) {
        m_transportBar->setRepeatChecked(enabled);
        m_queue.setRepeat(enabled);
        m_settings.setRepeat(enabled);
        syncNextQueuedFile();
        m_mpris->setRepeat(enabled);
    });

    setCentralWidget(central);

    m_scanProgress = new QProgressBar(this);
    m_scanProgress->setMaximumWidth(200);
    m_scanProgress->hide();
    statusBar()->addPermanentWidget(m_scanProgress);
    statusBar()->hide();
    connect(statusBar(), &QStatusBar::messageChanged, this, [this](const QString &msg) {
        updateStatusBarVisibility(!msg.isEmpty());
    });

    connect(m_coverCache, &CoverCache::coverReady, this, [this](const QString &) {
        if (m_tracksView)
            m_tracksView->viewport()->update();
    });
    connect(m_sidebarView, &QTreeView::clicked, this, [this](const QModelIndex &index) {
        const LibraryTreeModel::FilterSelection selection = m_treeModel->selectionForIndex(index);
        m_currentSelection = selection;
        if (selection.kind == LibraryTreeModel::NodeKind::ArtistsRoot
            || selection.kind == LibraryTreeModel::NodeKind::GenresRoot
            || selection.kind == LibraryTreeModel::NodeKind::FoldersRoot
            || selection.kind == LibraryTreeModel::NodeKind::PlaylistsRoot) {
            if (m_sidebarView->isExpanded(index))
                m_sidebarView->collapse(index);
            else
                m_sidebarView->expand(index);
        }
        applyCurrentView();
    });
    connect(m_sidebarView, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex index = m_sidebarView->indexAt(pos);
        if (!index.isValid())
            return;
        const LibraryTreeModel::FilterSelection selection = m_treeModel->selectionForIndex(index);
        QMenu menu(this);
        if (selection.kind == LibraryTreeModel::NodeKind::PlaylistsRoot) {
            QAction *newAction = menu.addAction(tr("New Playlist..."));
            connect(newAction, &QAction::triggered, this, [this]() {
                createPlaylistInteractive();
            });
        } else if (selection.kind == LibraryTreeModel::NodeKind::Playlist) {
            const qint64 playlistId = selection.playlistId;
            QAction *renameAction = menu.addAction(tr("Rename..."));
            connect(renameAction, &QAction::triggered, this, [this, playlistId]() {
                renamePlaylistInteractive(playlistId);
            });
            QAction *deleteAction = menu.addAction(tr("Delete..."));
            connect(deleteAction, &QAction::triggered, this, [this, playlistId]() {
                deletePlaylistInteractive(playlistId);
            });
        } else {
            return;
        }
        menu.exec(m_sidebarView->viewport()->mapToGlobal(pos));
    });
    connect(m_tracksView, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex index = m_tracksView->indexAt(pos);
        if (!index.isValid())
            return;
        const std::optional<Track> track = m_trackDelegate->trackAtPoint(
            m_tracksView->visualRect(index), index, pos);
        if (!track)
            return;
        const Track selectedTrack = *track;
        QMenu menu(this);
        QMenu *addMenu = menu.addMenu(tr("Add to Playlist"));
        for (const Playlist &playlist : m_playlists) {
            QAction *action = addMenu->addAction(playlist.name);
            const qint64 playlistId = playlist.id;
            const QString playlistName = playlist.name;
            connect(action, &QAction::triggered, this, [this, playlistId, playlistName, selectedTrack]() {
                addTrackToPlaylist(playlistId, playlistName, selectedTrack);
            });
        }
        if (!m_playlists.isEmpty())
            addMenu->addSeparator();
        QAction *newAction = addMenu->addAction(tr("New Playlist..."));
        connect(newAction, &QAction::triggered, this, [this, selectedTrack]() {
            createPlaylistInteractive(selectedTrack, false);
        });
        menu.exec(m_tracksView->viewport()->mapToGlobal(pos));
    });
    connect(m_playlistView, &QListView::doubleClicked, this, [this](const QModelIndex &index) {
        if (!index.isValid())
            return;
        const QVector<Track> tracks = m_playlistModel->tracks();
        if (index.row() < 0 || index.row() >= tracks.size())
            return;
        m_queue.setQueue(tracks, index.row());
        refreshNowPlayingIfActive();
        playTrack(tracks.at(index.row()));
    });
    connect(m_playlistModel, &PlaylistTracksModel::orderChanged, this,
            [this](const QVector<qint64> &trackIds) {
                if (!m_currentSelection
                    || m_currentSelection->kind != LibraryTreeModel::NodeKind::Playlist) {
                    return;
                }
                if (!m_db.replacePlaylistItems(m_currentSelection->playlistId, trackIds))
                    statusBar()->showMessage(m_db.lastError());
            });
    connect(m_playlistView, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex index = m_playlistView->indexAt(pos);
        if (!index.isValid())
            return;
        QMenu menu(this);
        QAction *removeAction = menu.addAction(tr("Remove from Playlist"));
        const int row = index.row();
        connect(removeAction, &QAction::triggered, this, [this, row]() {
            removeSelectedPlaylistTrack(row);
        });
        menu.exec(m_playlistView->viewport()->mapToGlobal(pos));
    });
    auto *deleteShortcut = new QShortcut(QKeySequence::Delete, m_playlistView);
    deleteShortcut->setContext(Qt::WidgetShortcut);
    connect(deleteShortcut, &QShortcut::activated, this, [this]() {
        const QModelIndex index = m_playlistView->currentIndex();
        if (index.isValid())
            removeSelectedPlaylistTrack(index.row());
    });
    connect(m_trackDelegate, &AlbumTrackDelegate::trackActivated, this,
            [this](const QString &filePath, qint64 trackId) {
                if (m_currentSelection
                    && m_currentSelection->kind == LibraryTreeModel::NodeKind::NowPlaying
                    && m_searchQuery.isEmpty()) {
                    const QVector<Track> &queued = m_queue.tracks();
                    for (int i = 0; i < queued.size(); ++i) {
                        if (queued.at(i).id == trackId) {
                            if (m_queue.jumpToIndex(i))
                                playTrack(queued.at(i));
                            return;
                        }
                    }
                }

                const QVector<Track> list = m_trackModel->flattenedTracks();
                int index = -1;
                for (int i = 0; i < list.size(); ++i) {
                    if (list.at(i).id == trackId) {
                        index = i;
                        break;
                    }
                }
                if (index < 0) {
                    for (int i = 0; i < list.size(); ++i) {
                        if (list.at(i).path == filePath) {
                            index = i;
                            break;
                        }
                    }
                }
                if (index >= 0) {
                    m_queue.setQueue(list, index);
                    refreshNowPlayingIfActive();
                    playTrack(list.at(index));
                } else {
                    m_queue.clear();
                    m_player->setNextFile(QString());
                    refreshNowPlayingIfActive();
                    loadFile(filePath, trackId);
                }
            });
    connect(m_trackDelegate, &AlbumTrackDelegate::ratingChanged, this,
            [this](qint64 trackId, int newRating) {
                if (!m_db.setRating(trackId, newRating)) {
                    statusBar()->showMessage(m_db.lastError());
                    return;
                }
                m_trackModel->updateTrackRating(trackId, newRating);
                m_playlistModel->updateTrackRating(trackId, newRating);
                for (Track &track : m_allTracks) {
                    if (track.id == trackId) {
                        track.rating = newRating;
                        break;
                    }
                }
                m_queue.updateTrackRating(trackId, newRating);
            });
    connect(m_player, &AudioPlayer::stateChanged, this,
            [this](AudioPlayer::PlaybackState state) {
                m_mpris->setPlaybackState(state);
                if (state == AudioPlayer::PlaybackState::Stopped) {
                    m_trackDelegate->setPlayingTrackId(-1);
                    m_playlistModel->setPlayingTrackId(-1);
                    if (m_tracksView)
                        m_tracksView->viewport()->update();
                    m_mpris->setTrack(nullptr, QString(), QString());
                }
            });
    connect(m_player, &AudioPlayer::positionChanged, this, [this](double seconds) {
        m_mpris->setPositionSeconds(seconds);
    });
    connect(m_player, &AudioPlayer::errorOccurred, this, [this](const QString &message) {
        statusBar()->showMessage(message);
    });
    connect(m_player, &AudioPlayer::trackAdvancedGaplessly, this,
            [this](const QString &) {
                if (auto next = m_queue.advanceNext()) {
                    updateActiveTrackUi(*next);
                    syncNextQueuedFile();
                }
            });
    connect(m_player, &AudioPlayer::trackEnded, this, [this]() {
        if (auto next = m_queue.advanceNext()) {
            playTrack(*next);
        } else {
            if (m_trackDelegate)
                m_trackDelegate->setPlayingTrackId(-1);
            if (m_playlistModel)
                m_playlistModel->setPlayingTrackId(-1);
            if (m_tracksView)
                m_tracksView->viewport()->update();
        }
    });

    connect(m_transportBar, &TransportBar::nextClicked, this, [this]() {
        if (auto next = m_queue.advanceNext())
            playTrack(*next);
    });
    connect(m_transportBar, &TransportBar::previousClicked, this, [this]() {
        if (m_player->positionSeconds() > 3.0) {
            m_player->seekSeconds(0.0);
        } else if (auto prev = m_queue.stepPrevious()) {
            playTrack(*prev);
        }
    });
    connect(m_transportBar, &TransportBar::shuffleToggled, this, [this](bool enabled) {
        m_queue.setShuffle(enabled);
        m_settings.setShuffle(enabled);
        syncNextQueuedFile();
        m_mpris->setShuffle(enabled);
    });
    connect(m_transportBar, &TransportBar::repeatToggled, this, [this](bool enabled) {
        m_queue.setRepeat(enabled);
        m_settings.setRepeat(enabled);
        syncNextQueuedFile();
        m_mpris->setRepeat(enabled);
    });
    connect(m_transportBar, &TransportBar::equalizerClicked, this, [this]() {
        EqualizerDialog dialog(m_settings.isEqualizerEnabled(),
                               m_settings.equalizerPreampDb(),
                               m_settings.equalizerGainsDb(),
                               this);
        connect(&dialog, &EqualizerDialog::equalizerChanged, this,
                [this](bool enabled, double preampDb, const std::array<double, 10> &gainsDb) {
                    m_settings.setEqualizerEnabled(enabled);
                    m_settings.setEqualizerPreampDb(preampDb);
                    m_settings.setEqualizerGainsDb(gainsDb);
                    m_player->setEqualizer(enabled, preampDb, gainsDb);
                    m_transportBar->setEqualizerActive(enabled);
                });
        dialog.exec();
    });

    m_scanner = new LibraryScanner(this);
    connect(m_scanner, &LibraryScanner::scanProgress, this,
            [this](int done, int total, const QString &currentFileName) {
                if (total > 0)
                    m_scanProgress->setRange(0, total);
                m_scanProgress->setValue(done);
                m_scanProgress->show();
                statusBar()->showMessage(tr("Scanning: %1").arg(currentFileName));
            });
    connect(m_scanner, &LibraryScanner::scanFinished, this,
            [this](const ScanSummary &summary) {
                m_scanProgress->hide();
                updateLibraryActions(true);
                if (summary.canceled) {
                    statusBar()->showMessage(tr("Scan canceled"));
                    updateStatusBarVisibility(true);
                    return;
                }
                if (m_coverCache)
                    m_coverCache->clear();
                reloadLibraryView();
                QString message = tr("Scan complete: %1 added, %2 updated, %3 unchanged, %4 removed")
                    .arg(summary.added)
                    .arg(summary.updated)
                    .arg(summary.unchanged)
                    .arg(summary.removed);
                if (summary.errors > 0)
                    message += tr(", %1 errors").arg(summary.errors);
                statusBar()->showMessage(message);
                updateStatusBarVisibility(true);
            });
    connect(m_scanner, &LibraryScanner::scanFailed, this, [this](const QString &error) {
        m_scanProgress->hide();
        updateLibraryActions(true);
        statusBar()->showMessage(error);
        updateStatusBarVisibility(true);
    });

    if (!m_player->initialize()) {
        setOpenEnabled(false);
        m_transportBar->setEnabled(false);
    }

    const bool eqEnabled = m_settings.isEqualizerEnabled();
    m_player->setEqualizer(eqEnabled, m_settings.equalizerPreampDb(), m_settings.equalizerGainsDb());
    m_transportBar->setEqualizerActive(eqEnabled);

    m_player->setVolume(m_settings.volume());
    m_player->setMuted(m_settings.isMuted());
    m_queue.setShuffle(m_settings.isShuffle());
    m_queue.setRepeat(m_settings.isRepeat());
    m_transportBar->setShuffleChecked(m_settings.isShuffle());
    m_transportBar->setRepeatChecked(m_settings.isRepeat());
    connect(m_player, &AudioPlayer::volumeChanged, this, [this](int volume) {
        m_settings.setVolume(volume);
        m_mpris->setVolume(volume);
    });
    m_mpris->setVolume(m_settings.volume());
    m_mpris->setShuffle(m_settings.isShuffle());
    m_mpris->setRepeat(m_settings.isRepeat());
    m_mpris->setPlaybackState(AudioPlayer::PlaybackState::Stopped);
    m_mpris->registerOnSessionBus();
    connect(m_player, &AudioPlayer::mutedChanged, this, [this](bool muted) {
        m_settings.setMuted(muted);
    });

    if (!m_db.open(LibraryDb::defaultDatabasePath())) {
        statusBar()->showMessage(m_db.lastError());
    } else {
        reloadLibraryView();
    }
    updateLibraryActions();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_settings.setWindowGeometry(saveGeometry());
    if (m_scanner)
        m_scanner->cancelAndWait();
    QMainWindow::closeEvent(event);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (m_tracksView && watched == m_tracksView->viewport() && event->type() == QEvent::Leave) {
        if (m_trackDelegate)
            m_trackDelegate->clearHover();
        m_tracksView->viewport()->update();
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::setOpenEnabled(bool enabled)
{
    m_openAction->setEnabled(enabled);
}

void MainWindow::updateLibraryActions(bool forceIdle)
{
    const bool dbOk = m_db.isOpen();
    const bool busy = !forceIdle && m_scanner && m_scanner->isRunning();
    const bool canAdd = dbOk && !busy;
    const bool canRescan = dbOk && !busy && !m_settings.libraryFolders().isEmpty();

    m_addFolderAction->setEnabled(canAdd);
    m_manageFoldersAction->setEnabled(canAdd);
    m_rescanAction->setEnabled(canRescan);
}

void MainWindow::reloadLibraryView()
{
    m_allTracks = m_db.fetchAllTracks();
    m_playlists = m_db.fetchPlaylists();
    m_treeModel->populate(m_allTracks, m_settings.libraryFolders(), m_playlists);

    bool playlistMissing = false;
    if (m_currentSelection && m_currentSelection->kind == LibraryTreeModel::NodeKind::Playlist) {
        playlistMissing = true;
        for (const Playlist &playlist : m_playlists) {
            if (playlist.id == m_currentSelection->playlistId) {
                playlistMissing = false;
                break;
            }
        }
    }

    const QModelIndex artistsIndex = m_treeModel->artistsRootIndex();
    if (!m_currentSelection || playlistMissing) {
        m_currentSelection = m_treeModel->selectionForIndex(artistsIndex);
        m_sidebarView->expand(artistsIndex);
        m_sidebarView->setCurrentIndex(artistsIndex);
    } else if (m_currentSelection->kind == LibraryTreeModel::NodeKind::Playlist) {
        const QModelIndex playlistIndex = m_treeModel->playlistIndex(m_currentSelection->playlistId);
        if (playlistIndex.isValid()) {
            const QModelIndex playlistsRoot = m_treeModel->playlistsRootIndex();
            if (playlistsRoot.isValid())
                m_sidebarView->expand(playlistsRoot);
            m_sidebarView->setCurrentIndex(playlistIndex);
        }
    }
    applyCurrentView();
}

void MainWindow::applyCurrentView()
{
    if (!m_searchQuery.isEmpty()) {
        QVector<Track> filtered;
        for (const Track &track : m_allTracks) {
            if (trackMatchesSearch(track, m_searchScope, m_searchQuery))
                filtered.append(track);
        }
        m_viewStack->setCurrentWidget(m_tracksView);
        m_trackModel->setTracks(filtered);
        const LibraryStats stats = m_trackModel->stats();
        m_statsLabel->setText(tr("%1 tracks, %2 total time, %3 MB")
            .arg(stats.trackCount)
            .arg(formatDuration(stats.totalDurationSec))
            .arg(formatSizeMb(stats.totalSizeBytes)));
        return;
    }

    const LibraryTreeModel::FilterSelection selection = m_currentSelection.value_or(
        LibraryTreeModel::FilterSelection());
    if (selection.kind == LibraryTreeModel::NodeKind::Playlist) {
        const QVector<Track> items = m_db.fetchPlaylistTracks(selection.playlistId);
        m_playlistModel->setTracks(items);
        m_playlistModel->setPlayingTrackId(m_trackDelegate->playingTrackId());
        m_viewStack->setCurrentWidget(m_playlistView);
        const LibraryStats stats = m_playlistModel->stats();
        m_statsLabel->setText(tr("%1 tracks, %2 total time, %3 MB")
            .arg(stats.trackCount)
            .arg(formatDuration(stats.totalDurationSec))
            .arg(formatSizeMb(stats.totalSizeBytes)));
        return;
    }

    QVector<Track> filtered;
    switch (selection.kind) {
    case LibraryTreeModel::NodeKind::NowPlaying:
        filtered = m_queue.tracks();
        break;
    case LibraryTreeModel::NodeKind::ArtistsRoot:
    case LibraryTreeModel::NodeKind::GenresRoot:
    case LibraryTreeModel::NodeKind::FoldersRoot:
    case LibraryTreeModel::NodeKind::PlaylistsRoot:
        filtered = m_allTracks;
        break;
    case LibraryTreeModel::NodeKind::Artist:
        for (const Track &track : m_allTracks) {
            if (effectiveArtist(track).compare(selection.artist, Qt::CaseInsensitive) == 0)
                filtered.append(track);
        }
        break;
    case LibraryTreeModel::NodeKind::ArtistAlbum:
        for (const Track &track : m_allTracks) {
            if (effectiveArtist(track).compare(selection.artist, Qt::CaseInsensitive) == 0
                && effectiveAlbum(track).compare(selection.album, Qt::CaseInsensitive) == 0) {
                filtered.append(track);
            }
        }
        break;
    case LibraryTreeModel::NodeKind::Genre:
        for (const Track &track : m_allTracks) {
            if (effectiveGenre(track).compare(selection.genre, Qt::CaseInsensitive) == 0)
                filtered.append(track);
        }
        break;
    case LibraryTreeModel::NodeKind::Folder: {
        const QString folderPath = selection.folderPath;
        const QString prefix = folderPath.endsWith(QLatin1Char('/'))
            ? folderPath
            : folderPath + QLatin1Char('/');
        for (const Track &track : m_allTracks) {
            if (track.dirPath == folderPath || track.dirPath.startsWith(prefix))
                filtered.append(track);
        }
        break;
    }
    case LibraryTreeModel::NodeKind::Playlist:
        break;
    }

    m_viewStack->setCurrentWidget(m_tracksView);
    m_trackModel->setTracks(filtered);
    const LibraryStats stats = m_trackModel->stats();
    m_statsLabel->setText(tr("%1 tracks, %2 total time, %3 MB")
        .arg(stats.trackCount)
        .arg(formatDuration(stats.totalDurationSec))
        .arg(formatSizeMb(stats.totalSizeBytes)));
}

void MainWindow::reloadPlaylists(std::optional<qint64> selectPlaylistId)
{
    bool artistsExpanded = false;
    bool genresExpanded = false;
    bool foldersExpanded = false;
    const int oldTopRows = m_treeModel->rowCount();
    for (int i = 0; i < oldTopRows; ++i) {
        const QModelIndex index = m_treeModel->index(i, 0);
        const LibraryTreeModel::FilterSelection selection = m_treeModel->selectionForIndex(index);
        if (selection.kind == LibraryTreeModel::NodeKind::ArtistsRoot)
            artistsExpanded = m_sidebarView->isExpanded(index);
        else if (selection.kind == LibraryTreeModel::NodeKind::GenresRoot)
            genresExpanded = m_sidebarView->isExpanded(index);
        else if (selection.kind == LibraryTreeModel::NodeKind::FoldersRoot)
            foldersExpanded = m_sidebarView->isExpanded(index);
    }

    m_playlists = m_db.fetchPlaylists();
    m_treeModel->populate(m_allTracks, m_settings.libraryFolders(), m_playlists);

    const int newTopRows = m_treeModel->rowCount();
    for (int i = 0; i < newTopRows; ++i) {
        const QModelIndex index = m_treeModel->index(i, 0);
        const LibraryTreeModel::FilterSelection selection = m_treeModel->selectionForIndex(index);
        if (selection.kind == LibraryTreeModel::NodeKind::ArtistsRoot && artistsExpanded)
            m_sidebarView->expand(index);
        else if (selection.kind == LibraryTreeModel::NodeKind::GenresRoot && genresExpanded)
            m_sidebarView->expand(index);
        else if (selection.kind == LibraryTreeModel::NodeKind::FoldersRoot && foldersExpanded)
            m_sidebarView->expand(index);
    }

    const QModelIndex playlistsRoot = m_treeModel->playlistsRootIndex();
    if (playlistsRoot.isValid())
        m_sidebarView->expand(playlistsRoot);

    bool selected = false;
    if (selectPlaylistId) {
        const QModelIndex index = m_treeModel->playlistIndex(*selectPlaylistId);
        if (index.isValid()) {
            m_currentSelection = m_treeModel->selectionForIndex(index);
            m_sidebarView->setCurrentIndex(index);
            selected = true;
        }
    }

    if (!selected && m_currentSelection
        && m_currentSelection->kind == LibraryTreeModel::NodeKind::Playlist) {
        const QModelIndex index = m_treeModel->playlistIndex(m_currentSelection->playlistId);
        if (index.isValid()) {
            m_sidebarView->setCurrentIndex(index);
            selected = true;
        } else {
            const QModelIndex artistsIndex = m_treeModel->artistsRootIndex();
            m_currentSelection = m_treeModel->selectionForIndex(artistsIndex);
            m_sidebarView->expand(artistsIndex);
            m_sidebarView->setCurrentIndex(artistsIndex);
            selected = true;
        }
    }

    if (!selected && m_currentSelection) {
        const LibraryTreeModel::NodeKind kind = m_currentSelection->kind;
        if (kind == LibraryTreeModel::NodeKind::NowPlaying
            || kind == LibraryTreeModel::NodeKind::ArtistsRoot
            || kind == LibraryTreeModel::NodeKind::GenresRoot
            || kind == LibraryTreeModel::NodeKind::FoldersRoot
            || kind == LibraryTreeModel::NodeKind::PlaylistsRoot) {
            for (int i = 0; i < newTopRows; ++i) {
                const QModelIndex index = m_treeModel->index(i, 0);
                if (m_treeModel->selectionForIndex(index).kind == kind) {
                    m_currentSelection = m_treeModel->selectionForIndex(index);
                    m_sidebarView->setCurrentIndex(index);
                    break;
                }
            }
        }
    }

    applyCurrentView();
}

void MainWindow::createPlaylistInteractive(std::optional<Track> trackToAdd, bool selectCreated)
{
    bool ok = false;
    const QString name = QInputDialog::getText(
        this, tr("New Playlist"), tr("Playlist name:"), QLineEdit::Normal, QString(), &ok);
    if (!ok)
        return;

    const std::optional<qint64> playlistId = m_db.createPlaylist(name);
    if (!playlistId) {
        statusBar()->showMessage(m_db.lastError());
        return;
    }

    if (trackToAdd && !m_db.appendTrackToPlaylist(*playlistId, trackToAdd->id))
        statusBar()->showMessage(m_db.lastError());

    reloadPlaylists(selectCreated ? playlistId : std::nullopt);
    if (trackToAdd)
        statusBar()->showMessage(tr("Added to %1").arg(name.trimmed()));
}

void MainWindow::renamePlaylistInteractive(qint64 playlistId)
{
    QString currentName;
    for (const Playlist &playlist : m_playlists) {
        if (playlist.id == playlistId) {
            currentName = playlist.name;
            break;
        }
    }

    bool ok = false;
    const QString name = QInputDialog::getText(
        this, tr("Rename Playlist"), tr("Playlist name:"), QLineEdit::Normal, currentName, &ok);
    if (!ok)
        return;

    if (!m_db.renamePlaylist(playlistId, name)) {
        statusBar()->showMessage(m_db.lastError());
        return;
    }
    reloadPlaylists(playlistId);
}

void MainWindow::deletePlaylistInteractive(qint64 playlistId)
{
    QString name;
    for (const Playlist &playlist : m_playlists) {
        if (playlist.id == playlistId) {
            name = playlist.name;
            break;
        }
    }

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        tr("Delete Playlist"),
        tr("Delete playlist \"%1\"?").arg(name),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    if (!m_db.deletePlaylist(playlistId)) {
        statusBar()->showMessage(m_db.lastError());
        return;
    }
    reloadPlaylists();
}

void MainWindow::addTrackToPlaylist(qint64 playlistId, const QString &playlistName, const Track &track)
{
    if (!m_db.appendTrackToPlaylist(playlistId, track.id)) {
        statusBar()->showMessage(m_db.lastError());
        return;
    }
    if (m_currentSelection
        && m_currentSelection->kind == LibraryTreeModel::NodeKind::Playlist
        && m_currentSelection->playlistId == playlistId) {
        applyCurrentView();
    }
    statusBar()->showMessage(tr("Added to %1").arg(playlistName));
}

void MainWindow::removeSelectedPlaylistTrack(int row)
{
    if (!m_currentSelection
        || m_currentSelection->kind != LibraryTreeModel::NodeKind::Playlist) {
        return;
    }
    if (row < 0 || row >= m_playlistModel->rowCount())
        return;

    const qint64 playlistId = m_currentSelection->playlistId;
    m_playlistModel->removeRowAt(row);
    if (!m_db.replacePlaylistItems(playlistId, m_playlistModel->trackIds()))
        statusBar()->showMessage(m_db.lastError());

    const LibraryStats stats = m_playlistModel->stats();
    m_statsLabel->setText(tr("%1 tracks, %2 total time, %3 MB")
        .arg(stats.trackCount)
        .arg(formatDuration(stats.totalDurationSec))
        .arg(formatSizeMb(stats.totalSizeBytes)));
}

void MainWindow::refreshNowPlayingIfActive()
{
    if (!m_searchQuery.isEmpty())
        return;
    if (!m_currentSelection
        || m_currentSelection->kind != LibraryTreeModel::NodeKind::NowPlaying) {
        return;
    }
    applyCurrentView();
}

void MainWindow::syncNextQueuedFile()
{
    if (!m_player)
        return;
    const std::optional<Track> next = m_queue.peekNext();
    m_player->setNextFile(next ? next->path : QString());
}

void MainWindow::addLibraryFolder()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Add Music Folder"));
    if (dir.isEmpty())
        return;

    m_settings.addLibraryFolder(dir);
    updateLibraryActions();
    startScan();
}

void MainWindow::manageLibraryFolders()
{
    FoldersDialog dialog(this);
    dialog.setFolders(m_settings.libraryFolders());

    bool folderAdded = false;
    bool folderRemoved = false;

    connect(&dialog, &FoldersDialog::folderAdded, this, [&](const QString &dir) {
        if (m_settings.addLibraryFolder(dir))
            folderAdded = true;
    });
    connect(&dialog, &FoldersDialog::folderRemoved, this, [&](const QString &dir) {
        m_settings.removeLibraryFolder(dir);
        if (!m_db.deleteTracksUnderFolder(dir, m_settings.libraryFolders()))
            statusBar()->showMessage(m_db.lastError());
        folderRemoved = true;
    });

    dialog.exec();

    if (folderRemoved) {
        reloadLibraryView();
        const std::optional<Track> current = m_queue.currentTrack();
        if (current && current->id >= 0) {
            bool stillPresent = false;
            for (const Track &track : m_allTracks) {
                if (track.id == current->id) {
                    stillPresent = true;
                    break;
                }
            }
            if (!stillPresent) {
                m_queue.clear();
                m_player->setNextFile(QString());
                refreshNowPlayingIfActive();
            }
        }
        updateLibraryActions();
    }
    if (folderAdded)
        startScan();
}

void MainWindow::startScan()
{
    if (!m_db.isOpen() || !m_scanner || m_scanner->isRunning())
        return;

    const QStringList folders = m_settings.libraryFolders();
    if (folders.isEmpty()) {
        statusBar()->showMessage(tr("No music folders configured"));
        return;
    }

    m_scanProgress->setRange(0, 0);
    m_scanProgress->show();
    m_scanner->startScan(LibraryDb::defaultDatabasePath(), folders);
    statusBar()->show();
    updateLibraryActions();
}

void MainWindow::updateStatusBarVisibility(bool hasMessage)
{
    const bool scanning = m_scanner && m_scanner->isRunning();
    statusBar()->setVisible(hasMessage || scanning);
}

void MainWindow::openFileDialog()
{
    const QString filePath = QFileDialog::getOpenFileName(
        this,
        tr("Open Audio File"),
        QString(),
        tr("Audio Files (*.mp3 *.flac *.ogg *.oga *.opus *.m4a *.aac *.wav *.aiff *.aif *.wv *.ape *.mpc *.tta *.wma *.asf *.spx);;All Files (*)"));
    if (filePath.isEmpty())
        return;

    m_queue.clear();
    m_player->setNextFile(QString());
    refreshNowPlayingIfActive();
    loadFile(filePath, -1);
}

void MainWindow::loadFile(const QString &filePath, qint64 trackId)
{
    const QString label = formatTrackLabel(filePath);
    setWindowTitle(label + QStringLiteral(" \u2014 Shriek"));
    statusBar()->clearMessage();
    if (m_trackDelegate)
        m_trackDelegate->setPlayingTrackId(trackId);
    if (m_playlistModel)
        m_playlistModel->setPlayingTrackId(trackId);
    if (m_tracksView)
        m_tracksView->viewport()->update();
    if (trackId < 0)
        m_mpris->setTrack(nullptr, label, QString());
    m_player->loadFile(filePath);
}

void MainWindow::playTrack(const Track &track)
{
    loadFile(track.path, track.id);
    const QString artUrl = CoverCache::resolveArtUrlForTrack(track.dirPath, track.path);
    m_mpris->setTrack(&track, formatTrackLabel(track.path), artUrl);
    syncNextQueuedFile();
}

void MainWindow::updateActiveTrackUi(const Track &track)
{
    const QString label = formatTrackLabel(track.path);
    setWindowTitle(label + QStringLiteral(" \u2014 Shriek"));
    statusBar()->clearMessage();
    if (m_trackDelegate)
        m_trackDelegate->setPlayingTrackId(track.id);
    if (m_playlistModel)
        m_playlistModel->setPlayingTrackId(track.id);
    if (m_tracksView)
        m_tracksView->viewport()->update();
    const QString artUrl = CoverCache::resolveArtUrlForTrack(track.dirPath, track.path);
    m_mpris->setTrack(&track, label, artUrl);
}
