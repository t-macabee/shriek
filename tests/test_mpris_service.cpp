#include <QtTest>

#include <QDBusObjectPath>
#include <QSignalSpy>

#include "desktop/MprisService.h"

namespace {

QObject *adaptorWithProperty(MprisService &service, const char *propertyName)
{
    const QList<QObject *> children = service.children();
    for (QObject *child : children) {
        if (child->property(propertyName).isValid())
            return child;
    }
    return nullptr;
}

QVariantMap playerMetadata(QObject *playerAdaptor)
{
    return playerAdaptor->property("Metadata").toMap();
}

}

class MprisServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void initialState();
    void playbackStateAndIndexedTrackMetadata();
    void externalTrackFallbackMetadata();
    void artUrlUpdatesAndCapabilities();
    void adaptorSignalsAndPropertyWrites();
};

void MprisServiceTest::initialState()
{
    MprisService service;
    QObject *root = adaptorWithProperty(service, "Identity");
    QObject *player = adaptorWithProperty(service, "PlaybackStatus");
    QVERIFY(root != nullptr);
    QVERIFY(player != nullptr);

    QCOMPARE(root->property("CanQuit").toBool(), true);
    QCOMPARE(root->property("CanRaise").toBool(), true);
    QCOMPARE(root->property("HasTrackList").toBool(), false);
    QCOMPARE(root->property("Identity").toString(), QStringLiteral("Shriek"));
    QCOMPARE(root->property("DesktopEntry").toString(), QStringLiteral("io.github.t_macabee.Shriek"));
    QCOMPARE(root->property("SupportedUriSchemes").toStringList(), QStringList({QStringLiteral("file")}));
    QVERIFY(root->property("SupportedMimeTypes").toStringList().contains(QStringLiteral("audio/flac")));

    QCOMPARE(player->property("PlaybackStatus").toString(), QStringLiteral("Stopped"));
    QCOMPARE(player->property("LoopStatus").toString(), QStringLiteral("None"));
    QCOMPARE(player->property("Rate").toDouble(), 1.0);
    QCOMPARE(player->property("MinimumRate").toDouble(), 1.0);
    QCOMPARE(player->property("MaximumRate").toDouble(), 1.0);
    QCOMPARE(player->property("Shuffle").toBool(), false);
    QCOMPARE(player->property("Volume").toDouble(), 0.8);
    QCOMPARE(player->property("Position").toLongLong(), 0);
    QCOMPARE(player->property("CanControl").toBool(), true);
    QCOMPARE(player->property("CanGoNext").toBool(), false);
    QCOMPARE(player->property("CanGoPrevious").toBool(), false);
    QCOMPARE(player->property("CanPlay").toBool(), false);
    QCOMPARE(player->property("CanPause").toBool(), false);
    QCOMPARE(player->property("CanSeek").toBool(), false);

    const QVariantMap metadata = playerMetadata(player);
    QCOMPARE(metadata.value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>().path(),
             QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack"));
}

void MprisServiceTest::playbackStateAndIndexedTrackMetadata()
{
    MprisService service;
    QObject *player = adaptorWithProperty(service, "PlaybackStatus");
    QVERIFY(player != nullptr);

    service.setPlaybackState(AudioPlayer::PlaybackState::Playing);
    QCOMPARE(player->property("PlaybackStatus").toString(), QStringLiteral("Playing"));
    service.setPlaybackState(AudioPlayer::PlaybackState::Paused);
    QCOMPARE(player->property("PlaybackStatus").toString(), QStringLiteral("Paused"));
    service.setPlaybackState(AudioPlayer::PlaybackState::Stopped);
    QCOMPARE(player->property("PlaybackStatus").toString(), QStringLiteral("Stopped"));

    Track track;
    track.id = 42;
    track.path = QStringLiteral("/music/album/song.flac");
    track.title = QStringLiteral("Song Title");
    track.artist = QStringLiteral("Track Artist");
    track.albumArtist = QStringLiteral("Album Artist");
    track.album = QStringLiteral("Album Name");
    track.durationSec = 125;

    service.setTrack(&track, QStringLiteral("Fallback Label"),
                     QStringLiteral("file:///tmp/art.png"));

    QVariantMap metadata = playerMetadata(player);
    QCOMPARE(metadata.value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>().path(),
             QStringLiteral("/org/shriek/track/42"));
    QCOMPARE(metadata.value(QStringLiteral("mpris:length")).toLongLong(), 125'000'000LL);
    QCOMPARE(metadata.value(QStringLiteral("xesam:title")).toString(), QStringLiteral("Song Title"));
    QCOMPARE(metadata.value(QStringLiteral("xesam:artist")).toStringList(),
             QStringList({QStringLiteral("Track Artist")}));
    QCOMPARE(metadata.value(QStringLiteral("xesam:album")).toString(), QStringLiteral("Album Name"));
    QCOMPARE(metadata.value(QStringLiteral("xesam:url")).toString(),
             QUrl::fromLocalFile(track.path).toString());
    QCOMPARE(metadata.value(QStringLiteral("mpris:artUrl")).toString(),
             QStringLiteral("file:///tmp/art.png"));

    track.artist.clear();
    track.title = QStringLiteral("Song Title");
    service.setTrack(&track, QString(), QString());
    metadata = playerMetadata(player);
    QCOMPARE(metadata.value(QStringLiteral("xesam:artist")).toStringList(),
             QStringList({QStringLiteral("Album Artist")}));
    QVERIFY(!metadata.contains(QStringLiteral("mpris:artUrl")));

    service.setTrack(nullptr, QString(), QString());
    metadata = playerMetadata(player);
    QCOMPARE(metadata.value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>().path(),
             QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack"));
    QVERIFY(!metadata.contains(QStringLiteral("xesam:title")));
    QVERIFY(!metadata.contains(QStringLiteral("xesam:url")));
}

void MprisServiceTest::externalTrackFallbackMetadata()
{
    MprisService service;
    QObject *player = adaptorWithProperty(service, "PlaybackStatus");
    QVERIFY(player != nullptr);

    Track external;
    external.id = 0;
    external.path = QStringLiteral("/tmp/untagged.flac");
    external.fileName = QStringLiteral("untagged.flac");
    external.albumArtist = QStringLiteral("Fallback Artist");
    external.durationSec = 90;
    service.setTrack(&external, QStringLiteral("Ignored Label"),
                     QStringLiteral("file:///tmp/art.png"));
    QVariantMap metadata = playerMetadata(player);
    const QString externalId = metadata.value(QStringLiteral("mpris:trackid"))
        .value<QDBusObjectPath>().path();
    QVERIFY(externalId.startsWith(QStringLiteral("/org/shriek/track/ext_")));
    QCOMPARE(metadata.value(QStringLiteral("xesam:title")).toString(),
             QStringLiteral("untagged.flac"));
    QCOMPARE(metadata.value(QStringLiteral("mpris:length")).toLongLong(), 90'000'000LL);
    QCOMPARE(metadata.value(QStringLiteral("xesam:artist")).toStringList(),
             QStringList({QStringLiteral("Fallback Artist")}));
    QCOMPARE(metadata.value(QStringLiteral("xesam:url")).toString(),
             QUrl::fromLocalFile(external.path).toString());
    QCOMPARE(metadata.value(QStringLiteral("mpris:artUrl")).toString(),
             QStringLiteral("file:///tmp/art.png"));
    QVERIFY(!metadata.contains(QStringLiteral("xesam:album")));

    Track labeled;
    labeled.id = 0;
    service.setTrack(&labeled, QStringLiteral("External Label"), QString());
    metadata = playerMetadata(player);
    const QString labeledId = metadata.value(QStringLiteral("mpris:trackid"))
        .value<QDBusObjectPath>().path();
    QVERIFY(labeledId.startsWith(QStringLiteral("/org/shriek/track/ext_")));
    QVERIFY(labeledId != externalId);
    QCOMPARE(metadata.value(QStringLiteral("xesam:title")).toString(),
             QStringLiteral("External Label"));
    QVERIFY(!metadata.contains(QStringLiteral("mpris:length")));
    QVERIFY(!metadata.contains(QStringLiteral("xesam:url")));
    QVERIFY(!metadata.contains(QStringLiteral("xesam:artist")));
}

void MprisServiceTest::artUrlUpdatesAndCapabilities()
{
    MprisService service;
    QObject *player = adaptorWithProperty(service, "PlaybackStatus");
    QVERIFY(player != nullptr);

    service.setArtUrl(QStringLiteral("file:///tmp/ignored.png"));
    QVERIFY(!playerMetadata(player).contains(QStringLiteral("mpris:artUrl")));

    Track track;
    track.id = 5;
    track.path = QStringLiteral("/music/track.flac");
    service.setTrack(&track, QString(), QString());

    service.setArtUrl(QStringLiteral("file:///tmp/cover.png"));
    QCOMPARE(playerMetadata(player).value(QStringLiteral("mpris:artUrl")).toString(),
             QStringLiteral("file:///tmp/cover.png"));
    service.setArtUrl(QString());
    QVERIFY(!playerMetadata(player).contains(QStringLiteral("mpris:artUrl")));

    service.setCapabilities(true, true, true, true, true);
    QCOMPARE(player->property("CanGoNext").toBool(), true);
    QCOMPARE(player->property("CanGoPrevious").toBool(), true);
    QCOMPARE(player->property("CanPlay").toBool(), true);
    QCOMPARE(player->property("CanPause").toBool(), true);
    QCOMPARE(player->property("CanSeek").toBool(), true);
    service.setCapabilities(false, false, false, false, false);
    QCOMPARE(player->property("CanGoNext").toBool(), false);
    QCOMPARE(player->property("CanSeek").toBool(), false);

    service.setVolume(150);
    QCOMPARE(player->property("Volume").toDouble(), 1.0);
    service.setVolume(-5);
    QCOMPARE(player->property("Volume").toDouble(), 0.0);
    service.setVolume(37);
    QCOMPARE(player->property("Volume").toDouble(), 0.37);

    service.setShuffle(true);
    QCOMPARE(player->property("Shuffle").toBool(), true);
    service.setLoopStatus(QStringLiteral("Track"));
    QCOMPARE(player->property("LoopStatus").toString(), QStringLiteral("Track"));
    service.setLoopStatus(QStringLiteral("Bogus"));
    QCOMPARE(player->property("LoopStatus").toString(), QStringLiteral("None"));

    service.setPositionSeconds(-3.0);
    QCOMPARE(player->property("Position").toLongLong(), 0);
    service.setPositionSeconds(12.5);
    QCOMPARE(player->property("Position").toLongLong(), 12'500'000LL);
}

void MprisServiceTest::adaptorSignalsAndPropertyWrites()
{
    MprisService service;
    QObject *root = adaptorWithProperty(service, "Identity");
    QObject *player = adaptorWithProperty(service, "PlaybackStatus");
    QVERIFY(root != nullptr);
    QVERIFY(player != nullptr);

    QSignalSpy raiseSpy(&service, &MprisService::raiseRequested);
    QSignalSpy quitSpy(&service, &MprisService::quitRequested);
    QSignalSpy playSpy(&service, &MprisService::playRequested);
    QSignalSpy pauseSpy(&service, &MprisService::pauseRequested);
    QSignalSpy playPauseSpy(&service, &MprisService::playPauseRequested);
    QSignalSpy stopSpy(&service, &MprisService::stopRequested);
    QSignalSpy nextSpy(&service, &MprisService::nextRequested);
    QSignalSpy previousSpy(&service, &MprisService::previousRequested);
    QSignalSpy seekSpy(&service, &MprisService::seekRequested);
    QSignalSpy setPositionSpy(&service, &MprisService::setPositionRequested);
    QSignalSpy volumeSpy(&service, &MprisService::volumeRequested);
    QSignalSpy shuffleSpy(&service, &MprisService::shuffleRequested);
    QSignalSpy loopSpy(&service, &MprisService::loopStatusRequested);
    QSignalSpy openUriSpy(&service, &MprisService::openUriRequested);

    QVERIFY(QMetaObject::invokeMethod(root, "Raise"));
    QVERIFY(QMetaObject::invokeMethod(root, "Quit"));
    QVERIFY(QMetaObject::invokeMethod(player, "Play"));
    QVERIFY(QMetaObject::invokeMethod(player, "Pause"));
    QVERIFY(QMetaObject::invokeMethod(player, "PlayPause"));
    QVERIFY(QMetaObject::invokeMethod(player, "Stop"));
    QVERIFY(QMetaObject::invokeMethod(player, "Next"));
    QVERIFY(QMetaObject::invokeMethod(player, "Previous"));
    QVERIFY(QMetaObject::invokeMethod(player, "Seek", Q_ARG(qlonglong, 1'500'000)));
    QVERIFY(QMetaObject::invokeMethod(player, "OpenUri",
                                      Q_ARG(QString, QStringLiteral("file:///tmp/a.flac"))));
    QCOMPARE(raiseSpy.count(), 1);
    QCOMPARE(quitSpy.count(), 1);
    QCOMPARE(playSpy.count(), 1);
    QCOMPARE(pauseSpy.count(), 1);
    QCOMPARE(playPauseSpy.count(), 1);
    QCOMPARE(stopSpy.count(), 1);
    QCOMPARE(nextSpy.count(), 1);
    QCOMPARE(previousSpy.count(), 1);
    QCOMPARE(seekSpy.count(), 1);
    QVERIFY(qAbs(seekSpy.first().at(0).toDouble() - 1.5) < 0.0001);
    QCOMPARE(openUriSpy.first().at(0).toString(), QStringLiteral("file:///tmp/a.flac"));

    Track track;
    track.id = 9;
    service.setTrack(&track, QString(), QString());
    QVERIFY(QMetaObject::invokeMethod(player, "SetPosition",
                                      Q_ARG(QDBusObjectPath, QDBusObjectPath(QStringLiteral("/org/shriek/track/9"))),
                                      Q_ARG(qlonglong, 2'000'000)));
    QCOMPARE(setPositionSpy.count(), 1);
    QVERIFY(qAbs(setPositionSpy.first().at(0).toDouble() - 2.0) < 0.0001);
    QVERIFY(QMetaObject::invokeMethod(player, "SetPosition",
                                      Q_ARG(QDBusObjectPath, QDBusObjectPath(QStringLiteral("/wrong/track"))),
                                      Q_ARG(qlonglong, 3'000'000)));
    QCOMPARE(setPositionSpy.count(), 1);

    QVERIFY(player->setProperty("Volume", 0.25));
    QCOMPARE(volumeSpy.count(), 1);
    QCOMPARE(volumeSpy.first().at(0).toInt(), 25);
    QVERIFY(player->setProperty("Shuffle", true));
    QCOMPARE(shuffleSpy.count(), 1);
    QCOMPARE(shuffleSpy.first().at(0).toBool(), true);
    QVERIFY(player->setProperty("LoopStatus", QStringLiteral("Playlist")));
    QCOMPARE(loopSpy.count(), 1);
    QCOMPARE(loopSpy.first().at(0).toString(), QStringLiteral("Playlist"));
}

QTEST_GUILESS_MAIN(MprisServiceTest)

#include "test_mpris_service.moc"
