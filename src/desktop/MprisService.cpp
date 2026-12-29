#include "desktop/MprisService.h"

#include <QCryptographicHash>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QStringList>
#include <QUrl>

#include <algorithm>
#include <cmath>

namespace {

const QString kServiceName = QStringLiteral("org.mpris.MediaPlayer2.shriek");
const QString kObjectPath = QStringLiteral("/org/mpris/MediaPlayer2");
const QString kPlayerInterface = QStringLiteral("org.mpris.MediaPlayer2.Player");

QString noTrackId()
{
    return QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack");
}

QString externalTrackId(const QString &pathOrLabel)
{
    const QByteArray hash = QCryptographicHash::hash(pathOrLabel.toUtf8(), QCryptographicHash::Sha1);
    return QStringLiteral("/org/shriek/track/ext_%1").arg(QString::fromLatin1(hash.toHex()));
}

}

class MprisRootAdaptor final : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")

    Q_PROPERTY(bool CanQuit READ canQuit)
    Q_PROPERTY(bool CanRaise READ canRaise)
    Q_PROPERTY(bool HasTrackList READ hasTrackList)
    Q_PROPERTY(QString Identity READ identity)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ supportedUriSchemes)
    Q_PROPERTY(QStringList SupportedMimeTypes READ supportedMimeTypes)

public:
    explicit MprisRootAdaptor(MprisService *service)
        : QDBusAbstractAdaptor(service)
        , m_service(service)
    {
    }

    bool canQuit() const { return true; }
    bool canRaise() const { return true; }
    bool hasTrackList() const { return false; }
    QString identity() const { return QStringLiteral("Shriek"); }
    QString desktopEntry() const { return QStringLiteral("io.github.t_macabee.Shriek"); }

    QStringList supportedUriSchemes() const
    {
        return {QStringLiteral("file")};
    }

    QStringList supportedMimeTypes() const
    {
        return {
            QStringLiteral("audio/mpeg"),
            QStringLiteral("audio/flac"),
            QStringLiteral("audio/ogg"),
            QStringLiteral("audio/opus"),
            QStringLiteral("audio/x-opus+ogg"),
            QStringLiteral("audio/mp4"),
            QStringLiteral("audio/x-m4b"),
            QStringLiteral("audio/x-m4r"),
            QStringLiteral("audio/aac"),
            QStringLiteral("audio/wav"),
            QStringLiteral("audio/x-wav"),
            QStringLiteral("audio/vnd.wave"),
            QStringLiteral("audio/x-aiff"),
            QStringLiteral("audio/x-wavpack"),
            QStringLiteral("audio/x-ape"),
            QStringLiteral("audio/x-musepack"),
            QStringLiteral("audio/x-tta"),
            QStringLiteral("audio/x-ms-wma"),
            QStringLiteral("application/vnd.ms-asf"),
            QStringLiteral("audio/x-speex"),
            QStringLiteral("audio/x-speex+ogg")
        };
    }

public slots:
    void Raise()
    {
        emit m_service->raiseRequested();
    }

    void Quit()
    {
        emit m_service->quitRequested();
    }

private:
    MprisService *m_service = nullptr;
};

class MprisPlayerAdaptor final : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")

    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(QString LoopStatus READ loopStatus WRITE setLoopStatus)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(bool Shuffle READ shuffle WRITE setShuffle)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ minimumRate)
    Q_PROPERTY(double MaximumRate READ maximumRate)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious)
    Q_PROPERTY(bool CanPlay READ canPlay)
    Q_PROPERTY(bool CanPause READ canPause)
    Q_PROPERTY(bool CanSeek READ canSeek)
    Q_PROPERTY(bool CanControl READ canControl)

public:
    explicit MprisPlayerAdaptor(MprisService *service)
        : QDBusAbstractAdaptor(service)
        , m_service(service)
    {
    }

    QString playbackStatus() const { return m_service->m_playbackStatus; }

    QString loopStatus() const { return m_service->m_loopStatus; }

    void setLoopStatus(const QString &value)
    {
        if (value == QStringLiteral("None")
            || value == QStringLiteral("Track")
            || value == QStringLiteral("Playlist")) {
            emit m_service->loopStatusRequested(value);
        }
    }

    double rate() const { return 1.0; }
    void setRate(double) {}

    bool shuffle() const { return m_service->m_shuffle; }

    void setShuffle(bool value)
    {
        emit m_service->shuffleRequested(value);
    }

    QVariantMap metadata() const { return m_service->m_metadata; }
    double volume() const { return m_service->m_volume; }

    void setVolume(double value)
    {
        const double clamped = std::clamp(value, 0.0, 1.0);
        emit m_service->volumeRequested(qRound(clamped * 100.0));
    }

    qlonglong position() const { return m_service->m_positionUs; }
    double minimumRate() const { return 1.0; }
    double maximumRate() const { return 1.0; }
    bool canGoNext() const { return m_service->m_canGoNext; }
    bool canGoPrevious() const { return m_service->m_canGoPrevious; }
    bool canPlay() const { return m_service->m_canPlay; }
    bool canPause() const { return m_service->m_canPause; }
    bool canSeek() const { return m_service->m_canSeek; }
    bool canControl() const { return true; }

public slots:
    void Next()
    {
        emit m_service->nextRequested();
    }

    void Previous()
    {
        emit m_service->previousRequested();
    }

    void Pause()
    {
        emit m_service->pauseRequested();
    }

    void PlayPause()
    {
        emit m_service->playPauseRequested();
    }

    void Stop()
    {
        emit m_service->stopRequested();
    }

    void Play()
    {
        emit m_service->playRequested();
    }

    void Seek(qlonglong offsetUs)
    {
        emit m_service->seekRequested(offsetUs / 1'000'000.0);
    }

    void SetPosition(const QDBusObjectPath &trackId, qlonglong positionUs)
    {
        const QString currentTrackId = m_service->m_metadata
            .value(QStringLiteral("mpris:trackid"))
            .value<QDBusObjectPath>()
            .path();
        if (currentTrackId.isEmpty() || currentTrackId == noTrackId()
            || trackId.path() != currentTrackId) {
            return;
        }
        emit m_service->setPositionRequested(std::max<qlonglong>(0, positionUs) / 1'000'000.0);
    }

    void OpenUri(const QString &uri)
    {
        emit m_service->openUriRequested(uri);
    }

signals:
    void Seeked(qlonglong positionUs);

private:
    MprisService *m_service = nullptr;
};

MprisService::MprisService(QObject *parent)
    : QObject(parent)
{
    new MprisRootAdaptor(this);
    m_playerAdaptor = new MprisPlayerAdaptor(this);
    m_metadata.insert(QStringLiteral("mpris:trackid"),
                      QVariant::fromValue(QDBusObjectPath(noTrackId())));
}

MprisService::~MprisService()
{
    if (!m_registered)
        return;
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.unregisterObject(kObjectPath);
    bus.unregisterService(kServiceName);
    m_registered = false;
}

bool MprisService::registerOnSessionBus()
{
    if (m_registered)
        return true;

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qWarning("MPRIS: session bus is not connected");
        return false;
    }

    if (!bus.registerService(kServiceName)) {
        qWarning("MPRIS: failed to register service %s", qPrintable(kServiceName));
        return false;
    }

    if (!bus.registerObject(kObjectPath, this)) {
        qWarning("MPRIS: failed to register object %s", qPrintable(kObjectPath));
        bus.unregisterService(kServiceName);
        return false;
    }

    m_registered = true;
    return true;
}

void MprisService::setPlaybackState(AudioPlayer::PlaybackState state)
{
    QString status = QStringLiteral("Stopped");
    if (state == AudioPlayer::PlaybackState::Playing)
        status = QStringLiteral("Playing");
    else if (state == AudioPlayer::PlaybackState::Paused)
        status = QStringLiteral("Paused");

    if (status == m_playbackStatus)
        return;
    m_playbackStatus = status;
    emitPropertiesChanged(kPlayerInterface,
                          {{QStringLiteral("PlaybackStatus"), m_playbackStatus}});
}

void MprisService::setTrack(const Track *track, const QString &fallbackLabel, const QString &artUrl,
                            const QString &fallbackPath, int fallbackDurationSec)
{
    QVariantMap metadata;
    const QString path = track ? track->path : fallbackPath;
    const bool hasTrack = track || !fallbackPath.isEmpty() || !fallbackLabel.isEmpty();
    if (!hasTrack) {
        metadata.insert(QStringLiteral("mpris:trackid"),
                        QVariant::fromValue(QDBusObjectPath(noTrackId())));
    } else {
        QString trackId;
        if (track && track->id > 0)
            trackId = QStringLiteral("/org/shriek/track/%1").arg(track->id);
        else if (!path.isEmpty())
            trackId = externalTrackId(path);
        else
            trackId = externalTrackId(fallbackLabel);
        metadata.insert(QStringLiteral("mpris:trackid"),
                        QVariant::fromValue(QDBusObjectPath(trackId)));

        const int durationSec = track ? track->durationSec : fallbackDurationSec;
        if (track && track->id > 0) {
            metadata.insert(QStringLiteral("mpris:length"),
                            static_cast<qlonglong>(std::max(0, durationSec)) * 1'000'000LL);
        } else if (durationSec > 0) {
            metadata.insert(QStringLiteral("mpris:length"),
                            static_cast<qlonglong>(durationSec) * 1'000'000LL);
        }

        QString title = fallbackLabel;
        if (track) {
            if (!track->title.isEmpty())
                title = track->title;
            else if (!track->fileName.isEmpty())
                title = track->fileName;
        }
        if (!title.isEmpty())
            metadata.insert(QStringLiteral("xesam:title"), title);

        if (track) {
            const QString artist = !track->artist.isEmpty() ? track->artist : track->albumArtist;
            if (!artist.isEmpty())
                metadata.insert(QStringLiteral("xesam:artist"), QStringList{artist});
            if (!track->album.isEmpty())
                metadata.insert(QStringLiteral("xesam:album"), track->album);
        }
        if (!path.isEmpty())
            metadata.insert(QStringLiteral("xesam:url"), QUrl::fromLocalFile(path).toString());
        if (!artUrl.isEmpty())
            metadata.insert(QStringLiteral("mpris:artUrl"), artUrl);
    }

    m_metadata = metadata;
    emitPropertiesChanged(kPlayerInterface,
                          {{QStringLiteral("Metadata"), m_metadata}});
}

void MprisService::setArtUrl(const QString &artUrl)
{
    if (m_metadata.value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>().path() == noTrackId())
        return;
    if (m_metadata.value(QStringLiteral("mpris:artUrl")).toString() == artUrl)
        return;
    if (artUrl.isEmpty())
        m_metadata.remove(QStringLiteral("mpris:artUrl"));
    else
        m_metadata.insert(QStringLiteral("mpris:artUrl"), artUrl);
    emitPropertiesChanged(kPlayerInterface,
                          {{QStringLiteral("Metadata"), m_metadata}});
}

void MprisService::setPositionSeconds(double seconds)
{
    if (!std::isfinite(seconds) || seconds < 0.0)
        seconds = 0.0;
    m_positionUs = static_cast<qlonglong>(seconds * 1'000'000.0);
}

void MprisService::notifySeeked(double seconds)
{
    setPositionSeconds(seconds);
    if (m_playerAdaptor)
        emit m_playerAdaptor->Seeked(m_positionUs);
}

void MprisService::setVolume(int volume0to100)
{
    const double vol = std::clamp(volume0to100, 0, 100) / 100.0;
    if (qFuzzyCompare(vol + 1.0, m_volume + 1.0))
        return;
    m_volume = vol;
    emitPropertiesChanged(kPlayerInterface,
                          {{QStringLiteral("Volume"), m_volume}});
}

void MprisService::setShuffle(bool enabled)
{
    if (m_shuffle == enabled)
        return;
    m_shuffle = enabled;
    emitPropertiesChanged(kPlayerInterface,
                          {{QStringLiteral("Shuffle"), m_shuffle}});
}

void MprisService::setLoopStatus(const QString &status)
{
    const QString normalized = (status == QStringLiteral("Track")
                                || status == QStringLiteral("Playlist"))
        ? status
        : QStringLiteral("None");
    if (m_loopStatus == normalized)
        return;
    m_loopStatus = normalized;
    emitPropertiesChanged(kPlayerInterface,
                          {{QStringLiteral("LoopStatus"), m_loopStatus}});
}

void MprisService::setCapabilities(bool canGoNext, bool canGoPrevious, bool canPlay,
                                   bool canPause, bool canSeek)
{
    QVariantMap changed;
    const auto update = [&changed](const char *name, bool &field, bool value) {
        if (field == value)
            return;
        field = value;
        changed.insert(QString::fromLatin1(name), value);
    };
    update("CanGoNext", m_canGoNext, canGoNext);
    update("CanGoPrevious", m_canGoPrevious, canGoPrevious);
    update("CanPlay", m_canPlay, canPlay);
    update("CanPause", m_canPause, canPause);
    update("CanSeek", m_canSeek, canSeek);
    if (!changed.isEmpty())
        emitPropertiesChanged(kPlayerInterface, changed);
}

void MprisService::emitPropertiesChanged(const QString &interfaceName, const QVariantMap &changed)
{
    QDBusMessage msg = QDBusMessage::createSignal(
        kObjectPath,
        QStringLiteral("org.freedesktop.DBus.Properties"),
        QStringLiteral("PropertiesChanged"));
    msg << interfaceName << changed << QStringList();
    QDBusConnection::sessionBus().send(msg);
}

#include "MprisService.moc"
