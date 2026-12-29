#include <QtTest>

#include <QSignalSpy>

#include <array>
#include <clocale>

#include "audio/AudioPlayer.h"

class AudioPlayerTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void defaultsBeforeInitialize();
    void initializeAndPropertyUpdates();
    void loadFileAndCommands();
    void clearCurrentFilePreventsReplay();
};

void AudioPlayerTest::initTestCase()
{
    std::setlocale(LC_NUMERIC, "C");
}

void AudioPlayerTest::defaultsBeforeInitialize()
{
    AudioPlayer player;

    QCOMPARE(player.state(), AudioPlayer::PlaybackState::Stopped);
    QCOMPARE(player.currentFile(), QString());
    QCOMPARE(player.positionSeconds(), 0.0);
    QCOMPARE(player.durationSeconds(), 0.0);
    QCOMPARE(player.volume(), 80);
    QVERIFY(!player.isMuted());
    QVERIFY(player.libmpvVersion().startsWith(QStringLiteral("client API ")));

    player.loadFile(QStringLiteral("/tmp/nonexistent.flac"));
    QCOMPARE(player.currentFile(), QString());
    player.setVolume(10);
    QCOMPARE(player.volume(), 80);
    player.setMuted(true);
    QVERIFY(!player.isMuted());
    player.seekSeconds(5.0);
    QCOMPARE(player.positionSeconds(), 0.0);
    player.stop();
    player.setEqualizer(true, 2.0, {});
    player.setNextFile(QStringLiteral("/tmp/next.flac"));
}

void AudioPlayerTest::initializeAndPropertyUpdates()
{
    AudioPlayer player;
    QVERIFY(player.initialize(120));
    QCOMPARE(player.volume(), 100);
    QVERIFY(player.initialize(0));
    QCOMPARE(player.volume(), 100);
    QVERIFY(!player.libmpvVersion().isEmpty());

    QSignalSpy volumeSpy(&player, &AudioPlayer::volumeChanged);
    player.setVolume(42);
    QTRY_COMPARE_WITH_TIMEOUT(player.volume(), 42, 3000);
    QVERIFY(!volumeSpy.isEmpty());

    QSignalSpy mutedSpy(&player, &AudioPlayer::mutedChanged);
    player.setMuted(true);
    QTRY_VERIFY_WITH_TIMEOUT(player.isMuted(), 3000);
    QVERIFY(!mutedSpy.isEmpty());
    player.setMuted(false);
    QTRY_VERIFY_WITH_TIMEOUT(!player.isMuted(), 3000);

    player.setVolume(-10);
    QTRY_COMPARE_WITH_TIMEOUT(player.volume(), 0, 3000);
    player.setVolume(200);
    QTRY_COMPARE_WITH_TIMEOUT(player.volume(), 100, 3000);
}

void AudioPlayerTest::loadFileAndCommands()
{
    AudioPlayer player;
    QVERIFY(player.initialize(80));

    const QString trackPath = QStringLiteral("/tmp/shriek-nonexistent-track.flac");
    player.loadFile(trackPath);
    QCOMPARE(player.currentFile(), trackPath);

    player.loadFile(QString());
    QCOMPARE(player.currentFile(), trackPath);

    const std::array<double, 10> gains = {
        1.0, 0.0, -1.0, 0.0, 2.0, 0.0, -2.0, 0.0, 0.5, 0.0
    };
    player.setEqualizer(true, 1.5, gains);
    player.setEqualizer(false, 0.0, {});
    player.setNextFile(QStringLiteral("/tmp/shriek-queued.flac"));
    player.setNextFile(QString());
    player.stop();
}

void AudioPlayerTest::clearCurrentFilePreventsReplay()
{
    AudioPlayer player;
    QVERIFY(player.initialize(80));

    const QString trackPath = QStringLiteral("/tmp/shriek-nonexistent-track.flac");
    player.loadFile(trackPath);
    QCOMPARE(player.currentFile(), trackPath);

    player.stop();
    QCOMPARE(player.currentFile(), trackPath);

    player.clearCurrentFile();
    QCOMPARE(player.currentFile(), QString());

    QSignalSpy replaySpy(&player, &AudioPlayer::trackReplayed);
    player.play();
    QCOMPARE(replaySpy.count(), 0);
}

QTEST_GUILESS_MAIN(AudioPlayerTest)

#include "test_audio_player.moc"
