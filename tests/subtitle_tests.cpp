#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "subtitlefinder.h"

namespace {

void touch(const QString &path) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("1\n00:00:01,000 --> 00:00:02,000\nHi\n");
}

QStringList names(const QList<SubtitleFinder::Found> &found, const QString &root) {
    QStringList out;
    for (const auto &f : found)
        out << QDir(root).relativeFilePath(f.path);
    return out;
}

} // namespace

// The layouts downloads actually come in, so automatic subtitles keep
// working for them.
class SubtitleTests : public QObject {
    Q_OBJECT

private slots:
    void aMovieOwnsItsSubsFolder() {
        QTemporaryDir dir;
        touch(dir.filePath("Movie.2024.1080p.mkv"));
        touch(dir.filePath("Subs/2_English.srt"));
        touch(dir.filePath("Subs/3_English.srt"));
        touch(dir.filePath("Subs/10_French.srt"));
        const auto found = SubtitleFinder::find(dir.filePath("Movie.2024.1080p.mkv"));
        QCOMPARE(names(found, dir.path()), QStringList({"Subs/2_English.srt", "Subs/3_English.srt", "Subs/10_French.srt"}));
        QCOMPARE(found[0].title, QString("English"));
        QCOMPARE(SubtitleFinder::preferred(found, {"fr", "en"}), 2);
        QCOMPARE(SubtitleFinder::preferred(found, {"en"}), 0);
        QCOMPARE(SubtitleFinder::preferred(found, {"rw"}), 0);
    }

    void anEpisodeTakesTheFolderNamedAfterIt() {
        QTemporaryDir dir;
        touch(dir.filePath("Show.S01E01.mkv"));
        touch(dir.filePath("Show.S01E02.mkv"));
        touch(dir.filePath("Subs/Show.S01E01/2_English.srt"));
        touch(dir.filePath("Subs/Show.S01E02/2_English.srt"));
        touch(dir.filePath("Subs/Show.S01E02/5_Spanish.srt"));
        QCOMPARE(names(SubtitleFinder::find(dir.filePath("Show.S01E02.mkv")), dir.path()),
                 QStringList({"Subs/Show.S01E02/2_English.srt", "Subs/Show.S01E02/5_Spanish.srt"}));
    }

    void anEpisodeTakesFilesNamedAfterIt() {
        QTemporaryDir dir;
        touch(dir.filePath("Show S01E01.mp4"));
        touch(dir.filePath("Show S01E02.mp4"));
        touch(dir.filePath("Subtitles/Show.S01E01.English.srt"));
        touch(dir.filePath("Subtitles/Show.S01E02.English.srt"));
        QCOMPARE(names(SubtitleFinder::find(dir.filePath("Show S01E01.mp4")), dir.path()),
                 QStringList({"Subtitles/Show.S01E01.English.srt"}));
    }

    void unrelatedSubtitlesBesideSeveralVideosStayOut() {
        QTemporaryDir dir;
        touch(dir.filePath("a.mkv"));
        touch(dir.filePath("b.mkv"));
        touch(dir.filePath("subs/English.srt"));
        QVERIFY(SubtitleFinder::find(dir.filePath("a.mkv")).isEmpty());
    }

    void aVobSubIsOneTrack() {
        QTemporaryDir dir;
        touch(dir.filePath("Film.mkv"));
        touch(dir.filePath("Sub/Film.idx"));
        touch(dir.filePath("Sub/Film.sub"));
        QCOMPARE(names(SubtitleFinder::find(dir.filePath("Film.mkv")), dir.path()), QStringList({"Sub/Film.idx"}));
    }

    void nothingWithoutASubsFolder() {
        QTemporaryDir dir;
        touch(dir.filePath("Film.mkv"));
        touch(dir.filePath("Film.en.srt")); // mpv's own job, beside the video
        QVERIFY(SubtitleFinder::find(dir.filePath("Film.mkv")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(SubtitleTests)
#include "subtitle_tests.moc"
