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
    void setTrack(const Track *track, const QString &fallbackLabel, const QString &artUrl);
    void setArtUrl(const QString &artUrl);
    void setPositionSeconds(double seconds);
    void notifySeeked(double seconds);
    void setVolume(int volume0to100);
    void setShuffle(bool enabled);
    void setRepeat(bool enabled);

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
    void repeatRequested(bool enabled);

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
    bool m_repeat = false;
    bool m_registered = false;
};
