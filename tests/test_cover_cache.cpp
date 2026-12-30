#include <QtTest>

#include <QBuffer>
#include <QColor>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QPixmap>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>

#include <taglib/attachedpictureframe.h>
#include <taglib/id3v2tag.h>
#include <taglib/mpegfile.h>
#include <taglib/tbytevector.h>

#include "library/CoverCache.h"

namespace {

QImage solidImage(const QColor &color)
{
    QImage image(32, 32, QImage::Format_RGB32);
    image.fill(color);
    return image;
}

bool saveSolidPng(const QString &path, const QColor &color)
{
    return solidImage(color).save(path, "PNG");
}

QByteArray solidPngBytes(const QColor &color)
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly))
        return QByteArray();
    if (!solidImage(color).save(&buffer, "PNG"))
        return QByteArray();
    return bytes;
}

bool writeSilentMpegFile(const QString &path)
{
    QByteArray frame;
    frame.append(char(0xFF));
    frame.append(char(0xFB));
    frame.append(char(0x90));
    frame.append(char(0x00));
    frame.append(QByteArray(413, '\0'));

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    if (file.write(frame) != frame.size())
        return false;
    return file.write(frame) == frame.size();
}

bool writeEmbeddedCoverMpegFile(const QString &path, const QColor &color)
{
    if (!writeSilentMpegFile(path))
        return false;

    const QByteArray png = solidPngBytes(color);
    if (png.isEmpty())
        return false;

    TagLib::MPEG::File mpeg(QFile::encodeName(path).constData(), true);
    if (!mpeg.isValid())
        return false;

    TagLib::ID3v2::Tag *tag = mpeg.ID3v2Tag(true);
    if (!tag)
        return false;

    auto *picture = new TagLib::ID3v2::AttachedPictureFrame();
    picture->setMimeType("image/png");
    picture->setType(TagLib::ID3v2::AttachedPictureFrame::FrontCover);
    picture->setDescription("Front Cover");
    picture->setPicture(TagLib::ByteVector(png.constData(), png.size()));
    tag->addFrame(picture);

    return mpeg.save();
}

}

class CoverCacheTest : public QObject
{
    Q_OBJECT

private slots:
    void frontAndCoverNamesBeatEmbedded();
    void embeddedBeatsFolderAndArbitrary();
    void folderBeatsArbitraryImage();
    void arbitraryImageIsFinalFallback();
    void resolveArtUrlForFolderImage();
    void resolveArtUrlForEmbeddedCover();
    void resolveArtUrlForSiblingEmbeddedCover();
    void clearPreservesPendingArtUrlResolution();

private:
    void verifyResolvedCover(CoverCache &cache,
                             const QString &dirPath,
                             const QString &trackPath,
                             const QColor &expectedColor);
};

void CoverCacheTest::verifyResolvedCover(CoverCache &cache,
                                         const QString &dirPath,
                                         const QString &trackPath,
                                         const QColor &expectedColor)
{
    QSignalSpy spy(&cache, &CoverCache::coverReady);
    const QString key = CoverCache::makeKey(dirPath, trackPath);

    cache.lookupOrRequest(dirPath, trackPath);
    QVERIFY(spy.wait(5000));
    QVERIFY(!spy.isEmpty());
    QCOMPARE(spy.last().at(0).toString(), key);

    const QPixmap pixmap = cache.lookupOrRequest(dirPath, trackPath);
    QVERIFY(!pixmap.isNull());

    const QImage image = pixmap.toImage();
    QVERIFY(!image.isNull());
    const QColor center = QColor(image.pixel(image.width() / 2, image.height() / 2));
    QCOMPARE(center, expectedColor);
}

void CoverCacheTest::frontAndCoverNamesBeatEmbedded()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("album-front"))));
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("album-cover"))));

    const QColor embeddedColor(30, 60, 210);
    const QColor frontColor(210, 40, 40);
    const QColor coverColor(220, 140, 30);

    const QString frontDir = dir.filePath(QStringLiteral("album-front"));
    const QString frontTrack = frontDir + QStringLiteral("/track.mp3");
    QVERIFY(saveSolidPng(frontDir + QStringLiteral("/album-front.png"), frontColor));
    QVERIFY(saveSolidPng(frontDir + QStringLiteral("/folder.png"), QColor(40, 180, 60)));
    QVERIFY(writeEmbeddedCoverMpegFile(frontTrack, embeddedColor));

    CoverCache frontCache;
    verifyResolvedCover(frontCache, frontDir, frontTrack, frontColor);

    const QString coverDir = dir.filePath(QStringLiteral("album-cover"));
    const QString coverTrack = coverDir + QStringLiteral("/track.mp3");
    QVERIFY(saveSolidPng(coverDir + QStringLiteral("/my-cover.png"), coverColor));
    QVERIFY(saveSolidPng(coverDir + QStringLiteral("/folder.png"), QColor(40, 180, 60)));
    QVERIFY(writeEmbeddedCoverMpegFile(coverTrack, embeddedColor));

    CoverCache coverCache;
    verifyResolvedCover(coverCache, coverDir, coverTrack, coverColor);
}

void CoverCacheTest::embeddedBeatsFolderAndArbitrary()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("album"))));

    const QString albumDir = dir.filePath(QStringLiteral("album"));
    const QString trackPath = albumDir + QStringLiteral("/track.mp3");
    const QColor embeddedColor(25, 160, 80);

    QVERIFY(saveSolidPng(albumDir + QStringLiteral("/folder.png"), QColor(200, 50, 50)));
    QVERIFY(saveSolidPng(albumDir + QStringLiteral("/aaa.png"), QColor(240, 220, 30)));
    QVERIFY(writeEmbeddedCoverMpegFile(trackPath, embeddedColor));

    CoverCache cache;
    verifyResolvedCover(cache, albumDir, trackPath, embeddedColor);
}

void CoverCacheTest::folderBeatsArbitraryImage()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("album"))));

    const QString albumDir = dir.filePath(QStringLiteral("album"));
    const QString trackPath = albumDir + QStringLiteral("/track.mp3");
    const QColor folderColor(35, 170, 60);

    QVERIFY(saveSolidPng(albumDir + QStringLiteral("/aaa.png"), QColor(240, 220, 30)));
    QVERIFY(saveSolidPng(albumDir + QStringLiteral("/folder.png"), folderColor));
    QVERIFY(writeSilentMpegFile(trackPath));

    CoverCache cache;
    verifyResolvedCover(cache, albumDir, trackPath, folderColor);
}

void CoverCacheTest::arbitraryImageIsFinalFallback()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("album"))));

    const QString albumDir = dir.filePath(QStringLiteral("album"));
    const QString trackPath = albumDir + QStringLiteral("/track.mp3");
    const QColor firstColor(150, 50, 190);

    QVERIFY(saveSolidPng(albumDir + QStringLiteral("/aaa.png"), firstColor));
    QVERIFY(saveSolidPng(albumDir + QStringLiteral("/zzz.png"), QColor(10, 10, 10)));
    QVERIFY(writeSilentMpegFile(trackPath));

    CoverCache cache;
    verifyResolvedCover(cache, albumDir, trackPath, firstColor);
}

void CoverCacheTest::resolveArtUrlForFolderImage()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("album"))));

    const QString albumDir = dir.filePath(QStringLiteral("album"));
    const QString trackPath = albumDir + QStringLiteral("/track.mp3");
    const QString coverPath = albumDir + QStringLiteral("/cover.png");
    QVERIFY(saveSolidPng(coverPath, QColor(200, 40, 40)));
    QVERIFY(writeSilentMpegFile(trackPath));

    CoverCache cache;
    QSignalSpy spy(&cache, &CoverCache::artUrlReady);
    cache.resolveArtUrlAsync(albumDir, trackPath);

    QVERIFY(spy.wait(5000));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().at(0).toString(), trackPath);
    QCOMPARE(spy.first().at(1).toString(), QUrl::fromLocalFile(coverPath).toString());
}

void CoverCacheTest::resolveArtUrlForEmbeddedCover()
{
    QStandardPaths::setTestModeEnabled(true);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("album"))));

    const QString albumDir = dir.filePath(QStringLiteral("album"));
    const QString trackPath = albumDir + QStringLiteral("/track.mp3");
    const QColor embeddedColor(30, 90, 200);
    QVERIFY(writeEmbeddedCoverMpegFile(trackPath, embeddedColor));

    CoverCache cache;
    QSignalSpy spy(&cache, &CoverCache::artUrlReady);
    cache.resolveArtUrlAsync(albumDir, trackPath);

    QVERIFY(spy.wait(5000));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().at(0).toString(), trackPath);
    const QString artUrl = spy.first().at(1).toString();
    QVERIFY(artUrl.startsWith(QStringLiteral("file://")));
    const QString artPath = QUrl(artUrl).toLocalFile();
    QVERIFY(QFileInfo::exists(artPath));

    const QImage image(artPath);
    QVERIFY(!image.isNull());
    QCOMPARE(QColor(image.pixel(0, 0)), embeddedColor);
}

void CoverCacheTest::resolveArtUrlForSiblingEmbeddedCover()
{
    QStandardPaths::setTestModeEnabled(true);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("album"))));

    const QString albumDir = dir.filePath(QStringLiteral("album"));
    const QString firstTrackPath = albumDir + QStringLiteral("/track-1.mp3");
    const QString secondTrackPath = albumDir + QStringLiteral("/track-2.mp3");
    const QColor embeddedColor(190, 60, 140);
    QVERIFY(writeSilentMpegFile(firstTrackPath));
    QVERIFY(writeEmbeddedCoverMpegFile(secondTrackPath, embeddedColor));

    CoverCache cache;
    QSignalSpy spy(&cache, &CoverCache::artUrlReady);
    cache.resolveArtUrlAsync(albumDir, firstTrackPath, {secondTrackPath});

    QVERIFY(spy.wait(5000));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().at(0).toString(), firstTrackPath);
    const QString artUrl = spy.first().at(1).toString();
    QVERIFY(artUrl.startsWith(QStringLiteral("file://")));
    const QString artPath = QUrl(artUrl).toLocalFile();
    QVERIFY(QFileInfo::exists(artPath));

    const QImage image(artPath);
    QVERIFY(!image.isNull());
    QCOMPARE(QColor(image.pixel(0, 0)), embeddedColor);

    const QFileInfo sourceInfo(secondTrackPath);
    const QByteArray hashInput = secondTrackPath.toUtf8()
        + QByteArrayLiteral("\n")
        + QByteArray::number(sourceInfo.size())
        + QByteArrayLiteral("\n")
        + QByteArray::number(sourceInfo.lastModified().toSecsSinceEpoch());
    const QString expectedName = QStringLiteral("mpris_cover_%1.png")
        .arg(QString::fromLatin1(
            QCryptographicHash::hash(hashInput, QCryptographicHash::Sha1).toHex()));
    QCOMPARE(QFileInfo(artPath).fileName(), expectedName);
}

void CoverCacheTest::clearPreservesPendingArtUrlResolution()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("album"))));

    const QString albumDir = dir.filePath(QStringLiteral("album"));
    const QString trackPath = albumDir + QStringLiteral("/track.mp3");
    const QString coverPath = albumDir + QStringLiteral("/cover.png");
    QVERIFY(saveSolidPng(coverPath, QColor(20, 160, 80)));
    QVERIFY(writeSilentMpegFile(trackPath));

    CoverCache cache;
    QSignalSpy spy(&cache, &CoverCache::artUrlReady);
    cache.resolveArtUrlAsync(albumDir, trackPath);
    cache.clear();

    QVERIFY(spy.wait(5000));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().at(0).toString(), trackPath);
    QCOMPARE(spy.first().at(1).toString(), QUrl::fromLocalFile(coverPath).toString());
}

QTEST_MAIN(CoverCacheTest)

#include "test_cover_cache.moc"
