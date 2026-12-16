#include <QElapsedTimer>
#include <QImage>
#include <QProcess>
#include <QQuickImageProvider>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>
#include <memory>

#include "filepicker.h"
#include "mediainfo.h"
#include "portalfilepicker.h"
#include "thumbnailer.h"

namespace {

// A picker that answers every dialog at once, as if the user chose `answer`.
class FakeBackend : public FilePickerBackend {
public:
    QStringList answer = {"file:///tmp/a.mkv", "file:///tmp/b.mp4"};
    QString lastSaveName;
    void openFiles() override { emit picked("files", answer); }
    void openFolder() override { emit picked("folder", {"file:///tmp"}); }
    void openSubtitle() override { emit picked("subtitle", {"file:///tmp/a.srt"}); }
    void saveFile(const QString &name) override {
        lastSaveName = name;
        emit failed("no portal in tests");
    }
};

bool runFfmpeg(const QStringList &args) {
    QProcess ffmpeg;
    ffmpeg.start("ffmpeg", QStringList{"-v", "error", "-y"} + args);
    return ffmpeg.waitForFinished(60000) && ffmpeg.exitStatus() == QProcess::NormalExit && ffmpeg.exitCode() == 0;
}

} // namespace

class MediaTests : public QObject {
    Q_OBJECT

private:
    QTemporaryDir dir;
    QString video;
    QString audio;
    QString anamorphic;
    bool haveFfmpeg = false;

private slots:
    void initTestCase() {
        QVERIFY(dir.isValid());
        haveFfmpeg = !QStandardPaths::findExecutable("ffmpeg").isEmpty()
                     && !QStandardPaths::findExecutable("ffprobe").isEmpty();
        if (!haveFfmpeg)
            return;
        video = dir.filePath("clip.mp4");
        audio = dir.filePath("tone.mp3");
        anamorphic = dir.filePath("wide.mkv");
        // 3 s of 320x180 test pattern with a keyframe every 10 frames and a
        // stereo tone, so seeks land on distinct frames.
        QVERIFY(runFfmpeg({"-f", "lavfi", "-i", "testsrc2=size=320x180:rate=30", "-f", "lavfi", "-i",
                           "sine=frequency=440:sample_rate=48000", "-t", "3", "-c:v", "libx264", "-g", "10",
                           "-pix_fmt", "yuv420p", "-c:a", "aac", "-ac", "2", "-shortest", video}));
        QVERIFY(runFfmpeg({"-f", "lavfi", "-i", "sine=frequency=440", "-t", "2", "-c:a", "libmp3lame", audio}));
        // 360x288 stored, shown 16:9: the preview must come out 160x90.
        QVERIFY(runFfmpeg({"-f", "lavfi", "-i", "testsrc2=size=360x288:rate=25", "-t", "2", "-vf", "setdar=16/9",
                           "-c:v", "libx264", "-g", "10", anamorphic}));
    }

    void mediaInfoReadsStreams() {
        if (!haveFfmpeg)
            QSKIP("ffmpeg is not installed");
        MediaInfo info;
        QSignalSpy finished(&info, &MediaInfo::finished);
        info.load(QUrl::fromLocalFile(video).toString());
        QVERIFY(info.loading());
        QVERIFY(finished.wait(10000));
        QVERIFY(!info.loading());
        QVERIFY2(info.error().isEmpty(), qPrintable(info.error()));
        const QVariantMap map = info.info();
        QVERIFY(map.value("container").toString().contains("mp4"));
        QVERIFY(qAbs(map.value("duration").toDouble() - 3.0) < 0.2);
        QVERIFY(map.value("size").toLongLong() > 0);
        QCOMPARE(map.value("name").toString(), QString("clip.mp4"));
        const QVariantMap v = map.value("video").toMap();
        QCOMPARE(v.value("codec").toString(), QString("h264"));
        QCOMPARE(v.value("width").toInt(), 320);
        QCOMPARE(v.value("height").toInt(), 180);
        QVERIFY(qAbs(v.value("fps").toDouble() - 30) < 0.01);
        QCOMPARE(v.value("hdr").toBool(), false);
        const QVariantMap a = map.value("audio").toMap();
        QCOMPARE(a.value("codec").toString(), QString("aac"));
        QCOMPARE(a.value("channels").toInt(), 2);
        QCOMPARE(a.value("samplerate").toInt(), 48000);
        QCOMPARE(map.value("audioStreams").toInt(), 1);
    }

    void mediaInfoAudioOnlyAndErrors() {
        if (!haveFfmpeg)
            QSKIP("ffmpeg is not installed");
        MediaInfo info;
        QSignalSpy finished(&info, &MediaInfo::finished);
        info.load(audio);
        QVERIFY(finished.wait(10000));
        QVERIFY(info.info().value("video").toMap().isEmpty());
        QCOMPARE(info.info().value("audio").toMap().value("codec").toString(), QString("mp3"));

        info.load(dir.filePath("missing.mkv"));
        QVERIFY(finished.wait(10000));
        QVERIFY(!info.error().isEmpty());
        QVERIFY(info.info().isEmpty());

        info.setProgram(dir.filePath("no-such-ffprobe"));
        info.load(video);
        QVERIFY(finished.wait(10000));
        QVERIFY(info.error().contains("ffprobe"));
    }

    void mediaInfoNewLoadReplacesRunningProbe() {
        if (!haveFfmpeg)
            QSKIP("ffmpeg is not installed");
        MediaInfo info;
        QSignalSpy finished(&info, &MediaInfo::finished);
        info.load(audio);
        info.load(video);
        QVERIFY(finished.wait(10000));
        QTest::qWait(200);
        QCOMPARE(finished.count(), 1);
        QCOMPARE(info.info().value("video").toMap().value("width").toInt(), 320);
    }

    void mediaInfoParsesHdrAndAnamorphic() {
        const QByteArray json = R"json({"streams":[
            {"codec_type":"video","codec_name":"hevc","width":3840,"height":2160,"avg_frame_rate":"24000/1001",
             "pix_fmt":"yuv420p10le","color_transfer":"smpte2084","tags":{"BPS":"40000000"}},
            {"codec_type":"video","codec_name":"mjpeg","disposition":{"attached_pic":1}},
            {"codec_type":"audio","codec_name":"eac3","channels":6,"channel_layout":"5.1(side)","sample_rate":"48000",
             "tags":{"language":"eng"}},
            {"codec_type":"subtitle","codec_name":"subrip","tags":{"language":"dan","title":"Danish"}}],
            "format":{"format_name":"matroska,webm","duration":"5400.5","bit_rate":"42000000","size":"28350000000",
             "tags":{"title":"A Film"}}})json";
        const QVariantMap map = MediaInfo::parse(json);
        const QVariantMap v = map.value("video").toMap();
        QCOMPARE(v.value("codec").toString(), QString("hevc"));
        QCOMPARE(v.value("hdr").toBool(), true);
        QCOMPARE(v.value("hdrFormat").toString(), QString("HDR10"));
        QCOMPARE(v.value("bitDepth").toInt(), 10);
        QCOMPARE(v.value("bitrate").toLongLong(), 40000000);
        QVERIFY(qAbs(v.value("fps").toDouble() - 23.976) < 0.001);
        QCOMPARE(map.value("videoStreams").toInt(), 1);
        QCOMPARE(map.value("audio").toMap().value("language").toString(), QString("eng"));
        QCOMPARE(map.value("subtitles").toList().size(), 1);
        QCOMPARE(map.value("tags").toMap().value("title").toString(), QString("A Film"));
        QVERIFY(MediaInfo::parse("not json").isEmpty());

        MediaInfo info;
        QVERIFY(!info.formatBytes(28350000000).isEmpty());
        QVERIFY(info.formatBytes(0).isEmpty());
        QCOMPARE(info.formatBitrate(4500000), QString("4.5 Mb/s"));
        QCOMPARE(info.formatBitrate(320000), QString("320 kb/s"));
    }

    void thumbnailerMakesFrames() {
        if (!haveFfmpeg)
            QSKIP("ffmpeg is not installed");
        Thumbnailer thumbs;
        QSignalSpy ready(&thumbs, &Thumbnailer::readyChanged);
        QSignalSpy frames(&thumbs, &Thumbnailer::thumbnailReady);
        QElapsedTimer clock;
        clock.start();
        thumbs.setSource(QUrl::fromLocalFile(video).toString());
        // Asked before the file is open: answered once it is.
        thumbs.request(1.2);
        QVERIFY(frames.wait(10000));
        qInfo("first frame (open + seek + decode): %lld ms", clock.elapsed());
        QVERIFY(thumbs.ready());
        QVERIFY(qAbs(thumbs.duration() - 3.0) < 0.2);
        QCOMPARE(frames.last().at(0).toDouble(), 1.0);
        const QString url = frames.last().at(1).toString();
        QVERIFY(url.startsWith("image://thumb/"));

        // Served by the provider the app registers.
        std::unique_ptr<QQuickImageProvider> provider(Thumbnailer::provider());
        QSize size;
        const QImage image = provider->requestImage(url.mid(QString("image://thumb/").size()), &size, {});
        QCOMPARE(image.width(), 160);
        QCOMPARE(image.height(), 90);
        QCOMPARE(size, QSize(160, 90));

        // A miss once the file is open, then a hit.
        frames.clear();
        clock.restart();
        thumbs.request(2.4);
        QVERIFY(frames.wait(5000));
        qInfo("uncached frame: %lld ms", clock.elapsed());
        const QImage other = Thumbnailer::cachedImage(frames.last().at(1).toString());
        QCOMPARE(other.width(), 160);
        QVERIFY(other != image);

        frames.clear();
        QElapsedTimer hit;
        hit.start();
        thumbs.request(1.1); // snaps to 1 s, cached
        const qint64 hitNs = hit.nsecsElapsed();
        QCOMPARE(frames.count(), 1); // answered synchronously
        QCOMPARE(frames.last().at(1).toString(), url);
        QVERIFY(hitNs < 5'000'000);
        qInfo("cached frame: %.3f ms", hitNs / 1e6);
        QCOMPARE(thumbs.cachedUrl(0.9), url);
    }

    void thumbnailerCoalescesRequests() {
        if (!haveFfmpeg)
            QSKIP("ffmpeg is not installed");
        Thumbnailer thumbs;
        QSignalSpy ready(&thumbs, &Thumbnailer::readyChanged);
        QSignalSpy frames(&thumbs, &Thumbnailer::thumbnailReady);
        thumbs.setSource(anamorphic);
        QVERIFY(ready.wait(10000));
        QVERIFY(thumbs.ready());
        // A sweep: only the last one, and at most one already running, are made.
        thumbs.request(0.0);
        thumbs.request(0.2);
        thumbs.request(0.6);
        thumbs.request(1.4);
        QTRY_VERIFY_WITH_TIMEOUT(!frames.isEmpty() && frames.last().at(0).toDouble() == 1.0, 5000);
        QTest::qWait(150);
        QVERIFY(frames.count() <= 2);
        const QImage image = Thumbnailer::cachedImage(frames.last().at(1).toString());
        // Display aspect, not stored pixels.
        QCOMPARE(image.size(), QSize(160, 90));
    }

    void thumbnailerRotatesPhoneVideo() {
        if (!haveFfmpeg)
            QSKIP("ffmpeg is not installed");
        // Landscape frames flagged to show turned 90°, like a phone's portrait video.
        const QString rotated = dir.filePath("portrait.mp4");
        QVERIFY(runFfmpeg({"-display_rotation", "90", "-i", video, "-c", "copy", rotated}));
        Thumbnailer thumbs;
        QSignalSpy frames(&thumbs, &Thumbnailer::thumbnailReady);
        thumbs.setSource(rotated);
        thumbs.request(1);
        QVERIFY(frames.wait(10000));
        QCOMPARE(Thumbnailer::cachedImage(frames.last().at(1).toString()).size(), QSize(90, 160));
    }

    void thumbnailerSkipsAudioAndStreams() {
        if (!haveFfmpeg)
            QSKIP("ffmpeg is not installed");
        Thumbnailer thumbs;
        QSignalSpy frames(&thumbs, &Thumbnailer::thumbnailReady);
        thumbs.setSource(QUrl::fromLocalFile(audio).toString());
        thumbs.request(1);
        QTest::qWait(300);
        QVERIFY(!thumbs.ready());
        QVERIFY(frames.isEmpty());

        // An audio file without an audio name is found out by the decoder.
        const QString disguised = dir.filePath("tone.mp4");
        QVERIFY(QFile::copy(audio, disguised));
        thumbs.setSource(disguised);
        thumbs.request(1);
        QTest::qWait(500);
        QVERIFY(!thumbs.ready());
        QVERIFY(frames.isEmpty());

        thumbs.setSource("https://example.com/stream.m3u8");
        QVERIFY(!thumbs.ready());
        thumbs.setSource({});
        QVERIFY(!thumbs.ready());

        // And recovers on the next real video.
        QSignalSpy ready(&thumbs, &Thumbnailer::readyChanged);
        thumbs.setSource(video);
        QVERIFY(ready.wait(10000));
        QVERIFY(thumbs.ready());
    }

    void thumbnailerSnapsToGrid() {
        Thumbnailer thumbs;
        thumbs.setDuration(3000);
        QCOMPARE(thumbs.step(), 10.0);
        QCOMPARE(thumbs.snap(14), 10.0);
        QCOMPARE(thumbs.snap(16), 20.0);
        QCOMPARE(thumbs.snap(2999), 2990.0);
        QCOMPARE(thumbs.snap(-5), 0.0);
        thumbs.setDuration(60);
        QCOMPARE(thumbs.step(), 1.0);
        QCOMPARE(thumbs.snap(59.9), 59.0);
    }

    void pickerForwardsBackend() {
        auto *backend = new FakeBackend;
        FilePicker picker(backend);
        QSignalSpy picked(&picker, &FilePicker::picked);
        QSignalSpy failed(&picker, &FilePicker::failed);
        picker.openFiles();
        QCOMPARE(picked.count(), 1);
        QCOMPARE(picked.last().at(0).toString(), QString("files"));
        QCOMPARE(picked.last().at(1).toStringList(), backend->answer);
        picker.openFolder();
        QCOMPARE(picked.last().at(0).toString(), QString("folder"));
        picker.openSubtitle();
        QCOMPARE(picked.last().at(0).toString(), QString("subtitle"));
        picker.saveFile("list.m3u");
        QCOMPARE(backend->lastSaveName, QString("list.m3u"));
        QCOMPARE(failed.count(), 1);
    }

    void defaultPickerUsesPortal() {
        FilePicker picker;
        QVERIFY(qobject_cast<PortalFilePicker *>(picker.backend()));
    }
};

QTEST_MAIN(MediaTests)
#include "media_tests.moc"
