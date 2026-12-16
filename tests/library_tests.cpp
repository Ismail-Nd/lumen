#include "history.h"
#include "player.h"
#include "playlist.h"
#include "settings.h"

#include <QAbstractItemModelTester>
#include <QFile>
#include <QJSEngine>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

namespace {

bool writeFile(const QString &path, const QByteArray &contents = {}) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

QString title(const Playlist &playlist, int row) {
    return playlist.index(row).data(Playlist::TitleRole).toString();
}

QString url(const Playlist &playlist, int row) {
    return playlist.index(row).data(Playlist::UrlRole).toString();
}

} // namespace

class LibraryTests : public QObject {
    Q_OBJECT

private slots:
    void modelRolesAndInitialState() {
        Playlist list;
        const QHash<int, QByteArray> roles{{Playlist::UrlRole, "url"}, {Playlist::TitleRole, "title"},
            {Playlist::DurationRole, "duration"}, {Playlist::CurrentRole, "current"}, {Playlist::IndexRole, "index"}};
        QCOMPARE(list.roleNames(), roles);
        QCOMPARE(list.count(), 0);
        QCOMPARE(list.currentIndex(), -1);
        QCOMPARE(list.totalDuration(), 0.);
        QVERIFY(!list.shuffle());
        QCOMPARE(list.addUrls({}, true), -1);
        QCOMPARE(list.addUrls({"rtsp://example.org/channels/sport?token=abc"}, true), 0);
        QCOMPARE(title(list, 0), "example.org/sport");
        QCOMPARE(url(list, 0), "rtsp://example.org/channels/sport?token=abc");
    }

    void folderExpansionAndNaturalSort() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const auto name : {"ep2.mkv", "ep10.mkv", "ep1.mkv", "notes.txt"})
            QVERIFY(writeFile(dir.filePath(name)));

        Playlist list;
        QAbstractItemModelTester tester(&list, QAbstractItemModelTester::FailureReportingMode::QtTest);
        const int first = list.addUrls({QUrl::fromLocalFile(dir.path()).toString()}, true);
        QCOMPARE(first, 0);
        list.playIndex(first);
        QTRY_COMPARE(list.count(), 3);
        QCOMPARE(title(list, 0), "ep1.mkv");
        QCOMPARE(title(list, 1), "ep2.mkv");
        QCOMPARE(title(list, 2), "ep10.mkv");
        QCOMPARE(list.currentIndex(), 0);
        QVERIFY(list.index(0).data(Playlist::CurrentRole).toBool());
    }

    void pendingScansRespectEdits() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writeFile(dir.filePath("a.MP4")));
        QVERIFY(writeFile(dir.filePath("b.flac")));
        Playlist list;
        QAbstractItemModelTester tester(&list, QAbstractItemModelTester::FailureReportingMode::QtTest);
        list.addUrls({dir.path()}, true);
        list.clear();
        list.addUrls({dir.path()}, true);
        list.playIndex(list.addUrls({"after.wav"}, false));
        QTRY_COMPARE(list.count(), 3);
        QCOMPARE(title(list, 0), "a.MP4");
        QCOMPARE(title(list, 1), "b.flac");
        QCOMPARE(list.currentIndex(), 2);
        QCOMPARE(title(list, list.currentIndex()), "after.wav");
    }

    void m3uRoundTrip() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = QUrl::fromLocalFile(dir.filePath("été #9.mkv")).toString();
        const QString stream = "https://example.org/shows/live.m3u8?channel=4";
        const QString path = dir.filePath("queue.m3u8");
        Playlist list;
        QCOMPARE(list.addUrls({file, stream}, true), 0);
        list.setDuration(0, 45.75);
        QCOMPARE(title(list, 1), "example.org/live.m3u8");
        QVERIFY(list.save(QUrl::fromLocalFile(path).toString()));
        QFile saved(path);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QVERIFY(saved.readAll().contains(QString("été #9.mkv").toUtf8()));

        Playlist loaded;
        QVERIFY(loaded.load(path));
        QCOMPARE(loaded.count(), 2);
        QCOMPARE(url(loaded, 0), file);
        QCOMPARE(url(loaded, 1), stream);
        QCOMPARE(title(loaded, 0), "été #9.mkv");
        QCOMPARE(loaded.index(0).data(Playlist::DurationRole).toDouble(), 45.75);
        QCOMPARE(loaded.totalDuration(), 45.75);
        QVERIFY(!loaded.load(dir.filePath("absent.m3u")));
        QCOMPARE(loaded.count(), 2);
    }

    void savingPendingScanPreservesExistingFile() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("saved.m3u8");
        const QByteArray original("#EXTM3U\noriginal.mp3\n");
        QVERIFY(writeFile(path, original));
        Playlist list;
        list.addUrls({dir.path()}, true);
        QVERIFY(!list.save(path));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), original);
        QTRY_COMPARE(list.count(), 0);
    }

    void expandM3uAndPlsInOrder() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString m3u = dir.filePath("queue.M3U");
        const QString pls = dir.filePath("radio.pls");
        QVERIFY(writeFile(m3u, "#EXTM3U\r\n#EXTINF:14,An episode\r\n./ep1.mkv\r\n# note\r\nep2.mkv\r\n"));
        QVERIFY(writeFile(pls, "[playlist]\nTitle2=Radio\nFile2=rtsp://radio.test/a?k=v\nLength2=-1\n"
                               "File1=a.flac\nLength1=45\nNumberOfEntries=2\nVersion=2\n"));
        Playlist list;
        list.addUrls({m3u, pls, "final.mp4"}, true);
        QTRY_COMPARE(list.count(), 5);
        QCOMPARE(title(list, 0), "An episode");
        QCOMPARE(url(list, 0), dir.filePath("ep1.mkv"));
        QCOMPARE(title(list, 1), "ep2.mkv");
        QCOMPARE(url(list, 2), dir.filePath("a.flac"));
        QCOMPARE(title(list, 3), "Radio");
        QCOMPARE(url(list, 3), "rtsp://radio.test/a?k=v");
        QCOMPARE(title(list, 4), "final.mp4");
        QCOMPARE(list.totalDuration(), 59.0);
    }

    void hlsIsOneStream() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("manifest.m3u8");
        QVERIFY(writeFile(path, "#EXTM3U\n#EXT-X-TARGETDURATION:10\n#EXTINF:10,\npart.ts\n"));
        Playlist list;
        QVERIFY(list.load(path));
        QCOMPARE(list.count(), 1);
        QCOMPARE(url(list, 0), path);
    }

    void nextAndPreviousStopAtQueueEnds() {
        Playlist list;
        list.addUrls({"a.mp3", "b.mp3"}, true);
        QCOMPARE(list.currentIndex(), -1);
        QCOMPARE(list.repeat(), "off");
        list.next();
        QCOMPARE(list.currentIndex(), 0);
        list.previous();
        QCOMPARE(list.currentIndex(), 0);
        list.next();
        QCOMPARE(list.currentIndex(), 1);
        list.next();
        QCOMPARE(list.currentIndex(), 1);
        list.previous();
        QCOMPARE(list.currentIndex(), 0);
        list.playIndex(-1);
        list.playIndex(list.count());
        QCOMPARE(list.currentIndex(), 0);
    }

    void repeatOneStaysOnCurrentTrack() {
        Playlist list;
        list.addUrls({"a.mp3", "b.mp3", "c.mp3"}, true);
        list.playIndex(1);
        list.setRepeat("one");
        list.next();
        QCOMPARE(list.currentIndex(), 1);
        list.previous();
        QCOMPARE(list.currentIndex(), 1);
        list.setRepeat("invalid");
        QCOMPARE(list.repeat(), "one");
    }

    void repeatAllWrapsInBothDirections() {
        Playlist list;
        list.addUrls({"a.mp3", "b.mp3"}, true);
        list.playIndex(0);
        list.setRepeat("all");
        list.previous();
        QCOMPARE(list.currentIndex(), 1);
        list.next();
        QCOMPARE(list.currentIndex(), 0);
    }

    void endReachedAtLastTrackLeavesPlayerIdle() {
        Player player;
        Playlist list;
        list.addUrls({"a.mp3"}, true);
        list.playIndex(0);
        list.setPlayer(&player);
        emit player.endReached();
        QCOMPARE(list.currentIndex(), 0);
        QVERIFY(!player.active());
    }

    void shuffleVisitsEveryEntryBeforeRepeating() {
        Playlist list;
        list.addUrls({"a.mp3", "b.mp3", "c.mp3", "a.mp3", "d.mp3"}, true);
        list.setShuffle(true);
        list.playIndex(2);
        QSet<int> visited{2};
        for (int i = 1; i < list.count(); ++i) {
            const int previous = list.currentIndex();
            list.next();
            QVERIFY(!visited.contains(list.currentIndex()));
            visited.insert(list.currentIndex());
            list.previous();
            QCOMPARE(list.currentIndex(), previous);
            list.next();
        }
        QCOMPARE(visited.size(), list.count());
        const int last = list.currentIndex();
        list.next();
        QCOMPARE(list.currentIndex(), last);
        list.setRepeat("all");
        list.next();
        QCOMPARE(list.currentIndex(), 2);
    }

    void moveAndRemoveTrackCurrentRow() {
        Playlist list;
        QAbstractItemModelTester tester(&list, QAbstractItemModelTester::FailureReportingMode::QtTest);
        list.addUrls({"a.mp3", "b.mp3", "c.mp3", "d.mp3"}, true);
        list.playIndex(2);
        list.move(0, 3);
        QCOMPARE(list.currentIndex(), 1);
        list.move(3, 0);
        QCOMPARE(list.currentIndex(), 2);
        list.move(2, 3);
        QCOMPARE(list.currentIndex(), 3);
        list.remove(1);
        QCOMPARE(list.currentIndex(), 2);
        QCOMPARE(title(list, 2), "c.mp3");
        QCOMPARE(list.index(2).data(Playlist::IndexRole).toInt(), 2);
        list.remove(2);
        QCOMPARE(list.currentIndex(), 1);
        QCOMPARE(title(list, 1), "d.mp3");
        list.clear();
        QCOMPARE(list.currentIndex(), -1);
        QCOMPARE(list.count(), 0);
    }

    void totalDurationTracksEdits() {
        Playlist list;
        list.addUrls({"a.mp3", "b.mp3"}, true);
        QSignalSpy changed(&list, &Playlist::totalDurationChanged);
        list.setDuration(1, 12.5);
        list.setDuration(1, 12.5);
        list.setDuration(0, 2.25);
        list.setDuration(-1, 100);
        list.setDuration(0, -1);
        QCOMPARE(changed.count(), 2);
        QCOMPARE(list.totalDuration(), 14.75);
        list.remove(1);
        QCOMPARE(list.totalDuration(), 2.25);
        list.clear();
        QCOMPARE(list.totalDuration(), 0.0);
    }

    void sortPreservesCurrentIdentity() {
        Playlist list;
        list.addUrls({"ep10.mp4", "ep1.mp4", "ep2.mp4"}, true);
        list.playIndex(0);
        list.sortBy("name");
        QCOMPARE(list.currentIndex(), 2);
        QCOMPARE(title(list, 1), "ep2.mp4");
        list.sortBy("random");
        QCOMPARE(title(list, list.currentIndex()), "ep10.mp4");
    }

    void sortByModificationDate() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString oldPath = dir.filePath("old.mp4");
        const QString newPath = dir.filePath("new.mp4");
        QFile old(oldPath);
        QVERIFY(old.open(QIODevice::WriteOnly));
        QVERIFY(old.setFileTime(QDateTime::currentDateTimeUtc().addDays(-1), QFileDevice::FileModificationTime));
        old.close();
        QVERIFY(writeFile(newPath));
        Playlist list;
        list.addUrls({oldPath, newPath}, true);
        list.playIndex(0);
        list.sortBy("date");
        QTRY_COMPARE(title(list, 0), "new.mp4");
        QCOMPARE(list.currentIndex(), 1);
    }

    void recentOrderAndDeduplication() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        History history(dir.path());
        const QString first = dir.filePath("a #1.mp3");
        const QString encoded = QUrl::fromLocalFile(first).toString();
        history.record(first, "Old", 5, 100);
        history.record("b.mp3", "B", 11, 100);
        history.record(encoded, "New", 12, 100);
        QCOMPARE(history.recent().size(), 2);
        const auto item = history.recent().first().toMap();
        QCOMPARE(item.value("url").toString(), encoded);
        QCOMPARE(item.value("title").toString(), "New");
        QVERIFY(QDateTime::fromString(item.value("lastPlayed").toString(), Qt::ISODateWithMs).isValid());
        QCOMPARE(history.resumePosition(first), 12.);
        history.removeRecent(first);
        QCOMPARE(history.recent().size(), 1);
        QCOMPARE(history.resumePosition(encoded), 0.);
        history.clearRecent();
        QVERIFY(history.recent().isEmpty());
    }

    void recentLimit() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        History history(dir.path());
        for (int i = 0; i < 55; ++i)
            history.record(QString::number(i), "Track", 15, 100);
        QCOMPARE(history.recent().size(), 50);
        QCOMPARE(history.recent().first().toMap().value("url").toString(), "54");
        QCOMPARE(history.recent().last().toMap().value("url").toString(), "5");
    }

    void resumeThresholds() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        History history(dir.path());
        QCOMPARE(history.resumePosition("video"), 0.);
        history.record("video", "Test", 4.999, 100);
        QCOMPARE(history.resumePosition("video"), 0.);
        history.record("video", "Test", 5, 100);
        QCOMPARE(history.resumePosition("video"), 5.);
        history.record("video", "Test", 94.99, 100);
        QCOMPARE(history.resumePosition("video"), 94.99);
        QVERIFY(!history.recent().first().toMap().value("watched").toBool());
        history.record("video", "Test", 95, 100);
        QCOMPARE(history.resumePosition("video"), 0.);
        QVERIFY(history.recent().first().toMap().value("watched").toBool());
    }

    void bookmarksAreSortedAndIndependent() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        History history(dir.path());
        const QString file = dir.filePath("file one.mp4");
        history.addBookmark(file, 55, "Later");
        history.addBookmark(QUrl::fromLocalFile(file).toString(), 12, "First");
        history.addBookmark("other", 11, "Separate");
        QCOMPARE(history.bookmarks(file).size(), 2);
        QCOMPARE(history.bookmarks(file).first().toMap().value("title").toString(), "First");
        history.removeBookmark(file, -1);
        history.removeBookmark(file, 0);
        QCOMPARE(history.bookmarks(file).first().toMap().value("time").toDouble(), 55.);
        history.removeBookmark(file, 0);
        QVERIFY(history.bookmarks(file).isEmpty());
        QCOMPARE(history.bookmarks("other").size(), 1);
    }

    void historyPersistsUnloadAndBookmarks() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Player player;
        {
            History history(dir.path());
            history.attach(&player);
            emit player.aboutToUnload("video.mkv", 30, 60);
            history.addBookmark("video.mkv", 12.5, "Entrée");
        }
        QVERIFY(!player.active());
        History restored(dir.path());
        QCOMPARE(restored.resumePosition("video.mkv"), 30.);
        QCOMPARE(restored.recent().first().toMap().value("title").toString(), "video.mkv");
        QCOMPARE(restored.bookmarks("video.mkv").first().toMap().value("title").toString(), "Entrée");
    }

    void settingsDefaultsAndFallback() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Settings settings(dir.path());
        QCOMPARE(settings.value("unknown", 42).toInt(), 42);
        QCOMPARE(settings.value("seek.small").toInt(), 5);
        QCOMPARE(settings.value("seek.large").toInt(), 30);
        QCOMPARE(settings.value("eq.bands").toList(), QVariantList(10, 0.0));
        QCOMPARE(settings.value("screenshot.folder").toString(),
                 QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + "/Lumen");
        QCOMPARE(settings.defaults().value("muted").typeId(), QMetaType::Bool);
        QSignalSpy changed(&settings, &Settings::changed);
        settings.setValue("seek.small", 8);
        settings.setValue("seek.small", 8);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.first().first().toString(), "seek.small");
        QCOMPARE(settings.defaults().value("seek.small").toInt(), 5);
    }

    void settingsPersistPlayerAndCustomValues() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString directory = dir.filePath("config");
        {
            Player player;
            Settings settings(directory);
            settings.apply(&player);
            player.setVolume(123.5);
            player.setMuted(true);
            settings.setValue("bands", QVariantList{1.5, 0, -3.5});
            QVERIFY(!player.active());
        }
        Settings restored(directory);
        Player player;
        restored.apply(&player);
        QCOMPARE(player.volume(), 123.5);
        QVERIFY(player.muted());
        QVERIFY(!player.active());
        QCOMPARE(restored.value("bands").toList(), (QVariantList{1.5, 0, -3.5}));
    }

    void equalizerArrayOutlivesQmlEngine() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        {
            Settings settings(dir.path());
            QJSEngine engine;
            const auto bands = engine.evaluate("[1, 0, 0, 0, -3, 0, 0, 0, 0, 2]");
            settings.setValue("eq.bands", QVariant::fromValue(bands));
        }
        Settings restored(dir.path());
        const auto bands = restored.value("eq.bands").toList();
        QCOMPARE(bands.size(), 10);
        QCOMPARE(bands.at(4).toInt(), -3);
    }

    void debouncedWritesFinishBeforeDestruction() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        History history(dir.path());
        Settings settings(dir.path());
        history.record("a", "A", 30, 60);
        settings.setValue("custom", 1);
        settings.setValue("custom", 2);
        QVERIFY(!QFile::exists(dir.filePath("settings.json")));
        QVERIFY(!QFile::exists(dir.filePath("history.json")));
        QTRY_VERIFY(QFile::exists(dir.filePath("settings.json")));
        QTRY_VERIFY(QFile::exists(dir.filePath("history.json")));
        QCOMPARE(Settings(dir.path()).value("custom").toInt(), 2);
        QCOMPARE(History(dir.path()).resumePosition("a"), 30.);
    }
};

QTEST_MAIN(LibraryTests)
#include "library_tests.moc"
