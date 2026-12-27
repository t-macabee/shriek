#pragma once

#include <QWidget>

#include "audio/AudioPlayer.h"

class QLabel;
class QPushButton;
class QSlider;

class TransportBar final : public QWidget
{
    Q_OBJECT

public:
    explicit TransportBar(AudioPlayer *player, QWidget *parent = nullptr);

    void setShuffleChecked(bool enabled);
    void setRepeatChecked(bool enabled);
    void setEqualizerActive(bool active);

signals:
    void previousClicked();
    void nextClicked();
    void shuffleToggled(bool enabled);
    void repeatToggled(bool enabled);
    void equalizerClicked();

private:
    QString formatTime(double seconds) const;
    void updateTimeLabel(double position);
    void updatePlayPauseButton(AudioPlayer::PlaybackState state);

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
    QPushButton *m_muteButton = nullptr;
    QSlider *m_volumeSlider = nullptr;
    double m_duration = 0.0;
    double m_position = 0.0;
    bool m_userSeeking = false;
};
