#include "ui/TransportBar.h"

#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QPolygonF>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>

#include <cmath>

namespace {

enum class IconKind {
    Play,
    Pause,
    Stop,
    Prev,
    Next,
    Shuffle,
    Repeat,
    Equalizer,
    Volume,
    Muted
};

QIcon makeTransportIcon(IconKind kind, int logicalSize, bool active = true)
{
    const int scale = 2;
    QPixmap pixmap(logicalSize * scale, logicalSize * scale);
    pixmap.setDevicePixelRatio(scale);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const qreal s = logicalSize;
    QColor color(QStringLiteral("#e0e0e0"));
    if (kind == IconKind::Shuffle || kind == IconKind::Repeat)
        color = active ? QColor(QStringLiteral("#ffffff")) : QColor(QStringLiteral("#7f7f7f"));
    else if (kind == IconKind::Equalizer)
        color = active ? QColor(QStringLiteral("#e0e0e0")) : QColor(QStringLiteral("#9a9a9a"));
    painter.setBrush(color);
    painter.setPen(Qt::NoPen);

    if (kind == IconKind::Play) {
        QPolygonF triangle;
        triangle << QPointF(s * 0.28, s * 0.16)
                 << QPointF(s * 0.84, s * 0.50)
                 << QPointF(s * 0.28, s * 0.84);
        painter.drawPolygon(triangle);
    } else if (kind == IconKind::Pause) {
        painter.drawRect(QRectF(s * 0.24, s * 0.16, s * 0.20, s * 0.68));
        painter.drawRect(QRectF(s * 0.56, s * 0.16, s * 0.20, s * 0.68));
    } else if (kind == IconKind::Stop) {
        painter.drawRect(QRectF(s * 0.22, s * 0.22, s * 0.56, s * 0.56));
    } else if (kind == IconKind::Prev) {
        painter.drawRect(QRectF(s * 0.20, s * 0.22, s * 0.12, s * 0.56));
        QPolygonF triangle;
        triangle << QPointF(s * 0.84, s * 0.20)
                 << QPointF(s * 0.42, s * 0.50)
                 << QPointF(s * 0.84, s * 0.80);
        painter.drawPolygon(triangle);
    } else if (kind == IconKind::Next) {
        painter.drawRect(QRectF(s * 0.68, s * 0.22, s * 0.12, s * 0.56));
        QPolygonF triangle;
        triangle << QPointF(s * 0.16, s * 0.20)
                 << QPointF(s * 0.58, s * 0.50)
                 << QPointF(s * 0.16, s * 0.80);
        painter.drawPolygon(triangle);
    } else if (kind == IconKind::Shuffle) {
        const QPen pen(color, s * 0.085, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        const auto line = [&painter, s](qreal x1, qreal y1, qreal x2, qreal y2) {
            painter.drawLine(QPointF(s * x1, s * y1), QPointF(s * x2, s * y2));
        };
        line(0.14, 0.32, 0.36, 0.32);
        line(0.36, 0.32, 0.64, 0.68);
        line(0.64, 0.68, 0.84, 0.68);
        line(0.84, 0.68, 0.73, 0.57);
        line(0.84, 0.68, 0.73, 0.79);
        line(0.14, 0.68, 0.36, 0.68);
        line(0.36, 0.68, 0.64, 0.32);
        line(0.64, 0.32, 0.84, 0.32);
        line(0.84, 0.32, 0.73, 0.21);
        line(0.84, 0.32, 0.73, 0.43);
    } else if (kind == IconKind::Repeat) {
        const QPen pen(color, s * 0.085, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        const auto line = [&painter, s](qreal x1, qreal y1, qreal x2, qreal y2) {
            painter.drawLine(QPointF(s * x1, s * y1), QPointF(s * x2, s * y2));
        };
        line(0.24, 0.62, 0.24, 0.36);
        line(0.24, 0.36, 0.74, 0.36);
        line(0.74, 0.36, 0.62, 0.25);
        line(0.74, 0.36, 0.62, 0.47);
        line(0.76, 0.38, 0.76, 0.64);
        line(0.76, 0.64, 0.26, 0.64);
        line(0.26, 0.64, 0.38, 0.53);
        line(0.26, 0.64, 0.38, 0.75);
    } else if (kind == IconKind::Equalizer) {
        const qreal xs[3] = {0.22, 0.50, 0.78};
        const qreal notchYs[3] = {0.32, 0.60, 0.44};
        const qreal barWidth = s * 0.11;
        const qreal notchWidth = s * 0.26;
        const qreal notchHeight = s * 0.11;
        for (int i = 0; i < 3; ++i) {
            painter.drawRect(QRectF(s * xs[i] - barWidth / 2.0,
                                    s * 0.14,
                                    barWidth,
                                    s * 0.72));
        }
        for (int i = 0; i < 3; ++i) {
            painter.drawRect(QRectF(s * xs[i] - notchWidth / 2.0,
                                    s * notchYs[i] - notchHeight / 2.0,
                                    notchWidth,
                                    notchHeight));
        }
    } else {
        QPolygonF speaker;
        speaker << QPointF(s * 0.08, s * 0.37)
                << QPointF(s * 0.26, s * 0.37)
                << QPointF(s * 0.48, s * 0.17)
                << QPointF(s * 0.48, s * 0.83)
                << QPointF(s * 0.26, s * 0.63)
                << QPointF(s * 0.08, s * 0.63);
        painter.drawPolygon(speaker);

        if (kind == IconKind::Volume) {
            painter.setBrush(Qt::NoBrush);
            QPen wavePen(color, s * 0.075, Qt::SolidLine, Qt::RoundCap);
            painter.setPen(wavePen);
            const qreal cx = s * 0.46;
            const qreal cy = s * 0.50;
            const qreal r1 = s * 0.17;
            const qreal r2 = s * 0.30;
            painter.drawArc(QRectF(cx - r1, cy - r1, r1 * 2, r1 * 2), -50 * 16, 100 * 16);
            painter.drawArc(QRectF(cx - r2, cy - r2, r2 * 2, r2 * 2), -50 * 16, 100 * 16);
        } else {
            QPen xPen(color, s * 0.09, Qt::SolidLine, Qt::RoundCap);
            painter.setPen(xPen);
            const qreal x0 = s * 0.63;
            const qreal x1 = s * 0.92;
            const qreal y0 = s * 0.35;
            const qreal y1 = s * 0.65;
            painter.drawLine(QPointF(x0, y0), QPointF(x1, y1));
            painter.drawLine(QPointF(x1, y0), QPointF(x0, y1));
        }
    }

    painter.end();
    return QIcon(pixmap);
}

}

TransportBar::TransportBar(AudioPlayer *player, QWidget *parent)
    : QWidget(parent)
    , m_player(player)
{
    setObjectName(QStringLiteral("transportBar"));
    setAttribute(Qt::WA_StyledBackground, true);

    m_seekSlider = new QSlider(Qt::Horizontal, this);
    m_seekSlider->setObjectName(QStringLiteral("seekSlider"));
    m_seekSlider->setRange(0, 1000);
    m_seekSlider->setEnabled(false);
    m_seekSlider->setFixedHeight(14);

    m_eqButton = new QPushButton(this);
    m_eqButton->setFixedSize(28, 28);
    m_eqButton->setIconSize(QSize(16, 16));
    m_eqButton->setIcon(makeTransportIcon(IconKind::Equalizer, 16, false));
    m_eqButton->setToolTip(tr("Equalizer"));
    m_eqButton->setAccessibleName(tr("Equalizer"));

    m_shuffleButton = new QPushButton(this);
    m_shuffleButton->setCheckable(true);
    m_shuffleButton->setFixedSize(28, 28);
    m_shuffleButton->setIconSize(QSize(16, 16));
    m_shuffleButton->setIcon(makeTransportIcon(IconKind::Shuffle, 16, false));
    m_shuffleButton->setToolTip(tr("Shuffle"));
    m_shuffleButton->setAccessibleName(tr("Shuffle"));

    m_repeatButton = new QPushButton(this);
    m_repeatButton->setCheckable(true);
    m_repeatButton->setFixedSize(28, 28);
    m_repeatButton->setIconSize(QSize(16, 16));
    m_repeatButton->setIcon(makeTransportIcon(IconKind::Repeat, 16, false));
    m_repeatButton->setToolTip(tr("Repeat"));
    m_repeatButton->setAccessibleName(tr("Repeat"));

    m_prevButton = new QPushButton(this);
    m_prevButton->setFixedSize(30, 30);
    m_prevButton->setIconSize(QSize(16, 16));
    m_prevButton->setIcon(makeTransportIcon(IconKind::Prev, 16));
    m_prevButton->setToolTip(tr("Previous"));
    m_prevButton->setAccessibleName(tr("Previous"));

    m_playPauseButton = new QPushButton(this);
    m_playPauseButton->setCheckable(false);
    m_playPauseButton->setFixedSize(36, 36);
    m_playPauseButton->setIconSize(QSize(22, 22));
    m_playPauseButton->setIcon(makeTransportIcon(IconKind::Play, 22));

    m_nextButton = new QPushButton(this);
    m_nextButton->setFixedSize(30, 30);
    m_nextButton->setIconSize(QSize(16, 16));
    m_nextButton->setIcon(makeTransportIcon(IconKind::Next, 16));
    m_nextButton->setToolTip(tr("Next"));
    m_nextButton->setAccessibleName(tr("Next"));

    m_stopButton = new QPushButton(this);
    m_stopButton->setFixedSize(30, 30);
    m_stopButton->setIconSize(QSize(16, 16));
    m_stopButton->setIcon(makeTransportIcon(IconKind::Stop, 16));
    m_stopButton->setToolTip(tr("Stop"));
    m_stopButton->setAccessibleName(tr("Stop"));

    m_timeLabel = new QLabel(this);
    m_timeLabel->setText(QStringLiteral("0:00 / 0:00"));
    m_timeLabel->setMinimumWidth(96);

    m_muteButton = new QPushButton(this);
    m_muteButton->setCheckable(true);
    m_muteButton->setFixedSize(28, 28);
    m_muteButton->setIconSize(QSize(16, 16));
    m_muteButton->setIcon(makeTransportIcon(IconKind::Volume, 16));
    m_muteButton->setToolTip(tr("Mute"));
    m_muteButton->setAccessibleName(tr("Mute"));

    m_volumeSlider = new QSlider(Qt::Horizontal, this);
    m_volumeSlider->setObjectName(QStringLiteral("volumeSlider"));
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setFixedWidth(110);
    m_volumeSlider->setFixedHeight(20);

    auto *bottomRow = new QHBoxLayout;
    bottomRow->setContentsMargins(14, 2, 14, 2);
    bottomRow->setSpacing(6);
    bottomRow->addWidget(m_eqButton);
    bottomRow->addWidget(m_shuffleButton);
    bottomRow->addWidget(m_repeatButton);
    bottomRow->addWidget(m_timeLabel);
    bottomRow->addStretch();
    bottomRow->addWidget(m_prevButton);
    bottomRow->addWidget(m_playPauseButton);
    bottomRow->addWidget(m_nextButton);
    bottomRow->addWidget(m_stopButton);
    bottomRow->addStretch();
    bottomRow->addWidget(m_muteButton);
    bottomRow->addWidget(m_volumeSlider);

    auto *seekRow = new QHBoxLayout;
    seekRow->setContentsMargins(8, 0, 8, 0);
    seekRow->setSpacing(0);
    seekRow->addWidget(m_seekSlider);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 2, 0, 6);
    layout->setSpacing(4);
    layout->addLayout(seekRow);
    layout->addLayout(bottomRow);

    connect(m_eqButton, &QPushButton::clicked, this, [this]() {
        emit equalizerClicked();
    });
    connect(m_prevButton, &QPushButton::clicked, this, [this]() {
        emit previousClicked();
    });
    connect(m_nextButton, &QPushButton::clicked, this, [this]() {
        emit nextClicked();
    });
    connect(m_shuffleButton, &QPushButton::toggled, this, [this](bool checked) {
        m_shuffleButton->setIcon(makeTransportIcon(IconKind::Shuffle, 16, checked));
        emit shuffleToggled(checked);
    });
    connect(m_repeatButton, &QPushButton::toggled, this, [this](bool checked) {
        m_repeatButton->setIcon(makeTransportIcon(IconKind::Repeat, 16, checked));
        emit repeatToggled(checked);
    });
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
            m_muteButton->setIcon(makeTransportIcon(
                muted ? IconKind::Muted : IconKind::Volume, 16));
        });

        {
            const QSignalBlocker blocker(m_volumeSlider);
            m_volumeSlider->setValue(m_player->volume());
        }
        {
            const QSignalBlocker blocker(m_muteButton);
            m_muteButton->setChecked(m_player->isMuted());
            m_muteButton->setIcon(makeTransportIcon(
                m_player->isMuted() ? IconKind::Muted : IconKind::Volume, 16));
        }
        updatePlayPauseButton(m_player->state());
        m_duration = m_player->durationSeconds();
        m_position = m_player->positionSeconds();
        m_seekSlider->setEnabled(m_duration > 0.0);
        updateTimeLabel(m_position);
    }
}

void TransportBar::setShuffleChecked(bool enabled)
{
    const QSignalBlocker blocker(m_shuffleButton);
    m_shuffleButton->setChecked(enabled);
    m_shuffleButton->setIcon(makeTransportIcon(IconKind::Shuffle, 16, enabled));
}

void TransportBar::setRepeatChecked(bool enabled)
{
    const QSignalBlocker blocker(m_repeatButton);
    m_repeatButton->setChecked(enabled);
    m_repeatButton->setIcon(makeTransportIcon(IconKind::Repeat, 16, enabled));
}

void TransportBar::setEqualizerActive(bool active)
{
    m_eqButton->setIcon(makeTransportIcon(IconKind::Equalizer, 16, active));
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
    m_playPauseButton->setIcon(makeTransportIcon(
        playing ? IconKind::Pause : IconKind::Play, 22));
    m_playPauseButton->setText(QString());
    m_playPauseButton->setToolTip(playing ? tr("Pause") : tr("Play"));
    m_playPauseButton->setAccessibleName(playing ? tr("Pause") : tr("Play"));
}
