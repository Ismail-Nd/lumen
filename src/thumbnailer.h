#pragma once

#include <QObject>
#include <QString>
#include <memory>

class Player;
class QQuickImageProvider;
class QImage;
struct ThumbnailerShared;

// Seek-bar hover previews. A second, headless libmpv instance on its own
// thread (software decoding, no audio, keyframe seeks, a 160 px scale filter)
// grabs a frame for a time and caches it; playback never waits on it. A miss
// costs one keyframe seek and decode (~40 ms for 1080p H.264), a hit is
// answered synchronously.
//
// Times snap to a grid of max(1 s, duration / 300) so neighbouring hovers
// share a frame, only the newest pending request is decoded (a fast sweep
// across the bar doesn't queue up), and once a file has been open a moment a
// coarse grid is prefetched while nothing else is asked for.
//
// Images are served at image://thumb/<source-hash>/<ms> by `provider()`,
// which the app registers with `engine.addImageProvider("thumb", ...)`.
class Thumbnailer : public QObject {
    Q_OBJECT
    // True once the current source is known to have a video track to preview.
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(QString source READ source NOTIFY sourceChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    // max(1, duration / 300): the spacing of the times frames are made for.
    Q_PROPERTY(double step READ step NOTIFY durationChanged)

public:
    explicit Thumbnailer(QObject *parent = nullptr);
    ~Thumbnailer() override;

    bool ready() const { return m_ready; }
    QString source() const { return m_source; }
    double duration() const { return m_duration; }
    double step() const;

    // A local path or file:// URL. Network streams, audio-only files and an
    // empty string leave the thumbnailer not ready (and idle).
    Q_INVOKABLE void setSource(const QString &location);
    // Asks for the frame nearest `seconds`. Answers with thumbnailReady,
    // at once when it is cached. The seconds in the answer are the snapped
    // time, which `snap()` gives too.
    Q_INVOKABLE void request(double seconds);
    // The URL of a cached frame for `seconds`, or "" — lets QML show
    // something immediately.
    Q_INVOKABLE QString cachedUrl(double seconds) const;
    Q_INVOKABLE double snap(double seconds) const;
    // Overrides the duration the worker reads from the file (the player
    // knows it first for some streams).
    Q_INVOKABLE void setDuration(double seconds);

    // Follows the player: its file becomes the source, its duration the duration.
    void attach(Player *player);

    // A provider for image://thumb/... A new object each call (the engine
    // owns it); they all read the one process-wide cache.
    static QQuickImageProvider *provider();
    // The cached image behind an image://thumb URL or its id, null if gone.
    static QImage cachedImage(const QString &urlOrId);
    // Frames kept across all sources.
    static constexpr int cacheSize = 300;

signals:
    void readyChanged();
    void sourceChanged();
    void durationChanged();
    void thumbnailReady(double seconds, const QString &imageUrl);

private:
    friend struct ThumbnailerShared;
    void workerLoaded(quint64 generation, bool hasVideo, double duration);
    void workerFrame(quint64 generation, qint64 ms);
    void setReady(bool ready);
    QString urlFor(qint64 ms) const;
    qint64 keyFor(double seconds) const;

    std::shared_ptr<ThumbnailerShared> m_shared;
    QString m_source;
    QString m_sourceKey;
    quint64 m_generation = 0;
    double m_duration = 0;
    bool m_ready = false;
};
