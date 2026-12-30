#pragma once

#include <QObject>
#include <QPointer>
#include <vector>

class Player;
class Settings;
class QProcess;

// Lines a subtitle up with the speech in the video: decodes the audio, marks
// where people talk, and finds the shift (and, for subtitles made for another
// frame rate, the speed) that best matches the subtitle's cues to it. The
// subtitle file is then rewritten with the corrected times.
class SubtitleSync : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    // Align subtitles Lumen downloads by title (not matched to this file).
    Q_PROPERTY(bool automatic READ automatic WRITE setAutomatic NOTIFY automaticChanged)

public:
    explicit SubtitleSync(Settings *settings = nullptr, QObject *parent = nullptr);
    ~SubtitleSync() override;

    void attach(Player *player);
    bool busy() const { return m_busy; }
    QString status() const { return m_status; }
    double progress() const { return m_progress; }
    bool automatic() const { return m_automatic; }
    void setAutomatic(bool on);

    // Aligns the subtitle on screen.
    Q_INVOKABLE void alignCurrent();
    // Aligns the external SRT file at `path`, rewriting it.
    void alignFile(const QString &path);
    Q_INVOKABLE void cancel();

    struct Cue {
        qint64 start = 0; // ms
        qint64 end = 0;
        QString text;
    };
    static QList<Cue> parseSrt(const QByteArray &srt);
    static QByteArray writeSrt(const QList<Cue> &cues, bool utf8 = true);

    // 100 values a second: how much louder than its surroundings each 10 ms
    // of the speech band is. `samples` are mono 16-bit at 8 kHz.
    static constexpr int kRate = 8000;
    static constexpr int kFrame = kRate / 100;
    static std::vector<float> speechFrames(const qint16 *samples, qsizetype count);
    static std::vector<float> speechFeature(const std::vector<float> &energies);

    struct Fit {
        qint64 offset = 0; // ms added after scaling
        double ratio = 1.0; // times are multiplied by this first
        double confidence = 0; // how far the best match stands out; > ~8 is sure
    };
    // Below this the best match doesn't stand out enough to trust.
    static constexpr double kSure = 8.0;
    static Fit fit(const std::vector<float> &speech, const QList<Cue> &cues);
    static QList<Cue> apply(const QList<Cue> &cues, const Fit &fit);

signals:
    void changed();
    void automaticChanged();
    void message(const QString &text);

private:
    struct Job {
        QString video;
        QString subtitle; // a file to rewrite, or empty to add a new track
        QString language;
        QByteArray srt;
    };
    void run(Job job);
    void decode(const Job &job);
    void solve(const Job &job);
    void finish(const Job &job, const Fit &found, const QByteArray &srt);
    void setStatus(bool busy, const QString &text, double progress = 0);

    QPointer<Settings> m_settings;
    QPointer<Player> m_player;
    bool m_automatic = true;
    QProcess *m_decoder = nullptr;
    bool m_busy = false;
    QString m_status;
    double m_progress = 0;
    int m_generation = 0;
    // The last video's audio, so a second subtitle aligns at once.
    QString m_speechFor;
    std::vector<float> m_energies;
    QByteArray m_pending;
};
