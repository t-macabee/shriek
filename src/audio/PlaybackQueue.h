#pragma once

#include <QSet>
#include <QVector>

#include <optional>

#include "library/Track.h"

class PlaybackQueue final
{
public:
    void setQueue(const QVector<Track> &tracks, int startIndex);
    void clear();

    const QVector<Track> &tracks() const { return m_tracks; }
    int currentIndex() const { return m_currentIndex; }
    std::optional<Track> currentTrack() const;

    bool isShuffle() const { return m_shuffle; }
    bool isRepeat() const { return m_repeat; }
    void setShuffle(bool enabled);
    void setRepeat(bool enabled);

    bool jumpToIndex(int trackIndex);
    void updateTrackRating(qint64 trackId, int rating);
    bool pruneMissingTracks(const QSet<qint64> &validTrackIds);
    std::optional<Track> peekNext() const;
    std::optional<Track> advanceNext();
    std::optional<Track> stepPrevious();

private:
    void rebuildShuffleOrder(int anchorIndex);
    std::optional<int> nextIndex() const;
    std::optional<int> previousIndex() const;

    QVector<Track> m_tracks;
    int m_currentIndex = -1;
    bool m_shuffle = false;
    bool m_repeat = false;
    QVector<int> m_shuffleOrder;
    int m_shufflePos = -1;
};
