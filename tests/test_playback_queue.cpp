#include <QtTest>

#include <algorithm>

#include "audio/PlaybackQueue.h"

namespace {

QVector<Track> makeTracks(int count)
{
    QVector<Track> tracks;
    tracks.reserve(count);
    for (int i = 1; i <= count; ++i) {
        Track track;
        track.id = i;
        track.path = QStringLiteral("/music/track-%1.flac").arg(i);
        track.fileName = QStringLiteral("track-%1.flac").arg(i);
        track.title = QStringLiteral("Track %1").arg(i);
        track.artist = QStringLiteral("Artist");
        track.album = QStringLiteral("Album");
        tracks.append(track);
    }
    return tracks;
}

QVector<qint64> idsOf(const QVector<Track> &tracks)
{
    QVector<qint64> ids;
    ids.reserve(tracks.size());
    for (const Track &track : tracks)
        ids.append(track.id);
    return ids;
}

}

class PlaybackQueueTest : public QObject
{
    Q_OBJECT

private slots:
    void emptyQueueBehavior();
    void linearNextAndPrevious();
    void repeatWrapAround();
    void shuffleVisitsEveryItemOncePerCycle();
};

void PlaybackQueueTest::emptyQueueBehavior()
{
    PlaybackQueue queue;

    QCOMPARE(queue.tracks().size(), 0);
    QCOMPARE(queue.currentIndex(), -1);
    QVERIFY(!queue.currentTrack().has_value());
    QVERIFY(!queue.peekNext().has_value());
    QVERIFY(!queue.advanceNext().has_value());
    QVERIFY(!queue.stepPrevious().has_value());
    QVERIFY(!queue.jumpToIndex(0));

    queue.setQueue({}, 0);
    QCOMPARE(queue.tracks().size(), 0);
    QCOMPARE(queue.currentIndex(), -1);
    QVERIFY(!queue.currentTrack().has_value());
    QVERIFY(!queue.advanceNext().has_value());
    QVERIFY(!queue.stepPrevious().has_value());

    queue.setQueue(makeTracks(2), 0);
    QCOMPARE(queue.tracks().size(), 2);
    queue.clear();
    QCOMPARE(queue.tracks().size(), 0);
    QCOMPARE(queue.currentIndex(), -1);
    QVERIFY(!queue.currentTrack().has_value());
    QVERIFY(!queue.peekNext().has_value());
    QVERIFY(!queue.advanceNext().has_value());
    QVERIFY(!queue.stepPrevious().has_value());
}

void PlaybackQueueTest::linearNextAndPrevious()
{
    PlaybackQueue queue;
    queue.setQueue(makeTracks(4), 1);

    QCOMPARE(queue.currentIndex(), 1);
    QVERIFY(queue.currentTrack().has_value());
    QCOMPARE(queue.currentTrack()->id, 2);

    const std::optional<Track> peeked = queue.peekNext();
    QVERIFY(peeked.has_value());
    QCOMPARE(peeked->id, 3);
    QCOMPARE(queue.currentIndex(), 1);

    QVERIFY(queue.advanceNext().has_value());
    QCOMPARE(queue.currentTrack()->id, 3);
    QCOMPARE(queue.currentIndex(), 2);

    QVERIFY(queue.advanceNext().has_value());
    QCOMPARE(queue.currentTrack()->id, 4);
    QCOMPARE(queue.currentIndex(), 3);

    QVERIFY(!queue.peekNext().has_value());
    QVERIFY(!queue.advanceNext().has_value());
    QCOMPARE(queue.currentIndex(), 3);

    QVERIFY(queue.stepPrevious().has_value());
    QCOMPARE(queue.currentTrack()->id, 3);
    QCOMPARE(queue.currentIndex(), 2);

    QVERIFY(queue.stepPrevious().has_value());
    QCOMPARE(queue.currentTrack()->id, 2);
    QCOMPARE(queue.currentIndex(), 1);

    QVERIFY(queue.stepPrevious().has_value());
    QCOMPARE(queue.currentTrack()->id, 1);
    QCOMPARE(queue.currentIndex(), 0);

    const std::optional<Track> previousAtStart = queue.stepPrevious();
    QVERIFY(previousAtStart.has_value());
    QCOMPARE(previousAtStart->id, 1);
    QCOMPARE(queue.currentIndex(), 0);

    QVERIFY(queue.jumpToIndex(2));
    QCOMPARE(queue.currentTrack()->id, 3);
    QVERIFY(!queue.jumpToIndex(-1));
    QVERIFY(!queue.jumpToIndex(4));
    QCOMPARE(queue.currentIndex(), 2);
}

void PlaybackQueueTest::repeatWrapAround()
{
    PlaybackQueue queue;
    queue.setRepeat(true);
    queue.setQueue(makeTracks(3), 2);

    QCOMPARE(queue.currentTrack()->id, 3);
    const std::optional<Track> peeked = queue.peekNext();
    QVERIFY(peeked.has_value());
    QCOMPARE(peeked->id, 1);

    QVERIFY(queue.advanceNext().has_value());
    QCOMPARE(queue.currentTrack()->id, 1);
    QCOMPARE(queue.currentIndex(), 0);

    QVERIFY(queue.stepPrevious().has_value());
    QCOMPARE(queue.currentTrack()->id, 3);
    QCOMPARE(queue.currentIndex(), 2);

    QVERIFY(queue.advanceNext().has_value());
    QCOMPARE(queue.currentTrack()->id, 1);

    QVERIFY(queue.advanceNext().has_value());
    QCOMPARE(queue.currentTrack()->id, 2);

    QVERIFY(queue.advanceNext().has_value());
    QCOMPARE(queue.currentTrack()->id, 3);

    QVERIFY(queue.advanceNext().has_value());
    QCOMPARE(queue.currentTrack()->id, 1);

    queue.setRepeat(false);
    QVERIFY(queue.jumpToIndex(2));
    QVERIFY(!queue.peekNext().has_value());
    QVERIFY(!queue.advanceNext().has_value());
    QCOMPARE(queue.currentTrack()->id, 3);
}

void PlaybackQueueTest::shuffleVisitsEveryItemOncePerCycle()
{
    const int count = 12;
    const QVector<Track> tracks = makeTracks(count);
    QVector<qint64> expectedIds = idsOf(tracks);
    std::sort(expectedIds.begin(), expectedIds.end());

    PlaybackQueue queue;
    queue.setQueue(tracks, 5);
    queue.setShuffle(true);
    QVERIFY(queue.isShuffle());

    QVector<qint64> cycleIds;
    QVERIFY(queue.currentTrack().has_value());
    QCOMPARE(queue.currentTrack()->id, 6);
    QCOMPARE(queue.currentIndex(), 5);
    cycleIds.append(queue.currentTrack()->id);

    while (const std::optional<Track> next = queue.advanceNext()) {
        cycleIds.append(next->id);
        QVERIFY(cycleIds.size() <= count);
    }

    QCOMPARE(cycleIds.size(), count);
    QVector<qint64> sortedCycleIds = cycleIds;
    std::sort(sortedCycleIds.begin(), sortedCycleIds.end());
    QCOMPARE(sortedCycleIds, expectedIds);

    queue.setRepeat(true);
    QVector<qint64> repeatedCycle;
    for (int i = 0; i < count; ++i) {
        const std::optional<Track> next = queue.advanceNext();
        QVERIFY(next.has_value());
        repeatedCycle.append(next->id);
    }
    QCOMPARE(repeatedCycle.size(), count);
    std::sort(repeatedCycle.begin(), repeatedCycle.end());
    QCOMPARE(repeatedCycle, expectedIds);
}

QTEST_GUILESS_MAIN(PlaybackQueueTest)

#include "test_playback_queue.moc"
