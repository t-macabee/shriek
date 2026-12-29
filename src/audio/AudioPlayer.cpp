#include "audio/AudioPlayer.h"

#include <QByteArray>
#include <QFile>
#include <QMetaObject>
#include <QStringList>

#include <algorithm>
#include <cmath>

#include <mpv/client.h>

AudioPlayer::AudioPlayer(QObject *parent)
    : QObject(parent)
{
}

AudioPlayer::~AudioPlayer()
{
    if (m_mpv) {
        mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
        mpv_terminate_destroy(m_mpv);
        m_mpv = nullptr;
    }
}

bool AudioPlayer::initialize(int initialVolume)
{
    if (m_mpv)
        return true;

    m_volume = std::clamp(initialVolume, 0, 100);

    m_mpv = mpv_create();
    if (!m_mpv) {
        emit errorOccurred(QStringLiteral("Failed to create mpv handle."));
        return false;
    }

    const char *options[][2] = {
        {"vo", "null"},
        {"vid", "no"},
        {"audio-display", "no"},
        {"terminal", "no"},
        {"idle", "yes"},
        {"keep-open", "no"},
        {"gapless-audio", "yes"},
        {"config", "no"},
        {"load-scripts", "no"},
        {"input-default-bindings", "no"},
        {"input-vo-keyboard", "no"},
        {"audio-client-name", "Shriek"},
    };
    for (const auto &option : options)
        mpv_set_option_string(m_mpv, option[0], option[1]);

    const int status = mpv_initialize(m_mpv);
    if (status < 0) {
        emit errorOccurred(QString::fromUtf8(mpv_error_string(status)));
        mpv_destroy(m_mpv);
        m_mpv = nullptr;
        return false;
    }

    mpv_observe_property(m_mpv, 1, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 2, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 3, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 4, "idle-active", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 5, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 6, "mute", MPV_FORMAT_FLAG);

    mpv_set_wakeup_callback(
        m_mpv,
        [](void *ctx) {
            auto *self = static_cast<AudioPlayer *>(ctx);
            QMetaObject::invokeMethod(self, &AudioPlayer::drainEvents, Qt::QueuedConnection);
        },
        this);

    setVolume(m_volume);
    return true;
}

QString AudioPlayer::libmpvVersion() const
{
    if (m_mpv) {
        char *version = mpv_get_property_string(m_mpv, "mpv-version");
        if (version) {
            QString text = QString::fromUtf8(version);
            mpv_free(version);
            if (text.startsWith(QStringLiteral("mpv ")))
                text.remove(0, 4);
            return text;
        }
    }

    const unsigned long api = mpv_client_api_version();
    return QStringLiteral("client API %1.%2").arg(api >> 16).arg(api & 0xFFFF);
}

void AudioPlayer::drainEvents()
{
    while (m_mpv) {
        mpv_event *event = mpv_wait_event(m_mpv, 0.0);
        if (!event || event->event_id == MPV_EVENT_NONE)
            break;
        handleEvent(event);
    }
}

void AudioPlayer::handleEvent(const mpv_event *event)
{
    if (!event)
        return;

    switch (event->event_id) {
    case MPV_EVENT_PROPERTY_CHANGE: {
        const auto *prop = static_cast<const mpv_event_property *>(event->data);
        if (!prop)
            return;
        if (!prop->data) {
            if (prop->format == MPV_FORMAT_NONE) {
                if (event->reply_userdata == 1) {
                    m_position = 0.0;
                    emit positionChanged(m_position);
                } else if (event->reply_userdata == 2) {
                    m_duration = 0.0;
                    emit durationChanged(m_duration);
                }
            }
            return;
        }
        switch (event->reply_userdata) {
        case 1:
            if (prop->format == MPV_FORMAT_DOUBLE) {
                m_position = std::max(*static_cast<const double *>(prop->data), 0.0);
                emit positionChanged(m_position);
            }
            break;
        case 2:
            if (prop->format == MPV_FORMAT_DOUBLE) {
                m_duration = std::max(*static_cast<const double *>(prop->data), 0.0);
                emit durationChanged(m_duration);
            }
            break;
        case 3:
            if (prop->format == MPV_FORMAT_FLAG) {
                m_paused = (*static_cast<const int *>(prop->data) != 0);
                updateState();
            }
            break;
        case 4:
            if (prop->format == MPV_FORMAT_FLAG) {
                m_idleActive = (*static_cast<const int *>(prop->data) != 0);
                updateState();
            }
            break;
        case 5:
            if (prop->format == MPV_FORMAT_DOUBLE) {
                const double raw = *static_cast<const double *>(prop->data);
                const int value = std::clamp(static_cast<int>(std::lround(raw)), 0, 100);
                if (value != m_volume) {
                    m_volume = value;
                    emit volumeChanged(m_volume);
                }
            }
            break;
        case 6:
            if (prop->format == MPV_FORMAT_FLAG) {
                const bool muted = (*static_cast<const int *>(prop->data) != 0);
                if (muted != m_muted) {
                    m_muted = muted;
                    emit mutedChanged(m_muted);
                }
            }
            break;
        default:
            break;
        }
        break;
    }
    case MPV_EVENT_END_FILE: {
        const auto *end = static_cast<const mpv_event_end_file *>(event->data);
        if (!end)
            break;
        if (end->reason == MPV_END_FILE_REASON_EOF) {
            if (!m_queuedNextFile.isEmpty()) {
                m_currentFile = m_queuedNextFile;
                m_queuedNextFile.clear();
                emit trackAdvancedGaplessly(m_currentFile);
            } else {
                emit trackEnded();
            }
        } else if (end->reason == MPV_END_FILE_REASON_ERROR) {
            m_queuedNextFile.clear();
            emit errorOccurred(QString::fromUtf8(mpv_error_string(end->error)));
        }
        break;
    }
    default:
        break;
    }
}

void AudioPlayer::updateState()
{
    PlaybackState next = PlaybackState::Playing;
    if (m_idleActive)
        next = PlaybackState::Stopped;
    else if (m_paused)
        next = PlaybackState::Paused;

    if (next != m_state) {
        m_state = next;
        emit stateChanged(m_state);
    }
}

void AudioPlayer::sendCommandAsync(const char *const *args)
{
    if (!m_mpv)
        return;
    const int status = mpv_command_async(m_mpv, 0, const_cast<const char **>(args));
    if (status < 0)
        emit errorOccurred(QString::fromUtf8(mpv_error_string(status)));
}

void AudioPlayer::loadFile(const QString &filePath)
{
    if (!m_mpv || filePath.isEmpty())
        return;

    m_currentFile = filePath;
    m_queuedNextFile.clear();

    int pauseFlag = 0;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &pauseFlag);

    const QByteArray pathBytes = QFile::encodeName(filePath);
    const char *args[] = {"loadfile", pathBytes.constData(), "replace", nullptr};
    sendCommandAsync(args);
}

void AudioPlayer::play()
{
    if (!m_mpv)
        return;

    if (m_state == PlaybackState::Stopped && !m_currentFile.isEmpty()) {
        loadFile(m_currentFile);
        emit trackReplayed(m_currentFile);
        return;
    }

    int pauseFlag = 0;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &pauseFlag);
}

void AudioPlayer::pause()
{
    if (!m_mpv)
        return;

    int pauseFlag = 1;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &pauseFlag);
}

void AudioPlayer::togglePlayPause()
{
    if (m_state == PlaybackState::Playing)
        pause();
    else
        play();
}

void AudioPlayer::stop()
{
    if (!m_mpv)
        return;

    m_queuedNextFile.clear();
    const char *args[] = {"stop", nullptr};
    sendCommandAsync(args);
}

void AudioPlayer::setNextFile(const QString &filePath)
{
    if (!m_mpv)
        return;
    if (filePath == m_queuedNextFile)
        return;

    if (!m_queuedNextFile.isEmpty()) {
        m_queuedNextFile.clear();
        const char *rmArgs[] = {"playlist-remove", "1", nullptr};
        mpv_command_async(m_mpv, 0, const_cast<const char **>(rmArgs));
    }

    if (filePath.isEmpty())
        return;

    m_queuedNextFile = filePath;
    const QByteArray pathBytes = QFile::encodeName(filePath);
    const char *args[] = {"loadfile", pathBytes.constData(), "append", nullptr};
    sendCommandAsync(args);
}

void AudioPlayer::seekSeconds(double seconds)
{
    if (!m_mpv || m_state == PlaybackState::Stopped)
        return;

    seconds = std::max(seconds, 0.0);
    if (m_duration > 0.0)
        seconds = std::min(seconds, m_duration);

    const QByteArray posBytes = QByteArray::number(seconds, 'f', 3);
    const char *args[] = {"seek", posBytes.constData(), "absolute", nullptr};
    sendCommandAsync(args);
    emit seeked(seconds);
}

void AudioPlayer::setVolume(int volume)
{
    if (!m_mpv)
        return;

    double v = std::clamp(volume, 0, 100);
    mpv_set_property_async(m_mpv, 0, "volume", MPV_FORMAT_DOUBLE, &v);
}

void AudioPlayer::setMuted(bool muted)
{
    if (!m_mpv)
        return;

    int flag = muted ? 1 : 0;
    mpv_set_property_async(m_mpv, 0, "mute", MPV_FORMAT_FLAG, &flag);
}

void AudioPlayer::setEqualizer(bool enabled, double preampDb, const std::array<double, 10> &gainsDb)
{
    if (!m_mpv)
        return;

    static constexpr std::array<double, 10> kFrequencies = {
        31.5, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000
    };

    QString filterSpec;
    if (enabled) {
        QStringList parts;
        const double preamp = std::clamp(preampDb, -12.0, 12.0);
        if (std::abs(preamp) >= 0.05) {
            parts.append(QStringLiteral("volume=volume=%1dB")
                             .arg(QString::number(preamp, 'f', 1)));
        }
        for (int i = 0; i < 10; ++i) {
            const double gain = std::clamp(gainsDb[static_cast<size_t>(i)], -12.0, 12.0);
            if (std::abs(gain) < 0.05)
                continue;
            parts.append(QStringLiteral("equalizer=f=%1:width_type=o:w=1:g=%2")
                             .arg(QString::number(kFrequencies[static_cast<size_t>(i)]))
                             .arg(QString::number(gain, 'f', 1)));
        }
        if (!parts.isEmpty())
            filterSpec = QStringLiteral("lavfi=[%1]").arg(parts.join(QLatin1Char(',')));
    }

    const QByteArray utf8 = filterSpec.toUtf8();
    const char *cstr = utf8.constData();
    const int status = mpv_set_property_async(m_mpv, 0, "af", MPV_FORMAT_STRING, &cstr);
    if (status < 0)
        emit errorOccurred(QString::fromUtf8(mpv_error_string(status)));
}
