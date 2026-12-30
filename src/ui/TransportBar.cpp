#include "ui/TransportBar.h"
#include "library/Track.h"

#include <QEnterEvent>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QPolygonF>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

class ElidedLabel final : public QLabel
{
public:
    using QLabel::QLabel;

    QSize minimumSizeHint() const override
    {
        return QSize(0, QLabel::minimumSizeHint().height());
    }

    QSize sizeHint() const override
    {
        return QSize(0, QLabel::sizeHint().height());
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        const QRect rect = contentsRect();
        if (rect.width() <= 0 || text().isEmpty())
            return;
        const QFontMetrics fm(font());
        const QString elided = fm.elidedText(text(), Qt::ElideRight, rect.width());
        style()->drawItemText(&painter, rect, alignment(), palette(), isEnabled(),
                              elided, foregroundRole());
    }
};

class JumpSlider final : public QSlider
{
public:
    explicit JumpSlider(Qt::Orientation orientation, QWidget *parent = nullptr)
        : QSlider(orientation, parent)
    {
        setCursor(Qt::PointingHandCursor);
    }

protected:
    void enterEvent(QEnterEvent *event) override
    {
        setProperty("hovered", true);
        style()->unpolish(this);
        style()->polish(this);
        QSlider::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        setProperty("hovered", false);
        style()->unpolish(this);
        style()->polish(this);
        QSlider::leaveEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            setSliderDown(true);
            const int target = valueForX(event->position().x());
            setValue(target);
            emit sliderMoved(target);
            event->accept();
            return;
        }
        QSlider::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (isSliderDown()) {
            const int target = valueForX(event->position().x());
            setValue(target);
            emit sliderMoved(target);
            event->accept();
            return;
        }
        QSlider::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && isSliderDown()) {
            setSliderDown(false);
            event->accept();
            return;
        }
        QSlider::mouseReleaseEvent(event);
    }

private:
    int valueForX(qreal x) const
    {
        constexpr qreal kHandleRadius = 7.0;
        const qreal usable = std::max(1.0, width() - 2.0 * kHandleRadius);
        const qreal t = std::clamp((x - kHandleRadius) / usable, 0.0, 1.0);
        const int raw = static_cast<int>(std::lround(minimum() + t * (maximum() - minimum())));
        return std::clamp(raw, minimum(), maximum());
    }
};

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

QIcon makeTransportIcon(IconKind kind, int logicalSize, bool active = true,
                        bool repeatOne = false)
{
    const int scale = 2;
    QPixmap pixmap(logicalSize * scale, logicalSize * scale);
    pixmap.setDevicePixelRatio(scale);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const qreal s = logicalSize;
    QColor color(QStringLiteral("#c8ceda"));
    if (kind == IconKind::Play || kind == IconKind::Pause)
        color = QColor(QStringLiteral("#0d0f12"));
    else if (kind == IconKind::Shuffle || kind == IconKind::Repeat || kind == IconKind::Equalizer)
        color = active ? QColor(QStringLiteral("#e06c4e")) : QColor(QStringLiteral("#6a7283"));
    painter.setBrush(color);
    painter.setPen(Qt::NoPen);

    if (kind == IconKind::Play) {
        QPolygonF triangle;
        triangle << QPointF(s * 0.34, s * 0.18)
                 << QPointF(s * 0.84, s * 0.50)
                 << QPointF(s * 0.34, s * 0.82);
        painter.drawPolygon(triangle);
    } else if (kind == IconKind::Pause) {
        painter.drawRoundedRect(QRectF(s * 0.25, s * 0.18, s * 0.18, s * 0.64), s * 0.05, s * 0.05);
        painter.drawRoundedRect(QRectF(s * 0.57, s * 0.18, s * 0.18, s * 0.64), s * 0.05, s * 0.05);
    } else if (kind == IconKind::Stop) {
        painter.drawRoundedRect(QRectF(s * 0.24, s * 0.24, s * 0.52, s * 0.52), s * 0.08, s * 0.08);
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

    if (kind == IconKind::Repeat && repeatOne) {
        const QRectF badgeRect(s * 0.57, s * 0.57, s * 0.40, s * 0.40);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawRoundedRect(badgeRect, s * 0.12, s * 0.12);

        QFont badgeFont = painter.font();
        badgeFont.setPixelSize(std::max(6, qRound(s * 0.30)));
        badgeFont.setBold(true);
        painter.setFont(badgeFont);
        painter.setPen(QColor(QStringLiteral("#0d0f12")));
        painter.drawText(badgeRect, Qt::AlignCenter, QStringLiteral("1"));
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

    m_seekSlider = new JumpSlider(Qt::Horizontal, this);
    m_seekSlider->setObjectName(QStringLiteral("seekSlider"));
    m_seekSlider->setRange(0, 1000);
    m_seekSlider->setEnabled(false);
    m_seekSlider->setFixedHeight(18);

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
    updateRepeatButton();

    m_prevButton = new QPushButton(this);
    m_prevButton->setFixedSize(30, 30);
    m_prevButton->setIconSize(QSize(16, 16));
    m_prevButton->setIcon(makeTransportIcon(IconKind::Prev, 16));
    m_prevButton->setToolTip(tr("Previous"));
    m_prevButton->setAccessibleName(tr("Previous"));

    m_playPauseButton = new QPushButton(this);
    m_playPauseButton->setObjectName(QStringLiteral("playPauseButton"));
    m_playPauseButton->setCheckable(false);
    m_playPauseButton->setFixedSize(40, 40);
    m_playPauseButton->setIconSize(QSize(20, 20));
    m_playPauseButton->setIcon(makeTransportIcon(IconKind::Play, 20));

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
    m_timeLabel->setObjectName(QStringLiteral("timeLabel"));
    m_timeLabel->setText(QStringLiteral("0:00 / 0:00"));
    m_timeLabel->setMinimumWidth(124);

    m_nowPlayingLabel = new ElidedLabel(this);
    m_nowPlayingLabel->setObjectName(QStringLiteral("nowPlayingLabel"));
    m_nowPlayingLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_nowPlayingLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    m_muteButton = new QPushButton(this);
    m_muteButton->setCheckable(true);
    m_muteButton->setFixedSize(28, 28);
    m_muteButton->setIconSize(QSize(16, 16));
    m_muteButton->setIcon(makeTransportIcon(IconKind::Volume, 16));
    m_muteButton->setToolTip(tr("Mute"));
    m_muteButton->setAccessibleName(tr("Mute"));

    m_volumeSlider = new JumpSlider(Qt::Horizontal, this);
    m_volumeSlider->setObjectName(QStringLiteral("volumeSlider"));
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setFixedWidth(110);
    m_volumeSlider->setFixedHeight(20);

    auto *leftContainer = new QWidget(this);
    leftContainer->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto *leftLayout = new QHBoxLayout(leftContainer);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(8);
    leftLayout->addWidget(m_eqButton);
    leftLayout->addWidget(m_shuffleButton);
    leftLayout->addWidget(m_repeatButton);
    leftLayout->addWidget(m_timeLabel);
    leftLayout->addWidget(m_nowPlayingLabel, 1);

    auto *centerContainer = new QWidget(this);
    centerContainer->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    auto *centerLayout = new QHBoxLayout(centerContainer);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(8);
    // Balance Stop (30px) + spacing (8px) on the right so Play sits dead center.
    centerLayout->addSpacing(38);
    centerLayout->addWidget(m_prevButton);
    centerLayout->addWidget(m_playPauseButton);
    centerLayout->addWidget(m_nextButton);
    centerLayout->addWidget(m_stopButton);

    auto *rightContainer = new QWidget(this);
    rightContainer->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto *rightLayout = new QHBoxLayout(rightContainer);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(8);
    rightLayout->addStretch(1);
    rightLayout->addWidget(m_muteButton);
    rightLayout->addWidget(m_volumeSlider);

    auto *bottomRow = new QHBoxLayout;
    bottomRow->setContentsMargins(18, 4, 18, 8);
    bottomRow->setSpacing(8);
    bottomRow->addWidget(leftContainer, 1);
    bottomRow->addWidget(centerContainer, 0);
    bottomRow->addWidget(rightContainer, 1);

    auto *seekRow = new QHBoxLayout;
    seekRow->setContentsMargins(10, 0, 10, 0);
    seekRow->setSpacing(0);
    seekRow->addWidget(m_seekSlider);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 4, 0, 6);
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
    connect(m_repeatButton, &QPushButton::clicked, this, [this]() {
        PlaybackQueue::RepeatMode nextMode = PlaybackQueue::RepeatMode::Off;
        switch (m_repeatMode) {
        case PlaybackQueue::RepeatMode::Off:
            nextMode = PlaybackQueue::RepeatMode::All;
            break;
        case PlaybackQueue::RepeatMode::All:
            nextMode = PlaybackQueue::RepeatMode::One;
            break;
        case PlaybackQueue::RepeatMode::One:
            nextMode = PlaybackQueue::RepeatMode::Off;
            break;
        }
        setRepeatMode(nextMode);
        emit repeatModeChanged(nextMode);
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
    connect(m_seekSlider, &QSlider::actionTriggered, this, [this](int) {
        if (m_userSeeking || m_duration <= 0.0)
            return;
        const double target = (m_seekSlider->sliderPosition() / 1000.0) * m_duration;
        updateTimeLabel(target);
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

void TransportBar::setRepeatMode(PlaybackQueue::RepeatMode mode)
{
    m_repeatMode = mode;
    updateRepeatButton();
}

void TransportBar::updateRepeatButton()
{
    const bool active = m_repeatMode != PlaybackQueue::RepeatMode::Off;
    const bool repeatOne = m_repeatMode == PlaybackQueue::RepeatMode::One;
    m_repeatButton->setChecked(active);
    m_repeatButton->setIcon(makeTransportIcon(IconKind::Repeat, 16, active, repeatOne));

    QString modeLabel;
    switch (m_repeatMode) {
    case PlaybackQueue::RepeatMode::Off:
        modeLabel = tr("Off");
        break;
    case PlaybackQueue::RepeatMode::All:
        modeLabel = tr("All");
        break;
    case PlaybackQueue::RepeatMode::One:
        modeLabel = tr("One");
        break;
    }
    m_repeatButton->setToolTip(tr("Repeat: %1").arg(modeLabel));
    m_repeatButton->setAccessibleName(m_repeatButton->toolTip());
}

void TransportBar::setEqualizerActive(bool active)
{
    m_eqButton->setIcon(makeTransportIcon(IconKind::Equalizer, 16, active));
}

void TransportBar::setNowPlayingText(const QString &text)
{
    const QString trimmed = text.trimmed();
    m_nowPlayingLabel->setText(trimmed);
    m_nowPlayingLabel->setToolTip(trimmed);
}

QString TransportBar::formatTime(double seconds) const
{
    if (!std::isfinite(seconds) || seconds < 0.0)
        seconds = 0.0;
    return formatDuration(static_cast<qint64>(seconds), m_duration >= 3600.0);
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
        playing ? IconKind::Pause : IconKind::Play, 20));
    m_playPauseButton->setText(QString());
    m_playPauseButton->setToolTip(playing ? tr("Pause") : tr("Play"));
    m_playPauseButton->setAccessibleName(playing ? tr("Pause") : tr("Play"));
}
