#include "library/LibraryDb.h"

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QtDebug>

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

Track readTrack(sqlite3_stmt *stmt)
{
    Track t;
    t.id = sqlite3_column_int64(stmt, 0);
    t.path = readText(stmt, 1);
    t.dirPath = readText(stmt, 2);
    t.fileName = readText(stmt, 3);
    t.fileSize = sqlite3_column_int64(stmt, 4);
    t.mtimeSec = sqlite3_column_int64(stmt, 5);
    t.title = readText(stmt, 6);
    t.artist = readText(stmt, 7);
    t.albumArtist = readText(stmt, 8);
    t.album = readText(stmt, 9);
    t.genre = readText(stmt, 10);
    t.trackNo = readOptionalInt(stmt, 11);
    t.discNo = readOptionalInt(stmt, 12);
    t.year = readOptionalInt(stmt, 13);
    t.durationSec = sqlite3_column_int(stmt, 14);
    t.addedAt = sqlite3_column_int64(stmt, 15);
    return t;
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
    if (m_upsertStmt) {
        sqlite3_finalize(m_upsertStmt);
        m_upsertStmt = nullptr;
    }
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
            added_at     INTEGER NOT NULL
        );
        DROP INDEX IF EXISTS idx_tracks_dir_path;
        DROP INDEX IF EXISTS idx_tracks_album;
        DROP INDEX IF EXISTS idx_tracks_genre;

        CREATE TABLE IF NOT EXISTS playlists (
            id         INTEGER PRIMARY KEY AUTOINCREMENT,
            name       TEXT NOT NULL COLLATE NOCASE UNIQUE,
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
            track_no, disc_no, year, duration_sec, added_at
        ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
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

    if (!m_upsertStmt) {
        if (sqlite3_prepare_v2(m_db, kSql, -1, &m_upsertStmt, nullptr) != SQLITE_OK) {
            captureError();
            return false;
        }
    }

    sqlite3_reset(m_upsertStmt);
    sqlite3_clear_bindings(m_upsertStmt);

    const QByteArray pathUtf8 = track.path.toUtf8();
    sqlite3_bind_text(m_upsertStmt, 1, pathUtf8.constData(), pathUtf8.size(), SQLITE_TRANSIENT);
    const QByteArray dirUtf8 = track.dirPath.toUtf8();
    sqlite3_bind_text(m_upsertStmt, 2, dirUtf8.constData(), dirUtf8.size(), SQLITE_TRANSIENT);
    const QByteArray fileNameUtf8 = track.fileName.toUtf8();
    sqlite3_bind_text(m_upsertStmt, 3, fileNameUtf8.constData(), fileNameUtf8.size(), SQLITE_TRANSIENT);
    sqlite3_bind_int64(m_upsertStmt, 4, track.fileSize);
    sqlite3_bind_int64(m_upsertStmt, 5, track.mtimeSec);
    bindNullableText(m_upsertStmt, 6, track.title);
    bindNullableText(m_upsertStmt, 7, track.artist);
    bindNullableText(m_upsertStmt, 8, track.albumArtist);
    bindNullableText(m_upsertStmt, 9, track.album);
    bindNullableText(m_upsertStmt, 10, track.genre);
    bindNullableInt(m_upsertStmt, 11, track.trackNo);
    bindNullableInt(m_upsertStmt, 12, track.discNo);
    bindNullableInt(m_upsertStmt, 13, track.year);
    sqlite3_bind_int(m_upsertStmt, 14, track.durationSec);
    sqlite3_bind_int64(m_upsertStmt, 15, track.addedAt);

    if (sqlite3_step(m_upsertStmt) != SQLITE_DONE) {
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

bool LibraryDb::deleteTracksUnderFolder(const QString &folderPath, const QStringList &remainingRoots)
{
    if (!m_db) {
        m_lastError = QStringLiteral("SQLite connection is not open");
        return false;
    }

    const QString cleanedFolder = QDir::cleanPath(folderPath);
    QString folderPrefix = cleanedFolder;
    if (!folderPrefix.endsWith(QLatin1Char('/')))
        folderPrefix += QLatin1Char('/');

    QStringList remainingCleaned;
    QStringList remainingPrefixes;
    for (const QString &root : remainingRoots) {
        const QString cleaned = QDir::cleanPath(root);
        if (cleaned.isEmpty())
            continue;
        remainingCleaned.append(cleaned);
        remainingPrefixes.append(cleaned.endsWith(QLatin1Char('/'))
                                    ? cleaned
                                    : cleaned + QLatin1Char('/'));
    }

    const auto isCovered = [&remainingCleaned, &remainingPrefixes](const QString &dirPath) {
        for (int i = 0; i < remainingCleaned.size(); ++i) {
            if (dirPath == remainingCleaned.at(i) || dirPath.startsWith(remainingPrefixes.at(i)))
                return true;
        }
        return false;
    };

    QVector<qint64> toDelete;
    {
        Statement st;
        if (sqlite3_prepare_v2(m_db, "SELECT id, dir_path FROM tracks;", -1, &st.stmt, nullptr) != SQLITE_OK) {
            captureError();
            return false;
        }
        while (sqlite3_step(st.stmt) == SQLITE_ROW) {
            const qint64 id = sqlite3_column_int64(st.stmt, 0);
            const QString dirPath = readText(st.stmt, 1);
            if (dirPath != cleanedFolder && !dirPath.startsWith(folderPrefix))
                continue;
            if (isCovered(dirPath))
                continue;
            toDelete.append(id);
        }
    }

    if (toDelete.isEmpty())
        return true;
    if (!beginTransaction())
        return false;
    if (!deleteTracksByIds(toDelete)) {
        rollbackTransaction();
        return false;
    }
    if (!commitTransaction()) {
        rollbackTransaction();
        return false;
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
               track_no, disc_no, year, duration_sec, added_at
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

    while (sqlite3_step(st.stmt) == SQLITE_ROW)
        tracks.append(readTrack(st.stmt));

    return tracks;
}

QVector<Playlist> LibraryDb::fetchPlaylists() const
{
    QVector<Playlist> playlists;
    if (!m_db)
        return playlists;

    static const char kSql[] =
        "SELECT id, name, sort_order, created_at FROM playlists ORDER BY sort_order, LOWER(name), id;";

    Statement st;
    if (sqlite3_prepare_v2(m_db, kSql, -1, &st.stmt, nullptr) != SQLITE_OK) {
        qWarning() << "LibraryDb::fetchPlaylists prepare failed:" << sqlite3_errmsg(m_db);
        return playlists;
    }

    while (sqlite3_step(st.stmt) == SQLITE_ROW) {
        Playlist p;
        p.id = sqlite3_column_int64(st.stmt, 0);
        p.name = readText(st.stmt, 1);
        p.sortOrder = sqlite3_column_int(st.stmt, 2);
        p.createdAt = sqlite3_column_int64(st.stmt, 3);
        playlists.append(p);
    }

    return playlists;
}

std::optional<qint64> LibraryDb::createPlaylist(const QString &name)
{
    if (!m_db) {
        m_lastError = QStringLiteral("SQLite connection is not open");
        return std::nullopt;
    }

    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        m_lastError = QStringLiteral("Playlist name cannot be empty.");
        return std::nullopt;
    }

    const QByteArray nameUtf8 = trimmed.toUtf8();
    {
        Statement existing;
        if (sqlite3_prepare_v2(m_db,
                               "SELECT 1 FROM playlists WHERE LOWER(name) = LOWER(?1);",
                               -1, &existing.stmt, nullptr) != SQLITE_OK) {
            captureError();
            return std::nullopt;
        }
        sqlite3_bind_text(existing.stmt, 1, nameUtf8.constData(), nameUtf8.size(), SQLITE_TRANSIENT);
        const int stepResult = sqlite3_step(existing.stmt);
        if (stepResult == SQLITE_ROW) {
            m_lastError = QStringLiteral("A playlist with that name already exists.");
            return std::nullopt;
        }
        if (stepResult != SQLITE_DONE) {
            captureError();
            return std::nullopt;
        }
    }

    int nextOrder = 0;
    {
        Statement orderSt;
        if (sqlite3_prepare_v2(m_db, "SELECT COALESCE(MAX(sort_order), -1) + 1 FROM playlists;", -1, &orderSt.stmt, nullptr) != SQLITE_OK) {
            captureError();
            return std::nullopt;
        }
        if (sqlite3_step(orderSt.stmt) == SQLITE_ROW)
            nextOrder = sqlite3_column_int(orderSt.stmt, 0);
    }

    Statement st;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT INTO playlists (name, sort_order, created_at) VALUES (?1, ?2, ?3);",
                           -1, &st.stmt, nullptr) != SQLITE_OK) {
        captureError();
        return std::nullopt;
    }

    sqlite3_bind_text(st.stmt, 1, nameUtf8.constData(), nameUtf8.size(), SQLITE_TRANSIENT);
    sqlite3_bind_int(st.stmt, 2, nextOrder);
    sqlite3_bind_int64(st.stmt, 3, QDateTime::currentSecsSinceEpoch());

    if (sqlite3_step(st.stmt) != SQLITE_DONE) {
        if (sqlite3_extended_errcode(m_db) == SQLITE_CONSTRAINT_UNIQUE)
            m_lastError = QStringLiteral("A playlist with that name already exists.");
        else
            captureError();
        return std::nullopt;
    }
    return sqlite3_last_insert_rowid(m_db);
}

bool LibraryDb::renamePlaylist(qint64 playlistId, const QString &newName)
{
    if (!m_db) {
        m_lastError = QStringLiteral("SQLite connection is not open");
        return false;
    }

    const QString trimmed = newName.trimmed();
    if (trimmed.isEmpty()) {
        m_lastError = QStringLiteral("Playlist name cannot be empty.");
        return false;
    }

    const QByteArray nameUtf8 = trimmed.toUtf8();
    {
        Statement existing;
        if (sqlite3_prepare_v2(m_db,
                               "SELECT 1 FROM playlists WHERE LOWER(name) = LOWER(?1) AND id != ?2;",
                               -1, &existing.stmt, nullptr) != SQLITE_OK) {
            captureError();
            return false;
        }
        sqlite3_bind_text(existing.stmt, 1, nameUtf8.constData(), nameUtf8.size(), SQLITE_TRANSIENT);
        sqlite3_bind_int64(existing.stmt, 2, playlistId);
        const int stepResult = sqlite3_step(existing.stmt);
        if (stepResult == SQLITE_ROW) {
            m_lastError = QStringLiteral("A playlist with that name already exists.");
            return false;
        }
        if (stepResult != SQLITE_DONE) {
            captureError();
            return false;
        }
    }

    Statement st;
    if (sqlite3_prepare_v2(m_db,
                           "UPDATE playlists SET name = ?1 WHERE id = ?2;",
                           -1, &st.stmt, nullptr) != SQLITE_OK) {
        captureError();
        return false;
    }

    sqlite3_bind_text(st.stmt, 1, nameUtf8.constData(), nameUtf8.size(), SQLITE_TRANSIENT);
    sqlite3_bind_int64(st.stmt, 2, playlistId);

    if (sqlite3_step(st.stmt) != SQLITE_DONE) {
        if (sqlite3_extended_errcode(m_db) == SQLITE_CONSTRAINT_UNIQUE)
            m_lastError = QStringLiteral("A playlist with that name already exists.");
        else
            captureError();
        return false;
    }
    if (sqlite3_changes(m_db) == 0) {
        m_lastError = QStringLiteral("Playlist not found.");
        return false;
    }
    return true;
}

bool LibraryDb::deletePlaylist(qint64 playlistId)
{
    if (!m_db) {
        m_lastError = QStringLiteral("SQLite connection is not open");
        return false;
    }

    Statement st;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM playlists WHERE id = ?1;", -1, &st.stmt, nullptr) != SQLITE_OK) {
        captureError();
        return false;
    }

    sqlite3_bind_int64(st.stmt, 1, playlistId);
    if (sqlite3_step(st.stmt) != SQLITE_DONE) {
        captureError();
        return false;
    }
    if (sqlite3_changes(m_db) == 0) {
        m_lastError = QStringLiteral("Playlist not found.");
        return false;
    }
    return true;
}

QVector<Track> LibraryDb::fetchPlaylistTracks(qint64 playlistId) const
{
    QVector<Track> tracks;
    if (!m_db)
        return tracks;

    static const char kSql[] = R"SQL(
        SELECT t.id, t.path, t.dir_path, t.file_name, t.file_size, t.mtime_sec,
               t.title, t.artist, t.album_artist, t.album, t.genre,
               t.track_no, t.disc_no, t.year, t.duration_sec, t.added_at
        FROM playlist_items pi
        JOIN tracks t ON t.id = pi.track_id
        WHERE pi.playlist_id = ?1
        ORDER BY pi.position;
    )SQL";

    Statement st;
    if (sqlite3_prepare_v2(m_db, kSql, -1, &st.stmt, nullptr) != SQLITE_OK) {
        qWarning() << "LibraryDb::fetchPlaylistTracks prepare failed:" << sqlite3_errmsg(m_db);
        return tracks;
    }

    sqlite3_bind_int64(st.stmt, 1, playlistId);
    while (sqlite3_step(st.stmt) == SQLITE_ROW)
        tracks.append(readTrack(st.stmt));

    return tracks;
}

bool LibraryDb::appendTrackToPlaylist(qint64 playlistId, qint64 trackId)
{
    if (!m_db) {
        m_lastError = QStringLiteral("SQLite connection is not open");
        return false;
    }

    static const char kSql[] = R"SQL(
        INSERT INTO playlist_items (playlist_id, track_id, position)
        VALUES (?1, ?2, COALESCE((SELECT MAX(position) + 1 FROM playlist_items WHERE playlist_id = ?1), 0));
    )SQL";

    Statement st;
    if (sqlite3_prepare_v2(m_db, kSql, -1, &st.stmt, nullptr) != SQLITE_OK) {
        captureError();
        return false;
    }

    sqlite3_bind_int64(st.stmt, 1, playlistId);
    sqlite3_bind_int64(st.stmt, 2, trackId);
    if (sqlite3_step(st.stmt) != SQLITE_DONE) {
        captureError();
        return false;
    }
    return true;
}

bool LibraryDb::replacePlaylistItems(qint64 playlistId, const QVector<qint64> &trackIds)
{
    if (!m_db) {
        m_lastError = QStringLiteral("SQLite connection is not open");
        return false;
    }

    if (!beginTransaction())
        return false;

    {
        Statement delSt;
        if (sqlite3_prepare_v2(m_db,
                               "DELETE FROM playlist_items WHERE playlist_id = ?1;",
                               -1, &delSt.stmt, nullptr) != SQLITE_OK) {
            captureError();
            rollbackTransaction();
            return false;
        }
        sqlite3_bind_int64(delSt.stmt, 1, playlistId);
        if (sqlite3_step(delSt.stmt) != SQLITE_DONE) {
            captureError();
            rollbackTransaction();
            return false;
        }

        Statement insSt;
        if (sqlite3_prepare_v2(m_db,
                               "INSERT INTO playlist_items (playlist_id, track_id, position) VALUES (?1, ?2, ?3);",
                               -1, &insSt.stmt, nullptr) != SQLITE_OK) {
            captureError();
            rollbackTransaction();
            return false;
        }

        for (int i = 0; i < trackIds.size(); ++i) {
            sqlite3_reset(insSt.stmt);
            sqlite3_bind_int64(insSt.stmt, 1, playlistId);
            sqlite3_bind_int64(insSt.stmt, 2, trackIds.at(i));
            sqlite3_bind_int(insSt.stmt, 3, i);
            if (sqlite3_step(insSt.stmt) != SQLITE_DONE) {
                captureError();
                rollbackTransaction();
                return false;
            }
        }
    }

    if (!commitTransaction()) {
        rollbackTransaction();
        return false;
    }
    return true;
}
