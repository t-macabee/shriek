#include <QtTest>

#include <QDataStream>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>

#include <sqlite3.h>

#include "library/LibraryDb.h"
#include "library/LibraryScanner.h"

namespace {

bool writeTinyWav(const QString &path)
{
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);

    constexpr quint16 channels = 1;
    constexpr quint16 bitsPerSample = 16;
    constexpr quint32 sampleRate = 44100;
    constexpr quint32 dataSize = 400;
    constexpr quint16 blockAlign = channels * (bitsPerSample / 8);

    out.writeRawData("RIFF", 4);
    out << quint32(36 + dataSize);
    out.writeRawData("WAVE", 4);
    out.writeRawData("fmt ", 4);
    out << quint32(16) << quint16(1) << channels << sampleRate
        << quint32(sampleRate * blockAlign) << blockAlign << bitsPerSample;
    out.writeRawData("data", 4);
    out << dataSize;
    out.writeRawData(QByteArray(dataSize, '\0').constData(), dataSize);

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    return file.write(bytes) == bytes.size();
}

Track makeTrack(const QString &path, const QString &title)
{
    const QFileInfo info(path);
    Track track;
    track.path = QFileInfo(path).absoluteFilePath();
    track.dirPath = info.absolutePath();
    track.fileName = info.fileName();
    track.fileSize = 1024;
    track.mtimeSec = 1700000000;
    track.title = title;
    track.artist = QStringLiteral("Test Artist");
    track.album = QStringLiteral("Test Album");
    track.albumArtist = QStringLiteral("Test Artist");
    track.genre = QStringLiteral("Test Genre");
    track.durationSec = 180;
    track.addedAt = 1700000001;
    return track;
}

QVector<qint64> idsOf(const QVector<Track> &tracks)
{
    QVector<qint64> ids;
    ids.reserve(tracks.size());
    for (const Track &track : tracks)
        ids.append(track.id);
    return ids;
}

struct ScanResult
{
    bool ok = false;
    ScanSummary summary;
    QString error;
};

ScanResult runScan(LibraryScanner &scanner, const QString &dbPath, const QStringList &folders)
{
    ScanResult result;
    QSignalSpy finishedSpy(&scanner, &LibraryScanner::scanFinished);
    QSignalSpy failedSpy(&scanner, &LibraryScanner::scanFailed);

    QObject probe;
    bool runningAtFinish = false;
    bool runningAtFailure = false;
    QObject::connect(&scanner, &LibraryScanner::scanFinished, &probe,
                     [&](const ScanSummary &) { runningAtFinish = scanner.isRunning(); },
                     Qt::DirectConnection);
    QObject::connect(&scanner, &LibraryScanner::scanFailed, &probe,
                     [&](const QString &) { runningAtFailure = scanner.isRunning(); },
                     Qt::DirectConnection);

    scanner.startScan(dbPath, folders);

    QElapsedTimer timer;
    timer.start();
    while (finishedSpy.isEmpty() && failedSpy.isEmpty() && timer.elapsed() < 10000)
        QTest::qWait(10);

    if (!failedSpy.isEmpty()) {
        if (runningAtFailure) {
            result.error = QStringLiteral("Scanner still running when scan failed");
            return result;
        }
        result.error = failedSpy.first().at(0).toString();
        return result;
    }
    if (finishedSpy.isEmpty()) {
        result.error = QStringLiteral("Timed out waiting for scan to finish");
        return result;
    }

    result.summary = qvariant_cast<ScanSummary>(finishedSpy.first().at(0));
    if (runningAtFinish) {
        result.error = QStringLiteral("Scanner still running when scan finished");
        return result;
    }
    if (scanner.isRunning()) {
        result.error = QStringLiteral("Scanner still running after scan finished");
        return result;
    }

    result.ok = true;
    return result;
}

}

class LibraryDbTest : public QObject
{
    Q_OBJECT

private slots:
    void schemaInit();
    void upsertIdempotency();
    void missingFilePruning();
    void playlistCreateRenameDeleteAndReorder();
    void playlistNamesCaseInsensitive();
    void deleteTracksUnderOverlappingFolders();
    void scannerSkipsHiddenEntries();
    void scannerHandlesDirectorySymlinks();
    void scannerStartsFollowUpScanInsideFinishedSignal();
    void scannerSignalsFailedAfterThreadCleanup();
};

void LibraryDbTest::schemaInit()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dbPath = dir.filePath(QStringLiteral("nested/shriek/library.db"));
    QVERIFY(!QFileInfo::exists(dbPath));

    LibraryDb db;
    QVERIFY2(db.open(dbPath), qPrintable(db.lastError()));
    QVERIFY(db.isOpen());
    QCOMPARE(db.path(), QFileInfo(dbPath).absoluteFilePath());
    QVERIFY(QFileInfo::exists(dbPath));
    QVERIFY(db.fetchAllTracks().isEmpty());
    QVERIFY(db.fetchPlaylists().isEmpty());

    sqlite3 *raw = nullptr;
    const QByteArray pathUtf8 = QFileInfo(dbPath).absoluteFilePath().toUtf8();
    QCOMPARE(sqlite3_open_v2(pathUtf8.constData(), &raw, SQLITE_OPEN_READONLY, nullptr),
             SQLITE_OK);
    QVERIFY(raw != nullptr);

    sqlite3_stmt *stmt = nullptr;
    QCOMPARE(sqlite3_prepare_v2(
                 raw,
                 "SELECT name FROM sqlite_master WHERE type = 'table' "
                 "AND name IN ('tracks', 'playlists', 'playlist_items');",
                 -1, &stmt, nullptr),
             SQLITE_OK);

    QStringList tables;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char *text = sqlite3_column_text(stmt, 0);
        tables.append(QString::fromUtf8(reinterpret_cast<const char *>(text)));
    }
    sqlite3_finalize(stmt);
    sqlite3_close(raw);

    tables.sort();
    QCOMPARE(tables, QStringList({QStringLiteral("playlist_items"),
                                  QStringLiteral("playlists"),
                                  QStringLiteral("tracks")}));

    db.close();
    QVERIFY(!db.isOpen());
    QVERIFY2(db.open(dbPath), qPrintable(db.lastError()));
    QVERIFY(db.fetchAllTracks().isEmpty());
}

void LibraryDbTest::upsertIdempotency()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    LibraryDb db;
    QVERIFY2(db.open(dir.filePath(QStringLiteral("library.db"))), qPrintable(db.lastError()));

    const QString trackPath = dir.filePath(QStringLiteral("album/song.mp3"));
    Track track = makeTrack(trackPath, QStringLiteral("Original Title"));

    QVERIFY(db.upsertTrack(track));
    QVector<Track> tracks = db.fetchAllTracks();
    QCOMPARE(tracks.size(), 1);
    const qint64 trackId = tracks.first().id;
    QVERIFY(trackId > 0);
    QCOMPARE(tracks.first().title, QStringLiteral("Original Title"));
    QCOMPARE(tracks.first().addedAt, 1700000001);

    QVERIFY(db.upsertTrack(track));
    tracks = db.fetchAllTracks();
    QCOMPARE(tracks.size(), 1);
    QCOMPARE(tracks.first().id, trackId);

    Track updated = track;
    updated.title = QStringLiteral("Updated Title");
    updated.fileSize = 2048;
    updated.mtimeSec = 1700000100;
    QVERIFY(db.upsertTrack(updated));

    tracks = db.fetchAllTracks();
    QCOMPARE(tracks.size(), 1);
    QCOMPARE(tracks.first().id, trackId);
    QCOMPARE(tracks.first().title, QStringLiteral("Updated Title"));
    QCOMPARE(tracks.first().fileSize, 2048);
    QCOMPARE(tracks.first().mtimeSec, 1700000100);
    QCOMPARE(tracks.first().addedAt, 1700000001);
}

void LibraryDbTest::missingFilePruning()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString musicDir = dir.filePath(QStringLiteral("music"));
    QVERIFY(QDir().mkpath(musicDir));

    const QString firstPath = musicDir + QStringLiteral("/first.wav");
    const QString secondPath = musicDir + QStringLiteral("/second.wav");
    QVERIFY(writeTinyWav(firstPath));
    QVERIFY(writeTinyWav(secondPath));

    LibraryDb db;
    const QString dbPath = dir.filePath(QStringLiteral("library.db"));
    QVERIFY2(db.open(dbPath), qPrintable(db.lastError()));

    LibraryScanner scanner;
    ScanResult initial = runScan(scanner, dbPath, {musicDir});
    QVERIFY2(initial.ok, qPrintable(initial.error));
    QCOMPARE(initial.summary.added, 2);
    QCOMPARE(initial.summary.removed, 0);
    QCOMPARE(initial.summary.errors, 0);

    QVector<Track> tracks = db.fetchAllTracks();
    QCOMPARE(tracks.size(), 2);

    QVERIFY(QFile::remove(firstPath));

    ScanResult rescan = runScan(scanner, dbPath, {musicDir});
    QVERIFY2(rescan.ok, qPrintable(rescan.error));
    QCOMPARE(rescan.summary.added, 0);
    QCOMPARE(rescan.summary.removed, 1);
    QCOMPARE(rescan.summary.errors, 0);

    tracks = db.fetchAllTracks();
    QCOMPARE(tracks.size(), 1);
    QCOMPARE(tracks.first().path, QFileInfo(secondPath).absoluteFilePath());

    QVERIFY(QFile::remove(secondPath));

    ScanResult finalScan = runScan(scanner, dbPath, {musicDir});
    QVERIFY2(finalScan.ok, qPrintable(finalScan.error));
    QCOMPARE(finalScan.summary.added, 0);
    QCOMPARE(finalScan.summary.removed, 1);
    QVERIFY(db.fetchAllTracks().isEmpty());
}

void LibraryDbTest::playlistCreateRenameDeleteAndReorder()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    LibraryDb db;
    QVERIFY2(db.open(dir.filePath(QStringLiteral("library.db"))), qPrintable(db.lastError()));

    QVector<qint64> trackIds;
    for (int i = 1; i <= 3; ++i) {
        const Track track = makeTrack(
            dir.filePath(QStringLiteral("track-%1.flac").arg(i)),
            QStringLiteral("Track %1").arg(i));
        QVERIFY(db.upsertTrack(track));
    }
    const QVector<Track> tracks = db.fetchAllTracks();
    QCOMPARE(tracks.size(), 3);
    for (const Track &track : tracks)
        trackIds.append(track.id);
    QCOMPARE(trackIds.size(), 3);

    const std::optional<qint64> firstId = db.createPlaylist(QStringLiteral("Road Trip"));
    QVERIFY(firstId.has_value());
    QVERIFY(*firstId > 0);
    const std::optional<qint64> secondId = db.createPlaylist(QStringLiteral("Focus"));
    QVERIFY(secondId.has_value());
    QVERIFY(*secondId > 0);
    QVERIFY(*firstId != *secondId);

    QVector<Playlist> playlists = db.fetchPlaylists();
    QCOMPARE(playlists.size(), 2);
    QStringList names;
    for (const Playlist &playlist : playlists)
        names.append(playlist.name);
    names.sort();
    QCOMPARE(names, QStringList({QStringLiteral("Focus"), QStringLiteral("Road Trip")}));

    QVERIFY(db.renamePlaylist(*firstId, QStringLiteral("Night Drive")));
    playlists = db.fetchPlaylists();
    QCOMPARE(playlists.size(), 2);
    bool foundRenamed = false;
    for (const Playlist &playlist : playlists) {
        if (playlist.id == *firstId) {
            QCOMPARE(playlist.name, QStringLiteral("Night Drive"));
            foundRenamed = true;
        }
        QVERIFY(playlist.name != QStringLiteral("Road Trip"));
    }
    QVERIFY(foundRenamed);

    QVERIFY(db.appendTrackToPlaylist(*firstId, trackIds.at(0)));
    QVERIFY(db.appendTrackToPlaylist(*firstId, trackIds.at(1)));
    QVERIFY(db.appendTrackToPlaylist(*firstId, trackIds.at(2)));
    QCOMPARE(idsOf(db.fetchPlaylistTracks(*firstId)),
             QVector<qint64>({trackIds.at(0), trackIds.at(1), trackIds.at(2)}));

    QVERIFY(db.replacePlaylistItems(*firstId,
                                    {trackIds.at(2), trackIds.at(0), trackIds.at(1)}));
    QCOMPARE(idsOf(db.fetchPlaylistTracks(*firstId)),
             QVector<qint64>({trackIds.at(2), trackIds.at(0), trackIds.at(1)}));

    QVERIFY(db.deletePlaylist(*secondId));
    playlists = db.fetchPlaylists();
    QCOMPARE(playlists.size(), 1);
    QCOMPARE(playlists.first().id, *firstId);
    QVERIFY(db.fetchPlaylistTracks(*secondId).isEmpty());

    QVERIFY(db.deletePlaylist(*firstId));
    QVERIFY(db.fetchPlaylists().isEmpty());
    QVERIFY(db.fetchPlaylistTracks(*firstId).isEmpty());
}

void LibraryDbTest::playlistNamesCaseInsensitive()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    {
        LibraryDb db;
        QVERIFY2(db.open(dir.filePath(QStringLiteral("new/library.db"))), qPrintable(db.lastError()));

        const std::optional<qint64> rockId = db.createPlaylist(QStringLiteral("Rock"));
        QVERIFY(rockId.has_value());
        QVERIFY(!db.createPlaylist(QStringLiteral("rock")).has_value());
        QCOMPARE(db.fetchPlaylists().size(), 1);

        const std::optional<qint64> jazzId = db.createPlaylist(QStringLiteral("Jazz"));
        QVERIFY(jazzId.has_value());
        QVERIFY(!db.renamePlaylist(*jazzId, QStringLiteral("ROCK")));
        QCOMPARE(db.fetchPlaylists().size(), 2);
        for (const Playlist &playlist : db.fetchPlaylists()) {
            if (playlist.id == *jazzId)
                QCOMPARE(playlist.name, QStringLiteral("Jazz"));
        }

        QVERIFY(db.renamePlaylist(*rockId, QStringLiteral("ROCK")));
    }

    {
        const QString legacyDbPath = dir.filePath(QStringLiteral("legacy/library.db"));
        QVERIFY(QDir().mkpath(QFileInfo(legacyDbPath).absolutePath()));
        sqlite3 *raw = nullptr;
        const QByteArray pathUtf8 = QFileInfo(legacyDbPath).absoluteFilePath().toUtf8();
        QCOMPARE(sqlite3_open(pathUtf8.constData(), &raw), SQLITE_OK);
        QVERIFY(raw != nullptr);
        const char *legacySchema =
            "CREATE TABLE playlists ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "name TEXT NOT NULL UNIQUE, "
            "sort_order INTEGER NOT NULL DEFAULT 0, "
            "created_at INTEGER NOT NULL);"
            "INSERT INTO playlists (name, sort_order, created_at) VALUES ('Rock', 0, 1700000000);";
        QCOMPARE(sqlite3_exec(raw, legacySchema, nullptr, nullptr, nullptr), SQLITE_OK);
        sqlite3_close(raw);

        LibraryDb db;
        QVERIFY2(db.open(legacyDbPath), qPrintable(db.lastError()));
        QVERIFY(!db.createPlaylist(QStringLiteral("rock")).has_value());
        const std::optional<qint64> jazzId = db.createPlaylist(QStringLiteral("Jazz"));
        QVERIFY(jazzId.has_value());
        QVERIFY(!db.renamePlaylist(*jazzId, QStringLiteral("ROCK")));
        QCOMPARE(db.fetchPlaylists().size(), 2);
        for (const Playlist &playlist : db.fetchPlaylists()) {
            if (playlist.id == *jazzId)
                QCOMPARE(playlist.name, QStringLiteral("Jazz"));
        }
    }
}

void LibraryDbTest::deleteTracksUnderOverlappingFolders()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    LibraryDb db;
    QVERIFY2(db.open(dir.filePath(QStringLiteral("library.db"))), qPrintable(db.lastError()));

    const QString musicRoot = dir.filePath(QStringLiteral("music"));
    const QString rockRoot = musicRoot + QStringLiteral("/rock");
    const QString liveDir = rockRoot + QStringLiteral("/live");
    const QString jazzDir = musicRoot + QStringLiteral("/jazz");
    const QString siblingRoot = dir.filePath(QStringLiteral("music-other"));

    QVERIFY(QDir().mkpath(rockRoot));
    QVERIFY(QDir().mkpath(liveDir));
    QVERIFY(QDir().mkpath(jazzDir));
    QVERIFY(QDir().mkpath(siblingRoot));

    const QString topPath = musicRoot + QStringLiteral("/top.flac");
    const QString jazzPath = jazzDir + QStringLiteral("/jazz.flac");
    const QString rockPath = rockRoot + QStringLiteral("/rock.flac");
    const QString livePath = liveDir + QStringLiteral("/live.flac");
    const QString siblingPath = siblingRoot + QStringLiteral("/other.flac");

    for (const QString &path : {topPath, jazzPath, rockPath, livePath, siblingPath})
        QVERIFY(db.upsertTrack(makeTrack(path, QFileInfo(path).completeBaseName())));
    QCOMPARE(db.fetchAllTracks().size(), 5);

    // Removing the parent root keeps tracks covered by the nested remaining root.
    QVERIFY(db.deleteTracksUnderFolder(musicRoot + QStringLiteral("/"), {rockRoot}));
    QVector<qint64> remainingIds = idsOf(db.fetchAllTracks());
    QCOMPARE(remainingIds.size(), 3);

    QStringList remainingPaths;
    for (const Track &track : db.fetchAllTracks())
        remainingPaths.append(track.path);
    remainingPaths.sort();
    QStringList expectedPaths = {QFileInfo(rockPath).absoluteFilePath(),
                                 QFileInfo(livePath).absoluteFilePath(),
                                 QFileInfo(siblingPath).absoluteFilePath()};
    expectedPaths.sort();
    QCOMPARE(remainingPaths, expectedPaths);

    // Removing a nested root is a no-op while a covering parent root remains.
    QVERIFY(db.deleteTracksUnderFolder(rockRoot, {musicRoot}));
    QCOMPARE(db.fetchAllTracks().size(), 3);

    // Without remaining roots, the nested folder and its subfolders are removed,
    // but sibling directories sharing a name prefix are untouched.
    QVERIFY(db.deleteTracksUnderFolder(rockRoot, {}));
    const QVector<Track> finalTracks = db.fetchAllTracks();
    QCOMPARE(finalTracks.size(), 1);
    QCOMPARE(finalTracks.first().path, QFileInfo(siblingPath).absoluteFilePath());
}

void LibraryDbTest::scannerSkipsHiddenEntries()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString musicDir = dir.filePath(QStringLiteral("music"));
    const QString hiddenDir = musicDir + QStringLiteral("/.hidden");
    QVERIFY(QDir().mkpath(hiddenDir));

    const QString visiblePath = musicDir + QStringLiteral("/visible.wav");
    const QString hiddenFilePath = musicDir + QStringLiteral("/.hidden-file.wav");
    const QString hiddenDirPath = hiddenDir + QStringLiteral("/hidden.wav");
    QVERIFY(writeTinyWav(visiblePath));
    QVERIFY(writeTinyWav(hiddenFilePath));
    QVERIFY(writeTinyWav(hiddenDirPath));

    LibraryDb db;
    const QString dbPath = dir.filePath(QStringLiteral("library.db"));
    QVERIFY2(db.open(dbPath), qPrintable(db.lastError()));

    LibraryScanner scanner;
    const ScanResult result = runScan(scanner, dbPath, {musicDir});
    QVERIFY2(result.ok, qPrintable(result.error));
    QCOMPARE(result.summary.added, 1);
    QCOMPARE(result.summary.errors, 0);

    const QVector<Track> tracks = db.fetchAllTracks();
    QCOMPARE(tracks.size(), 1);
    QCOMPARE(tracks.first().path, QFileInfo(visiblePath).absoluteFilePath());
}

void LibraryDbTest::scannerHandlesDirectorySymlinks()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString musicDir = dir.filePath(QStringLiteral("music"));
    const QString realDir = musicDir + QStringLiteral("/real");
    QVERIFY(QDir().mkpath(realDir));

    const QString songPath = realDir + QStringLiteral("/song.wav");
    QVERIFY(writeTinyWav(songPath));

    const QString aliasPath = musicDir + QStringLiteral("/alias");
    const QString loopPath = musicDir + QStringLiteral("/loop");
    QVERIFY(QFile::link(realDir, aliasPath));
    QVERIFY(QFile::link(musicDir, loopPath));

    LibraryDb db;
    const QString dbPath = dir.filePath(QStringLiteral("library.db"));
    QVERIFY2(db.open(dbPath), qPrintable(db.lastError()));

    LibraryScanner scanner;
    const ScanResult result = runScan(scanner, dbPath, {musicDir});
    QVERIFY2(result.ok, qPrintable(result.error));
    QCOMPARE(result.summary.added, 1);
    QCOMPARE(result.summary.errors, 0);

    const QVector<Track> tracks = db.fetchAllTracks();
    QCOMPARE(tracks.size(), 1);
    QVERIFY(QFileInfo::exists(tracks.first().path));
}

void LibraryDbTest::scannerStartsFollowUpScanInsideFinishedSignal()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString musicDir = dir.filePath(QStringLiteral("music"));
    QVERIFY(QDir().mkpath(musicDir));
    QVERIFY(writeTinyWav(musicDir + QStringLiteral("/song.wav")));
    const QString dbPath = dir.filePath(QStringLiteral("library.db"));

    LibraryScanner scanner;
    QSignalSpy finishedSpy(&scanner, &LibraryScanner::scanFinished);
    QObject probe;
    bool runningAtFinish = false;
    bool followUpStarted = false;
    int finishCount = 0;
    QObject::connect(&scanner, &LibraryScanner::scanFinished, &probe,
                     [&](const ScanSummary &) {
                         runningAtFinish = runningAtFinish || scanner.isRunning();
                         ++finishCount;
                         if (finishCount == 1) {
                             scanner.startScan(dbPath, {musicDir});
                             followUpStarted = scanner.isRunning();
                         }
                     },
                     Qt::DirectConnection);

    scanner.startScan(dbPath, {musicDir});

    QElapsedTimer timer;
    timer.start();
    while (finishedSpy.count() < 2 && timer.elapsed() < 10000)
        QTest::qWait(10);

    QCOMPARE(finishedSpy.count(), 2);
    QVERIFY(!runningAtFinish);
    QVERIFY(followUpStarted);
    QVERIFY(!scanner.isRunning());
    QCOMPARE(qvariant_cast<ScanSummary>(finishedSpy.first().at(0)).added, 1);
    QCOMPARE(qvariant_cast<ScanSummary>(finishedSpy.last().at(0)).unchanged, 1);
}

void LibraryDbTest::scannerSignalsFailedAfterThreadCleanup()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dbPath = dir.filePath(QStringLiteral("not-a-database"));
    QVERIFY(QDir().mkpath(dbPath));

    LibraryScanner scanner;
    QSignalSpy failedSpy(&scanner, &LibraryScanner::scanFailed);
    QObject probe;
    bool runningAtFailure = false;
    QObject::connect(&scanner, &LibraryScanner::scanFailed, &probe,
                     [&](const QString &) { runningAtFailure = scanner.isRunning(); },
                     Qt::DirectConnection);

    scanner.startScan(dbPath, {});

    QElapsedTimer timer;
    timer.start();
    while (failedSpy.isEmpty() && timer.elapsed() < 10000)
        QTest::qWait(10);

    QCOMPARE(failedSpy.count(), 1);
    QVERIFY(!failedSpy.first().at(0).toString().isEmpty());
    QVERIFY(!runningAtFailure);
    QVERIFY(!scanner.isRunning());
}

QTEST_GUILESS_MAIN(LibraryDbTest)

#include "test_library_db.moc"
