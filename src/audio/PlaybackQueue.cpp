#include "audio/PlaybackQueue.h"

#include <QRandomGenerator>

void PlaybackQueue::setQueue(const QVector<Track> &tracks, int startIndex)
{
    m_tracks = tracks;
    if (m_tracks.isEmpty()) {
        clear();
        return;
    }

    m_currentIndex = qBound(0, startIndex, m_tracks.size() - 1);
    if (m_shuffle)
        rebuildShuffleOrder(m_currentIndex);
}

void PlaybackQueue::clear()
{
    m_tracks.clear();
    m_shuffleOrder.clear();
    m_currentIndex = -1;
    m_shufflePos = -1;
}

std::optional<Track> PlaybackQueue::currentTrack() const
{
    if (m_currentIndex < 0 || m_currentIndex >= m_tracks.size())
        return std::nullopt;
    return m_tracks.at(m_currentIndex);
}

void PlaybackQueue::setShuffle(bool enabled)
{
    if (m_shuffle == enabled)
        return;
    m_shuffle = enabled;
    if (m_shuffle && m_currentIndex >= 0) {
        rebuildShuffleOrder(m_currentIndex);
    } else if (!m_shuffle) {
        m_shuffleOrder.clear();
        m_shufflePos = -1;
    }
}

void PlaybackQueue::setRepeat(bool enabled)
{
    setRepeatMode(enabled ? RepeatMode::All : RepeatMode::Off);
}

void PlaybackQueue::setRepeatMode(RepeatMode mode)
{
    m_repeatMode = mode;
}

bool PlaybackQueue::jumpToIndex(int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= m_tracks.size())
        return false;

    m_currentIndex = trackIndex;
    if (m_shuffle) {
        const int position = m_shuffleOrder.indexOf(trackIndex);
        if (position >= 0)
            m_shufflePos = position;
        else
            rebuildShuffleOrder(trackIndex);
    }
    return true;
}

void PlaybackQueue::updateTrackRating(qint64 trackId, int rating)
{
    for (Track &track : m_tracks) {
        if (track.id == trackId)
            track.rating = rating;
    }
}

bool PlaybackQueue::pruneMissingTracks(const QSet<qint64> &validTrackIds)
{
    if (m_tracks.isEmpty())
        return false;

    if (m_currentIndex >= 0 && m_currentIndex < m_tracks.size()) {
        const qint64 currentId = m_tracks.at(m_currentIndex).id;
        if (currentId >= 0 && !validTrackIds.contains(currentId)) {
            clear();
            return true;
        }
    }

    QVector<int> remap(m_tracks.size(), -1);
    QVector<Track> kept;
    kept.reserve(m_tracks.size());
    for (int i = 0; i < m_tracks.size(); ++i) {
        const Track &track = m_tracks.at(i);
        if (track.id < 0 || validTrackIds.contains(track.id)) {
            remap[i] = kept.size();
            kept.append(track);
        }
    }

    if (kept.size() == m_tracks.size())
        return false;

    if (kept.isEmpty()) {
        clear();
        return true;
    }

    m_tracks = std::move(kept);
    m_currentIndex = (m_currentIndex >= 0 && m_currentIndex < remap.size())
        ? remap.at(m_currentIndex)
        : -1;

    if (m_shuffle) {
        QVector<int> newOrder;
        newOrder.reserve(m_shuffleOrder.size());
        int newPos = -1;
        for (const int oldIdx : m_shuffleOrder) {
            if (oldIdx < 0 || oldIdx >= remap.size())
                continue;
            const int mapped = remap.at(oldIdx);
            if (mapped < 0)
                continue;
            if (mapped == m_currentIndex)
                newPos = newOrder.size();
            newOrder.append(mapped);
        }
        m_shuffleOrder = std::move(newOrder);
        m_shufflePos = newPos;
        if (m_currentIndex >= 0 && m_shufflePos < 0)
            rebuildShuffleOrder(m_currentIndex);
    }

    return true;
}

void PlaybackQueue::rebuildShuffleOrder(int anchorIndex)
{
    m_shuffleOrder.clear();
    m_shufflePos = -1;

    const int count = m_tracks.size();
    if (count <= 0 || anchorIndex < 0 || anchorIndex >= count)
        return;

    QVector<int> remaining;
    remaining.reserve(count - 1);
    for (int i = 0; i < count; ++i) {
        if (i != anchorIndex)
            remaining.append(i);
    }

    for (int i = remaining.size() - 1; i > 0; --i) {
        const int j = QRandomGenerator::global()->bounded(i + 1);
        if (i != j)
            remaining.swapItemsAt(i, j);
    }

    m_shuffleOrder.reserve(count);
    m_shuffleOrder.append(anchorIndex);
    m_shuffleOrder += remaining;
    m_shufflePos = 0;
}

std::optional<int> PlaybackQueue::nextIndex() const
{
    if (m_tracks.isEmpty() || m_currentIndex < 0)
        return std::nullopt;

    if (m_repeatMode == RepeatMode::One)
        return m_currentIndex;

    if (m_shuffle) {
        if (m_shuffleOrder.isEmpty())
            return std::nullopt;
        if (m_shufflePos + 1 < m_shuffleOrder.size())
            return m_shuffleOrder.at(m_shufflePos + 1);
        if (m_repeatMode == RepeatMode::All)
            return m_shuffleOrder.first();
        return std::nullopt;
    }

    if (m_currentIndex + 1 < m_tracks.size())
        return m_currentIndex + 1;
    if (m_repeatMode == RepeatMode::All)
        return 0;
    return std::nullopt;
}

std::optional<int> PlaybackQueue::previousIndex() const
{
    if (m_tracks.isEmpty() || m_currentIndex < 0)
        return std::nullopt;

    if (m_shuffle) {
        if (m_shuffleOrder.isEmpty())
            return std::nullopt;
        if (m_shufflePos > 0)
            return m_shuffleOrder.at(m_shufflePos - 1);
        if (m_repeatMode != RepeatMode::Off)
            return m_shuffleOrder.last();
        return m_shuffleOrder.first();
    }

    if (m_currentIndex > 0)
        return m_currentIndex - 1;
    if (m_repeatMode != RepeatMode::Off)
        return m_tracks.size() - 1;
    return 0;
}

std::optional<Track> PlaybackQueue::peekNext() const
{
    const std::optional<int> index = nextIndex();
    if (!index)
        return std::nullopt;
    return m_tracks.at(*index);
}

std::optional<Track> PlaybackQueue::advanceNext()
{
    const std::optional<int> index = nextIndex();
    if (!index)
        return std::nullopt;

    m_currentIndex = *index;
    if (m_shuffle) {
        const int position = m_shuffleOrder.indexOf(m_currentIndex);
        if (position >= 0)
            m_shufflePos = position;
    }
    return m_tracks.at(m_currentIndex);
}

std::optional<Track> PlaybackQueue::stepPrevious()
{
    const std::optional<int> index = previousIndex();
    if (!index)
        return std::nullopt;

    m_currentIndex = *index;
    if (m_shuffle) {
        const int position = m_shuffleOrder.indexOf(m_currentIndex);
        if (position >= 0)
            m_shufflePos = position;
    }
    return m_tracks.at(m_currentIndex);
}
