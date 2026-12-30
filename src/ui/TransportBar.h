#pragma once

#include <QWidget>

#include "audio/AudioPlayer.h"
#include "audio/PlaybackQueue.h"

class QLabel;
class QPushButton;
class QSlider;

class TransportBar final : public QWidget
{
    Q_OBJECT

public:
    explicit TransportBar(AudioPlayer *player, QWidget *parent = nullptr);

    void setShuffleChecked(bool enabled);
    void setRepeatMode(PlaybackQueue::RepeatMode mode);
    void setEqualizerActive(bool active);
    void setNowPlayingText(const QString &text);

signals:
    void previousClicked();
    void nextClicked();
    void shuffleToggled(bool enabled);
    void repeatModeChanged(PlaybackQueue::RepeatMode mode);
    void equalizerClicked();

private:
    QString formatTime(double seconds) const;
    void updateTimeLabel(double position);
    void updatePlayPauseButton(AudioPlayer::PlaybackState state);
    void updateRepeatButton();

    AudioPlayer *m_player = nullptr;
    QSlider *m_seekSlider = nullptr;
    QPushButton *m_eqButton = nullptr;
    QPushButton *m_shuffleButton = nullptr;
    QPushButton *m_repeatButton = nullptr;
    QPushButton *m_prevButton = nullptr;
    QPushButton *m_playPauseButton = nullptr;
    QPushButton *m_nextButton = nullptr;
    QPushButton *m_stopButton = nullptr;
    QLabel *m_timeLabel = nullptr;
    QLabel *m_nowPlayingLabel = nullptr;
    QPushButton *m_muteButton = nullptr;
    QSlider *m_volumeSlider = nullptr;
    double m_duration = 0.0;
    double m_position = 0.0;
    bool m_userSeeking = false;
    PlaybackQueue::RepeatMode m_repeatMode = PlaybackQueue::RepeatMode::Off;
};
