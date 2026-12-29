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

    scanner.startScan(dbPath, folders);

    QElapsedTimer timer;
    timer.start();
    while (finishedSpy.isEmpty() && failedSpy.isEmpty() && timer.elapsed() < 10000)
        QTest::qWait(10);

    if (!failedSpy.isEmpty()) {
        result.error = failedSpy.first().at(0).toString();
        return result;
    }
    if (finishedSpy.isEmpty()) {
        result.error = QStringLiteral("Timed out waiting for scan to finish");
        return result;
    }

    result.summary = qvariant_cast<ScanSummary>(finishedSpy.first().at(0));

    timer.restart();
    while (scanner.isRunning() && timer.elapsed() < 5000)
        QTest::qWait(5);
    if (scanner.isRunning()) {
        result.error = QStringLiteral("Scanner thread did not clean up");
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
    void ratingPersistence();
    void playlistCreateRenameDeleteAndReorder();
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
    track.rating = 3;

    QVERIFY(db.upsertTrack(track));
    QVector<Track> tracks = db.fetchAllTracks();
    QCOMPARE(tracks.size(), 1);
    const qint64 trackId = tracks.first().id;
    QVERIFY(trackId > 0);
    QCOMPARE(tracks.first().title, QStringLiteral("Original Title"));
    QCOMPARE(tracks.first().rating, 3);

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
    QCOMPARE(tracks.first().rating, 3);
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

void LibraryDbTest::ratingPersistence()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dbPath = dir.filePath(QStringLiteral("library.db"));

    qint64 trackId = 0;
    {
        LibraryDb db;
        QVERIFY2(db.open(dbPath), qPrintable(db.lastError()));

        const Track track = makeTrack(dir.filePath(QStringLiteral("song.flac")),
                                      QStringLiteral("Song"));
        QVERIFY(db.upsertTrack(track));

        const QVector<Track> tracks = db.fetchAllTracks();
        QCOMPARE(tracks.size(), 1);
        trackId = tracks.first().id;
        QCOMPARE(tracks.first().rating, 0);

        QVERIFY(db.setRating(trackId, 4));
        QCOMPARE(db.fetchAllTracks().first().rating, 4);

        Track updated = track;
        updated.title = QStringLiteral("Rescanned Song");
        updated.fileSize = 4096;
        updated.mtimeSec = 1700000200;
        QVERIFY(db.upsertTrack(updated));
        const QVector<Track> rescanned = db.fetchAllTracks();
        QCOMPARE(rescanned.size(), 1);
        QCOMPARE(rescanned.first().title, QStringLiteral("Rescanned Song"));
        QCOMPARE(rescanned.first().rating, 4);
    }

    LibraryDb reopened;
    QVERIFY2(reopened.open(dbPath), qPrintable(reopened.lastError()));
    const QVector<Track> tracks = reopened.fetchAllTracks();
    QCOMPARE(tracks.size(), 1);
    QCOMPARE(tracks.first().id, trackId);
    QCOMPARE(tracks.first().rating, 4);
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

QTEST_GUILESS_MAIN(LibraryDbTest)

#include "test_library_db.moc"
