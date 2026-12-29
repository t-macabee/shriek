#pragma once

#include <QObject>
#include <QString>

#include <array>

struct mpv_handle;
struct mpv_event;
struct mpv_node;

class AudioPlayer final : public QObject
{
    Q_OBJECT

public:
    enum class PlaybackState {
        Stopped,
        Playing,
        Paused
    };
    Q_ENUM(PlaybackState)

    explicit AudioPlayer(QObject *parent = nullptr);
    ~AudioPlayer() override;

    AudioPlayer(const AudioPlayer &) = delete;
    AudioPlayer &operator=(const AudioPlayer &) = delete;
    AudioPlayer(AudioPlayer &&) = delete;
    AudioPlayer &operator=(AudioPlayer &&) = delete;

    bool initialize(int initialVolume = 80);

    PlaybackState state() const { return m_state; }
    QString currentFile() const { return m_currentFile; }
    double positionSeconds() const { return m_position; }
    double durationSeconds() const { return m_duration; }
    int volume() const { return m_volume; }
    bool isMuted() const { return m_muted; }
    QString libmpvVersion() const;

public slots:
    void loadFile(const QString &filePath);
    void play();
    void pause();
    void togglePlayPause();
    void stop();
    void clearCurrentFile();
    void seekSeconds(double seconds);
    void setVolume(int volume);
    void setMuted(bool muted);
    void setEqualizer(bool enabled, double preampDb, const std::array<double, 10> &gainsDb);
    void setNextFile(const QString &filePath);

signals:
    void stateChanged(AudioPlayer::PlaybackState state);
    void positionChanged(double seconds);
    void durationChanged(double seconds);
    void volumeChanged(int volume);
    void mutedChanged(bool muted);
    void trackEnded();
    void trackAdvancedGaplessly(const QString &filePath);
    void trackReplayed(const QString &filePath);
    void seeked(double seconds);
    void errorOccurred(const QString &message);

private:
    void drainEvents();
    void handleEvent(const mpv_event *event);
    void updatePlaylistState(const mpv_node *playlist);
    void updateState();
    void sendCommandAsync(const char *const *args);
    void removeQueuedEntry(qint64 entryId, const QString &filePath);

    mpv_handle *m_mpv = nullptr;
    PlaybackState m_state = PlaybackState::Stopped;
    QString m_currentFile;
    QString m_queuedNextFile;
    qint64 m_currentEntryId = 0;
    qint64 m_queuedEntryId = 0;
    int m_queuedEntryIndex = -1;
    double m_position = 0.0;
    double m_duration = 0.0;
    int m_volume = 80;
    bool m_muted = false;
    bool m_paused = false;
    bool m_idleActive = true;
};
