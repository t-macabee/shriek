#pragma once

#include <QMainWindow>

class AudioPlayer;
class QAction;
class QLabel;
class QPushButton;
class TransportBar;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void openFileDialog();
    void loadFile(const QString &filePath);
    void setOpenEnabled(bool enabled);

    AudioPlayer *m_player = nullptr;
    TransportBar *m_transportBar = nullptr;
    QPushButton *m_openButton = nullptr;
    QLabel *m_trackLabel = nullptr;
    QAction *m_openAction = nullptr;
};
