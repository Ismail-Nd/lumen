#include <QTest>
#include <cmath>

#include "audioscope.h"

class AudioScopeTests : public QObject {
    Q_OBJECT
private slots:
    // A pure tone lights the band it falls in and leaves the far ones dark.
    void toneLightsItsBand() {
        AudioScope scope;
        QVector<qint16> samples(AudioScope::kRate * 2);
        for (int i = 0; i < samples.size(); ++i)
            samples[i] = qint16(16000 * std::sin(2 * M_PI * 440.0 * i / AudioScope::kRate));
        scope.setSamples(samples);
        for (int i = 0; i < 20; ++i)
            scope.analyze(1.0);
        const QVariantList levels = scope.levels();
        QCOMPARE(levels.size(), AudioScope::kBands);
        // 440 Hz sits about halfway up a 45 Hz to 5 kHz pitch scale.
        const int band = int(std::log(440.0 / 45) / std::log(5000.0 / 45) * AudioScope::kBands);
        QVERIFY2(levels[band].toDouble() > 0.6, qPrintable(QString::number(levels[band].toDouble())));
        QVERIFY(levels[0].toDouble() < 0.2);
        QVERIFY(levels[AudioScope::kBands - 1].toDouble() < 0.3);
        // The waveform swings both ways.
        double lo = 0, hi = 0;
        for (const QVariant &v : scope.wave()) {
            lo = std::min(lo, v.toDouble());
            hi = std::max(hi, v.toDouble());
        }
        QVERIFY(lo < -0.5 && hi > 0.5);
    }

    // Silence draws nothing; the overview follows loudness.
    void silenceAndOverview() {
        AudioScope scope;
        QVector<qint16> samples(AudioScope::kRate * 4, 0);
        for (int i = AudioScope::kRate * 2; i < samples.size(); ++i)
            samples[i] = qint16(12000 * std::sin(2 * M_PI * 220.0 * i / AudioScope::kRate));
        scope.setSamples(samples);
        scope.analyze(0.5);
        for (const QVariant &v : scope.levels())
            QCOMPARE(v.toDouble(), 0.0);
        const QVariantList overview = scope.overview();
        QCOMPARE(overview.size(), AudioScope::kOverview);
        QVERIFY(overview.first().toDouble() < 0.01);
        QVERIFY(overview.last().toDouble() > 0.9);
    }
};

QTEST_GUILESS_MAIN(AudioScopeTests)
#include "audioscope_tests.moc"
