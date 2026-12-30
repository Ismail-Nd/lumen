#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>
#include <zlib.h>

#include "onlinesubtitles.h"

namespace {
QByteArray result(const QString &file, const QString &name, const QString &year, const QString &downloads,
                  const QString &matched = "fulltext", const QString &kind = "movie", int season = 0, int episode = 0) {
    return QStringLiteral("{\"IDSubtitleFile\":\"%1\",\"SubFileName\":\"%1\",\"MovieName\":\"%2\",\"MovieYear\":\"%3\","
                          "\"SubDownloadsCnt\":\"%4\",\"MatchedBy\":\"%5\",\"MovieKind\":\"%6\",\"SeriesSeason\":\"%7\","
                          "\"SeriesEpisode\":\"%8\",\"SubFormat\":\"srt\",\"SubSumCD\":\"1\",\"ISO639\":\"en\","
                          "\"LanguageName\":\"English\",\"SubDownloadLink\":\"https://example.com/%1.gz\"}")
        .arg(file, name, year, downloads, matched, kind)
        .arg(season)
        .arg(episode)
        .toUtf8();
}
} // namespace

class OnlineSubtitlesTests : public QObject {
    Q_OBJECT
private slots:
    void guessesTitles() {
        auto g = OnlineSubtitles::guessFromFileName("/v/Digger (2026) [1080p]/Digger.2026.1080p.WEBRip.x264.AAC5.1-[YTS.GG].mp4");
        QCOMPARE(g.title, QString("Digger"));
        QCOMPARE(g.year, 2026);
        g = OnlineSubtitles::guessFromFileName("After.mp4");
        QCOMPARE(g.title, QString("After"));
        QCOMPARE(g.year, 0);
        g = OnlineSubtitles::guessFromFileName("The.Night.Shift.S02E05.720p.HDTV.x264.mkv");
        QCOMPARE(g.title, QString("The Night Shift"));
        QCOMPARE(g.season, 2);
        QCOMPARE(g.episode, 5);
        g = OnlineSubtitles::guessFromFileName("2001 A Space Journey (1968) BluRay.mkv");
        QCOMPARE(g.title, QString("2001 A Space Journey"));
        QCOMPARE(g.year, 1968);
        g = OnlineSubtitles::guessFromFileName("after 2019");
        QCOMPARE(g.title, QString("after"));
        QCOMPARE(g.year, 2019);
    }

    void hashesFiles() {
        QTemporaryDir dir;
        QFile file(dir.filePath("v.bin"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QByteArray data(200000, '\0');
        qToLittleEndian<quint64>(5, data.data());
        qToLittleEndian<quint64>(7, data.data() + data.size() - 8);
        file.write(data);
        file.close();
        // The size plus every word of both ends: 200000 + 5 + 7.
        QCOMPARE(OnlineSubtitles::fileHash(file.fileName()), QString("%1").arg(200012, 16, 16, QLatin1Char('0')));
        QVERIFY(OnlineSubtitles::fileHash(dir.filePath("missing")).isEmpty());
    }

    void ranksResults() {
        const QByteArray json = "[" + result("other", "After Everything", "2023", "900000") + "," +
                                result("cam", "After", "2019", "500000") + "," +
                                result("blu", "After", "2019", "400000") + "," +
                                result("exact", "After", "2019", "10", "moviehash") + "," +
                                result("cam", "After", "2019", "1") + "]";
        OnlineSubtitles::Guess guess;
        guess.title = "After";
        guess.year = 2019;
        const QVariantList ranked = OnlineSubtitles::rank(json, guess);
        QCOMPARE(ranked.size(), 4); // The duplicate is dropped.
        QCOMPARE(ranked[0].toMap()["id"].toString(), QString("exact"));
        QCOMPARE(ranked[1].toMap()["id"].toString(), QString("cam"));
        QVERIFY(ranked[1].toMap()["good"].toBool());
        QCOMPARE(ranked[3].toMap()["id"].toString(), QString("other"));
        QVERIFY(!ranked[3].toMap()["good"].toBool());
    }

    void ranksEpisodes() {
        const QByteArray json = "[" + result("e4", "\\\"Night Shift\\\" Four", "2015", "9000", "fulltext", "episode", 2, 4) +
                                "," + result("e5", "\\\"Night Shift\\\" Five", "2015", "10", "fulltext", "episode", 2, 5) + "]";
        OnlineSubtitles::Guess guess;
        guess.title = "Night Shift";
        guess.season = 2;
        guess.episode = 5;
        const QVariantList ranked = OnlineSubtitles::rank(json, guess);
        QCOMPARE(ranked[0].toMap()["id"].toString(), QString("e5"));
        QVERIFY(ranked[0].toMap()["good"].toBool());
        QVERIFY(!ranked[1].toMap()["good"].toBool());
    }

    void removesAds() {
        const QByteArray srt = "1\r\n00:00:01,000 --> 00:00:03,000\r\nWatch movies at www.example.com\r\n\r\n"
                               "2\r\n00:00:05,000 --> 00:00:07,000\r\nHello.\r\nHow are you?\r\n\r\n"
                               "3\r\n00:00:09,000 --> 00:00:10,000\r\nFine.\r\n";
        QCOMPARE(OnlineSubtitles::removeAds(srt),
                 QByteArray("1\n00:00:05,000 --> 00:00:07,000\nHello.\nHow are you?\n\n2\n00:00:09,000 --> 00:00:10,000\nFine.\n"));
    }

    void unzips() {
        const QByteArray text = "subtitle text";
        QByteArray packed(256, '\0');
        z_stream s{};
        QCOMPARE(deflateInit2(&s, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 16 + MAX_WBITS, 8, Z_DEFAULT_STRATEGY), Z_OK);
        s.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(text.constData()));
        s.avail_in = uInt(text.size());
        s.next_out = reinterpret_cast<Bytef *>(packed.data());
        s.avail_out = uInt(packed.size());
        QCOMPARE(deflate(&s, Z_FINISH), Z_STREAM_END);
        packed.resize(int(s.total_out));
        deflateEnd(&s);
        QCOMPARE(OnlineSubtitles::gunzip(packed), text);
        QVERIFY(OnlineSubtitles::gunzip("junk").isEmpty());
    }
};

QTEST_GUILESS_MAIN(OnlineSubtitlesTests)
#include "onlinesubtitles_tests.moc"
