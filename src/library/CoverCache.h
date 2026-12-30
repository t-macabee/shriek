#pragma once

#include <QCache>
#include <QObject>
#include <QPixmap>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QThreadPool>

#include <atomic>

class CoverCache final : public QObject
{
    Q_OBJECT

public:
    static constexpr int kDecodeSizePx = 240;

    explicit CoverCache(QObject *parent = nullptr);
    ~CoverCache() override;

    CoverCache(const CoverCache &) = delete;
    CoverCache &operator=(const CoverCache &) = delete;

    QPixmap lookupOrRequest(const QString &dirPath, const QString &sampleTrackPath,
                            const QStringList &fallbackTrackPaths = QStringList());
    void resolveArtUrlAsync(const QString &dirPath, const QString &trackPath,
                            const QStringList &fallbackTrackPaths = QStringList());
    void clear();

    static QString makeKey(const QString &dirPath, const QString &sampleTrackPath);

signals:
    void coverReady(const QString &key);
    void artUrlReady(const QString &trackPath, const QString &artUrl);

private:
    QThreadPool m_pool;
    QCache<QString, QPixmap> m_cache;
    QSet<QString> m_pending;
    QSet<QString> m_missing;
    std::atomic<quint64> m_generation{0};
    std::atomic<quint64> m_artSeq{0};
    std::atomic<bool> m_shuttingDown{false};
};
