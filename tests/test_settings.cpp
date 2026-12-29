#include <QtTest>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <cmath>

#include "app/Settings.h"

class SettingsTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();

    void defaults();
    void clamping();
    void libraryFolderManagement();
    void equalizerAndPlaybackRoundTrip();
    void windowStateRoundTrip();

private:
    QTemporaryDir m_settingsDir;
};

void SettingsTest::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    QCoreApplication::setOrganizationName(QStringLiteral("ShriekTests"));
    QCoreApplication::setApplicationName(QStringLiteral("SettingsTest"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    QStandardPaths::setTestModeEnabled(true);
}

void SettingsTest::cleanup()
{
    QSettings settings;
    settings.clear();
    settings.sync();
}

void SettingsTest::defaults()
{
    Settings settings;

    QVERIFY(settings.libraryFolders().isEmpty());
    QCOMPARE(settings.volume(), 80);
    QVERIFY(!settings.isMuted());
    QVERIFY(!settings.isShuffle());
    QVERIFY(!settings.isRepeat());
    QVERIFY(!settings.isEqualizerEnabled());
    QCOMPARE(settings.equalizerPreampDb(), 0.0);
    for (const double gain : settings.equalizerGainsDb())
        QCOMPARE(gain, 0.0);
    QVERIFY(settings.windowGeometry().isEmpty());
    QCOMPARE(settings.sidebarWidth(), 230);
    QCOMPARE(settings.searchScope(), QStringLiteral("All"));
    QVERIFY(settings.sidebarSelectionState().isEmpty());
}

void SettingsTest::clamping()
{
    Settings settings;

    settings.setVolume(-5);
    QCOMPARE(settings.volume(), 0);
    settings.setVolume(250);
    QCOMPARE(settings.volume(), 100);
    settings.setVolume(37);
    QCOMPARE(settings.volume(), 37);

    settings.setEqualizerPreampDb(-50.0);
    QCOMPARE(settings.equalizerPreampDb(), -12.0);
    settings.setEqualizerPreampDb(50.0);
    QCOMPARE(settings.equalizerPreampDb(), 12.0);
    settings.setEqualizerPreampDb(3.5);
    QCOMPARE(settings.equalizerPreampDb(), 3.5);

    const std::array<double, 10> gains = {
        -100.0, -12.0, -3.5, 0.0, 1.25, 12.0, 100.0, -0.5, 4.0, 8.0
    };
    settings.setEqualizerGainsDb(gains);
    const std::array<double, 10> stored = settings.equalizerGainsDb();
    QCOMPARE(stored.at(0), -12.0);
    QCOMPARE(stored.at(1), -12.0);
    QCOMPARE(stored.at(2), -3.5);
    QCOMPARE(stored.at(5), 12.0);
    QCOMPARE(stored.at(6), 12.0);

    settings.setSidebarWidth(1);
    QCOMPARE(settings.sidebarWidth(), 160);
    settings.setSidebarWidth(5000);
    QCOMPARE(settings.sidebarWidth(), 1200);
    settings.setSidebarWidth(300);
    QCOMPARE(settings.sidebarWidth(), 300);
}

void SettingsTest::libraryFolderManagement()
{
    QTemporaryDir musicDir;
    QVERIFY(musicDir.isValid());
    const QString first = musicDir.filePath(QStringLiteral("music"));
    const QString second = musicDir.filePath(QStringLiteral("more-music"));
    const QString filePath = musicDir.filePath(QStringLiteral("not-a-directory"));
    QVERIFY(QDir().mkpath(first));
    QVERIFY(QDir().mkpath(second));
    {
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::WriteOnly));
    }

    Settings settings;
    QVERIFY(!settings.addLibraryFolder(musicDir.filePath(QStringLiteral("missing"))));
    QVERIFY(!settings.addLibraryFolder(filePath));

    QVERIFY(settings.addLibraryFolder(first + QStringLiteral("/")));
    QCOMPARE(settings.libraryFolders(), QStringList({QDir::cleanPath(first)}));
    QVERIFY(!settings.addLibraryFolder(first));

    QVERIFY(settings.addLibraryFolder(second));
    QCOMPARE(settings.libraryFolders().size(), 2);

    QVERIFY(!settings.removeLibraryFolder(musicDir.filePath(QStringLiteral("missing"))));
    QVERIFY(settings.removeLibraryFolder(first + QStringLiteral("/.")));
    QCOMPARE(settings.libraryFolders(), QStringList({QDir::cleanPath(second)}));
    QVERIFY(!settings.removeLibraryFolder(first));
}

void SettingsTest::equalizerAndPlaybackRoundTrip()
{
    Settings settings;

    settings.setMuted(true);
    settings.setShuffle(true);
    settings.setRepeat(true);
    settings.setEqualizerEnabled(true);
    settings.setSearchScope(QStringLiteral("Album"));

    Settings reloaded;
    QVERIFY(reloaded.isMuted());
    QVERIFY(reloaded.isShuffle());
    QVERIFY(reloaded.isRepeat());
    QCOMPARE(reloaded.repeatMode(), PlaybackQueue::RepeatMode::All);
    QVERIFY(reloaded.isEqualizerEnabled());
    QCOMPARE(reloaded.searchScope(), QStringLiteral("Album"));

    settings.setRepeatMode(PlaybackQueue::RepeatMode::One);
    Settings trackModeReloaded;
    QVERIFY(trackModeReloaded.isRepeat());
    QCOMPARE(trackModeReloaded.repeatMode(), PlaybackQueue::RepeatMode::One);

    settings.setRepeat(false);
    Settings offModeReloaded;
    QVERIFY(!offModeReloaded.isRepeat());
    QCOMPARE(offModeReloaded.repeatMode(), PlaybackQueue::RepeatMode::Off);
}

void SettingsTest::windowStateRoundTrip()
{
    Settings settings;
    const QByteArray geometry("\x01\x02\x03geometry", 12);
    const QByteArray selection("\x04\x05selection", 12);

    settings.setWindowGeometry(geometry);
    settings.setSidebarSelectionState(selection);

    Settings reloaded;
    QCOMPARE(reloaded.windowGeometry(), geometry);
    QCOMPARE(reloaded.sidebarSelectionState(), selection);
}

QTEST_GUILESS_MAIN(SettingsTest)

#include "test_settings.moc"
