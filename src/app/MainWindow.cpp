#include "app/MainWindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QProgressBar>
#include <QPushButton>
#include <QStatusBar>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>

#include <taglib/fileref.h>
#include <taglib/tag.h>

#include "audio/AudioPlayer.h"
#include "library/LibraryScanner.h"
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
    setWindowTitle(QStringLiteral("Shriek"));
    resize(900, 560);
    setMinimumSize(600, 360);

    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));

    m_openAction = fileMenu->addAction(tr("&Open File..."));
    m_openAction->setShortcut(QKeySequence(QKeySequence::Open));
    connect(m_openAction, &QAction::triggered, this, &MainWindow::openFileDialog);

    QAction *quitAction = fileMenu->addAction(tr("&Quit"));
    quitAction->setShortcut(QKeySequence(QKeySequence::Quit));
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    QMenu *libraryMenu = menuBar()->addMenu(tr("&Library"));
    m_addFolderAction = libraryMenu->addAction(tr("&Add Folder..."));
    connect(m_addFolderAction, &QAction::triggered, this, &MainWindow::addLibraryFolder);
    m_rescanAction = libraryMenu->addAction(tr("&Rescan Library"));
    connect(m_rescanAction, &QAction::triggered, this, &MainWindow::startScan);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);

    auto *topRow = new QHBoxLayout();
    m_openButton = new QPushButton(tr("Open File..."), central);
    connect(m_openButton, &QPushButton::clicked, this, &MainWindow::openFileDialog);
    topRow->addWidget(m_openButton);

    m_addFolderButton = new QPushButton(tr("Add Folder..."), central);
    connect(m_addFolderButton, &QPushButton::clicked, this, &MainWindow::addLibraryFolder);
    topRow->addWidget(m_addFolderButton);

    m_rescanButton = new QPushButton(tr("Rescan"), central);
    connect(m_rescanButton, &QPushButton::clicked, this, &MainWindow::startScan);
    topRow->addWidget(m_rescanButton);

    topRow->addStretch();

    m_statsLabel = new QLabel(tr("0 tracks, 0:00 total time, 0.0 MB"), central);
    topRow->addWidget(m_statsLabel);
    layout->addLayout(topRow);

    m_trackLabel = new QLabel(tr("No track loaded"), central);
    m_trackLabel->setWordWrap(true);
    layout->addWidget(m_trackLabel);

    m_tracksTable = new QTableWidget(0, 5, central);
    m_tracksTable->setHorizontalHeaderLabels(
        {tr("Artist"), tr("Album"), tr("#"), tr("Title"), tr("Duration")});
    m_tracksTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tracksTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tracksTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tracksTable->verticalHeader()->setVisible(false);
    m_tracksTable->setShowGrid(false);
    m_tracksTable->horizontalHeader()->setStretchLastSection(false);
    m_tracksTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    connect(m_tracksTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        QTableWidgetItem *item = m_tracksTable->item(row, 0);
        if (!item)
            return;
        const QString path = item->data(Qt::UserRole).toString();
        if (!path.isEmpty())
            loadFile(path);
    });
    layout->addWidget(m_tracksTable, 1);

    m_player = new AudioPlayer(this);

    m_transportBar = new TransportBar(m_player, central);
    layout->addWidget(m_transportBar);

    setCentralWidget(central);

    m_scanProgress = new QProgressBar(this);
    m_scanProgress->setMaximumWidth(200);
    m_scanProgress->hide();
    statusBar()->addPermanentWidget(m_scanProgress);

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

void MainWindow::setOpenEnabled(bool enabled)
{
    m_openAction->setEnabled(enabled);
    m_openButton->setEnabled(enabled);
}

void MainWindow::updateLibraryActions(bool forceIdle)
{
    const bool dbOk = m_db.isOpen();
    const bool busy = !forceIdle && m_scanner && m_scanner->isRunning();
    const bool canAdd = dbOk && !busy;
    const bool canRescan = dbOk && !busy && !m_settings.libraryFolders().isEmpty();

    m_addFolderButton->setEnabled(canAdd);
    m_addFolderAction->setEnabled(canAdd);
    m_rescanButton->setEnabled(canRescan);
    m_rescanAction->setEnabled(canRescan);
}

void MainWindow::reloadLibraryView()
{
    const QVector<Track> tracks = m_db.fetchAllTracks();
    const LibraryStats stats = m_db.fetchStats();

    m_tracksTable->setUpdatesEnabled(false);
    m_tracksTable->setRowCount(tracks.size());
    for (int row = 0; row < tracks.size(); ++row) {
        const Track &track = tracks.at(row);
        const QString artist = !track.albumArtist.isEmpty() ? track.albumArtist : track.artist;
        const QString title = !track.title.isEmpty() ? track.title : track.fileName;
        const QString trackNo = track.trackNo ? QString::number(*track.trackNo) : QString();

        auto *artistItem = new QTableWidgetItem(artist);
        artistItem->setData(Qt::UserRole, track.path);
        m_tracksTable->setItem(row, 0, artistItem);
        m_tracksTable->setItem(row, 1, new QTableWidgetItem(track.album));
        m_tracksTable->setItem(row, 2, new QTableWidgetItem(trackNo));
        m_tracksTable->setItem(row, 3, new QTableWidgetItem(title));
        m_tracksTable->setItem(row, 4, new QTableWidgetItem(formatDuration(track.durationSec)));
    }
    m_tracksTable->setUpdatesEnabled(true);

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

void MainWindow::loadFile(const QString &filePath)
{
    const QString label = formatTrackLabel(filePath);
    m_trackLabel->setText(label);
    setWindowTitle(label + QStringLiteral(" \u2014 Shriek"));
    statusBar()->clearMessage();
    m_player->loadFile(filePath);
}
