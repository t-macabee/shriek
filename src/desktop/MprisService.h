#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

#include "audio/AudioPlayer.h"
#include "library/Track.h"

class MprisPlayerAdaptor;
class MprisRootAdaptor;

class MprisService final : public QObject
{
    Q_OBJECT

public:
    explicit MprisService(QObject *parent = nullptr);
    ~MprisService() override;

    bool registerOnSessionBus();

    void setPlaybackState(AudioPlayer::PlaybackState state);
    void setTrack(const Track *track, const QString &fallbackLabel, const QString &artUrl,
                  const QString &fallbackPath = QString(), int fallbackDurationSec = 0);
    void setArtUrl(const QString &artUrl);
    void setPositionSeconds(double seconds);
    void notifySeeked(double seconds);
    void setVolume(int volume0to100);
    void setShuffle(bool enabled);
    void setLoopStatus(const QString &status);
    void setCapabilities(bool canGoNext, bool canGoPrevious, bool canPlay,
                         bool canPause, bool canSeek);

signals:
    void raiseRequested();
    void quitRequested();
    void playRequested();
    void pauseRequested();
    void playPauseRequested();
    void stopRequested();
    void nextRequested();
    void previousRequested();
    void seekRequested(double offsetSeconds);
    void setPositionRequested(double absoluteSeconds);
    void volumeRequested(int volume0to100);
    void shuffleRequested(bool enabled);
    void loopStatusRequested(const QString &status);
    void openUriRequested(const QString &uri);

private:
    friend class MprisRootAdaptor;
    friend class MprisPlayerAdaptor;

    void emitPropertiesChanged(const QString &interfaceName, const QVariantMap &changed);

    MprisPlayerAdaptor *m_playerAdaptor = nullptr;
    QString m_playbackStatus = QStringLiteral("Stopped");
    QVariantMap m_metadata;
    qlonglong m_positionUs = 0;
    double m_volume = 0.8;
    bool m_shuffle = false;
    QString m_loopStatus = QStringLiteral("None");
    bool m_canGoNext = false;
    bool m_canGoPrevious = false;
    bool m_canPlay = false;
    bool m_canPause = false;
    bool m_canSeek = false;
    bool m_registered = false;
};
