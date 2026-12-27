#pragma once

#include <QMainWindow>

#include "app/Settings.h"
#include "library/LibraryDb.h"

class AudioPlayer;
class LibraryScanner;
class QAction;
class QCloseEvent;
class QLabel;
class QProgressBar;
class QPushButton;
class QTableWidget;
class TransportBar;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void openFileDialog();
    void loadFile(const QString &filePath);
    void setOpenEnabled(bool enabled);
    void addLibraryFolder();
    void startScan();
    void reloadLibraryView();
    void updateLibraryActions(bool forceIdle = false);

    AudioPlayer *m_player = nullptr;
    TransportBar *m_transportBar = nullptr;
    QPushButton *m_openButton = nullptr;
    QPushButton *m_addFolderButton = nullptr;
    QPushButton *m_rescanButton = nullptr;
    QLabel *m_trackLabel = nullptr;
    QLabel *m_statsLabel = nullptr;
    QTableWidget *m_tracksTable = nullptr;
    QProgressBar *m_scanProgress = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_addFolderAction = nullptr;
    QAction *m_rescanAction = nullptr;
    LibraryScanner *m_scanner = nullptr;
    LibraryDb m_db;
    Settings m_settings;
};
