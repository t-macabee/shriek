#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <atomic>

#include "library/Track.h"

class QThread;

class LibraryScanner final : public QObject
{
    Q_OBJECT

public:
    explicit LibraryScanner(QObject *parent = nullptr);
    ~LibraryScanner() override;

    LibraryScanner(const LibraryScanner &) = delete;
    LibraryScanner &operator=(const LibraryScanner &) = delete;

    static bool readTrackTags(const QString &path, Track &track);

    bool isRunning() const { return m_thread != nullptr; }
    void startScan(const QString &dbPath, const QStringList &folders);
    void cancelAndWait();

signals:
    void scanProgress(int done, int total, const QString &currentFileName);
    void scanFinished(const ScanSummary &summary);
    void scanFailed(const QString &error);

private:
    enum class PendingOutcome {
        None,
        Finished,
        Failed
    };

    void runScan(const QString &dbPath, const QStringList &folders);
    void cleanupThread();

    QThread *m_thread = nullptr;
    std::atomic<bool> m_cancel{false};
    PendingOutcome m_pendingOutcome = PendingOutcome::None;
    ScanSummary m_pendingSummary;
    QString m_pendingError;
};
