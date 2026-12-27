#include "app/MainWindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QListView>
#include <QMenu>
#include <QProgressBar>
#include <QStatusBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

#include <taglib/fileref.h>
#include <taglib/tag.h>

#include "app/Theme.h"
#include "audio/AudioPlayer.h"
#include "library/CoverCache.h"
#include "library/LibraryScanner.h"
#include "ui/AlbumTrackDelegate.h"
#include "ui/TrackListModel.h"
#include "ui/TransportBar.h"

namespace {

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

}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    Theme::apply(this);

    setWindowTitle(QStringLiteral("Shriek"));
    resize(900, 560);
    setMinimumSize(600, 360);

    m_mainMenu = new QMenu(this);

    m_openAction = m_mainMenu->addAction(tr("&Open File..."));
    m_openAction->setShortcut(QKeySequence(QKeySequence::Open));
    connect(m_openAction, &QAction::triggered, this, &MainWindow::openFileDialog);

    m_addFolderAction = m_mainMenu->addAction(tr("&Add Folder..."));
    connect(m_addFolderAction, &QAction::triggered, this, &MainWindow::addLibraryFolder);

    m_rescanAction = m_mainMenu->addAction(tr("Rescan Library"));
    connect(m_rescanAction, &QAction::triggered, this, &MainWindow::startScan);

    m_mainMenu->addSeparator();

    QAction *quitAction = m_mainMenu->addAction(tr("&Quit"));
    quitAction->setShortcut(QKeySequence(QKeySequence::Quit));
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    addAction(m_openAction);
    addAction(quitAction);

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
    topLayout->addWidget(menuButton);
    topLayout->addStretch();

    m_statsLabel = new QLabel(tr("0 tracks, 0:00 total time, 0.0 MB"), topBar);
    m_statsLabel->setObjectName(QStringLiteral("statsLabel"));
    topLayout->addWidget(m_statsLabel);
    layout->addWidget(topBar);

    m_coverCache = new CoverCache(this);
    m_trackModel = new TrackListModel(this);
    m_trackDelegate = new AlbumTrackDelegate(m_trackModel, m_coverCache, this);

    m_tracksView = new QListView(central);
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
    m_tracksView->viewport()->installEventFilter(this);
    layout->addWidget(m_tracksView, 1);

    m_player = new AudioPlayer(this);
    m_transportBar = new TransportBar(m_player, central);
    layout->addWidget(m_transportBar);

    setCentralWidget(central);

    m_scanProgress = new QProgressBar(this);
    m_scanProgress->setMaximumWidth(200);
    m_scanProgress->hide();
    statusBar()->addPermanentWidget(m_scanProgress);

    connect(m_coverCache, &CoverCache::coverReady, this, [this](const QString &) {
        if (m_tracksView)
            m_tracksView->viewport()->update();
    });
    connect(m_trackDelegate, &AlbumTrackDelegate::trackActivated, this,
            [this](const QString &filePath, qint64 trackId) {
                loadFile(filePath, trackId);
            });
    connect(m_trackDelegate, &AlbumTrackDelegate::ratingChanged, this,
            [this](qint64 trackId, int newRating) {
                if (!m_db.setRating(trackId, newRating)) {
                    statusBar()->showMessage(m_db.lastError());
                    return;
                }
                m_trackModel->updateTrackRating(trackId, newRating);
            });
    connect(m_player, &AudioPlayer::stateChanged, this,
            [this](AudioPlayer::PlaybackState state) {
                if (state == AudioPlayer::PlaybackState::Stopped) {
                    m_trackDelegate->setPlayingTrackId(-1);
                    if (m_tracksView)
                        m_tracksView->viewport()->update();
                }
            });
    connect(m_player, &AudioPlayer::errorOccurred, this, [this](const QString &message) {
        statusBar()->showMessage(message);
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
            });
    connect(m_scanner, &LibraryScanner::scanFailed, this, [this](const QString &error) {
        m_scanProgress->hide();
        updateLibraryActions(true);
        statusBar()->showMessage(error);
    });

    if (!m_player->initialize()) {
        setOpenEnabled(false);
        m_transportBar->setEnabled(false);
    }

    if (!m_db.open(LibraryDb::defaultDatabasePath())) {
        statusBar()->showMessage(m_db.lastError());
    } else {
        reloadLibraryView();
    }
    updateLibraryActions();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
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
    m_rescanAction->setEnabled(canRescan);
}

void MainWindow::reloadLibraryView()
{
    const QVector<Track> tracks = m_db.fetchAllTracks();
    const LibraryStats stats = m_db.fetchStats();

    m_trackModel->setTracks(tracks);

    m_statsLabel->setText(tr("%1 tracks, %2 total time, %3 MB")
        .arg(stats.trackCount)
        .arg(formatDuration(stats.totalDurationSec))
        .arg(formatSizeMb(stats.totalSizeBytes)));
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
    updateLibraryActions();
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

    loadFile(filePath);
}

void MainWindow::loadFile(const QString &filePath, qint64 trackId)
{
    const QString label = formatTrackLabel(filePath);
    setWindowTitle(label + QStringLiteral(" \u2014 Shriek"));
    statusBar()->clearMessage();
    if (m_trackDelegate)
        m_trackDelegate->setPlayingTrackId(trackId);
    if (m_tracksView)
        m_tracksView->viewport()->update();
    m_player->loadFile(filePath);
}
