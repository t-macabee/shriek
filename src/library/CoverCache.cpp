#include "library/CoverCache.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QMetaObject>
#include <QMutex>
#include <QMutexLocker>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>

#include <taglib/fileref.h>
#include <taglib/tbytevector.h>
#include <taglib/tlist.h>
#include <taglib/tvariant.h>

namespace {

bool isImageFile(const QFileInfo &info)
{
    const QString suffix = info.suffix().toLower();
    if (suffix == QStringLiteral("jpg")
        || suffix == QStringLiteral("jpeg")
        || suffix == QStringLiteral("png")) {
        return true;
    }
    if (suffix != QStringLiteral("webp"))
        return false;

    static const bool webpSupported = []() {
        const QList<QByteArray> formats = QImageReader::supportedImageFormats();
        return std::any_of(formats.cbegin(), formats.cend(), [](const QByteArray &format) {
            return format.compare("webp", Qt::CaseInsensitive) == 0;
        });
    }();
    return webpSupported;
}

QFileInfoList collectImageFiles(const QString &dirPath)
{
    QDir dir(dirPath);
    if (!dir.exists())
        return {};
    const QFileInfoList entries = dir.entryInfoList(
        QDir::Files | QDir::Readable, QDir::Name | QDir::IgnoreCase);
    QFileInfoList images;
    images.reserve(entries.size());
    for (const QFileInfo &entry : entries) {
        if (isImageFile(entry))
            images.append(entry);
    }
    std::sort(images.begin(), images.end(), [](const QFileInfo &a, const QFileInfo &b) {
        const int cmp = a.fileName().compare(b.fileName(), Qt::CaseInsensitive);
        if (cmp != 0)
            return cmp < 0;
        return a.fileName() < b.fileName();
    });
    return images;
}

QImage loadImageFile(const QString &filePath)
{
    const QImage image(filePath);
    if (image.isNull())
        return QImage();
    return image;
}

bool canReadImageFile(const QString &filePath)
{
    return QImageReader(filePath).canRead();
}

QImage loadEmbeddedImage(const QString &trackPath)
{
    if (trackPath.isEmpty())
        return QImage();

    const TagLib::FileRef ref(QFile::encodeName(trackPath).constData(), false);
    if (ref.isNull())
        return QImage();

    const auto pics = ref.complexProperties("PICTURE");
    if (pics.isEmpty())
        return QImage();

    const auto findBytes = [](const TagLib::VariantMap &map) -> QByteArray {
        if (!map.contains("data"))
            return QByteArray();
        bool ok = false;
        const TagLib::ByteVector bytes = map["data"].toByteVector(&ok);
        if (!ok || bytes.isEmpty())
            return QByteArray();
        return QByteArray(bytes.data(), static_cast<qsizetype>(bytes.size()));
    };

    QByteArray chosen;
    for (const auto &map : pics) {
        if (!map.contains("pictureType"))
            continue;
        const QString type = QString::fromStdString(map["pictureType"].toString().to8Bit(true)).trimmed();
        if (type.compare(QStringLiteral("Front Cover"), Qt::CaseInsensitive) != 0)
            continue;
        chosen = findBytes(map);
        if (!chosen.isEmpty())
            break;
    }
    if (chosen.isEmpty()) {
        for (const auto &map : pics) {
            chosen = findBytes(map);
            if (!chosen.isEmpty())
                break;
        }
    }
    if (chosen.isEmpty())
        return QImage();

    const QImage image = QImage::fromData(reinterpret_cast<const uchar *>(chosen.constData()),
                                          static_cast<int>(chosen.size()));
    return image;
}

QImage squareCropAndScale(const QImage &source)
{
    if (source.isNull() || source.width() <= 0 || source.height() <= 0)
        return QImage();

    const int side = std::min(source.width(), source.height());
    QImage result = source;
    if (source.width() != source.height()) {
        result = source.copy(
            (source.width() - side) / 2,
            (source.height() - side) / 2,
            side,
            side);
    }
    if (side > CoverCache::kDecodeSizePx) {
        result = result.scaled(
            CoverCache::kDecodeSizePx,
            CoverCache::kDecodeSizePx,
            Qt::IgnoreAspectRatio,
            Qt::SmoothTransformation);
    }
    return result;
}

struct ResolvedCover
{
    QString filePath;
    QImage embeddedImage;
    bool isEmbedded = false;
    QString sourceTrackPath;
};

template <typename FileCheck>
ResolvedCover findCoverByPriority(const QString &dirPath,
                                  const QStringList &trackPaths,
                                  FileCheck &&fileOk)
{
    const QFileInfoList images = collectImageFiles(dirPath);

    for (const QFileInfo &info : images) {
        const QString base = info.completeBaseName().toLower();
        if (base.contains(QStringLiteral("front")) || base.contains(QStringLiteral("cover"))) {
            const QString path = info.absoluteFilePath();
            if (fileOk(path))
                return {path, {}, false, {}};
        }
    }

    for (const QString &trackPath : trackPaths) {
        const QImage embedded = loadEmbeddedImage(trackPath);
        if (!embedded.isNull())
            return {{}, embedded, true, trackPath};
    }

    for (const QFileInfo &info : images) {
        if (info.completeBaseName().compare(QStringLiteral("folder"), Qt::CaseInsensitive) == 0) {
            const QString path = info.absoluteFilePath();
            if (fileOk(path))
                return {path, {}, false, {}};
        }
    }

    for (const QFileInfo &info : images) {
        const QString path = info.absoluteFilePath();
        if (fileOk(path))
            return {path, {}, false, {}};
    }

    return {};
}

QImage loadCoverImage(const QString &dirPath, const QStringList &trackPaths)
{
    QImage decoded;
    const ResolvedCover found = findCoverByPriority(
        dirPath,
        trackPaths,
        [&decoded](const QString &path) {
            decoded = loadImageFile(path);
            return !decoded.isNull();
        });
    if (found.isEmbedded)
        return squareCropAndScale(found.embeddedImage);
    if (!found.filePath.isEmpty())
        return squareCropAndScale(decoded);
    return QImage();
}

QString resolveArtUrlInWorker(const QString &dirPath, const QString &trackPath,
                              const QStringList &fallbackTrackPaths)
{
    QStringList trackPaths;
    trackPaths.append(trackPath);
    for (const QString &path : fallbackTrackPaths) {
        if (!path.isEmpty() && !trackPaths.contains(path))
            trackPaths.append(path);
    }

    const ResolvedCover found = findCoverByPriority(
        dirPath,
        trackPaths,
        [](const QString &path) { return canReadImageFile(path); });

    if (!found.isEmbedded)
        return found.filePath.isEmpty() ? QString() : QUrl::fromLocalFile(found.filePath).toString();

    static QMutex artFileMutex;
    QMutexLocker locker(&artFileMutex);

    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation)
        + QStringLiteral("/shriek");
    if (!QDir().mkpath(cacheDir))
        return QString();

    const QString sourceTrackPath =
        found.sourceTrackPath.isEmpty() ? trackPath : found.sourceTrackPath;
    const QFileInfo trackInfo(sourceTrackPath);
    const QByteArray hashInput = sourceTrackPath.toUtf8()
        + QByteArrayLiteral("\n")
        + QByteArray::number(trackInfo.size())
        + QByteArrayLiteral("\n")
        + QByteArray::number(trackInfo.lastModified().toSecsSinceEpoch());
    const QByteArray hash = QCryptographicHash::hash(hashInput, QCryptographicHash::Sha1);
    const QString fileName = QStringLiteral("mpris_cover_%1.png")
        .arg(QString::fromLatin1(hash.toHex()));
    const QString savedPath = cacheDir + QLatin1Char('/') + fileName;
    if (QFileInfo::exists(savedPath))
        return QUrl::fromLocalFile(savedPath).toString();

    QDir cache(cacheDir);
    const QStringList stale = cache.entryList({QStringLiteral("mpris_cover_*")}, QDir::Files);
    for (const QString &name : stale)
        cache.remove(name);

    QSaveFile output(savedPath);
    if (!output.open(QIODevice::WriteOnly))
        return QString();
    if (!found.embeddedImage.save(&output, "PNG")) {
        output.cancelWriting();
        return QString();
    }
    if (!output.commit())
        return QString();
    return QUrl::fromLocalFile(savedPath).toString();
}

}

CoverCache::CoverCache(QObject *parent)
    : QObject(parent)
{
    m_pool.setMaxThreadCount(2);
    m_cache.setMaxCost(250);
}

CoverCache::~CoverCache()
{
    m_shuttingDown.store(true);
    m_generation.fetch_add(1);
    m_pool.clear();
    m_pool.waitForDone();
}

QString CoverCache::makeKey(const QString &dirPath, const QString &sampleTrackPath)
{
    return dirPath + QLatin1Char('\n') + sampleTrackPath;
}

void CoverCache::resolveArtUrlAsync(const QString &dirPath, const QString &trackPath,
                                    const QStringList &fallbackTrackPaths)
{
    const quint64 seq = m_artSeq.fetch_add(1) + 1;
    if (trackPath.isEmpty())
        return;

    m_pool.start([this, dirPath, trackPath, fallbackTrackPaths, seq]() {
        if (m_shuttingDown.load() || seq != m_artSeq.load())
            return;

        const QString artUrl = resolveArtUrlInWorker(dirPath, trackPath, fallbackTrackPaths);

        if (m_shuttingDown.load() || seq != m_artSeq.load())
            return;

        QMetaObject::invokeMethod(this, [this, trackPath, artUrl, seq]() {
            if (seq != m_artSeq.load())
                return;
            emit artUrlReady(trackPath, artUrl);
        }, Qt::QueuedConnection);
    });
}

QPixmap CoverCache::lookupOrRequest(const QString &dirPath, const QString &sampleTrackPath,
                                    const QStringList &fallbackTrackPaths)
{
    const QString key = makeKey(dirPath, sampleTrackPath);

    if (const QPixmap *hit = m_cache.object(key))
        return *hit;
    if (m_missing.contains(key) || m_pending.contains(key))
        return QPixmap();

    QStringList trackPaths;
    trackPaths.append(sampleTrackPath);
    for (const QString &path : fallbackTrackPaths) {
        if (!path.isEmpty() && !trackPaths.contains(path))
            trackPaths.append(path);
    }

    m_pending.insert(key);
    const quint64 jobGen = m_generation.load();
    m_pool.start([this, key, dirPath, trackPaths, jobGen]() {
        if (m_shuttingDown.load() || jobGen != m_generation.load())
            return;

        const QImage image = loadCoverImage(dirPath, trackPaths);

        if (m_shuttingDown.load() || jobGen != m_generation.load())
            return;

        QMetaObject::invokeMethod(this, [this, key, image, jobGen]() {
            if (jobGen != m_generation.load())
                return;
            m_pending.remove(key);
            if (!image.isNull())
                m_cache.insert(key, new QPixmap(QPixmap::fromImage(image)), 1);
            else
                m_missing.insert(key);
            emit coverReady(key);
        }, Qt::QueuedConnection);
    });

    return QPixmap();
}

void CoverCache::clear()
{
    m_generation.fetch_add(1);
    m_cache.clear();
    m_pending.clear();
    m_missing.clear();
}
