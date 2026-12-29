#include <QtTest>

#include "library/AudioFileFilter.h"

class AudioFileFilterTest : public QObject
{
    Q_OBJECT

private slots:
    void supportsKnownExtensionsCaseInsensitively();
    void rejectsUnsupportedPaths();
    void dialogFilterListsEveryExtension();
};

void AudioFileFilterTest::supportsKnownExtensionsCaseInsensitively()
{
    const QStringList expected = {
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("fla"),
        QStringLiteral("ogg"), QStringLiteral("oga"), QStringLiteral("opus"),
        QStringLiteral("m4a"), QStringLiteral("m4b"), QStringLiteral("m4r"),
        QStringLiteral("aac"), QStringLiteral("mp4"), QStringLiteral("wav"),
        QStringLiteral("aif"), QStringLiteral("aiff"), QStringLiteral("wv"),
        QStringLiteral("ape"), QStringLiteral("mpc"), QStringLiteral("tta"),
        QStringLiteral("wma"), QStringLiteral("asf"), QStringLiteral("spx")
    };

    QCOMPARE(AudioFileFilter::supportedExtensions(), expected);
    QCOMPARE(AudioFileFilter::supportedExtensionSet().size(), expected.size());
    for (const QString &extension : expected) {
        QVERIFY(AudioFileFilter::isSupportedAudioFile(
            QStringLiteral("/music/song.%1").arg(extension)));
        QVERIFY(AudioFileFilter::isSupportedAudioFile(
            QStringLiteral("/music/song.%1").arg(extension.toUpper())));
    }
}

void AudioFileFilterTest::rejectsUnsupportedPaths()
{
    QVERIFY(!AudioFileFilter::isSupportedAudioFile(QString()));
    QVERIFY(!AudioFileFilter::isSupportedAudioFile(QStringLiteral("/music/track.txt")));
    QVERIFY(!AudioFileFilter::isSupportedAudioFile(QStringLiteral("/music/track")));
    QVERIFY(!AudioFileFilter::isSupportedAudioFile(QStringLiteral("/music/folder.mp3/cover")));
    QVERIFY(!AudioFileFilter::isSupportedAudioFile(QStringLiteral("/music/track.mp3.bak")));
}

void AudioFileFilterTest::dialogFilterListsEveryExtension()
{
    const QString filter = AudioFileFilter::openFileDialogFilter();
    QVERIFY(filter.startsWith(QStringLiteral("Audio Files (")));
    QVERIFY(filter.endsWith(QStringLiteral(");;All Files (*)")));

    for (const QString &extension : AudioFileFilter::supportedExtensions())
        QVERIFY2(filter.contains(QStringLiteral("*.%1").arg(extension)), qPrintable(extension));
}

QTEST_GUILESS_MAIN(AudioFileFilterTest)

#include "test_audio_file_filter.moc"
