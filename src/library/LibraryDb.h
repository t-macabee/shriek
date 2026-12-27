#pragma once

#include <QHash>
#include <QString>
#include <QVector>

#include "library/Track.h"

struct sqlite3;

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

    QVector<Track> fetchAllTracks() const;
    LibraryStats fetchStats() const;
    bool setRating(qint64 trackId, int rating);

private:
    bool exec(const char *sql);
    bool createSchema();
    void captureError();

    sqlite3 *m_db = nullptr;
    QString m_path;
    QString m_lastError;
};
