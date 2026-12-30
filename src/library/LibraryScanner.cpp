#include "library/LibraryScanner.h"

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QSet>
#include <QThread>

#include <algorithm>

#include <taglib/audioproperties.h>
#include <taglib/fileref.h>
#include <taglib/tag.h>
#include <taglib/tpropertymap.h>

#include "library/AudioFileFilter.h"
#include "library/LibraryDb.h"

namespace {

std::optional<int> parseLeadingInt(const TagLib::String &value)
{
    const QString text = QString::fromStdString(value.to8Bit(true)).trimmed();
    const QString leading = text.section(QLatin1Char('/'), 0, 0).trimmed();
    bool ok = false;
    const int number = leading.toInt(&ok);
    if (!ok || number <= 0)
        return std::nullopt;
    return number;
}

}

bool LibraryScanner::readTrackTags(const QString &path, Track &track)
{
    TagLib::FileRef ref(QFile::encodeName(path).constData(), true, TagLib::AudioProperties::Fast);
    const bool readable = !ref.isNull();

    if (readable && ref.tag()) {
        TagLib::Tag *tag = ref.tag();
        track.title = QString::fromStdString(tag->title().to8Bit(true)).trimmed();
        track.artist = QString::fromStdString(tag->artist().to8Bit(true)).trimmed();
        track.album = QString::fromStdString(tag->album().to8Bit(true)).trimmed();
        track.genre = QString::fromStdString(tag->genre().to8Bit(true)).trimmed();
        if (tag->track() > 0)
            track.trackNo = static_cast<int>(tag->track());
        if (tag->year() > 0)
            track.year = static_cast<int>(tag->year());
    }

    if (readable) {
        const TagLib::PropertyMap props = ref.properties();

        if (props.contains("ALBUMARTIST")) {
            const TagLib::StringList values = props["ALBUMARTIST"];
            for (const TagLib::String &value : values) {
                const QString albumArtist = QString::fromStdString(value.to8Bit(true)).trimmed();
                if (!albumArtist.isEmpty()) {
                    track.albumArtist = albumArtist;
                    break;
                }
            }
        }

        if (props.contains("DISCNUMBER")) {
            const TagLib::StringList values = props["DISCNUMBER"];
            if (!values.isEmpty())
                track.discNo = parseLeadingInt(values.front());
        }

        if (!track.trackNo && props.contains("TRACKNUMBER")) {
            const TagLib::StringList values = props["TRACKNUMBER"];
            if (!values.isEmpty())
                track.trackNo = parseLeadingInt(values.front());
        }
    }

    if (readable && ref.audioProperties()) {
        track.durationSec = std::max(0, ref.audioProperties()->lengthInSeconds());
    }

    return readable;
}

LibraryScanner::LibraryScanner(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<ScanSummary>("ScanSummary");
}

LibraryScanner::~LibraryScanner()
{
    cancelAndWait();
}

void LibraryScanner::startScan(const QString &dbPath, const QStringList &folders)
{
    if (isRunning())
        return;

    m_cancel.store(false);
    m_pendingOutcome = PendingOutcome::None;
    m_pendingSummary = {};
    m_pendingError.clear();
    m_thread = QThread::create([this, dbPath, folders]() {
        runScan(dbPath, folders);
    });
    connect(m_thread, &QThread::finished, this, &LibraryScanner::cleanupThread, Qt::QueuedConnection);
    m_thread->start();
}

void LibraryScanner::cancelAndWait()
{
    m_cancel.store(true);
    if (m_thread) {
        m_thread->wait();
        delete m_thread;
        m_thread = nullptr;
    }
    m_pendingOutcome = PendingOutcome::None;
}

void LibraryScanner::cleanupThread()
{
    if (m_thread) {
        if (m_thread->isRunning())
            m_thread->wait();
        delete m_thread;
        m_thread = nullptr;
    }

    const PendingOutcome outcome = m_pendingOutcome;
    m_pendingOutcome = PendingOutcome::None;
    if (outcome == PendingOutcome::Finished) {
        const ScanSummary summary = m_pendingSummary;
        emit scanFinished(summary);
    } else if (outcome == PendingOutcome::Failed) {
        const QString error = m_pendingError;
        m_pendingError.clear();
        emit scanFailed(error);
    }
}

void LibraryScanner::runScan(const QString &dbPath, const QStringList &folders)
{
    auto postProgress = [this](int done, int total, const QString &name) {
        QMetaObject::invokeMethod(this, [this, done, total, name]() {
            emit scanProgress(done, total, name);
        }, Qt::QueuedConnection);
    };
    auto postFinished = [this](const ScanSummary &summary) {
        m_pendingSummary = summary;
        m_pendingOutcome = PendingOutcome::Finished;
    };
    auto postFailed = [this](const QString &error) {
        m_pendingError = error;
        m_pendingOutcome = PendingOutcome::Failed;
    };

    QStringList accessibleRoots;
    QSet<QString> seenSet;
    QStringList discoveredPaths;
    QSet<QString> visitedDirectories;

    for (const QString &rawRoot : folders) {
        const QString root = QDir::cleanPath(rawRoot);
        const QFileInfo rootInfo(root);
        if (!rootInfo.isDir())
            continue;

        QString prefix = root;
        if (!prefix.endsWith(QLatin1Char('/')))
            prefix += QLatin1Char('/');
        accessibleRoots.append(prefix);

        const QString rootCanonical = rootInfo.canonicalFilePath();
        if (!rootCanonical.isEmpty())
            visitedDirectories.insert(rootCanonical);

        QStringList pendingDirectories;
        pendingDirectories.append(root);
        while (!pendingDirectories.isEmpty()) {
            const QDir dir(pendingDirectories.takeLast());
            const QFileInfoList entries = dir.entryInfoList(
                QDir::AllEntries | QDir::NoDotAndDotDot,
                QDir::Name | QDir::IgnoreCase | QDir::DirsFirst);
            for (const QFileInfo &entry : entries) {
                if (m_cancel.load()) {
                    ScanSummary summary;
                    summary.canceled = true;
                    postFinished(summary);
                    return;
                }

                if (entry.fileName().startsWith(QLatin1Char('.')))
                    continue;

                if (entry.isDir()) {
                    const QString canonical = entry.canonicalFilePath();
                    if (canonical.isEmpty() || visitedDirectories.contains(canonical))
                        continue;
                    visitedDirectories.insert(canonical);
                    pendingDirectories.append(entry.absoluteFilePath());
                    continue;
                }

                if (!entry.isFile() || !entry.isReadable())
                    continue;

                const QString filePath = entry.absoluteFilePath();
                if (!AudioFileFilter::isSupportedAudioFile(filePath))
                    continue;

                const QString cleaned = QDir::cleanPath(filePath);
                if (!seenSet.contains(cleaned)) {
                    seenSet.insert(cleaned);
                    discoveredPaths.append(cleaned);
                }
            }
        }
    }

    LibraryDb db;
    if (!db.open(dbPath)) {
        postFailed(db.lastError());
        return;
    }

    const QHash<QString, LibraryDb::ExistingFile> existing = db.loadExistingFiles();

    if (!db.beginTransaction()) {
        postFailed(db.lastError());
        return;
    }

    QSet<QString> matchedExisting;
    ScanSummary summary;
    const qint64 nowSec = QDateTime::currentSecsSinceEpoch();
    const int total = discoveredPaths.size();
    QElapsedTimer progressTimer;
    progressTimer.start();
    const auto maybePostProgress = [&](int done, int totalCount, const QString &name) {
        if (done >= totalCount || progressTimer.elapsed() >= 100) {
            postProgress(done, totalCount, name);
            progressTimer.restart();
        }
    };

    for (int i = 0; i < total; ++i) {
        if (m_cancel.load()) {
            db.rollbackTransaction();
            summary.canceled = true;
            postFinished(summary);
            return;
        }

        const QString &path = discoveredPaths.at(i);
        const QFileInfo info(path);
        if (!info.exists()) {
            maybePostProgress(i + 1, total, info.fileName());
            continue;
        }

        const qint64 fileSize = info.size();
        const qint64 mtimeSec = info.lastModified().toSecsSinceEpoch();
        const bool alreadyExists = existing.contains(path);

        if (alreadyExists) {
            matchedExisting.insert(path);
            const auto &prev = existing[path];
            if (prev.fileSize == fileSize && prev.mtimeSec == mtimeSec) {
                ++summary.unchanged;
                maybePostProgress(i + 1, total, info.fileName());
                continue;
            }
        }

        Track track;
        track.path = path;
        track.dirPath = info.absolutePath();
        track.fileName = info.fileName();
        track.fileSize = fileSize;
        track.mtimeSec = mtimeSec;
        track.addedAt = nowSec;

        if (!readTrackTags(path, track)) {
            ++summary.errors;
            maybePostProgress(i + 1, total, info.fileName());
            continue;
        }

        if (!db.upsertTrack(track)) {
            db.rollbackTransaction();
            postFailed(db.lastError());
            return;
        }

        if (alreadyExists)
            ++summary.updated;
        else
            ++summary.added;

        maybePostProgress(i + 1, total, info.fileName());
    }

    QVector<qint64> toDelete;
    for (auto it = existing.constBegin(); it != existing.constEnd(); ++it) {
        const QString &path = it.key();
        if (matchedExisting.contains(path))
            continue;

        bool underAccessibleRoot = false;
        for (const QString &prefix : accessibleRoots) {
            if (path.startsWith(prefix)) {
                underAccessibleRoot = true;
                break;
            }
        }
        if (underAccessibleRoot)
            toDelete.append(it.value().id);
    }

    if (!db.deleteTracksByIds(toDelete)) {
        db.rollbackTransaction();
        postFailed(db.lastError());
        return;
    }
    summary.removed = toDelete.size();

    if (!db.commitTransaction()) {
        db.rollbackTransaction();
        postFailed(db.lastError());
        return;
    }

    postFinished(summary);
}
