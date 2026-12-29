#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

#include "library/Track.h"

struct sqlite3;
struct sqlite3_stmt;

class LibraryDb final
{
public:
    struct ExistingFile
    {
        qint64 id = 0;
        qint64 fileSize = 0;
        qint64 mtimeSec = 0;
    };

    LibraryDb() = default;
    ~LibraryDb();

    LibraryDb(const LibraryDb &) = delete;
    LibraryDb &operator=(const LibraryDb &) = delete;
    LibraryDb(LibraryDb &&) = delete;
    LibraryDb &operator=(LibraryDb &&) = delete;

    static QString defaultDatabasePath();

    bool open(const QString &dbPath);
    void close();
    bool isOpen() const { return m_db != nullptr; }
    QString path() const { return m_path; }
    QString lastError() const { return m_lastError; }

    bool beginTransaction();
    bool commitTransaction();
    void rollbackTransaction();

    QHash<QString, ExistingFile> loadExistingFiles() const;
    bool upsertTrack(const Track &track);
    bool deleteTracksByIds(const QVector<qint64> &ids);
    bool deleteTracksUnderFolder(const QString &folderPath, const QStringList &remainingRoots);

    QVector<Track> fetchAllTracks() const;
    bool setRating(qint64 trackId, int rating);

    QVector<Playlist> fetchPlaylists() const;
    std::optional<qint64> createPlaylist(const QString &name);
    bool renamePlaylist(qint64 playlistId, const QString &newName);
    bool deletePlaylist(qint64 playlistId);

    QVector<Track> fetchPlaylistTracks(qint64 playlistId) const;
    bool appendTrackToPlaylist(qint64 playlistId, qint64 trackId);
    bool replacePlaylistItems(qint64 playlistId, const QVector<qint64> &trackIds);

private:
    bool exec(const char *sql);
    bool createSchema();
    void captureError();

    sqlite3 *m_db = nullptr;
    sqlite3_stmt *m_upsertStmt = nullptr;
    QString m_path;
    QString m_lastError;
};
