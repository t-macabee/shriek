#include "app/MainWindow.h"

#include <QAction>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QWidget>

#include <taglib/fileref.h>
#include <taglib/tag.h>

#include "audio/AudioPlayer.h"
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

}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Shriek"));
    resize(720, 220);
    setMinimumSize(480, 180);

    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));

    m_openAction = fileMenu->addAction(tr("&Open File..."));
    m_openAction->setShortcut(QKeySequence(QKeySequence::Open));
    connect(m_openAction, &QAction::triggered, this, &MainWindow::openFileDialog);

    QAction *quitAction = fileMenu->addAction(tr("&Quit"));
    quitAction->setShortcut(QKeySequence(QKeySequence::Quit));
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);

    m_openButton = new QPushButton(tr("Open File..."), central);
    connect(m_openButton, &QPushButton::clicked, this, &MainWindow::openFileDialog);
    layout->addWidget(m_openButton, 0, Qt::AlignLeft);

    m_trackLabel = new QLabel(tr("No track loaded"), central);
    m_trackLabel->setWordWrap(true);
    layout->addWidget(m_trackLabel);

    layout->addStretch();

    m_player = new AudioPlayer(this);

    m_transportBar = new TransportBar(m_player, central);
    layout->addWidget(m_transportBar);

    setCentralWidget(central);

    connect(m_player, &AudioPlayer::errorOccurred, this, [this](const QString &message) {
        statusBar()->showMessage(message);
    });

    if (!m_player->initialize()) {
        setOpenEnabled(false);
        m_transportBar->setEnabled(false);
    }
}

void MainWindow::setOpenEnabled(bool enabled)
{
    m_openAction->setEnabled(enabled);
    m_openButton->setEnabled(enabled);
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
