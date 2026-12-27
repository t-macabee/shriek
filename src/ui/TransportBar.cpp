#include "ui/TransportBar.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QVBoxLayout>

#include <cmath>

TransportBar::TransportBar(AudioPlayer *player, QWidget *parent)
    : QWidget(parent)
    , m_player(player)
{
    m_seekSlider = new QSlider(Qt::Horizontal, this);
    m_seekSlider->setRange(0, 1000);
    m_seekSlider->setEnabled(false);

    m_playPauseButton = new QPushButton(this);
    m_playPauseButton->setCheckable(false);

    m_stopButton = new QPushButton(this);
    m_stopButton->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    m_stopButton->setToolTip(tr("Stop"));
    m_stopButton->setAccessibleName(tr("Stop"));

    m_timeLabel = new QLabel(this);
    m_timeLabel->setText(QStringLiteral("0:00 / 0:00"));

    m_muteButton = new QPushButton(this);
    m_muteButton->setCheckable(true);
    m_muteButton->setToolTip(tr("Mute"));
    m_muteButton->setAccessibleName(tr("Mute"));

    m_volumeSlider = new QSlider(Qt::Horizontal, this);
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setFixedWidth(110);

    auto *bottomRow = new QHBoxLayout;
    bottomRow->addWidget(m_playPauseButton);
    bottomRow->addWidget(m_stopButton);
    bottomRow->addWidget(m_timeLabel);
    bottomRow->addStretch();
    bottomRow->addWidget(m_muteButton);
    bottomRow->addWidget(m_volumeSlider);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_seekSlider);
    layout->addLayout(bottomRow);

    connect(m_playPauseButton, &QPushButton::clicked, this, [this]() {
        if (m_player)
            m_player->togglePlayPause();
    });
    connect(m_stopButton, &QPushButton::clicked, this, [this]() {
        if (m_player)
            m_player->stop();
    });
    connect(m_muteButton, &QPushButton::toggled, this, [this](bool checked) {
        if (m_player)
            m_player->setMuted(checked);
    });
    connect(m_volumeSlider, &QSlider::valueChanged, this, [this](int value) {
        if (m_player)
            m_player->setVolume(value);
    });
    connect(m_seekSlider, &QSlider::sliderPressed, this, [this]() {
        m_userSeeking = true;
    });
    connect(m_seekSlider, &QSlider::sliderMoved, this, [this](int value) {
        updateTimeLabel((value / 1000.0) * m_duration);
    });
    connect(m_seekSlider, &QSlider::sliderReleased, this, [this]() {
        const double target = (m_seekSlider->value() / 1000.0) * m_duration;
        m_userSeeking = false;
        if (m_player)
            m_player->seekSeconds(target);
    });

    if (m_player) {
        connect(m_player, &AudioPlayer::stateChanged, this,
                [this](AudioPlayer::PlaybackState state) { updatePlayPauseButton(state); });
        connect(m_player, &AudioPlayer::durationChanged, this, [this](double duration) {
            m_duration = duration;
            m_seekSlider->setEnabled(m_duration > 0.0);
            updateTimeLabel(m_userSeeking
                                ? (m_seekSlider->value() / 1000.0) * m_duration
                                : m_position);
        });
        connect(m_player, &AudioPlayer::positionChanged, this, [this](double position) {
            m_position = position;
            if (m_userSeeking)
                return;
            const QSignalBlocker blocker(m_seekSlider);
            m_seekSlider->setValue(m_duration > 0.0
                                       ? static_cast<int>(std::lround((position / m_duration) * 1000.0))
                                       : 0);
            updateTimeLabel(m_position);
        });
        connect(m_player, &AudioPlayer::volumeChanged, this, [this](int volume) {
            const QSignalBlocker blocker(m_volumeSlider);
            m_volumeSlider->setValue(volume);
        });
        connect(m_player, &AudioPlayer::mutedChanged, this, [this](bool muted) {
            const QSignalBlocker blocker(m_muteButton);
            m_muteButton->setChecked(muted);
            m_muteButton->setIcon(style()->standardIcon(
                muted ? QStyle::SP_MediaVolumeMuted : QStyle::SP_MediaVolume));
        });

        {
            const QSignalBlocker blocker(m_volumeSlider);
            m_volumeSlider->setValue(m_player->volume());
        }
        {
            const QSignalBlocker blocker(m_muteButton);
            m_muteButton->setChecked(m_player->isMuted());
            m_muteButton->setIcon(style()->standardIcon(
                m_player->isMuted() ? QStyle::SP_MediaVolumeMuted : QStyle::SP_MediaVolume));
        }
        updatePlayPauseButton(m_player->state());
        m_duration = m_player->durationSeconds();
        m_position = m_player->positionSeconds();
        m_seekSlider->setEnabled(m_duration > 0.0);
        updateTimeLabel(m_position);
    }
}

QString TransportBar::formatTime(double seconds) const
{
    if (!std::isfinite(seconds) || seconds < 0.0)
        seconds = 0.0;
    const qint64 total = static_cast<qint64>(seconds);
    const qint64 hours = total / 3600;
    const qint64 minutes = (total % 3600) / 60;
    const qint64 secs = total % 60;

    if (m_duration >= 3600.0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes)
        .arg(secs, 2, 10, QLatin1Char('0'));
}

void TransportBar::updateTimeLabel(double position)
{
    if (!std::isfinite(position) || position < 0.0)
        position = 0.0;
    const double duration = std::isfinite(m_duration) && m_duration > 0.0 ? m_duration : 0.0;
    m_timeLabel->setText(formatTime(position) + QStringLiteral(" / ") + formatTime(duration));
}

void TransportBar::updatePlayPauseButton(AudioPlayer::PlaybackState state)
{
    const bool playing = state == AudioPlayer::PlaybackState::Playing;
    m_playPauseButton->setIcon(style()->standardIcon(
        playing ? QStyle::SP_MediaPause : QStyle::SP_MediaPlay));
    m_playPauseButton->setText(playing ? tr("Pause") : tr("Play"));
    m_playPauseButton->setToolTip(playing ? tr("Pause") : tr("Play"));
    m_playPauseButton->setAccessibleName(playing ? tr("Pause") : tr("Play"));
}
