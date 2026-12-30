#pragma once

#include <QSet>
#include <QVector>

#include <optional>

#include "library/Track.h"

class PlaybackQueue final
{
public:
    enum class RepeatMode {
        Off,
        All,
        One
    };

    void setQueue(const QVector<Track> &tracks, int startIndex);
    void clear();

    const QVector<Track> &tracks() const { return m_tracks; }
    int currentIndex() const { return m_currentIndex; }
    std::optional<Track> currentTrack() const;

    bool isShuffle() const { return m_shuffle; }
    bool isRepeat() const { return m_repeatMode != RepeatMode::Off; }
    RepeatMode repeatMode() const { return m_repeatMode; }
    void setShuffle(bool enabled);
    void setRepeat(bool enabled);
    void setRepeatMode(RepeatMode mode);

    bool jumpToIndex(int trackIndex);
    bool pruneMissingTracks(const QSet<qint64> &validTrackIds);
    std::optional<Track> peekNext(bool manualSkip = false) const;
    std::optional<Track> advanceNext(bool manualSkip = false);
    std::optional<Track> stepPrevious();

private:
    void rebuildShuffleOrder(int anchorIndex);
    std::optional<int> nextIndex(bool manualSkip) const;
    std::optional<int> previousIndex() const;

    QVector<Track> m_tracks;
    int m_currentIndex = -1;
    bool m_shuffle = false;
    RepeatMode m_repeatMode = RepeatMode::Off;
    QVector<int> m_shuffleOrder;
    int m_shufflePos = -1;
};
