#include <QRandomGenerator>
#include <QTest>

#include "subtitlesync.h"

namespace {
// A made-up film: lines of speech at irregular times, with background noise.
QList<SubtitleSync::Cue> script() {
    QList<SubtitleSync::Cue> cues;
    QRandomGenerator random(7);
    qint64 at = 20000;
    for (int i = 0; i < 300; ++i) {
        const qint64 length = 800 + random.bounded(2500);
        cues.append({at, at + length, QStringLiteral("Line %1").arg(i)});
        at += length + 300 + random.bounded(6000);
    }
    return cues;
}

std::vector<float> speechFor(const QList<SubtitleSync::Cue> &cues, qint64 lengthMs) {
    QRandomGenerator random(11);
    std::vector<float> energies(size_t(lengthMs / 10));
    for (float &e : energies)
        e = 40.0f + float(random.bounded(8.0));
    for (const auto &cue : cues)
        for (qint64 i = cue.start / 10; i < cue.end / 10 && i < qint64(energies.size()); ++i)
            energies[size_t(i)] += 12.0f + float(random.bounded(6.0));
    return SubtitleSync::speechFeature(energies);
}
} // namespace

class SubtitleSyncTests : public QObject {
    Q_OBJECT
private slots:
    void readsAndWritesSrt() {
        const QByteArray srt = "\xEF\xBB\xBF" "1\r\n00:00:01,500 --> 00:00:03,250\r\nHello\r\nthere\r\n\r\n2\r\n01:02:03.004 --> 01:02:04.5\r\nBye\r\n";
        const auto cues = SubtitleSync::parseSrt(srt);
        QCOMPARE(cues.size(), 2);
        QCOMPARE(cues[0].start, 1500);
        QCOMPARE(cues[0].end, 3250);
        QCOMPARE(cues[0].text, QString("Hello\nthere"));
        QCOMPARE(cues[1].start, 3723004);
        QCOMPARE(cues[1].end, 3724500);
        QCOMPARE(SubtitleSync::writeSrt(cues),
                 QByteArray("1\n00:00:01,500 --> 00:00:03,250\nHello\nthere\n\n2\n01:02:03,004 --> 01:02:04,500\nBye\n\n"));
    }

    void findsTheShift() {
        const auto truth = script();
        const auto speech = speechFor(truth, truth.last().end + 30000);
        SubtitleSync::Fit late;
        late.offset = 4370;
        const auto fit = SubtitleSync::fit(speech, SubtitleSync::apply(truth, late));
        QCOMPARE(fit.ratio, 1.0);
        QVERIFY2(std::abs(fit.offset + 4370) <= 20, qPrintable(QString::number(fit.offset)));
        QVERIFY(fit.confidence > SubtitleSync::kSure);
    }

    void findsTheFrameRate() {
        const auto truth = script();
        const auto speech = speechFor(truth, truth.last().end + 30000);
        // Timed for 25 fps, played at 23.976, and 2 s early.
        SubtitleSync::Fit wrong;
        wrong.ratio = 23.976 / 25.0;
        wrong.offset = -2000;
        const auto fit = SubtitleSync::fit(speech, SubtitleSync::apply(truth, wrong));
        QVERIFY(std::abs(fit.ratio - 25.0 / 23.976) < 1e-6);
        const auto fixed = SubtitleSync::apply(SubtitleSync::apply(truth, wrong), fit);
        QVERIFY2(std::abs(fixed[150].start - truth[150].start) <= 60, qPrintable(QString::number(fixed[150].start - truth[150].start)));
    }

    void doubtsAStranger() {
        auto other = script();
        QRandomGenerator random(99);
        for (auto &cue : other) {
            const qint64 move = random.bounded(20000);
            cue.start += move;
            cue.end += move;
        }
        const auto truth = script();
        const auto fit = SubtitleSync::fit(speechFor(truth, truth.last().end + 30000), other);
        QVERIFY2(fit.confidence < SubtitleSync::kSure, qPrintable(QString::number(fit.confidence)));
    }
};

QTEST_GUILESS_MAIN(SubtitleSyncTests)
#include "subtitlesync_tests.moc"
