#pragma once

#include <QMainWindow>

#include "app/Settings.h"
#include "library/LibraryDb.h"

class AlbumTrackDelegate;
class AudioPlayer;
class CoverCache;
class LibraryScanner;
class QAction;
class QCloseEvent;
class QLabel;
class QListView;
class QMenu;
class QProgressBar;
class TrackListModel;
class TransportBar;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void openFileDialog();
    void loadFile(const QString &filePath, qint64 trackId = -1);
    void setOpenEnabled(bool enabled);
    void addLibraryFolder();
    void startScan();
    void reloadLibraryView();
    void updateLibraryActions(bool forceIdle = false);

    AudioPlayer *m_player = nullptr;
    TransportBar *m_transportBar = nullptr;
    QMenu *m_mainMenu = nullptr;
    QLabel *m_statsLabel = nullptr;
    QListView *m_tracksView = nullptr;
    TrackListModel *m_trackModel = nullptr;
    AlbumTrackDelegate *m_trackDelegate = nullptr;
    CoverCache *m_coverCache = nullptr;
    QProgressBar *m_scanProgress = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_addFolderAction = nullptr;
    QAction *m_rescanAction = nullptr;
    LibraryScanner *m_scanner = nullptr;
    LibraryDb m_db;
    Settings m_settings;
};
