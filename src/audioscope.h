#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantList>
#include <QVector>

class Player;
class QProcess;

// The sound behind the visualizer. For a local audio file it decodes the
// whole track once, in the background, to a low-rate mono copy (FFmpeg, about
// half a second for a song), then at up to 60 frames a second reads the slice
// at the playback position and turns it into what the styles draw:
//   levels    the spectrum in `bands` log-spaced bands, 0..1, smoothed;
//   wave      the waveform under the playhead, -1..1;
//   overview  the loudness of the whole track in `overviewSize` steps, 0..1.
// Nothing runs while paused, hidden or playing video.
class AudioScope : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(QVariantList levels READ levels NOTIFY frame)
    Q_PROPERTY(QVariantList wave READ wave NOTIFY frame)
    Q_PROPERTY(QVariantList overview READ overview NOTIFY overviewChanged)
    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)

public:
    static constexpr int kRate = 11025;
    static constexpr int kWindow = 2048;
    static constexpr int kBands = 48;
    static constexpr int kWavePoints = 192;
    static constexpr int kOverview = 240;

    explicit AudioScope(QObject *parent = nullptr);
    ~AudioScope() override;

    void attach(Player *player);

    bool ready() const { return m_ready; }
    QVariantList levels() const { return m_levelList; }
    QVariantList wave() const { return m_waveList; }
    QVariantList overview() const { return m_overviewList; }
    bool running() const { return m_running; }
    void setRunning(bool running);

    // Analysis on its own, for tests: the bands and waveform at `seconds`.
    void setSamples(const QVector<qint16> &samples);
    void analyze(double seconds);

signals:
    void readyChanged();
    void frame();
    void overviewChanged();
    void runningChanged();

private:
    void load(const QString &path);
    void stopDecoder();
    void tick();
    void updateTimer();
    void buildOverview();
    void clear();

    QPointer<Player> m_player;
    QProcess *m_decoder = nullptr;
    QVector<qint16> m_samples;
    QByteArray m_pending;
    QString m_path;
    bool m_ready = false;
    bool m_running = false;
    bool m_decoded = false;
    QTimer m_timer;
    QElapsedTimer m_since;      // since the last position report
    double m_lastPosition = 0;

    QVector<float> m_levels;
    QVariantList m_levelList;
    QVariantList m_waveList;
    QVariantList m_overviewList;
    float m_gain = 1;           // follows the loudness, so quiet tracks still move
};
