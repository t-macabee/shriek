#include <QApplication>
#include <QCommandLineParser>
#include <QDataStream>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QLocalServer>
#include <QLocalSocket>
#include <QStandardPaths>
#include <QStringList>
#include <QTimer>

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

    struct IpcConnectionState {
        QByteArray buffer;
        quint32 payloadSize = 0;
        bool haveSize = false;
        QTimer *timeout = nullptr;
    };
    constexpr int kIpcIdleTimeoutMs = 5000;
    QHash<QLocalSocket *, IpcConnectionState> ipcConnections;

    const auto cleanupIpcConnection = [&ipcConnections](QLocalSocket *socket) {
        auto it = ipcConnections.find(socket);
        if (it == ipcConnections.end())
            return;
        if (it->timeout) {
            it->timeout->stop();
            it->timeout->deleteLater();
        }
        ipcConnections.erase(it);
    };

    const auto rejectIpcConnection = [&cleanupIpcConnection](QLocalSocket *connection) {
        cleanupIpcConnection(connection);
        connection->disconnectFromServer();
        connection->deleteLater();
    };

    const auto handleIpcData = [&](QLocalSocket *connection) {
        auto stateIt = ipcConnections.find(connection);
        if (stateIt == ipcConnections.end())
            return;
        IpcConnectionState &state = stateIt.value();

        constexpr qsizetype kLengthFieldSize = sizeof(quint32);
        if (!state.haveSize) {
            const qsizetype needed = kLengthFieldSize - state.buffer.size();
            if (needed > 0) {
                const QByteArray chunk = connection->read(needed);
                if (chunk.isEmpty())
                    return;
                state.buffer += chunk;
            }
            if (state.buffer.size() < kLengthFieldSize)
                return;

            QDataStream sizeStream(state.buffer.left(static_cast<int>(kLengthFieldSize)));
            sizeStream.setVersion(QDataStream::Qt_6_0);
            sizeStream >> state.payloadSize;
            if (sizeStream.status() != QDataStream::Ok
                || state.payloadSize > kMaxIpcPayloadSize) {
                rejectIpcConnection(connection);
                return;
            }
            state.haveSize = true;
        }

        const qsizetype totalSize = kLengthFieldSize + static_cast<qsizetype>(state.payloadSize);
        const qsizetype remaining = totalSize - state.buffer.size();
        if (remaining > 0) {
            const QByteArray chunk = connection->read(remaining);
            if (!chunk.isEmpty())
                state.buffer += chunk;
        }
        if (state.buffer.size() < totalSize)
            return;

        QDataStream payloadStream(state.buffer.mid(static_cast<int>(kLengthFieldSize),
                                                   static_cast<int>(state.payloadSize)));
        payloadStream.setVersion(QDataStream::Qt_6_0);
        QStringList paths;
        payloadStream >> paths;
        const bool payloadOk = payloadStream.status() == QDataStream::Ok;
        rejectIpcConnection(connection);
        if (payloadOk) {
            if (paths.isEmpty()) {
                window.raiseToFront();
            } else {
                window.openExternalFiles(paths);
                window.raiseToFront();
            }
        }
    };

    QObject::connect(&server, &QLocalServer::newConnection, &window, [&]() {
        while (server.hasPendingConnections()) {
            QLocalSocket *connection = server.nextPendingConnection();
            if (!connection)
                continue;

            IpcConnectionState &state = ipcConnections[connection];
            state.timeout = new QTimer(connection);
            state.timeout->setSingleShot(true);
            state.timeout->setInterval(kIpcIdleTimeoutMs);

            QObject::connect(connection, &QLocalSocket::readyRead, connection,
                             [connection, &handleIpcData]() { handleIpcData(connection); });
            QObject::connect(connection, &QLocalSocket::disconnected, connection,
                             [connection, &cleanupIpcConnection]() {
                                 cleanupIpcConnection(connection);
                                 connection->deleteLater();
                             });
            QObject::connect(state.timeout, &QTimer::timeout, connection,
                             [connection, &cleanupIpcConnection]() {
                                 cleanupIpcConnection(connection);
                                 connection->disconnectFromServer();
                                 connection->deleteLater();
                             });
            state.timeout->start();

            if (connection->bytesAvailable() > 0)
                handleIpcData(connection);
        }
    });

    window.show();
    if (!files.isEmpty())
        window.openExternalFiles(files);

    const int exitCode = app.exec();
    const QList<QLocalSocket *> remainingConnections = ipcConnections.keys();
    for (QLocalSocket *connection : remainingConnections) {
        cleanupIpcConnection(connection);
        connection->disconnectFromServer();
        delete connection;
    }
    return exitCode;
}
