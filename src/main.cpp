#include <QApplication>
#include <QCommandLineParser>
#include <QDataStream>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QStandardPaths>
#include <QStringList>

#include <clocale>

#include <unistd.h>

#include "app/AppIcon.h"
#include "app/MainWindow.h"

namespace {

QStringList normalizeFilePaths(const QStringList &paths)
{
    QStringList normalized;
    normalized.reserve(paths.size());
    for (const QString &path : paths) {
        if (path.isEmpty())
            continue;
        normalized.append(QDir::cleanPath(QFileInfo(path).absoluteFilePath()));
    }
    return normalized;
}

constexpr quint32 kMaxIpcPayloadSize = 4 * 1024 * 1024;

QString singleInstanceSocketName()
{
    QString runtimeDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtimeDir.isEmpty())
        runtimeDir = QDir::tempPath();
    return QDir(runtimeDir).filePath(
        QStringLiteral("shriek-%1").arg(static_cast<qulonglong>(::getuid())));
}

bool sendToRunningInstance(QLocalSocket &socket, const QStringList &files)
{
    QByteArray payload;
    QDataStream payloadStream(&payload, QIODevice::WriteOnly);
    payloadStream.setVersion(QDataStream::Qt_6_0);
    payloadStream << files;

    QByteArray block;
    QDataStream stream(&block, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_6_0);
    stream << payload;

    const qint64 written = socket.write(block);
    socket.flush();
    const bool ok = written == block.size()
        && (socket.bytesToWrite() == 0 || socket.waitForBytesWritten(1000));
    if (!ok) {
        qWarning().noquote() << QStringLiteral("Failed to send to running instance: %1")
                                    .arg(socket.errorString());
    }
    socket.disconnectFromServer();
    return ok;
}

}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // QApplication resets the locale; libmpv requires LC_NUMERIC=C before mpv_create().
    std::setlocale(LC_NUMERIC, "C");

    app.setApplicationName(QStringLiteral("shriek"));
    app.setApplicationVersion(QStringLiteral(SHRIEK_VERSION));
    app.setOrganizationName(QStringLiteral("shriek"));
    app.setWindowIcon(AppIcon::create());
    app.setDesktopFileName(QStringLiteral("io.github.t_macabee.Shriek"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Shriek - lean native Linux desktop music player"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(
        QStringLiteral("files"),
        QStringLiteral("Audio files to open"),
        QStringLiteral("[files...]"));
    parser.process(app);

    const QStringList files = normalizeFilePaths(parser.positionalArguments());
    const QString socketName = singleInstanceSocketName();

    QLocalSocket client;
    client.connectToServer(socketName);
    if (client.waitForConnected(500)) {
        if (!sendToRunningInstance(client, files))
            return 1;
        return 0;
    }

    QLocalServer::removeServer(socketName);

    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!server.listen(socketName))
        qWarning().noquote() << QStringLiteral("Single-instance socket failed: %1").arg(server.errorString());

    qInfo().noquote() << QStringLiteral("Shriek %1 starting (Qt %2)")
                             .arg(QStringLiteral(SHRIEK_VERSION), QString::fromLatin1(qVersion()));

    MainWindow window;
    auto raiseWindow = [&window]() {
        if (window.isMinimized())
            window.showNormal();
        else
            window.show();
        window.raise();
        window.activateWindow();
    };

    QObject::connect(&server, &QLocalServer::newConnection, &window, [&server, &window, &raiseWindow]() {
        while (server.hasPendingConnections()) {
            QLocalSocket *connection = server.nextPendingConnection();
            if (!connection)
                continue;

            QByteArray buffer;
            while (buffer.size() < static_cast<int>(sizeof(quint32))) {
                buffer += connection->readAll();
                if (buffer.size() >= static_cast<int>(sizeof(quint32)))
                    break;
                if (connection->state() != QLocalSocket::ConnectedState
                    || !connection->waitForReadyRead(500)) {
                    break;
                }
            }

            if (buffer.size() >= static_cast<int>(sizeof(quint32))) {
                quint32 payloadSize = 0;
                QDataStream sizeStream(buffer.left(static_cast<int>(sizeof(quint32))));
                sizeStream.setVersion(QDataStream::Qt_6_0);
                sizeStream >> payloadSize;
                if (payloadSize <= kMaxIpcPayloadSize) {
                    const qsizetype totalSize = static_cast<qsizetype>(sizeof(quint32)) + payloadSize;
                    while (buffer.size() < totalSize) {
                        buffer += connection->readAll();
                        if (buffer.size() >= totalSize)
                            break;
                        if (connection->state() != QLocalSocket::ConnectedState
                            || !connection->waitForReadyRead(500)) {
                            break;
                        }
                    }

                    if (buffer.size() >= totalSize) {
                        QDataStream payloadStream(buffer.mid(static_cast<int>(sizeof(quint32)),
                                                             static_cast<int>(payloadSize)));
                        payloadStream.setVersion(QDataStream::Qt_6_0);
                        QStringList paths;
                        payloadStream >> paths;
                        if (payloadStream.status() == QDataStream::Ok) {
                            if (paths.isEmpty()) {
                                raiseWindow();
                            } else {
                                window.openExternalFiles(paths);
                                raiseWindow();
                            }
                        }
                    }
                }
            }

            connection->disconnectFromServer();
            connection->deleteLater();
        }
    });

    window.show();
    if (!files.isEmpty())
        window.openExternalFiles(files);

    return app.exec();
}
