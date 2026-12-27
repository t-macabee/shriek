#include "library/CoverCache.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QMetaObject>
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
    return suffix == QStringLiteral("jpg")
        || suffix == QStringLiteral("jpeg")
        || suffix == QStringLiteral("png");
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

QImage loadCoverImage(const QString &dirPath, const QString &sampleTrackPath)
{
    const QFileInfoList images = collectImageFiles(dirPath);

    for (const QFileInfo &info : images) {
        const QString base = info.completeBaseName().toLower();
        if (base.contains(QStringLiteral("front")) || base.contains(QStringLiteral("cover"))) {
            const QImage image = loadImageFile(info.absoluteFilePath());
            if (!image.isNull())
                return squareCropAndScale(image);
        }
    }

    {
        const QImage image = loadEmbeddedImage(sampleTrackPath);
        if (!image.isNull())
            return squareCropAndScale(image);
    }

    for (const QFileInfo &info : images) {
        if (info.completeBaseName().compare(QStringLiteral("folder"), Qt::CaseInsensitive) == 0) {
            const QImage image = loadImageFile(info.absoluteFilePath());
            if (!image.isNull())
                return squareCropAndScale(image);
        }
    }

    if (!images.isEmpty()) {
        const QImage image = loadImageFile(images.first().absoluteFilePath());
        if (!image.isNull())
            return squareCropAndScale(image);
    }

    return QImage();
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

QString CoverCache::resolveArtUrlForTrack(const QString &dirPath, const QString &trackPath)
{
    const QFileInfoList images = collectImageFiles(dirPath);

    for (const QFileInfo &info : images) {
        const QString base = info.completeBaseName().toLower();
        if (base.contains(QStringLiteral("front")) || base.contains(QStringLiteral("cover"))) {
            if (!loadImageFile(info.absoluteFilePath()).isNull())
                return QUrl::fromLocalFile(info.absoluteFilePath()).toString();
        }
    }

    const QImage embedded = loadEmbeddedImage(trackPath);
    if (!embedded.isNull()) {
        const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation)
            + QStringLiteral("/shriek");
        if (QDir().mkpath(cacheDir)) {
            QDir cache(cacheDir);
            const QStringList stale = cache.entryList(
                {QStringLiteral("mpris_cover_*")}, QDir::Files);
            for (const QString &name : stale)
                cache.remove(name);
            const QString savedPath = cacheDir
                + QStringLiteral("/mpris_cover_%1.png")
                      .arg(static_cast<qulonglong>(qHash(trackPath)), 0, 16);
            if (embedded.save(savedPath, "PNG"))
                return QUrl::fromLocalFile(savedPath).toString();
        }
    }

    for (const QFileInfo &info : images) {
        if (info.completeBaseName().compare(QStringLiteral("folder"), Qt::CaseInsensitive) == 0) {
            if (!loadImageFile(info.absoluteFilePath()).isNull())
                return QUrl::fromLocalFile(info.absoluteFilePath()).toString();
        }
    }

    if (!images.isEmpty()) {
        const QFileInfo &first = images.first();
        if (!loadImageFile(first.absoluteFilePath()).isNull())
            return QUrl::fromLocalFile(first.absoluteFilePath()).toString();
    }

    return QString();
}

QPixmap CoverCache::lookupOrRequest(const QString &dirPath, const QString &sampleTrackPath)
{
    const QString key = makeKey(dirPath, sampleTrackPath);

    if (const QPixmap *hit = m_cache.object(key))
        return *hit;
    if (m_missing.contains(key) || m_pending.contains(key))
        return QPixmap();

    m_pending.insert(key);
    const quint64 jobGen = m_generation.load();
    m_pool.start([this, key, dirPath, sampleTrackPath, jobGen]() {
        if (m_shuttingDown.load() || jobGen != m_generation.load())
            return;

        const QImage image = loadCoverImage(dirPath, sampleTrackPath);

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
    m_pool.clear();
    m_cache.clear();
    m_pending.clear();
    m_missing.clear();
}
