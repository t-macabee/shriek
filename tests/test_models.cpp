#include <QtTest>

#include <QColor>
#include <QFont>
#include <QMimeData>
#include <QSignalSpy>

#include <memory>

#include "ui/LibraryTreeModel.h"
#include "ui/PlaylistTracksModel.h"
#include "ui/TrackListModel.h"

namespace {

Track makeTrack(qint64 id,
                const QString &dirPath,
                const QString &fileName,
                const QString &artist,
                const QString &albumArtist,
                const QString &album,
                const QString &genre)
{
    Track track;
    track.id = id;
    track.dirPath = dirPath;
    track.path = dirPath + QLatin1Char('/') + fileName;
    track.fileName = fileName;
    track.title = fileName;
    track.artist = artist;
    track.albumArtist = albumArtist;
    track.album = album;
    track.genre = genre;
    return track;
}

}

class ModelsTest : public QObject
{
    Q_OBJECT

private slots:
    void libraryTreeModelPopulatesAndResolvesSelections();
    void trackListModelGroupsAlbumsAndStats();
    void playlistTracksModelDisplayAndPlayingOccurrence();
    void playlistTracksModelReordersRowsByDrop();
};

void ModelsTest::libraryTreeModelPopulatesAndResolvesSelections()
{
    LibraryTreeModel model;
    model.populate(
        {
            makeTrack(1, QStringLiteral("/music/rock"), QStringLiteral("one.flac"),
                      QStringLiteral("Beta Band"), QStringLiteral("Alpha"),
                      QStringLiteral("LP"), QStringLiteral("Rock/Pop")),
            makeTrack(2, QStringLiteral("/music/rock"), QStringLiteral("two.flac"),
                      QStringLiteral("beta band"), QStringLiteral("alpha"),
                      QStringLiteral("lp"), QStringLiteral("Rock")),
            makeTrack(3, QStringLiteral("/music/jazz"), QStringLiteral("third.flac"),
                      QStringLiteral("Gamma"), QString(), QStringLiteral("Jazz"),
                      QStringLiteral("Jazz")),
            makeTrack(4, QStringLiteral("/other"), QStringLiteral("loose.flac"),
                      QString(), QString(), QString(), QString())
        },
        {QStringLiteral("/music"), QStringLiteral("/music/rock")},
        {
            Playlist{7, QStringLiteral("Favorites"), 0, 0},
            Playlist{8, QStringLiteral("Focus"), 1, 0}
        });

    QCOMPARE(model.rowCount(), 5);
    QCOMPARE(model.columnCount(), 1);
    QCOMPARE(model.data(model.index(0, 0)).toString(), QStringLiteral("NOW PLAYING"));

    const QModelIndex artistsRoot = model.artistsRootIndex();
    QVERIFY(artistsRoot.isValid());
    QCOMPARE(model.data(artistsRoot).toString(), QStringLiteral("ARTISTS"));
    QCOMPARE(model.rowCount(artistsRoot), 3);
    QCOMPARE(model.data(model.index(0, 0, artistsRoot)).toString(), QStringLiteral("Alpha"));
    const QModelIndex alphaAlbum = model.index(0, 0, model.index(0, 0, artistsRoot));
    QCOMPARE(model.data(alphaAlbum).toString(), QStringLiteral("LP"));
    QCOMPARE(model.parent(alphaAlbum), model.index(0, 0, artistsRoot));
    QCOMPARE(model.selectionForIndex(alphaAlbum).kind, LibraryTreeModel::NodeKind::ArtistAlbum);
    QCOMPARE(model.selectionForIndex(alphaAlbum).artist, QStringLiteral("Alpha"));
    QCOMPARE(model.selectionForIndex(alphaAlbum).album, QStringLiteral("LP"));
    QCOMPARE(model.data(model.index(2, 0, artistsRoot)).toString(), QStringLiteral("Unknown Artist"));

    const LibraryTreeModel::FilterSelection genreSelection = []() {
        LibraryTreeModel::FilterSelection selection;
        selection.kind = LibraryTreeModel::NodeKind::Genre;
        selection.genre = QStringLiteral("rock");
        return selection;
    }();
    const QModelIndex genreIndex = model.findIndex(genreSelection);
    QVERIFY(genreIndex.isValid());
    QCOMPARE(model.data(genreIndex).toString(), QStringLiteral("Rock"));
    QCOMPARE(model.parent(genreIndex), model.findIndex([]() {
        LibraryTreeModel::FilterSelection selection;
        selection.kind = LibraryTreeModel::NodeKind::GenresRoot;
        return selection;
    }()));

    LibraryTreeModel::FilterSelection folderSelection;
    folderSelection.kind = LibraryTreeModel::NodeKind::Folder;
    folderSelection.folderPath = QStringLiteral("/music/jazz");
    const QModelIndex jazzFolder = model.findIndex(folderSelection);
    QVERIFY(jazzFolder.isValid());
    QCOMPARE(model.data(jazzFolder).toString(), QStringLiteral("jazz"));
    QCOMPARE(model.selectionForIndex(jazzFolder).folderPath, QStringLiteral("/music/jazz"));

    LibraryTreeModel::FilterSelection rockSelection;
    rockSelection.kind = LibraryTreeModel::NodeKind::Folder;
    rockSelection.folderPath = QStringLiteral("/music/rock");
    const QModelIndex rockFolder = model.findIndex(rockSelection);
    QVERIFY(rockFolder.isValid());
    QCOMPARE(model.data(rockFolder).toString(), QStringLiteral("rock"));

    const QModelIndex playlistsRoot = model.playlistsRootIndex();
    QVERIFY(playlistsRoot.isValid());
    QCOMPARE(model.rowCount(playlistsRoot), 2);
    QCOMPARE(model.playlistIndex(7), model.index(0, 0, playlistsRoot));
    QCOMPARE(model.selectionForIndex(model.playlistIndex(8)).playlistId, 8);
    QVERIFY(!model.playlistIndex(99).isValid());

    LibraryTreeModel::FilterSelection playlistSelection;
    playlistSelection.kind = LibraryTreeModel::NodeKind::Playlist;
    playlistSelection.playlistId = 8;
    QCOMPARE(model.findIndex(playlistSelection), model.playlistIndex(8));

    LibraryTreeModel::FilterSelection nowPlayingSelection;
    nowPlayingSelection.kind = LibraryTreeModel::NodeKind::NowPlaying;
    QCOMPARE(model.data(model.findIndex(nowPlayingSelection)).toString(),
             QStringLiteral("NOW PLAYING"));
}

void ModelsTest::trackListModelGroupsAlbumsAndStats()
{
    Track first = makeTrack(1, QStringLiteral("/m"), QStringLiteral("a.flac"),
                            QStringLiteral("Artist A"), QStringLiteral("Album Artist A"),
                            QStringLiteral("Record"), QString());
    first.year = 2001;
    first.durationSec = 100;
    first.fileSize = 1000;

    Track second = makeTrack(2, QStringLiteral("/m"), QStringLiteral("b.flac"),
                             QStringLiteral("Artist A"), QStringLiteral("Album Artist A"),
                             QStringLiteral("Record"), QString());
    second.year = 2002;
    second.durationSec = 200;
    second.fileSize = 2000;

    Track third = makeTrack(3, QStringLiteral("/m"), QStringLiteral("c.flac"),
                            QStringLiteral("Artist A"), QStringLiteral("Album Artist A"),
                            QStringLiteral("Record"), QString());
    third.year = 2002;
    third.durationSec = 300;
    third.fileSize = 3000;

    Track loose = makeTrack(4, QStringLiteral("/loose"), QStringLiteral("x.flac"),
                            QStringLiteral("Solo"), QStringLiteral("Solo"),
                            QString(), QString());
    loose.durationSec = 50;
    loose.fileSize = 500;

    TrackListModel model;
    model.setTracks({first, second, third, loose});

    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.data(model.index(0, 0)).toString(), QStringLiteral("Album Artist A - Record"));
    QCOMPARE(model.data(model.index(1, 0)).toString(), QStringLiteral("Solo"));

    const AlbumGroup *record = model.albumAt(0);
    QVERIFY(record != nullptr);
    QCOMPARE(record->displayArtist, QStringLiteral("Album Artist A"));
    QCOMPARE(record->album, QStringLiteral("Record"));
    QCOMPARE(record->tracks.size(), 3);
    QCOMPARE(record->trackPaths.size(), 3);
    QVERIFY(record->year.has_value());
    QCOMPARE(*record->year, 2002);
    QCOMPARE(record->sampleTrackPath, QStringLiteral("/m/a.flac"));

    const AlbumGroup *looseGroup = model.albumAt(1);
    QVERIFY(looseGroup != nullptr);
    QCOMPARE(looseGroup->displayArtist, QStringLiteral("Solo"));
    QCOMPARE(looseGroup->dirPath, QStringLiteral("/loose"));
    QCOMPARE(looseGroup->tracks.size(), 1);
    QVERIFY(model.albumAt(-1) == nullptr);
    QVERIFY(model.albumAt(2) == nullptr);

    const QVector<Track> flattened = model.flattenedTracks();
    QCOMPARE(flattened.size(), 4);
    QCOMPARE(flattened.first().id, 1);
    QCOMPARE(flattened.last().id, 4);

    const LibraryStats stats = model.stats();
    QCOMPARE(stats.trackCount, 4);
    QCOMPARE(stats.totalDurationSec, 650);
    QCOMPARE(stats.totalSizeBytes, 6500);

    QSignalSpy dataSpy(&model, &QAbstractItemModel::dataChanged);
    model.updateTrackRating(2, 5);
    QCOMPARE(dataSpy.count(), 1);
    QCOMPARE(model.albumAt(0)->tracks.at(1).rating, 5);
    model.updateTrackRating(2, 5);
    QCOMPARE(dataSpy.count(), 1);
    model.updateTrackRating(999, 3);
    QCOMPARE(dataSpy.count(), 1);
}

void ModelsTest::playlistTracksModelDisplayAndPlayingOccurrence()
{
    Track first = makeTrack(10, QStringLiteral("/m"), QStringLiteral("song.flac"),
                            QStringLiteral("Artist"), QString(), QString(), QString());
    first.title = QStringLiteral("Song");
    first.durationSec = 65;
    first.fileSize = 100;
    Track second = first;
    Track third = makeTrack(11, QStringLiteral("/m"), QStringLiteral("raw.flac"),
                            QString(), QString(), QString(), QString());
    third.title.clear();
    third.durationSec = 5;
    third.fileSize = 50;

    PlaylistTracksModel model;
    model.setTracks({first, second, third});
    QCOMPARE(model.rowCount(), 3);
    QVERIFY(!model.data(QModelIndex()).isValid());
    QVERIFY(model.data(model.index(0, 0), Qt::DisplayRole).toString().contains(QStringLiteral("Artist")));
    QVERIFY(model.data(model.index(0, 0), Qt::DisplayRole).toString().contains(QStringLiteral("Song")));
    QVERIFY(model.data(model.index(0, 0), Qt::DisplayRole).toString().contains(QStringLiteral("1:05")));
    QVERIFY(model.data(model.index(2, 0), Qt::DisplayRole).toString().contains(QStringLiteral("raw.flac")));
    QCOMPARE(model.data(model.index(0, 0), Qt::SizeHintRole).toSize(), QSize(0, 36));

    QCOMPARE(model.flags(QModelIndex()), Qt::ItemIsDropEnabled);
    QCOMPARE(model.flags(model.index(0, 0)),
             Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled);
    QCOMPARE(model.supportedDropActions(), Qt::MoveAction);
    QCOMPARE(model.mimeTypes(), QStringList({QStringLiteral("application/x-shriek-playlist-row")}));

    QSignalSpy dataSpy(&model, &QAbstractItemModel::dataChanged);
    model.setPlayingTrackId(10, 0);
    QCOMPARE(dataSpy.count(), 1);
    QCOMPARE(model.data(model.index(0, 0), Qt::ForegroundRole).value<QColor>(),
             QColor(QStringLiteral("#e06c4e")));
    QCOMPARE(model.data(model.index(1, 0), Qt::ForegroundRole).value<QColor>(),
             QColor(QStringLiteral("#dce0e8")));
    QCOMPARE(model.data(model.index(0, 0), Qt::FontRole).value<QFont>().weight(),
             QFont::DemiBold);
    QCOMPARE(model.data(model.index(1, 0), Qt::FontRole).value<QFont>().weight(),
             QFont::Normal);

    model.setPlayingTrackId(10, 1);
    QCOMPARE(dataSpy.count(), 2);
    QCOMPARE(model.data(model.index(0, 0), Qt::ForegroundRole).value<QColor>(),
             QColor(QStringLiteral("#dce0e8")));
    QCOMPARE(model.data(model.index(1, 0), Qt::ForegroundRole).value<QColor>(),
             QColor(QStringLiteral("#e06c4e")));
    model.setPlayingTrackId(10, 1);
    QCOMPARE(dataSpy.count(), 2);

    model.updateTrackRating(10, 5);
    QCOMPARE(model.tracks().at(0).rating, 5);
    QCOMPARE(model.tracks().at(1).rating, 5);

    const LibraryStats stats = model.stats();
    QCOMPARE(stats.trackCount, 3);
    QCOMPARE(stats.totalDurationSec, 135);
    QCOMPARE(stats.totalSizeBytes, 250);

    model.removeRowAt(1);
    QCOMPARE(model.trackIds(), QVector<qint64>({10, 11}));
    model.removeRowAt(-1);
    model.removeRowAt(99);
    QCOMPARE(model.rowCount(), 2);
}

void ModelsTest::playlistTracksModelReordersRowsByDrop()
{
    QVector<Track> tracks;
    for (int i = 1; i <= 4; ++i) {
        Track track = makeTrack(i, QStringLiteral("/m"), QStringLiteral("%1.flac").arg(i),
                                QStringLiteral("Artist"), QString(), QString(), QString());
        tracks.append(track);
    }

    PlaylistTracksModel model;
    model.setTracks(tracks);

    QSignalSpy orderSpy(&model, &PlaylistTracksModel::orderChanged);
    std::unique_ptr<QMimeData> mime(model.mimeData({model.index(0, 0)}));
    QVERIFY(mime != nullptr);
    QCOMPARE(mime->data(QStringLiteral("application/x-shriek-playlist-row")), QByteArray("0"));
    QVERIFY(model.canDropMimeData(mime.get(), Qt::MoveAction, 3, 0, QModelIndex()));
    QVERIFY(!model.canDropMimeData(mime.get(), Qt::CopyAction, 3, 0, QModelIndex()));
    QVERIFY(!model.canDropMimeData(nullptr, Qt::MoveAction, 3, 0, QModelIndex()));

    QVERIFY(model.dropMimeData(mime.get(), Qt::MoveAction, 3, 0, QModelIndex()));
    QCOMPARE(model.trackIds(), QVector<qint64>({2, 3, 1, 4}));
    QCOMPARE(orderSpy.count(), 1);

    QVERIFY(!model.dropMimeData(mime.get(), Qt::MoveAction, 0, 0, QModelIndex()));

    std::unique_ptr<QMimeData> lastMime(model.mimeData({model.index(3, 0)}));
    QVERIFY(lastMime != nullptr);
    QVERIFY(model.dropMimeData(lastMime.get(), Qt::MoveAction, 0, 0, QModelIndex()));
    QCOMPARE(model.trackIds(), QVector<qint64>({4, 2, 3, 1}));
    QCOMPARE(orderSpy.count(), 2);
}

QTEST_MAIN(ModelsTest)

#include "test_models.moc"
