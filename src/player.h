#pragma once

#include <QObject>
#include <QStringList>
#include <QQmlPropertyMap>
#include <QUrl>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

struct mpv_handle;

// QQmlPropertyMap's one-argument constructor is deprecated in Qt 6.
class LivePropertyMap : public QQmlPropertyMap {
    Q_OBJECT
public:
    explicit LivePropertyMap(QObject *parent = nullptr) : QQmlPropertyMap(this, parent) {}
};
struct mpv_event_property;

// The playback engine: one libmpv instance, created the first time something
// is opened so the window comes up without waiting on decoder probing. Its
// state reaches QML as properties that mpv pushes to us (never polled), and
// anything not covered by a typed property is reachable through get/set/
// command and the live `props` map.
class Player : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(bool renderReady READ renderReady NOTIFY renderReadyChanged)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY hasMediaChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    Q_PROPERTY(QString path READ path NOTIFY pathChanged)
    Q_PROPERTY(QVariantList tracks READ tracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY chaptersChanged)
    Q_PROPERTY(int chapter READ chapter NOTIFY chapterChanged)
    Q_PROPERTY(double abLoopA READ abLoopA NOTIFY abLoopChanged)
    Q_PROPERTY(double abLoopB READ abLoopB NOTIFY abLoopChanged)
    Q_PROPERTY(bool hasVideo READ hasVideo NOTIFY videoParamsChanged)
    // Audio without pictures plays with sound waves drawn in these colors
    // (left to right), when `waves` is on.
    Q_PROPERTY(bool waves READ waves WRITE setWaves NOTIFY wavesChanged)
    Q_PROPERTY(QStringList waveColors READ waveColors WRITE setWaveColors NOTIFY wavesChanged)
    Q_PROPERTY(bool visualizing READ visualizing NOTIFY visualizingChanged)
    // True when mpv draws the waves itself (streams), as video.
    Q_PROPERTY(bool mpvWaves READ mpvWaves NOTIFY visualizingChanged)
    // How the window draws it: "pulse", "track", "dots", "bars", "line" or "mountain".
    Q_PROPERTY(QString waveStyle READ waveStyle WRITE setWaveStyle NOTIFY wavesChanged)
    // The embedded cover of the current audio file, as a file URL, or "".
    Q_PROPERTY(QString coverArt READ coverArt NOTIFY coverArtChanged)
    Q_PROPERTY(int videoWidth READ videoWidth NOTIFY videoParamsChanged)
    Q_PROPERTY(int videoHeight READ videoHeight NOTIFY videoParamsChanged)
    Q_PROPERTY(bool buffering READ buffering NOTIFY bufferingChanged)
    Q_PROPERTY(double cacheAhead READ cacheAhead NOTIFY cacheAheadChanged)
    Q_PROPERTY(bool seeking READ seeking NOTIFY seekingChanged)
    Q_PROPERTY(QString hwdec READ hwdec NOTIFY hwdecChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QQmlPropertyMap *props READ props CONSTANT)

public:
    explicit Player(QObject *parent = nullptr);
    ~Player() override;

    // The handle mpv renders through; null until something was opened.
    mpv_handle *handle() const { return m_mpv; }

    bool active() const { return m_mpv != nullptr; }
    bool renderReady() const { return m_renderReady; }
    bool hasMedia() const { return m_hasMedia; }
    bool paused() const { return m_paused; }
    double position() const { return m_position; }
    double duration() const { return m_duration; }
    double volume() const { return m_volume; }
    bool muted() const { return m_muted; }
    double speed() const { return m_speed; }
    QString title() const { return m_title; }
    QString path() const { return m_path; }
    QVariantList tracks() const { return m_tracks; }
    QVariantList chapters() const { return m_chapters; }
    int chapter() const { return m_chapter; }
    double abLoopA() const { return m_abA; }
    double abLoopB() const { return m_abB; }
    bool hasVideo() const { return m_videoWidth > 0 && !m_visualizing; }
    bool waves() const { return m_waves; }
    void setWaves(bool on);
    QStringList waveColors() const { return m_waveColors; }
    void setWaveColors(const QStringList &colors);
    bool visualizing() const { return m_visualizing; }
    bool mpvWaves() const { return m_mpvWaves; }
    QString waveStyle() const { return m_waveStyle; }
    void setWaveStyle(const QString &style);
    QString coverArt() const { return m_coverArt; }
    int videoWidth() const { return m_videoWidth; }
    int videoHeight() const { return m_videoHeight; }
    bool buffering() const { return m_buffering; }
    double cacheAhead() const { return m_cacheAhead; }
    bool seeking() const { return m_seeking; }
    QString hwdec() const { return m_hwdec; }
    QString error() const { return m_error; }
    QQmlPropertyMap *props() { return &m_props; }

    void setPaused(bool paused);
    void setVolume(double volume);
    void setMuted(bool muted);
    void setSpeed(double speed);

    // Opens a file path, file:// URL or network URL. `start` in seconds, or
    // negative to start at the beginning.
    Q_INVOKABLE void open(const QString &location, double start = -1);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void togglePause();
    // Absolute seek. `exact` false snaps to a keyframe, which is what a drag
    // on the seek bar wants: it answers at once instead of decoding up to the
    // exact frame for every pixel moved.
    Q_INVOKABLE void seek(double seconds, bool exact = true);
    Q_INVOKABLE void seekRelative(double seconds, bool exact = false);
    Q_INVOKABLE void frameStep(bool backwards = false);
    Q_INVOKABLE void setTrack(const QString &type, const QVariant &id);
    Q_INVOKABLE void setChapter(int index);
    // Cycles A -> B -> clear like a classic player's A-B repeat key.
    Q_INVOKABLE void cycleAbLoop();
    Q_INVOKABLE void clearAbLoop();
    // Saves a screenshot to the given folder (created if missing) and returns
    // nothing: mpv reports success or failure through `message`.
    Q_INVOKABLE void screenshot(const QString &folder, bool withSubtitles = true);
    Q_INVOKABLE void addSubtitle(const QString &location);
    Q_INVOKABLE void addAudio(const QString &location);

    // Called (from any thread) by a video surface once its mpv render
    // context exists. mpv picks its video output when a file starts, so the
    // first file waits for this; otherwise it would play without picture.
    Q_INVOKABLE void renderContextReady();

    // Generic access for everything else (filters, video adjustments, sub
    // styling). `set` and `command` are asynchronous so they never stall the
    // GUI thread behind a busy decoder.
    Q_INVOKABLE QVariant get(const QString &name) const;
    Q_INVOKABLE void set(const QString &name, const QVariant &value);
    Q_INVOKABLE void command(const QVariantList &args);
    // Makes `props[name]` follow mpv's property live.
    Q_INVOKABLE void observe(const QString &name);

signals:
    void activeChanged();
    void renderReadyChanged();
    void wavesChanged();
    void visualizingChanged();
    void coverArtChanged();
    void hasMediaChanged();
    void pausedChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void mutedChanged();
    void speedChanged();
    void titleChanged();
    void pathChanged();
    void tracksChanged();
    void chaptersChanged();
    void chapterChanged();
    void abLoopChanged();
    void videoParamsChanged();
    void bufferingChanged();
    void cacheAheadChanged();
    void seekingChanged();
    void hwdecChanged();
    void errorChanged();
    // A new file has started playing.
    void fileLoaded();
    // Render callbacks target the player, which outlives both video surfaces.
    void videoUpdateRequested();
    // The file played to its end (not stopped, not replaced).
    void endReached();
    // A short notice worth showing on screen, already in the user's language.
    void message(const QString &text);
    // Emitted with the current position just before a file is replaced or
    // stopped, so resume positions can be saved.
    void aboutToUnload(const QString &path, double position, double duration);

private:
    bool ensure();
    void drainEvents();
    void handleProperty(const mpv_event_property *property);
    void setError(const QString &error);

    void loadNow(const QString &target, double start);
    // Looks for subtitles in the download's Subs/ folders, off the GUI
    // thread, and adds them to the file that is playing.
    void findSubtitles();
    void addFoundSubtitles(const QString &forPath, const QList<QPair<QString, QString>> &found, int best);

    mpv_handle *m_mpv = nullptr;
    bool m_renderReady = false;
    QString m_pendingTarget;
    double m_pendingStart = -1;
    LivePropertyMap m_props;
    QStringList m_observed;

    bool m_hasMedia = false;
    bool m_paused = false;
    double m_position = 0;
    double m_duration = 0;
    double m_volume = 100;
    bool m_muted = false;
    double m_speed = 1;
    QString m_title;
    QString m_path;
    QVariantList m_tracks;
    QVariantList m_chapters;
    int m_chapter = -1;
    double m_abA = -1;
    double m_abB = -1;
    int m_videoWidth = 0;
    int m_videoHeight = 0;
    bool m_buffering = false;
    double m_cacheAhead = 0;
    bool m_seeking = false;
    bool m_eof = false;
    bool m_endReported = false;
    bool m_manualPause = false;
    bool m_changingFile = false;
    bool m_waves = true;
    bool m_visualizing = false;
    QStringList m_waveColors{"#2f6bff", "#8fb4ff", "#f3b7f0", "#ff8a4a"};
    QString m_waveStyle = QStringLiteral("pulse");
    bool m_mpvWaves = false;
    QString m_coverArt;
    void updateWaves();
    void extractCover(const QString &path);
    void setCoverArt(const QString &url);
    QString m_hwdec;
    QString m_error;
};
