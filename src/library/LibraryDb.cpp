#include "library/LibraryDb.h"

#include <QByteArray>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QtDebug>

#include <algorithm>

#include <sqlite3.h>

namespace {

struct Statement
{
    sqlite3_stmt *stmt = nullptr;

    Statement() = default;
    ~Statement()
    {
        if (stmt)
            sqlite3_finalize(stmt);
    }

    Statement(const Statement &) = delete;
    Statement &operator=(const Statement &) = delete;
};

void bindNullableText(sqlite3_stmt *stmt, int idx, const QString &value)
{
    if (value.trimmed().isEmpty()) {
        sqlite3_bind_null(stmt, idx);
        return;
    }
    const QByteArray utf8 = value.toUtf8();
    sqlite3_bind_text(stmt, idx, utf8.constData(), utf8.size(), SQLITE_TRANSIENT);
}

void bindNullableInt(sqlite3_stmt *stmt, int idx, const std::optional<int> &opt)
{
    if (!opt || *opt <= 0) {
        sqlite3_bind_null(stmt, idx);
        return;
    }
    sqlite3_bind_int(stmt, idx, *opt);
}

QString readText(sqlite3_stmt *stmt, int col)
{
    const unsigned char *text = sqlite3_column_text(stmt, col);
    if (!text)
        return QString();
    const int bytes = sqlite3_column_bytes(stmt, col);
    return QString::fromUtf8(reinterpret_cast<const char *>(text), bytes);
}

std::optional<int> readOptionalInt(sqlite3_stmt *stmt, int col)
{
    if (sqlite3_column_type(stmt, col) == SQLITE_NULL)
        return std::nullopt;
    return sqlite3_column_int(stmt, col);
}

}

LibraryDb::~LibraryDb()
{
    close();
}

QString LibraryDb::defaultDatabasePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + QStringLiteral("/shriek/library.db");
}

void LibraryDb::captureError()
{
    if (m_db)
        m_lastError = QString::fromUtf8(sqlite3_errmsg(m_db));
    else
        m_lastError = QStringLiteral("SQLite connection is not open");
}

void LibraryDb::close()
{
    if (m_db) {
        sqlite3_close(m_db);
        m_db = nullptr;
    }
    m_path.clear();
}

bool LibraryDb::exec(const char *sql)
{
    char *errMsg = nullptr;
    const int rc = sqlite3_exec(m_db, sql, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        m_lastError = errMsg ? QString::fromUtf8(errMsg) : QString::fromUtf8(sqlite3_errmsg(m_db));
        if (errMsg)
            sqlite3_free(errMsg);
        return false;
    }
    return true;
}

bool LibraryDb::open(const QString &dbPath)
{
    close();

    const QString parentDir = QFileInfo(dbPath).absolutePath();
    if (!QDir().mkpath(parentDir)) {
        m_lastError = QStringLiteral("Failed to create database directory: ") + parentDir;
        return false;
    }

    const QByteArray pathUtf8 = QFileInfo(dbPath).absoluteFilePath().toUtf8();
    const int rc = sqlite3_open_v2(
        pathUtf8.constData(),
        &m_db,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
        nullptr);
    if (rc != SQLITE_OK) {
        captureError();
        if (m_db) {
            sqlite3_close(m_db);
            m_db = nullptr;
        }
        return false;
    }

    m_path = QFileInfo(dbPath).absoluteFilePath();

    if (!exec("PRAGMA foreign_keys = ON;")
        || !exec("PRAGMA journal_mode = WAL;")
        || !exec("PRAGMA busy_timeout = 5000;")
        || !createSchema()) {
        close();
        return false;
    }

    return true;
}

bool LibraryDb::createSchema()
{
    static const char kSchema[] = R"SQL(
        CREATE TABLE IF NOT EXISTS tracks (
            id           INTEGER PRIMARY KEY AUTOINCREMENT,
            path         TEXT NOT NULL UNIQUE,
            dir_path     TEXT NOT NULL,
            file_name    TEXT NOT NULL,
            file_size    INTEGER NOT NULL,
            mtime_sec    INTEGER NOT NULL,
            title        TEXT,
            artist       TEXT,
            album_artist TEXT,
            album        TEXT,
            genre        TEXT,
            track_no     INTEGER,
            disc_no      INTEGER,
            year         INTEGER,
            duration_sec INTEGER NOT NULL DEFAULT 0,
            rating       INTEGER NOT NULL DEFAULT 0 CHECK (rating BETWEEN 0 AND 5),
            added_at     INTEGER NOT NULL
        );
        CREATE INDEX IF NOT EXISTS idx_tracks_dir_path ON tracks(dir_path);
        CREATE INDEX IF NOT EXISTS idx_tracks_album ON tracks(album_artist, artist, album);
        CREATE INDEX IF NOT EXISTS idx_tracks_genre ON tracks(genre);

        CREATE TABLE IF NOT EXISTS playlists (
            id         INTEGER PRIMARY KEY AUTOINCREMENT,
            name       TEXT NOT NULL UNIQUE,
            sort_order INTEGER NOT NULL DEFAULT 0,
            created_at INTEGER NOT NULL
        );

        CREATE TABLE IF NOT EXISTS playlist_items (
            playlist_id INTEGER NOT NULL REFERENCES playlists(id) ON DELETE CASCADE,
            track_id    INTEGER NOT NULL REFERENCES tracks(id) ON DELETE CASCADE,
            position    INTEGER NOT NULL,
            PRIMARY KEY (playlist_id, position)
        );
        CREATE INDEX IF NOT EXISTS idx_playlist_items_track ON playlist_items(track_id);
    )SQL";
    return exec(kSchema);
}

bool LibraryDb::beginTransaction()
{
    return exec("BEGIN IMMEDIATE;");
}

bool LibraryDb::commitTransaction()
{
    return exec("COMMIT;");
}

void LibraryDb::rollbackTransaction()
{
    if (!m_db)
        return;
    sqlite3_exec(m_db, "ROLLBACK;", nullptr, nullptr, nullptr);
}

QHash<QString, LibraryDb::ExistingFile> LibraryDb::loadExistingFiles() const
{
    QHash<QString, ExistingFile> result;
    if (!m_db)
        return result;

    Statement st;
    if (sqlite3_prepare_v2(m_db, "SELECT id, path, file_size, mtime_sec FROM tracks;", -1, &st.stmt, nullptr) != SQLITE_OK) {
        qWarning() << "LibraryDb::loadExistingFiles prepare failed:" << sqlite3_errmsg(m_db);
        return result;
    }

    while (sqlite3_step(st.stmt) == SQLITE_ROW) {
        ExistingFile rec;
        rec.id = sqlite3_column_int64(st.stmt, 0);
        const QString path = readText(st.stmt, 1);
        rec.fileSize = sqlite3_column_int64(st.stmt, 2);
        rec.mtimeSec = sqlite3_column_int64(st.stmt, 3);
        result.insert(path, rec);
    }

    return result;
}

bool LibraryDb::upsertTrack(const Track &track)
{
    if (!m_db) {
        m_lastError = QStringLiteral("SQLite connection is not open");
        return false;
    }

    static const char kSql[] = R"SQL(
        INSERT INTO tracks (
            path, dir_path, file_name, file_size, mtime_sec,
            title, artist, album_artist, album, genre,
            track_no, disc_no, year, duration_sec, rating, added_at
        ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
        ON CONFLICT(path) DO UPDATE SET
            dir_path = excluded.dir_path,
            file_name = excluded.file_name,
            file_size = excluded.file_size,
            mtime_sec = excluded.mtime_sec,
            title = excluded.title,
            artist = excluded.artist,
            album_artist = excluded.album_artist,
            album = excluded.album,
            genre = excluded.genre,
            track_no = excluded.track_no,
            disc_no = excluded.disc_no,
            year = excluded.year,
            duration_sec = excluded.duration_sec;
    )SQL";

    Statement st;
    if (sqlite3_prepare_v2(m_db, kSql, -1, &st.stmt, nullptr) != SQLITE_OK) {
        captureError();
        return false;
    }

    const QByteArray pathUtf8 = track.path.toUtf8();
    sqlite3_bind_text(st.stmt, 1, pathUtf8.constData(), pathUtf8.size(), SQLITE_TRANSIENT);
    const QByteArray dirUtf8 = track.dirPath.toUtf8();
    sqlite3_bind_text(st.stmt, 2, dirUtf8.constData(), dirUtf8.size(), SQLITE_TRANSIENT);
    const QByteArray fileNameUtf8 = track.fileName.toUtf8();
    sqlite3_bind_text(st.stmt, 3, fileNameUtf8.constData(), fileNameUtf8.size(), SQLITE_TRANSIENT);
    sqlite3_bind_int64(st.stmt, 4, track.fileSize);
    sqlite3_bind_int64(st.stmt, 5, track.mtimeSec);
    bindNullableText(st.stmt, 6, track.title);
    bindNullableText(st.stmt, 7, track.artist);
    bindNullableText(st.stmt, 8, track.albumArtist);
    bindNullableText(st.stmt, 9, track.album);
    bindNullableText(st.stmt, 10, track.genre);
    bindNullableInt(st.stmt, 11, track.trackNo);
    bindNullableInt(st.stmt, 12, track.discNo);
    bindNullableInt(st.stmt, 13, track.year);
    sqlite3_bind_int(st.stmt, 14, track.durationSec);
    sqlite3_bind_int(st.stmt, 15, track.rating);
    sqlite3_bind_int64(st.stmt, 16, track.addedAt);

    if (sqlite3_step(st.stmt) != SQLITE_DONE) {
        captureError();
        return false;
    }
    return true;
}

bool LibraryDb::deleteTracksByIds(const QVector<qint64> &ids)
{
    if (ids.isEmpty())
        return true;
    if (!m_db) {
        m_lastError = QStringLiteral("SQLite connection is not open");
        return false;
    }

    Statement st;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM tracks WHERE id = ?;", -1, &st.stmt, nullptr) != SQLITE_OK) {
        captureError();
        return false;
    }

    for (const qint64 id : ids) {
        sqlite3_reset(st.stmt);
        sqlite3_bind_int64(st.stmt, 1, id);
        if (sqlite3_step(st.stmt) != SQLITE_DONE) {
            captureError();
            return false;
        }
    }
    return true;
}

QVector<Track> LibraryDb::fetchAllTracks() const
{
    QVector<Track> tracks;
    if (!m_db)
        return tracks;

    static const char kSql[] = R"SQL(
        SELECT id, path, dir_path, file_name, file_size, mtime_sec,
               title, artist, album_artist, album, genre,
               track_no, disc_no, year, duration_sec, rating, added_at
        FROM tracks
        ORDER BY LOWER(COALESCE(NULLIF(album_artist, ''), artist, '')),
                 LOWER(COALESCE(album, '')),
                 COALESCE(disc_no, 0),
                 COALESCE(track_no, 0),
                 LOWER(file_name);
    )SQL";

    Statement st;
    if (sqlite3_prepare_v2(m_db, kSql, -1, &st.stmt, nullptr) != SQLITE_OK) {
        qWarning() << "LibraryDb::fetchAllTracks prepare failed:" << sqlite3_errmsg(m_db);
        return tracks;
    }

    while (sqlite3_step(st.stmt) == SQLITE_ROW) {
        Track t;
        t.id = sqlite3_column_int64(st.stmt, 0);
        t.path = readText(st.stmt, 1);
        t.dirPath = readText(st.stmt, 2);
        t.fileName = readText(st.stmt, 3);
        t.fileSize = sqlite3_column_int64(st.stmt, 4);
        t.mtimeSec = sqlite3_column_int64(st.stmt, 5);
        t.title = readText(st.stmt, 6);
        t.artist = readText(st.stmt, 7);
        t.albumArtist = readText(st.stmt, 8);
        t.album = readText(st.stmt, 9);
        t.genre = readText(st.stmt, 10);
        t.trackNo = readOptionalInt(st.stmt, 11);
        t.discNo = readOptionalInt(st.stmt, 12);
        t.year = readOptionalInt(st.stmt, 13);
        t.durationSec = sqlite3_column_int(st.stmt, 14);
        t.rating = sqlite3_column_int(st.stmt, 15);
        t.addedAt = sqlite3_column_int64(st.stmt, 16);
        tracks.append(t);
    }

    return tracks;
}

bool LibraryDb::setRating(qint64 trackId, int rating)
{
    if (!m_db) {
        m_lastError = QStringLiteral("SQLite connection is not open");
        return false;
    }

    Statement st;
    if (sqlite3_prepare_v2(m_db, "UPDATE tracks SET rating = ?1 WHERE id = ?2;", -1, &st.stmt, nullptr) != SQLITE_OK) {
        captureError();
        return false;
    }

    const int clamped = std::clamp(rating, 0, 5);
    sqlite3_bind_int(st.stmt, 1, clamped);
    sqlite3_bind_int64(st.stmt, 2, trackId);
    if (sqlite3_step(st.stmt) != SQLITE_DONE) {
        captureError();
        return false;
    }
    return true;
}

LibraryStats LibraryDb::fetchStats() const
{
    LibraryStats stats;
    if (!m_db)
        return stats;

    static const char kSql[] =
        "SELECT COUNT(*), COALESCE(SUM(duration_sec), 0), COALESCE(SUM(file_size), 0) FROM tracks;";

    Statement st;
    if (sqlite3_prepare_v2(m_db, kSql, -1, &st.stmt, nullptr) != SQLITE_OK) {
        qWarning() << "LibraryDb::fetchStats prepare failed:" << sqlite3_errmsg(m_db);
        return stats;
    }

    if (sqlite3_step(st.stmt) == SQLITE_ROW) {
        stats.trackCount = sqlite3_column_int64(st.stmt, 0);
        stats.totalDurationSec = sqlite3_column_int64(st.stmt, 1);
        stats.totalSizeBytes = sqlite3_column_int64(st.stmt, 2);
    }

    return stats;
}
