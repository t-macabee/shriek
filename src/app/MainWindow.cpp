#include "app/MainWindow.h"

#include <QAbstractButton>
#include <QAbstractItemModel>
#include <QAbstractSpinBox>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDataStream>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPaintEvent>
#include <QPainter>
#include <QPen>
#include <QPlainTextEdit>
#include <QPixmap>
#include <QProgressBar>
#include <QScrollBar>
#include <QSet>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <array>

#include <sqlite3.h>
#include <taglib/tstring.h>
#include <taglib/tversionnumber.h>

#include "app/Theme.h"
#include "audio/AudioPlayer.h"
#include "desktop/MprisService.h"
#include "library/AudioFileFilter.h"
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

class BalancedSideWidget final : public QWidget
{
public:
    using QWidget::QWidget;

    QSize sizeHint() const override
    {
        return QSize(0, QWidget::sizeHint().height());
    }
};

class EmptyHintListView final : public QListView
{
public:
    using QListView::QListView;

    void setEmptyHint(const QString &hint)
    {
        if (m_emptyHint == hint)
            return;
        m_emptyHint = hint;
        viewport()->update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QListView::paintEvent(event);
        const QAbstractItemModel *viewModel = model();
        if (m_emptyHint.isEmpty() || (viewModel && viewModel->rowCount() > 0))
            return;

        QPainter painter(viewport());
        QFont font = painter.font();
        font.setPointSizeF(10.0);
        painter.setFont(font);
        painter.setPen(QColor(QStringLiteral("#6e7688")));
        painter.drawText(viewport()->rect().adjusted(24, 24, -24, -24),
                         Qt::AlignCenter | Qt::TextWordWrap, m_emptyHint);
    }

private:
    QString m_emptyHint;
};

void setViewEmptyHint(QListView *view, const QString &hint)
{
    static_cast<EmptyHintListView *>(view)->setEmptyHint(hint);
}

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

QString formatTrackLabel(const Track &track)
{
    const QString artist = track.artist.trimmed();
    const QString title = track.title.trimmed();
    if (!artist.isEmpty() && !title.isEmpty())
        return artist + QStringLiteral(" - ") + title;
    if (!title.isEmpty())
        return title;
    return track.fileName.isEmpty() ? QFileInfo(track.path).fileName() : track.fileName;
}

QString formatStats(const LibraryStats &stats)
{
    const double mb = static_cast<double>(stats.totalSizeBytes) / (1024.0 * 1024.0);
    const QString sizeText = mb >= 1024.0
        ? QStringLiteral("%1 GB").arg(QString::number(mb / 1024.0, 'f', 2))
        : QStringLiteral("%1 MB").arg(QString::number(mb, 'f', 1));
    return QStringLiteral("%1 %2  \u00b7  %3  \u00b7  %4")
        .arg(stats.trackCount)
        .arg(stats.trackCount == 1 ? QStringLiteral("track") : QStringLiteral("tracks"))
        .arg(formatDuration(stats.totalDurationSec), sizeText);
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

QByteArray encodeSidebarSelection(const LibraryTreeModel::FilterSelection &selection)
{
    QByteArray data;
    QDataStream stream(&data, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_6_0);
    stream << static_cast<qint32>(selection.kind)
           << selection.artist
           << selection.album
           << selection.genre
           << selection.folderPath
           << selection.playlistId;
    return data;
}

std::optional<LibraryTreeModel::FilterSelection> decodeSidebarSelection(const QByteArray &data)
{
    if (data.isEmpty())
        return std::nullopt;

    QDataStream stream(data);
    stream.setVersion(QDataStream::Qt_6_0);
    qint32 kindValue = 0;
    LibraryTreeModel::FilterSelection selection;
    stream >> kindValue
           >> selection.artist
           >> selection.album
           >> selection.genre
           >> selection.folderPath
           >> selection.playlistId;
    if (stream.status() != QDataStream::Ok)
        return std::nullopt;
    if (kindValue < static_cast<qint32>(LibraryTreeModel::NodeKind::NowPlaying)
        || kindValue > static_cast<qint32>(LibraryTreeModel::NodeKind::Playlist)) {
        return std::nullopt;
    }
    selection.kind = static_cast<LibraryTreeModel::NodeKind>(kindValue);
    return selection;
}

bool widgetConsumesSpace(const QWidget *focus)
{
    if (!focus)
        return false;
    return qobject_cast<const QAbstractButton *>(focus)
        || qobject_cast<const QLineEdit *>(focus)
        || qobject_cast<const QTextEdit *>(focus)
        || qobject_cast<const QPlainTextEdit *>(focus)
        || qobject_cast<const QAbstractSpinBox *>(focus)
        || qobject_cast<const QComboBox *>(focus);
}

QString loopStatusForRepeatMode(PlaybackQueue::RepeatMode mode)
{
    switch (mode) {
    case PlaybackQueue::RepeatMode::One:
        return QStringLiteral("Track");
    case PlaybackQueue::RepeatMode::All:
        return QStringLiteral("Playlist");
    case PlaybackQueue::RepeatMode::Off:
        break;
    }
    return QStringLiteral("None");
}

}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    Theme::apply();

    const QStringList searchScopes = {
        QStringLiteral("All"),
        QStringLiteral("Artist"),
        QStringLiteral("Album"),
        QStringLiteral("Track")
    };
    const QString savedSearchScope = m_settings.searchScope();
    m_searchScope = searchScopes.contains(savedSearchScope) ? savedSearchScope : QStringLiteral("All");

    setWindowTitle(QStringLiteral("Shriek"));
    resize(980, 620);
    setMinimumSize(760, 420);
    setAcceptDrops(true);
    const QByteArray geometry = m_settings.windowGeometry();
    if (!geometry.isEmpty())
        restoreGeometry(geometry);

    QMenu *mainMenu = new QMenu(this);

    m_openAction = mainMenu->addAction(tr("&Open Files..."));
    m_openAction->setShortcut(QKeySequence(QKeySequence::Open));
    connect(m_openAction, &QAction::triggered, this, &MainWindow::openFileDialog);

    m_addFolderAction = mainMenu->addAction(tr("&Add Folder..."));
    connect(m_addFolderAction, &QAction::triggered, this, &MainWindow::addLibraryFolder);

    m_manageFoldersAction = mainMenu->addAction(tr("&Manage Folders..."));
    connect(m_manageFoldersAction, &QAction::triggered, this, &MainWindow::manageLibraryFolders);

    m_rescanAction = mainMenu->addAction(tr("Rescan Library"));
    connect(m_rescanAction, &QAction::triggered, this, &MainWindow::startScan);

    mainMenu->addSeparator();

    QAction *jumpAction = mainMenu->addAction(tr("&Jump to Playing Track"));
    jumpAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_J));
    connect(jumpAction, &QAction::triggered, this, &MainWindow::jumpToPlayingTrack);

    mainMenu->addSeparator();

    QAction *aboutAction = mainMenu->addAction(tr("&About Shriek"));
    connect(aboutAction, &QAction::triggered, this, &MainWindow::showAbout);

    mainMenu->addSeparator();

    QAction *quitAction = mainMenu->addAction(tr("&Quit"));
    quitAction->setShortcut(QKeySequence(QKeySequence::Quit));
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    addAction(m_openAction);
    addAction(jumpAction);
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
    topBar->setFixedHeight(46);

    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(10, 0, 10, 0);
    topLayout->setSpacing(8);

    auto *topLeft = new BalancedSideWidget(topBar);
    auto *topLeftLayout = new QHBoxLayout(topLeft);
    topLeftLayout->setContentsMargins(0, 0, 0, 0);
    topLeftLayout->setSpacing(8);

    auto *menuButton = new QToolButton(topLeft);
    menuButton->setObjectName(QStringLiteral("topMenuButton"));
    menuButton->setText(QStringLiteral("\u2630"));
    menuButton->setFixedSize(32, 32);
    menuButton->setPopupMode(QToolButton::InstantPopup);
    menuButton->setMenu(mainMenu);
    menuButton->setToolTip(tr("Menu"));
    menuButton->setAccessibleName(tr("Menu"));
    topLeftLayout->addWidget(menuButton, 0, Qt::AlignVCenter);

    auto *brandLabel = new QLabel(QStringLiteral("SHRIEK"), topLeft);
    brandLabel->setObjectName(QStringLiteral("brandLabel"));
    topLeftLayout->addWidget(brandLabel, 0, Qt::AlignVCenter);
    topLeftLayout->addStretch(1);
    topLayout->addWidget(topLeft, 1);

    auto *searchContainer = new QFrame(topBar);
    searchContainer->setObjectName(QStringLiteral("searchContainer"));
    searchContainer->setFixedSize(340, 30);
    auto *searchLayout = new QHBoxLayout(searchContainer);
    searchLayout->setContentsMargins(4, 0, 6, 0);
    searchLayout->setSpacing(4);

    m_searchScopeButton = new QToolButton(searchContainer);
    m_searchScopeButton->setObjectName(QStringLiteral("searchScopeButton"));
    m_searchScopeButton->setPopupMode(QToolButton::InstantPopup);
    m_searchScopeButton->setIcon(makeSearchIcon(13));
    m_searchScopeButton->setIconSize(QSize(13, 13));
    m_searchScopeButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_searchScopeButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_searchScopeButton->setFixedHeight(22);
    m_searchScopeButton->setToolTip(tr("Search scope"));
    auto *scopeMenu = new QMenu(m_searchScopeButton);
    m_searchScopeButton->setMenu(scopeMenu);
    auto *scopeGroup = new QActionGroup(this);
    scopeGroup->setExclusive(true);
    for (const QString &scope : searchScopes) {
        QAction *action = scopeMenu->addAction(scope);
        action->setCheckable(true);
        action->setChecked(scope == m_searchScope);
        scopeGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, scope]() {
            m_searchScope = scope;
            m_settings.setSearchScope(scope);
            m_searchScopeButton->setText(QStringLiteral("%1 \u25BE").arg(scope));
            m_searchTimer->stop();
            applyCurrentView();
        });
    }
    m_searchScopeButton->setText(QStringLiteral("%1 \u25BE").arg(m_searchScope));
    searchLayout->addWidget(m_searchScopeButton, 0, Qt::AlignVCenter);

    auto *searchDivider = new QFrame(searchContainer);
    searchDivider->setObjectName(QStringLiteral("searchDivider"));
    searchDivider->setFixedSize(1, 14);
    searchLayout->addWidget(searchDivider, 0, Qt::AlignVCenter);

    m_searchInput = new QLineEdit(searchContainer);
    m_searchInput->setObjectName(QStringLiteral("searchInput"));
    m_searchInput->setPlaceholderText(tr("Search library..."));
    m_searchInput->setClearButtonEnabled(true);
    m_searchInput->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_searchInput->setFixedHeight(22);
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
    searchLayout->addWidget(m_searchInput, 1, Qt::AlignVCenter);

    m_playPauseShortcut = new QShortcut(QKeySequence(Qt::Key_Space), this);
    connect(m_playPauseShortcut, &QShortcut::activated, this, [this]() {
        if (m_player)
            m_player->togglePlayPause();
    });
    const auto updatePlayPauseShortcut = [this](QWidget *focus) {
        if (m_playPauseShortcut)
            m_playPauseShortcut->setEnabled(!widgetConsumesSpace(focus));
    };
    connect(qApp, &QApplication::focusChanged, this,
            [updatePlayPauseShortcut](QWidget *, QWidget *now) {
                updatePlayPauseShortcut(now);
            });
    updatePlayPauseShortcut(QApplication::focusWidget());
    auto *focusSearchShortcut = new QShortcut(QKeySequence(QKeySequence::Find), this);
    connect(focusSearchShortcut, &QShortcut::activated, this, [this]() {
        m_searchInput->setFocus(Qt::ShortcutFocusReason);
        m_searchInput->selectAll();
    });

    topLayout->addWidget(searchContainer, 0, Qt::AlignVCenter);

    auto *topRight = new BalancedSideWidget(topBar);
    auto *topRightLayout = new QHBoxLayout(topRight);
    topRightLayout->setContentsMargins(0, 0, 0, 0);
    topRightLayout->setSpacing(0);
    topRightLayout->addStretch(1);

    m_statsLabel = new QLabel(formatStats({}), topRight);
    m_statsLabel->setObjectName(QStringLiteral("statsLabel"));
    topRightLayout->addWidget(m_statsLabel, 0, Qt::AlignVCenter);
    topLayout->addWidget(topRight, 1);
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
    m_sidebarView->setIndentation(18);
    m_sidebarView->setAnimated(false);
    m_sidebarView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_sidebarView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_sidebarView->setExpandsOnDoubleClick(false);
    m_sidebarView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_sidebarView->setMinimumWidth(160);

    m_viewStack = new QStackedWidget(m_splitter);

    m_tracksView = new EmptyHintListView(m_viewStack);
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

    m_playlistView = new EmptyHintListView(m_viewStack);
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
    setViewEmptyHint(m_tracksView,
                     tr("Use Menu \u2192 Add Folder... or drag a folder here to add music"));
    setViewEmptyHint(m_playlistView, tr("This playlist is empty"));

    m_viewStack->addWidget(m_tracksView);
    m_viewStack->addWidget(m_playlistView);
    m_viewStack->setCurrentWidget(m_tracksView);

    m_splitter->addWidget(m_sidebarView);
    m_splitter->addWidget(m_viewStack);
    m_splitter->setSizes({m_settings.sidebarWidth(), 750});
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    layout->addWidget(m_splitter, 1);

    m_player = new AudioPlayer(this);
    m_transportBar = new TransportBar(m_player, central);
    layout->addWidget(m_transportBar);

    m_mpris = new MprisService(this);
    connect(m_mpris, &MprisService::raiseRequested, this, &MainWindow::raiseToFront);
    connect(m_mpris, &MprisService::quitRequested, this, &QWidget::close);
    connect(m_mpris, &MprisService::playRequested, m_player, &AudioPlayer::play);
    connect(m_mpris, &MprisService::pauseRequested, m_player, &AudioPlayer::pause);
    connect(m_mpris, &MprisService::playPauseRequested, m_player, &AudioPlayer::togglePlayPause);
    connect(m_mpris, &MprisService::stopRequested, m_player, &AudioPlayer::stop);
    connect(m_mpris, &MprisService::nextRequested, this, [this]() {
        if (auto next = m_queue.advanceNext(true))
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
        m_player->seekSeconds(m_player->positionSeconds() + offset);
    });
    connect(m_mpris, &MprisService::setPositionRequested, this, [this](double position) {
        m_player->seekSeconds(position);
    });
    connect(m_player, &AudioPlayer::seeked, m_mpris, &MprisService::notifySeeked);
    connect(m_mpris, &MprisService::volumeRequested, m_player, &AudioPlayer::setVolume);
    connect(m_mpris, &MprisService::shuffleRequested, this, [this](bool enabled) {
        m_transportBar->setShuffleChecked(enabled);
        m_queue.setShuffle(enabled);
        m_settings.setShuffle(enabled);
        syncNextQueuedFile();
        m_mpris->setShuffle(enabled);
        updateMprisCapabilities();
    });
    connect(m_mpris, &MprisService::loopStatusRequested, this, [this](const QString &status) {
        PlaybackQueue::RepeatMode repeatMode = PlaybackQueue::RepeatMode::Off;
        if (status == QStringLiteral("Track"))
            repeatMode = PlaybackQueue::RepeatMode::One;
        else if (status == QStringLiteral("Playlist"))
            repeatMode = PlaybackQueue::RepeatMode::All;
        m_transportBar->setRepeatMode(repeatMode);
        m_queue.setRepeatMode(repeatMode);
        m_settings.setRepeatMode(repeatMode);
        syncNextQueuedFile();
        m_mpris->setLoopStatus(status);
        updateMprisCapabilities();
    });
    connect(m_mpris, &MprisService::openUriRequested, this, [this](const QString &uri) {
        const QUrl url(uri);
        if (url.isLocalFile())
            openExternalFiles({url.toLocalFile()});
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
    connect(m_coverCache, &CoverCache::artUrlReady, this,
            [this](const QString &trackPath, const QString &artUrl) {
                if (trackPath == m_player->currentFile())
                    m_mpris->setArtUrl(artUrl);
            });
    connect(m_sidebarView->selectionModel(), &QItemSelectionModel::currentChanged, this,
            [this](const QModelIndex &current, const QModelIndex &) {
                if (!current.isValid())
                    return;
                m_currentSelection = m_treeModel->selectionForIndex(current);
                if (m_searchInput && !m_searchInput->text().isEmpty()) {
                    m_searchInput->clear();
                } else {
                    m_searchTimer->stop();
                    m_searchQuery.clear();
                    applyCurrentView();
                }
            });
    connect(m_sidebarView, &QTreeView::clicked, this, [this](const QModelIndex &index) {
        const LibraryTreeModel::FilterSelection selection = m_treeModel->selectionForIndex(index);
        if (selection.kind == LibraryTreeModel::NodeKind::ArtistsRoot
            || selection.kind == LibraryTreeModel::NodeKind::GenresRoot
            || selection.kind == LibraryTreeModel::NodeKind::FoldersRoot
            || selection.kind == LibraryTreeModel::NodeKind::PlaylistsRoot) {
            if (m_sidebarView->isExpanded(index))
                m_sidebarView->collapse(index);
            else
                m_sidebarView->expand(index);
        }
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
        if (selectedTrack.id <= 0)
            return;
        QMenu menu(this);
        addToPlaylistSubmenu(&menu, selectedTrack);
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
        const int row = index.row();
        const QVector<Track> tracks = m_playlistModel->tracks();
        QMenu menu(this);
        QAction *playAction = menu.addAction(tr("Play"));
        connect(playAction, &QAction::triggered, this, [this, row]() {
            const QVector<Track> playlistTracks = m_playlistModel->tracks();
            if (row < 0 || row >= playlistTracks.size())
                return;
            m_queue.setQueue(playlistTracks, row);
            refreshNowPlayingIfActive();
            playTrack(playlistTracks.at(row));
        });
        if (row >= 0 && row < tracks.size()) {
            menu.addSeparator();
            addToPlaylistSubmenu(&menu, tracks.at(row));
        }
        menu.addSeparator();
        QAction *removeAction = menu.addAction(tr("Remove from Playlist"));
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
            [this](const QString &filePath, qint64 trackId, int occurrence) {
                if (m_currentSelection
                    && m_currentSelection->kind == LibraryTreeModel::NodeKind::NowPlaying
                    && m_searchQuery.isEmpty()) {
                    const QVector<Track> &queued = m_queue.tracks();
                    int seen = 0;
                    for (int i = 0; i < queued.size(); ++i) {
                        if (queued.at(i).id == trackId) {
                            if (seen == occurrence) {
                                if (m_queue.jumpToIndex(i))
                                    playTrack(queued.at(i));
                                return;
                            }
                            ++seen;
                        }
                    }
                }

                const QVector<Track> list = m_trackModel->flattenedTracks();
                int index = -1;
                int seen = 0;
                for (int i = 0; i < list.size(); ++i) {
                    if (list.at(i).id == trackId) {
                        if (seen == occurrence) {
                            index = i;
                            break;
                        }
                        ++seen;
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
                    Track externalTrack;
                    const QFileInfo fileInfo(filePath);
                    externalTrack.id = trackId;
                    externalTrack.path = filePath;
                    externalTrack.dirPath = fileInfo.absolutePath();
                    externalTrack.fileName = fileInfo.fileName();
                    LibraryScanner::readTrackTags(filePath, externalTrack);
                    m_player->loadFile(filePath);
                    updateActiveTrackUi(externalTrack);
                }
            });
    connect(m_player, &AudioPlayer::stateChanged, this,
            [this](AudioPlayer::PlaybackState state) {
                m_mpris->setPlaybackState(state);
                if (state == AudioPlayer::PlaybackState::Stopped) {
                    applyPlayingTrackId(-1);
                    setWindowTitle(QStringLiteral("Shriek"));
                    m_transportBar->setNowPlayingText(QString());
                    m_mpris->setTrack(nullptr, QString(), QString());
                }
                updateMprisCapabilities();
            });
    connect(m_player, &AudioPlayer::positionChanged, this, [this](double seconds) {
        m_mpris->setPositionSeconds(seconds);
    });
    connect(m_player, &AudioPlayer::durationChanged, this, [this](double) {
        updateMprisCapabilities();
    });
    connect(m_player, &AudioPlayer::errorOccurred, this, [this](const QString &message) {
        statusBar()->showMessage(message);
    });
    connect(m_player, &AudioPlayer::trackAdvancedGaplessly, this,
            [this](const QString &) {
                if (auto next = m_queue.advanceNext()) {
                    updateActiveTrackUi(*next);
                    syncNextQueuedFile();
                    updateMprisCapabilities();
                }
            });
    connect(m_player, &AudioPlayer::trackReplayed, this,
            [this](const QString &filePath) {
                const std::optional<Track> current = m_queue.currentTrack();
                if (current && current->path == filePath) {
                    updateActiveTrackUi(*current);
                    syncNextQueuedFile();
                    return;
                }
                Track externalTrack;
                externalTrack.path = filePath;
                externalTrack.dirPath = QFileInfo(filePath).absolutePath();
                externalTrack.fileName = QFileInfo(filePath).fileName();
                LibraryScanner::readTrackTags(filePath, externalTrack);
                updateActiveTrackUi(externalTrack);
            });
    connect(m_player, &AudioPlayer::trackEnded, this, [this]() {
        if (auto next = m_queue.advanceNext()) {
            playTrack(*next);
        } else {
            applyPlayingTrackId(-1);
            setWindowTitle(QStringLiteral("Shriek"));
            m_transportBar->setNowPlayingText(QString());
            updateMprisCapabilities();
        }
    });

    connect(m_transportBar, &TransportBar::nextClicked, this, [this]() {
        if (auto next = m_queue.advanceNext(true))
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
        updateMprisCapabilities();
    });
    connect(m_transportBar, &TransportBar::repeatModeChanged, this,
            [this](PlaybackQueue::RepeatMode repeatMode) {
                m_queue.setRepeatMode(repeatMode);
                m_settings.setRepeatMode(repeatMode);
                syncNextQueuedFile();
                m_mpris->setLoopStatus(loopStatusForRepeatMode(repeatMode));
                updateMprisCapabilities();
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
                updateLibraryActions();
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
        updateLibraryActions();
        statusBar()->showMessage(error);
        updateStatusBarVisibility(true);
    });

    const int savedVolume = m_settings.volume();
    if (!m_player->initialize(savedVolume)) {
        setOpenEnabled(false);
        m_transportBar->setEnabled(false);
    }

    const bool eqEnabled = m_settings.isEqualizerEnabled();
    m_player->setEqualizer(eqEnabled, m_settings.equalizerPreampDb(), m_settings.equalizerGainsDb());
    m_transportBar->setEqualizerActive(eqEnabled);

    m_player->setMuted(m_settings.isMuted());
    const PlaybackQueue::RepeatMode savedRepeatMode = m_settings.repeatMode();
    m_queue.setShuffle(m_settings.isShuffle());
    m_queue.setRepeatMode(savedRepeatMode);
    m_transportBar->setShuffleChecked(m_settings.isShuffle());
    m_transportBar->setRepeatMode(savedRepeatMode);
    connect(m_player, &AudioPlayer::volumeChanged, this, [this](int volume) {
        m_settings.setVolume(volume);
        m_mpris->setVolume(volume);
    });
    m_mpris->setVolume(savedVolume);
    m_mpris->setShuffle(m_settings.isShuffle());
    m_mpris->setLoopStatus(loopStatusForRepeatMode(savedRepeatMode));
    m_mpris->setPlaybackState(AudioPlayer::PlaybackState::Stopped);
    updateMprisCapabilities();
    m_mpris->registerOnSessionBus();
    connect(m_player, &AudioPlayer::mutedChanged, this, [this](bool muted) {
        m_settings.setMuted(muted);
    });

    if (!m_db.open(LibraryDb::defaultDatabasePath())) {
        statusBar()->showMessage(m_db.lastError());
    } else {
        if (const auto savedSelection = decodeSidebarSelection(m_settings.sidebarSelectionState()))
            m_currentSelection = *savedSelection;
        reloadLibraryView();
    }
    updateLibraryActions();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_settings.setWindowGeometry(saveGeometry());
    if (m_splitter)
        m_settings.setSidebarWidth(m_splitter->sizes().value(0, 230));
    m_settings.setSearchScope(m_searchScope);
    if (m_currentSelection)
        m_settings.setSidebarSelectionState(encodeSidebarSelection(*m_currentSelection));
    if (m_scanner)
        m_scanner->cancelAndWait();
    QMainWindow::closeEvent(event);
}

void MainWindow::raiseToFront()
{
    if (isMinimized())
        showNormal();
    else
        show();
    raise();
    activateWindow();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (!event->mimeData() || !event->mimeData()->hasUrls()) {
        event->ignore();
        return;
    }

    for (const QUrl &url : event->mimeData()->urls()) {
        if (!url.isLocalFile())
            continue;
        const QString path = url.toLocalFile();
        const QFileInfo info(path);
        if (info.isDir() || (info.isFile() && AudioFileFilter::isSupportedAudioFile(path))) {
            event->acceptProposedAction();
            return;
        }
    }
    event->ignore();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    if (!event->mimeData() || !event->mimeData()->hasUrls()) {
        event->ignore();
        return;
    }

    QStringList paths;
    for (const QUrl &url : event->mimeData()->urls()) {
        if (!url.isLocalFile())
            continue;
        const QString path = QDir::cleanPath(QFileInfo(url.toLocalFile()).absoluteFilePath());
        const QFileInfo info(path);
        if (info.isDir() || (info.isFile() && AudioFileFilter::isSupportedAudioFile(path)))
            paths.append(path);
    }

    if (paths.isEmpty()) {
        event->ignore();
        return;
    }

    event->acceptProposedAction();
    QTimer::singleShot(0, this, [this, paths]() {
        openExternalFiles(paths);
    });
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

void MainWindow::updateLibraryActions()
{
    const bool dbOk = m_db.isOpen();
    const bool busy = m_scanner && m_scanner->isRunning();
    const bool canAdd = dbOk && !busy;
    const bool canRescan = dbOk && !busy && !m_settings.libraryFolders().isEmpty();

    m_addFolderAction->setEnabled(canAdd);
    m_manageFoldersAction->setEnabled(canAdd);
    m_rescanAction->setEnabled(canRescan);
}

QVector<LibraryTreeModel::FilterSelection> MainWindow::expandedSidebarSelections() const
{
    QVector<LibraryTreeModel::FilterSelection> expanded;
    const auto collect = [this, &expanded](auto &&self, const QModelIndex &parent) -> void {
        const int rows = m_treeModel->rowCount(parent);
        for (int i = 0; i < rows; ++i) {
            const QModelIndex index = m_treeModel->index(i, 0, parent);
            if (m_sidebarView->isExpanded(index)) {
                expanded.append(m_treeModel->selectionForIndex(index));
                self(self, index);
            }
        }
    };
    collect(collect, QModelIndex());
    return expanded;
}

void MainWindow::restoreSidebarExpansion(
    const QVector<LibraryTreeModel::FilterSelection> &selections)
{
    for (const LibraryTreeModel::FilterSelection &selection : selections) {
        const QModelIndex index = m_treeModel->findIndex(selection);
        if (index.isValid())
            m_sidebarView->expand(index);
    }
}

void MainWindow::selectSidebarIndex(const QModelIndex &index)
{
    if (!index.isValid())
        return;
    QModelIndex parent = index.parent();
    while (parent.isValid()) {
        m_sidebarView->expand(parent);
        parent = parent.parent();
    }
    const QSignalBlocker blocker(m_sidebarView->selectionModel());
    m_sidebarView->setCurrentIndex(index);
}

void MainWindow::repopulateSidebar()
{
    const QVector<LibraryTreeModel::FilterSelection> expandedSelections =
        expandedSidebarSelections();
    {
        const QSignalBlocker blocker(m_sidebarView->selectionModel());
        m_treeModel->populate(m_allTracks, m_settings.libraryFolders(), m_playlists);
    }
    restoreSidebarExpansion(expandedSelections);
}

void MainWindow::reloadLibraryView()
{
    m_allTracks = m_db.fetchAllTracks();
    m_playlists = m_db.fetchPlaylists();
    const std::optional<Track> previousCurrentTrack = m_queue.currentTrack();
    repopulateSidebar();

    QSet<qint64> validIds;
    validIds.reserve(m_allTracks.size());
    for (const Track &track : m_allTracks)
        validIds.insert(track.id);
    if (m_queue.pruneMissingTracks(validIds)) {
        const bool lostActiveTrack = previousCurrentTrack && !m_queue.currentTrack();
        if (lostActiveTrack) {
            m_player->stop();
            m_player->clearCurrentFile();
            applyPlayingTrackId(-1);
            setWindowTitle(QStringLiteral("Shriek"));
            m_transportBar->setNowPlayingText(QString());
            m_mpris->setTrack(nullptr, QString(), QString());
        }
        syncNextQueuedFile();
        updateMprisCapabilities();
    }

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

    QModelIndex targetIndex;
    bool fallbackToArtists = false;
    if (!m_currentSelection || playlistMissing) {
        targetIndex = m_treeModel->artistsRootIndex();
        fallbackToArtists = true;
    } else {
        targetIndex = m_treeModel->findIndex(*m_currentSelection);
        if (!targetIndex.isValid()) {
            targetIndex = m_treeModel->artistsRootIndex();
            fallbackToArtists = true;
        }
    }

    if (targetIndex.isValid()) {
        m_currentSelection = m_treeModel->selectionForIndex(targetIndex);
        if (fallbackToArtists)
            m_sidebarView->expand(targetIndex);
        selectSidebarIndex(targetIndex);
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
        setViewEmptyHint(m_tracksView, tr("No tracks match your search"));
        m_statsLabel->setText(formatStats(m_trackModel->stats()));
        return;
    }

    const LibraryTreeModel::FilterSelection selection = m_currentSelection.value_or(
        LibraryTreeModel::FilterSelection());
    if (selection.kind == LibraryTreeModel::NodeKind::Playlist) {
        const QVector<Track> items = m_db.fetchPlaylistTracks(selection.playlistId);
        m_playlistModel->setTracks(items);
        m_playlistModel->setPlayingTrackId(m_trackDelegate->playingTrackId(),
                                           m_trackDelegate->playingTrackOccurrence());
        m_viewStack->setCurrentWidget(m_playlistView);
        setViewEmptyHint(m_playlistView, tr("This playlist is empty"));
        m_statsLabel->setText(formatStats(m_playlistModel->stats()));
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
            if (trackGenreList(track).contains(selection.genre, Qt::CaseInsensitive))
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
    QString emptyHint = tr("No tracks in this view");
    if (selection.kind == LibraryTreeModel::NodeKind::NowPlaying) {
        emptyHint = tr("Nothing queued in Now Playing \u2014 double-click a track to play");
    } else if (m_allTracks.isEmpty() && m_settings.libraryFolders().isEmpty()) {
        emptyHint = tr("Use Menu \u2192 Add Folder... or drag a folder here to add music");
    } else if (m_allTracks.isEmpty()) {
        emptyHint = tr("No music found \u2014 use Menu \u2192 Rescan Library");
    }
    setViewEmptyHint(m_tracksView, emptyHint);
    m_statsLabel->setText(formatStats(m_trackModel->stats()));
}

void MainWindow::reloadPlaylists(std::optional<qint64> selectPlaylistId)
{
    m_playlists = m_db.fetchPlaylists();
    repopulateSidebar();

    const QModelIndex playlistsRoot = m_treeModel->playlistsRootIndex();
    if (playlistsRoot.isValid())
        m_sidebarView->expand(playlistsRoot);

    bool selected = false;
    if (selectPlaylistId) {
        const QModelIndex index = m_treeModel->playlistIndex(*selectPlaylistId);
        if (index.isValid()) {
            m_currentSelection = m_treeModel->selectionForIndex(index);
            selectSidebarIndex(index);
            selected = true;
        }
    }

    if (!selected && m_currentSelection) {
        const QModelIndex index = m_treeModel->findIndex(*m_currentSelection);
        if (index.isValid()) {
            selectSidebarIndex(index);
            selected = true;
        } else if (m_currentSelection->kind == LibraryTreeModel::NodeKind::Playlist) {
            const QModelIndex artistsIndex = m_treeModel->artistsRootIndex();
            m_currentSelection = m_treeModel->selectionForIndex(artistsIndex);
            if (artistsIndex.isValid())
                m_sidebarView->expand(artistsIndex);
            selectSidebarIndex(artistsIndex);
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

    bool added = false;
    QString appendError;
    if (trackToAdd) {
        added = m_db.appendTrackToPlaylist(*playlistId, trackToAdd->id);
        if (!added)
            appendError = m_db.lastError();
    }

    reloadPlaylists(selectCreated ? playlistId : std::nullopt);
    if (!appendError.isEmpty())
        statusBar()->showMessage(appendError);
    else if (added)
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

void MainWindow::addToPlaylistSubmenu(QMenu *menu, const Track &track)
{
    if (!menu || track.id <= 0)
        return;

    QMenu *addMenu = menu->addMenu(tr("Add to Playlist"));
    for (const Playlist &playlist : m_playlists) {
        QAction *action = addMenu->addAction(playlist.name);
        const qint64 playlistId = playlist.id;
        const QString playlistName = playlist.name;
        connect(action, &QAction::triggered, this, [this, playlistId, playlistName, track]() {
            addTrackToPlaylist(playlistId, playlistName, track);
        });
    }
    if (!m_playlists.isEmpty())
        addMenu->addSeparator();
    QAction *newAction = addMenu->addAction(tr("New Playlist..."));
    connect(newAction, &QAction::triggered, this, [this, track]() {
        createPlaylistInteractive(track, false);
    });
}

void MainWindow::jumpToPlayingTrack()
{
    const std::optional<Track> current = m_queue.currentTrack();
    if (!current) {
        statusBar()->showMessage(tr("No track is currently playing"));
        return;
    }

    const QVector<Track> &queued = m_queue.tracks();
    const int currentIndex = m_queue.currentIndex();
    int playingOccurrence = 0;
    if (currentIndex >= 0 && currentIndex < queued.size()) {
        const Track &playing = queued.at(currentIndex);
        for (int i = 0; i < currentIndex; ++i) {
            const bool sameTrack = playing.id > 0
                ? queued.at(i).id == playing.id
                : queued.at(i).path == playing.path;
            if (sameTrack)
                ++playingOccurrence;
        }
    }

    const auto matchesPlayingKey = [&current](const Track &track) {
        if (current->id > 0)
            return track.id == current->id;
        return track.path == current->path;
    };
    const auto matchesPlaying = [&matchesPlayingKey, playingOccurrence](
                                    const Track &track, int occurrence, int totalOccurrences) {
        if (!matchesPlayingKey(track))
            return false;
        return totalOccurrences <= 1 || occurrence == playingOccurrence;
    };

    const auto jumpInTracksView = [this, &matchesPlayingKey, &matchesPlaying]() -> bool {
        for (int row = 0; row < m_trackModel->rowCount(); ++row) {
            const AlbumGroup *album = m_trackModel->albumAt(row);
            if (!album)
                continue;
            int totalOccurrences = 0;
            for (const Track &track : album->tracks) {
                if (matchesPlayingKey(track))
                    ++totalOccurrences;
            }
            int seenOccurrence = 0;
            for (int trackIndex = 0; trackIndex < album->tracks.size(); ++trackIndex) {
                const Track &track = album->tracks.at(trackIndex);
                const int occurrence = matchesPlayingKey(track) ? seenOccurrence++ : 0;
                if (!matchesPlaying(track, occurrence, totalOccurrences))
                    continue;
                const QModelIndex modelIndex = m_trackModel->index(row);
                QRect itemRect = m_tracksView->visualRect(modelIndex);
                if (!itemRect.isValid()) {
                    m_tracksView->scrollTo(modelIndex, QAbstractItemView::PositionAtCenter);
                    itemRect = m_tracksView->visualRect(modelIndex);
                }
                if (itemRect.isValid()) {
                    const QRect trackRect =
                        m_trackDelegate->trackRowVisualRect(itemRect, trackIndex);
                    QScrollBar *bar = m_tracksView->verticalScrollBar();
                    const int delta =
                        trackRect.center().y() - m_tracksView->viewport()->height() / 2;
                    bar->setValue(bar->value() + delta);
                } else {
                    m_tracksView->scrollTo(modelIndex, QAbstractItemView::PositionAtCenter);
                }
                return true;
            }
        }
        return false;
    };

    const auto jumpInPlaylistView = [this, &matchesPlayingKey, &matchesPlaying]() -> bool {
        const QVector<Track> &tracks = m_playlistModel->tracks();
        int totalOccurrences = 0;
        for (const Track &track : tracks) {
            if (matchesPlayingKey(track))
                ++totalOccurrences;
        }
        int seenOccurrence = 0;
        for (int row = 0; row < tracks.size(); ++row) {
            const Track &track = tracks.at(row);
            const int occurrence = matchesPlayingKey(track) ? seenOccurrence++ : 0;
            if (!matchesPlaying(track, occurrence, totalOccurrences))
                continue;
            const QModelIndex modelIndex = m_playlistModel->index(row);
            m_playlistView->scrollTo(modelIndex, QAbstractItemView::PositionAtCenter);
            m_playlistView->setCurrentIndex(modelIndex);
            return true;
        }
        return false;
    };

    if (m_viewStack->currentWidget() == m_playlistView && jumpInPlaylistView())
        return;
    if (m_viewStack->currentWidget() == m_tracksView && jumpInTracksView())
        return;

    LibraryTreeModel::FilterSelection nowPlaying;
    nowPlaying.kind = LibraryTreeModel::NodeKind::NowPlaying;
    const QModelIndex nowPlayingIndex = m_treeModel->findIndex(nowPlaying);
    if (!nowPlayingIndex.isValid())
        return;

    m_currentSelection = m_treeModel->selectionForIndex(nowPlayingIndex);
    selectSidebarIndex(nowPlayingIndex);
    if (m_searchInput && !m_searchInput->text().isEmpty())
        m_searchInput->clear();
    else
        applyCurrentView();
    if (m_viewStack->currentWidget() == m_tracksView)
        jumpInTracksView();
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

    m_statsLabel->setText(formatStats(m_playlistModel->stats()));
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

    addLibraryFolderPath(dir, false);
}

bool MainWindow::addLibraryFolderPath(const QString &folderPath, bool confirm,
                                      bool startScanAfter)
{
    if (!m_db.isOpen() || (m_scanner && m_scanner->isRunning())) {
        statusBar()->showMessage(m_scanner && m_scanner->isRunning()
                                     ? tr("A library scan is already running")
                                     : tr("Library is not available"));
        updateStatusBarVisibility(true);
        return false;
    }

    const QString normalized = QDir::cleanPath(QFileInfo(folderPath).absoluteFilePath());
    if (!QFileInfo(normalized).isDir())
        return false;

    const QStringList folders = m_settings.libraryFolders();
    for (const QString &entry : folders) {
        if (QDir::cleanPath(entry) == normalized) {
            statusBar()->showMessage(tr("Folder is already in your library"));
            updateStatusBarVisibility(true);
            return false;
        }
    }

    if (confirm) {
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this,
            tr("Add Music Folder"),
            tr("Add \"%1\" to your music library?").arg(normalized),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::Yes);
        if (answer != QMessageBox::Yes)
            return false;
    }

    m_settings.addLibraryFolder(normalized);
    updateLibraryActions();
    if (startScanAfter)
        startScan();
    return true;
}

void MainWindow::manageLibraryFolders()
{
    FoldersDialog dialog(this);
    dialog.setFolders(m_settings.libraryFolders());

    bool folderAdded = false;
    bool folderRemoved = false;
    QString removeError;

    connect(&dialog, &FoldersDialog::folderAdded, this, [&](const QString &dir) {
        if (m_settings.addLibraryFolder(dir))
            folderAdded = true;
    });
    connect(&dialog, &FoldersDialog::folderRemoved, this, [&](const QString &dir) {
        m_settings.removeLibraryFolder(dir);
        if (!m_db.deleteTracksUnderFolder(dir, m_settings.libraryFolders()))
            removeError = m_db.lastError();
        folderRemoved = true;
    });

    dialog.exec();

    if (folderRemoved) {
        if (m_coverCache)
            m_coverCache->clear();
        reloadLibraryView();
        updateLibraryActions();
    }
    if (folderAdded)
        startScan();
    else if (!removeError.isEmpty())
        statusBar()->showMessage(removeError);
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

void MainWindow::openExternalFiles(const QStringList &paths)
{
    QStringList audioFiles;
    QStringList directories;
    for (const QString &rawPath : paths) {
        if (rawPath.isEmpty())
            continue;
        const QString normalized = QDir::cleanPath(QFileInfo(rawPath).absoluteFilePath());
        const QFileInfo info(normalized);
        if (info.isDir()) {
            if (!directories.contains(normalized))
                directories.append(normalized);
            continue;
        }
        if (info.isFile() && AudioFileFilter::isSupportedAudioFile(normalized))
            audioFiles.append(normalized);
    }

    if (audioFiles.isEmpty()) {
        if (directories.isEmpty() && !paths.isEmpty()) {
            statusBar()->showMessage(tr("No supported audio files to open"));
            updateStatusBarVisibility(true);
        }
        bool folderAdded = false;
        for (const QString &directory : directories) {
            if (addLibraryFolderPath(directory, true, false))
                folderAdded = true;
        }
        if (folderAdded)
            startScan();
        return;
    }

    QVector<Track> tracks;
    tracks.reserve(audioFiles.size());
    qint64 externalId = -2;
    for (const QString &filePath : audioFiles) {
        Track track;
        bool found = false;
        for (const Track &existing : m_allTracks) {
            if (existing.path == filePath) {
                track = existing;
                found = true;
                break;
            }
        }
        if (!found) {
            const QFileInfo info(filePath);
            track.id = externalId--;
            track.path = filePath;
            track.dirPath = info.absolutePath();
            track.fileName = info.fileName();
            track.fileSize = info.size();
            track.mtimeSec = info.lastModified().toSecsSinceEpoch();
            LibraryScanner::readTrackTags(filePath, track);
        }
        tracks.append(track);
    }

    m_queue.clear();
    m_player->setNextFile(QString());
    m_queue.setQueue(tracks, 0);
    refreshNowPlayingIfActive();
    playTrack(tracks.first());

    bool folderAdded = false;
    for (const QString &directory : directories) {
        if (addLibraryFolderPath(directory, true, false))
            folderAdded = true;
    }
    if (folderAdded)
        startScan();
}

void MainWindow::showAbout()
{
    const QString qtVersion = QString::fromLatin1(qVersion());
    const QString mpvVersion = m_player ? m_player->libmpvVersion() : QStringLiteral("unavailable");
    const QString taglibVersion = QString::fromStdString(
        TagLib::runtimeVersion().toString().to8Bit(true));
    const QString sqliteVersion = QString::fromUtf8(sqlite3_libversion());

    const QString text = tr(
        "<h3>Shriek %1</h3>"
        "<p>Lean native Linux desktop music player.</p>"
        "<p>Licensed under the MIT License.</p>"
        "<p>Repository: <a href=\"https://github.com/t-macabee/shriek\">"
        "https://github.com/t-macabee/shriek</a></p>"
        "<p><b>Runtime versions</b><br>"
        "Qt %2<br>"
        "libmpv %3<br>"
        "TagLib %4<br>"
        "SQLite %5</p>")
        .arg(QStringLiteral(SHRIEK_VERSION), qtVersion, mpvVersion, taglibVersion, sqliteVersion);
    QMessageBox::about(this, tr("About Shriek"), text);
}

void MainWindow::openFileDialog()
{
    const QStringList filePaths = QFileDialog::getOpenFileNames(
        this,
        tr("Open Audio Files"),
        QString(),
        AudioFileFilter::openFileDialogFilter());
    if (filePaths.isEmpty())
        return;

    openExternalFiles(filePaths);
}

void MainWindow::applyPlayingTrackId(qint64 trackId)
{
    int occurrence = 0;
    if (trackId != -1) {
        const QVector<Track> &queued = m_queue.tracks();
        const int currentIndex = m_queue.currentIndex();
        if (currentIndex >= 0 && currentIndex < queued.size()) {
            for (int i = 0; i < currentIndex; ++i) {
                if (queued.at(i).id == trackId)
                    ++occurrence;
            }
        }
    }

    if (m_trackDelegate)
        m_trackDelegate->setPlayingTrackId(trackId, occurrence);
    if (m_playlistModel)
        m_playlistModel->setPlayingTrackId(trackId, occurrence);
    if (m_tracksView)
        m_tracksView->viewport()->update();
}

void MainWindow::updateMprisCapabilities()
{
    if (!m_mpris || !m_player)
        return;

    const bool hasFile = !m_player->currentFile().isEmpty();
    const std::optional<Track> current = m_queue.currentTrack();
    const bool hasDuration = m_player->durationSeconds() > 0.0
        || (current && current->durationSec > 0);
    const bool canGoNext = m_queue.peekNext(true).has_value();
    const bool canGoPrevious = m_queue.hasPrevious();
    const bool canPause = hasFile
        && m_player->state() != AudioPlayer::PlaybackState::Stopped;
    m_mpris->setCapabilities(canGoNext, canGoPrevious, hasFile, canPause,
                             canPause && hasDuration);
}

void MainWindow::playTrack(const Track &track)
{
    m_player->loadFile(track.path);
    updateActiveTrackUi(track);
    syncNextQueuedFile();
}

void MainWindow::updateActiveTrackUi(const Track &track)
{
    const QString label = formatTrackLabel(track);
    setWindowTitle(label + QStringLiteral(" \u2014 Shriek"));
    m_transportBar->setNowPlayingText(label);
    statusBar()->clearMessage();
    applyPlayingTrackId(track.id);
    m_mpris->setTrack(&track, label, QString());
    m_coverCache->resolveArtUrlAsync(track.dirPath, track.path, siblingAlbumTrackPaths(track));
    updateMprisCapabilities();
}

QStringList MainWindow::siblingAlbumTrackPaths(const Track &track) const
{
    QStringList paths;
    if (track.path.isEmpty())
        return paths;

    const QString key = albumKeyForTrack(track);
    const auto collect = [&](const QVector<Track> &tracks) {
        for (const Track &candidate : tracks) {
            if (candidate.path.isEmpty() || candidate.path == track.path
                || paths.contains(candidate.path)) {
                continue;
            }
            if (albumKeyForTrack(candidate) == key)
                paths.append(candidate.path);
        }
    };
    collect(m_allTracks);
    collect(m_queue.tracks());
    return paths;
}
