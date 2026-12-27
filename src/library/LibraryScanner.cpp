#include "library/LibraryScanner.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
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

#include "library/LibraryDb.h"

namespace {

const QSet<QString> &supportedExtensions()
{
    static const QSet<QString> exts = {
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("fla"),
        QStringLiteral("ogg"), QStringLiteral("oga"), QStringLiteral("opus"),
        QStringLiteral("m4a"), QStringLiteral("m4b"), QStringLiteral("m4r"),
        QStringLiteral("aac"), QStringLiteral("mp4"), QStringLiteral("wav"),
        QStringLiteral("aif"), QStringLiteral("aiff"), QStringLiteral("wv"),
        QStringLiteral("ape"), QStringLiteral("mpc"), QStringLiteral("tta"),
        QStringLiteral("wma"), QStringLiteral("asf"), QStringLiteral("spx")
    };
    return exts;
}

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

bool readTags(const QString &path, Track &track)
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
}

void LibraryScanner::cleanupThread()
{
    if (m_thread) {
        if (m_thread->isRunning())
            m_thread->wait();
        delete m_thread;
        m_thread = nullptr;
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
        QMetaObject::invokeMethod(this, [this, summary]() {
            emit scanFinished(summary);
        }, Qt::QueuedConnection);
    };
    auto postFailed = [this](const QString &error) {
        QMetaObject::invokeMethod(this, [this, error]() {
            emit scanFailed(error);
        }, Qt::QueuedConnection);
    };

    QStringList accessibleRoots;
    QSet<QString> seenSet;
    QStringList discoveredPaths;

    for (const QString &rawRoot : folders) {
        const QString root = QDir::cleanPath(rawRoot);
        if (!QFileInfo(root).isDir()) {
            continue;
        }

        QString prefix = root;
        if (!prefix.endsWith(QLatin1Char('/')))
            prefix += QLatin1Char('/');
        accessibleRoots.append(prefix);

        QDirIterator it(
            root,
            QDir::Files | QDir::Readable | QDir::NoDotAndDotDot | QDir::NoSymLinks,
            QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString filePath = it.next();

            if (m_cancel.load()) {
                ScanSummary summary;
                summary.canceled = true;
                postFinished(summary);
                return;
            }

            const QString relPath = QDir(root).relativeFilePath(filePath);
            bool hidden = false;
            const QStringList segments = relPath.split(QLatin1Char('/'));
            for (const QString &segment : segments) {
                if (segment.startsWith(QLatin1Char('.'))) {
                    hidden = true;
                    break;
                }
            }
            if (hidden)
                continue;

            if (!supportedExtensions().contains(QFileInfo(filePath).suffix().toLower()))
                continue;

            const QString cleaned = QDir::cleanPath(filePath);
            if (!seenSet.contains(cleaned)) {
                seenSet.insert(cleaned);
                discoveredPaths.append(cleaned);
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
            ++summary.errors;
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
                if (i % 25 == 0 || i + 1 == total)
                    postProgress(i + 1, total, info.fileName());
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

        if (!readTags(path, track)) {
            ++summary.errors;
            if (i % 25 == 0 || i + 1 == total)
                postProgress(i + 1, total, info.fileName());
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

        if (i % 25 == 0 || i + 1 == total)
            postProgress(i + 1, total, info.fileName());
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
