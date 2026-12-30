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
    void repeatOneRepeatsAutomaticallyAndSkipsManually();
    void hasPreviousTracksShuffleAndRepeat();
    void shuffleVisitsEveryItemOncePerCycle();
    void pruneMissingActiveTrackClearsQueue();
    void pruneMissingRemapsIndicesAndShuffleOrder();
};

void PlaybackQueueTest::emptyQueueBehavior()
{
    PlaybackQueue queue;

    QCOMPARE(queue.tracks().size(), 0);
    QCOMPARE(queue.currentIndex(), -1);
    QVERIFY(!queue.currentTrack().has_value());
    QVERIFY(!queue.hasPrevious());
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
    QVERIFY(!queue.hasPrevious());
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
    queue.setRepeatMode(PlaybackQueue::RepeatMode::All);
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

    queue.setRepeatMode(PlaybackQueue::RepeatMode::Off);
    QVERIFY(queue.jumpToIndex(2));
    QVERIFY(!queue.peekNext().has_value());
    QVERIFY(!queue.advanceNext().has_value());
    QCOMPARE(queue.currentTrack()->id, 3);
}

void PlaybackQueueTest::repeatOneRepeatsAutomaticallyAndSkipsManually()
{
    PlaybackQueue queue;
    queue.setQueue(makeTracks(3), 1);
    queue.setRepeatMode(PlaybackQueue::RepeatMode::One);
    QCOMPARE(queue.repeatMode(), PlaybackQueue::RepeatMode::One);

    QVERIFY(queue.peekNext().has_value());
    QCOMPARE(queue.peekNext()->id, 2);
    QVERIFY(queue.advanceNext().has_value());
    QCOMPARE(queue.currentTrack()->id, 2);
    QCOMPARE(queue.currentIndex(), 1);

    QVERIFY(queue.peekNext(true).has_value());
    QCOMPARE(queue.peekNext(true)->id, 3);
    QVERIFY(queue.advanceNext(true).has_value());
    QCOMPARE(queue.currentTrack()->id, 3);
    QCOMPARE(queue.currentIndex(), 2);

    QVERIFY(!queue.peekNext(true).has_value());
    QVERIFY(!queue.advanceNext(true).has_value());
    QCOMPARE(queue.currentTrack()->id, 3);

    queue.setRepeatMode(PlaybackQueue::RepeatMode::All);
    QVERIFY(queue.peekNext(true).has_value());
    QCOMPARE(queue.peekNext(true)->id, 1);
    QVERIFY(queue.advanceNext(true).has_value());
    QCOMPARE(queue.currentTrack()->id, 1);

    queue.setRepeatMode(PlaybackQueue::RepeatMode::One);
    QVERIFY(queue.stepPrevious().has_value());
    QCOMPARE(queue.currentTrack()->id, 1);
    QCOMPARE(queue.currentIndex(), 0);
    QVERIFY(!queue.hasPrevious());

    PlaybackQueue fromMiddle;
    fromMiddle.setQueue(makeTracks(3), 1);
    fromMiddle.setRepeatMode(PlaybackQueue::RepeatMode::One);
    QCOMPARE(fromMiddle.currentTrack()->id, 2);
    QVERIFY(fromMiddle.hasPrevious());
    QVERIFY(fromMiddle.stepPrevious().has_value());
    QCOMPARE(fromMiddle.currentTrack()->id, 1);
    QCOMPARE(fromMiddle.currentIndex(), 0);
    QVERIFY(fromMiddle.advanceNext(true).has_value());
    QCOMPARE(fromMiddle.currentTrack()->id, 2);
    QCOMPARE(fromMiddle.currentIndex(), 1);

    PlaybackQueue atEnd;
    atEnd.setQueue(makeTracks(3), 2);
    atEnd.setRepeatMode(PlaybackQueue::RepeatMode::One);
    QVERIFY(!atEnd.peekNext(true).has_value());
    QVERIFY(!atEnd.advanceNext(true).has_value());
    QCOMPARE(atEnd.currentTrack()->id, 3);
    QVERIFY(atEnd.advanceNext().has_value());
    QCOMPARE(atEnd.currentTrack()->id, 3);

    PlaybackQueue shuffled;
    shuffled.setQueue(makeTracks(4), 1);
    shuffled.setShuffle(true);
    shuffled.setRepeatMode(PlaybackQueue::RepeatMode::One);
    QVERIFY(shuffled.advanceNext().has_value());
    QCOMPARE(shuffled.currentTrack()->id, 2);
    const std::optional<Track> manualNext = shuffled.advanceNext(true);
    QVERIFY(manualNext.has_value());
    QVERIFY(manualNext->id != 2);
}

void PlaybackQueueTest::hasPreviousTracksShuffleAndRepeat()
{
    PlaybackQueue linear;
    linear.setQueue(makeTracks(3), 0);
    QVERIFY(!linear.hasPrevious());
    QVERIFY(linear.jumpToIndex(1));
    QVERIFY(linear.hasPrevious());

    PlaybackQueue one;
    one.setQueue(makeTracks(3), 0);
    one.setRepeatMode(PlaybackQueue::RepeatMode::One);
    QVERIFY(!one.hasPrevious());
    QVERIFY(one.jumpToIndex(2));
    QVERIFY(one.hasPrevious());

    PlaybackQueue shuffled;
    shuffled.setQueue(makeTracks(2), 1);
    shuffled.setShuffle(true);
    // The shuffle order is [track 2, track 1], so the current track is first.
    QVERIFY(!shuffled.hasPrevious());
    const std::optional<Track> next = shuffled.advanceNext();
    QVERIFY(next.has_value());
    QCOMPARE(next->id, 1);
    QCOMPARE(shuffled.currentIndex(), 0);
    // Previous is available via shuffle order even though currentIndex() == 0.
    QVERIFY(shuffled.hasPrevious());

    PlaybackQueue shuffledRepeatAll;
    shuffledRepeatAll.setQueue(makeTracks(3), 2);
    shuffledRepeatAll.setShuffle(true);
    shuffledRepeatAll.setRepeatMode(PlaybackQueue::RepeatMode::All);
    QVERIFY(shuffledRepeatAll.hasPrevious());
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

    queue.setRepeatMode(PlaybackQueue::RepeatMode::All);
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

void PlaybackQueueTest::pruneMissingActiveTrackClearsQueue()
{
    PlaybackQueue queue;
    queue.setQueue(makeTracks(4), 1);
    QCOMPARE(queue.currentTrack()->id, 2);

    QVERIFY(queue.pruneMissingTracks({1, 3, 4}));
    QVERIFY(queue.tracks().isEmpty());
    QCOMPARE(queue.currentIndex(), -1);
    QVERIFY(!queue.currentTrack().has_value());
    QVERIFY(!queue.pruneMissingTracks({1, 3, 4}));

    QVector<Track> tracks = makeTracks(2);
    Track external;
    external.id = -2;
    external.path = QStringLiteral("/tmp/external.flac");
    tracks.append(external);
    queue.setQueue(tracks, 0);

    QVERIFY(queue.pruneMissingTracks({1}));
    QCOMPARE(idsOf(queue.tracks()), QVector<qint64>({1, -2}));
    QCOMPARE(queue.currentIndex(), 0);
    QCOMPARE(queue.currentTrack()->id, 1);
    QVERIFY(!queue.pruneMissingTracks({1}));
}

void PlaybackQueueTest::pruneMissingRemapsIndicesAndShuffleOrder()
{
    PlaybackQueue queue;
    queue.setQueue(makeTracks(5), 3);
    QCOMPARE(queue.currentTrack()->id, 4);

    QVERIFY(queue.pruneMissingTracks({1, 3, 4, 5}));
    QCOMPARE(idsOf(queue.tracks()), QVector<qint64>({1, 3, 4, 5}));
    QCOMPARE(queue.currentIndex(), 2);
    QCOMPARE(queue.currentTrack()->id, 4);
    QVERIFY(!queue.pruneMissingTracks({1, 3, 4, 5}));

    PlaybackQueue shuffled;
    shuffled.setQueue(makeTracks(6), 2);
    shuffled.setShuffle(true);

    PlaybackQueue probe = shuffled;
    QVector<qint64> expectedOrder;
    expectedOrder.append(shuffled.currentTrack()->id);
    while (const std::optional<Track> next = probe.advanceNext())
        expectedOrder.append(next->id);

    const QSet<qint64> keep = {1, 2, 3, 4};
    QVERIFY(shuffled.pruneMissingTracks(keep));
    QCOMPARE(shuffled.currentTrack()->id, 3);
    QCOMPARE(idsOf(shuffled.tracks()), QVector<qint64>({1, 2, 3, 4}));

    QVector<qint64> expectedFiltered;
    for (const qint64 id : expectedOrder) {
        if (keep.contains(id))
            expectedFiltered.append(id);
    }
    QVector<qint64> actualOrder;
    actualOrder.append(shuffled.currentTrack()->id);
    while (const std::optional<Track> next = shuffled.advanceNext())
        actualOrder.append(next->id);
    QCOMPARE(actualOrder, expectedFiltered);

    PlaybackQueue advanced;
    advanced.setQueue(makeTracks(6), 0);
    advanced.setShuffle(true);
    const qint64 firstId = advanced.currentTrack()->id;
    const std::optional<Track> second = advanced.advanceNext();
    QVERIFY(second.has_value());
    const qint64 secondId = second->id;
    const std::optional<Track> expectedNext = advanced.peekNext();
    QVERIFY(expectedNext.has_value());

    QSet<qint64> remaining;
    for (const Track &track : makeTracks(6)) {
        if (track.id != firstId)
            remaining.insert(track.id);
    }
    QVERIFY(advanced.pruneMissingTracks(remaining));
    QCOMPARE(advanced.currentTrack()->id, secondId);
    const std::optional<Track> nextAfterPrune = advanced.peekNext();
    QVERIFY(nextAfterPrune.has_value());
    QCOMPARE(nextAfterPrune->id, expectedNext->id);
}

QTEST_GUILESS_MAIN(PlaybackQueueTest)

#include "test_playback_queue.moc"
