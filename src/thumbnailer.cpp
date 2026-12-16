#include "thumbnailer.h"

#include "player.h"

#include <QCache>
#include <QCryptographicHash>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QImage>
#include <QTransform>
#include <QMetaObject>
#include <QMutex>
#include <QMutexLocker>
#include <QQuickImageProvider>
#include <QUrl>
#include <algorithm>
#include <clocale>
#include <cmath>
#include <cstring>
#include <mpv/client.h>
#include <thread>

#ifdef Q_OS_LINUX
#include <sys/resource.h>
#include <unistd.h>
#endif

namespace {

constexpr int kWidth = 160;
// The tallest a frame gets (portrait video): a square, never a tower.
constexpr int kMaxHeight = 160;
// A frame for every point of this grid is made in the background once the
// file has been open this long and nothing is asked for.
constexpr int kPrefetchCount = 48;
constexpr qint64 kPrefetchDelayMs = 1200;

const QString kScheme = QStringLiteral("image://thumb/");

// Every Thumbnailer and every provider share one cache, so the provider the
// engine owns needs no pointer back to the object that fills it.
struct Cache {
    QMutex mutex;
    QCache<QString, QImage> images{Thumbnailer::cacheSize};
};

Cache &cache() {
    static Cache instance;
    return instance;
}

QString cacheKey(const QString &sourceKey, qint64 ms) { return sourceKey + '/' + QString::number(ms); }

bool cached(const QString &key) {
    QMutexLocker lock(&cache().mutex);
    return cache().images.contains(key);
}

class ThumbnailProvider : public QQuickImageProvider {
public:
    ThumbnailProvider() : QQuickImageProvider(QQmlImageProviderBase::Image) {}

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override {
        QImage image = Thumbnailer::cachedImage(id);
        if (!image.isNull() && requestedSize.isValid() && requestedSize != image.size())
            image = image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        if (size)
            *size = image.size();
        return image;
    }
};

bool isAudioOnlyName(const QString &path) {
    static const QStringList audio = {"aac", "aiff", "alac", "ape", "flac", "m4a", "mka", "mp3", "oga",
                                      "ogg", "opus", "wav", "wma", "wv", "dsf", "m3u", "m3u8", "pls", "cue"};
    return audio.contains(QFileInfo(path).suffix().toLower());
}

QImage fromScreenshot(const mpv_node &node) {
    if (node.format != MPV_FORMAT_NODE_MAP)
        return {};
    qint64 w = 0, h = 0, stride = 0;
    const mpv_byte_array *data = nullptr;
    for (int i = 0; i < node.u.list->num; ++i) {
        const char *key = node.u.list->keys[i];
        const mpv_node &value = node.u.list->values[i];
        if (!std::strcmp(key, "w"))
            w = value.u.int64;
        else if (!std::strcmp(key, "h"))
            h = value.u.int64;
        else if (!std::strcmp(key, "stride"))
            stride = value.u.int64;
        else if (!std::strcmp(key, "data") && value.format == MPV_FORMAT_BYTE_ARRAY)
            data = value.u.ba;
    }
    if (w <= 0 || h <= 0 || !data || stride < w * 4 || qint64(data->size) < stride * h)
        return {};
    // bgr0 is QImage's RGB32 in memory on little-endian machines.
    QImage image(int(w), int(h), QImage::Format_RGB32);
    for (int y = 0; y < h; ++y)
        std::memcpy(image.scanLine(y), static_cast<const char *>(data->data) + y * stride, size_t(w) * 4);
    return image;
}

} // namespace

// State the GUI thread and the worker share, behind `mutex`. The worker
// sleeps in mpv_wait_event; the GUI wakes it with mpv_wakeup.
struct ThumbnailerShared {
    QMutex mutex;
    mpv_handle *mpv = nullptr;
    bool quit = false;
    bool failed = false;
    quint64 generation = 0;
    QString path;
    QString sourceKey;
    double duration = 0;
    bool hasRequest = false;
    qint64 requestMs = 0;
    Thumbnailer *owner = nullptr;
    std::thread thread;

    void wake() {
        if (mpv)
            mpv_wakeup(mpv);
    }

    void run();
    // Hands results to the GUI thread; dropped if the Thumbnailer is gone.
    void postLoaded(quint64 generation, bool hasVideo, double duration) {
        Thumbnailer *target = owner;
        QMetaObject::invokeMethod(target, [target, generation, hasVideo, duration] {
            target->workerLoaded(generation, hasVideo, duration);
        }, Qt::QueuedConnection);
    }
    void postFrame(quint64 generation, qint64 ms) {
        Thumbnailer *target = owner;
        QMetaObject::invokeMethod(target, [target, generation, ms] { target->workerFrame(generation, ms); },
                                  Qt::QueuedConnection);
    }
};

namespace {

// The worker's own state, never touched by the GUI thread.
class Worker {
public:
    explicit Worker(ThumbnailerShared *shared) : s(shared) {}
    void run();

private:
    enum Wait { Got, Interrupted, Failed, TimedOut };
    bool create();
    // Reads events until `target` arrives. Gives up when the source changes
    // or the app quits (Interrupted), on an error end of file (Failed), or
    // after `timeout` seconds.
    Wait waitFor(mpv_event_id target, double timeout);
    void load(quint64 generation, const QString &path, const QString &key);
    QImage grab(qint64 ms);
    void post(bool request, qint64 ms);
    void postLoaded(bool hasVideo, double duration);
    double gridStep() const;

    ThumbnailerShared *s;
    mpv_handle *m = nullptr;
    quint64 m_generation = 0;
    QString m_key;
    bool m_ok = false;
    double m_duration = 0;
    double m_aspect = 0;
    qint64 m_rotate = 0;
    QList<qint64> m_prefetch;
    QElapsedTimer m_loadedFor;
};

bool Worker::create() {
#ifdef Q_OS_LINUX
    // Linux keeps niceness per thread, and the threads mpv starts from here
    // inherit it: previews yield the CPU to playback and the UI.
    setpriority(PRIO_PROCESS, gettid(), 10);
#endif
    m = mpv_create();
    if (!m)
        return false;
    auto opt = [this](const char *name, const char *value) { mpv_set_option_string(m, name, value); };
    opt("config", "no");
    opt("terminal", "no");
    opt("load-scripts", "no");
    opt("ytdl", "no");
    opt("osc", "no");
    opt("input-default-bindings", "no");
    opt("input-vo-keyboard", "no");
    opt("stop-screensaver", "no");
    opt("resume-playback", "no");
    opt("save-position-on-quit", "no");
    // No window, no sound, no subtitles: only decoded frames.
    opt("vo", "null");
    opt("ao", "null");
    opt("aid", "no");
    opt("sid", "no");
    opt("sub-auto", "no");
    opt("audio-file-auto", "no");
    opt("audio-display", "no");
    opt("idle", "yes");
    opt("pause", "yes");
    opt("keep-open", "always");
    // Software decoding keeps the GPU's decoder for playback; a keyframe
    // seek decodes one frame instead of everything up to the exact time.
    opt("hwdec", "no");
    opt("hr-seek", "no");
    opt("vd-lavc-threads", "4");
    opt("vd-lavc-fast", "yes");
    opt("vd-lavc-skiploopfilter", "all");
    // Nothing is read ahead: each seek reads only what one frame needs.
    opt("cache", "no");
    opt("demuxer-readahead-secs", "0");
    opt("demuxer-max-back-bytes", "0");
    opt("vf", "scale=w=160:h=160:force_original_aspect_ratio=decrease:force_divisible_by=2:flags=bilinear");
    if (mpv_initialize(m) < 0) {
        mpv_terminate_destroy(m);
        m = nullptr;
        return false;
    }
    return true;
}

Worker::Wait Worker::waitFor(mpv_event_id target, double timeout) {
    QElapsedTimer clock;
    clock.start();
    for (;;) {
        const double left = timeout - clock.elapsed() / 1000.0;
        if (left <= 0)
            return TimedOut;
        mpv_event *event = mpv_wait_event(m, left);
        if (event->event_id == target)
            return Got;
        if (event->event_id == MPV_EVENT_END_FILE) {
            const auto *end = static_cast<mpv_event_end_file *>(event->data);
            if (end && end->reason == MPV_END_FILE_REASON_ERROR)
                return Failed;
        }
        if (event->event_id == MPV_EVENT_NONE || event->event_id == MPV_EVENT_SHUTDOWN) {
            QMutexLocker lock(&s->mutex);
            if (s->quit || s->generation != m_generation)
                return Interrupted;
        }
    }
}

double Worker::gridStep() const {
    double duration;
    {
        QMutexLocker lock(&s->mutex);
        duration = s->duration > 0 ? s->duration : m_duration;
    }
    return std::max(1.0, duration / 300.0);
}

void Worker::load(quint64 generation, const QString &path, const QString &key) {
    m_generation = generation;
    m_key = key;
    m_ok = false;
    m_duration = 0;
    m_aspect = 0;
    m_rotate = 0;
    m_prefetch.clear();
    if (path.isEmpty()) {
        const char *stop[] = {"stop", nullptr};
        mpv_command(m, stop);
        return;
    }
    const QByteArray file = path.toUtf8();
    const char *args[] = {"loadfile", file.constData(), "replace", nullptr};
    mpv_command(m, args);

    Wait wait = waitFor(MPV_EVENT_FILE_LOADED, 10);
    if (wait == Interrupted)
        return;
    bool hasVideo = false;
    if (wait == Got) {
        // A cover picture or a still image is no video to preview.
        char *image = mpv_get_property_string(m, "current-tracks/video/image");
        hasVideo = image && std::strcmp(image, "no") == 0;
        mpv_free(image);
        mpv_get_property(m, "duration", MPV_FORMAT_DOUBLE, &m_duration);
    }
    if (hasVideo) {
        // The first frame shows the decoder works before anyone waits on it.
        wait = waitFor(MPV_EVENT_PLAYBACK_RESTART, 10);
        if (wait == Interrupted)
            return;
        hasVideo = wait == Got;
        mpv_get_property(m, "video-params/aspect", MPV_FORMAT_DOUBLE, &m_aspect);
        mpv_get_property(m, "video-params/rotate", MPV_FORMAT_INT64, &m_rotate);
    }
    m_ok = hasVideo;
    postLoaded(hasVideo, m_duration);
    if (!m_ok)
        return;

    // A coarse grid, coarsest first, so a few previews exist all along the
    // bar early on and the gaps fill in after.
    const double step = gridStep();
    const int count = int(std::min<double>(kPrefetchCount, std::floor(m_duration / step)));
    QList<qint64> order;
    for (int stride = 32; stride >= 1; stride /= 2)
        for (int i = 0; i < count; i += stride)
            if (!order.contains(i))
                order << i;
    for (int i : order) {
        const double t = std::round((m_duration * i / count) / step) * step;
        m_prefetch << qRound64(t * 1000);
    }
    m_loadedFor.start();
}

QImage Worker::grab(qint64 ms) {
    const QByteArray time = QByteArray::number(ms / 1000.0, 'f', 3);
    const char *seek[] = {"seek", time.constData(), "absolute+keyframes", nullptr};
    if (mpv_command(m, seek) < 0)
        return {};
    const Wait wait = waitFor(MPV_EVENT_PLAYBACK_RESTART, 5);
    if (wait == Failed) {
        m_ok = false;
        postLoaded(false, m_duration);
    }
    if (wait != Got)
        return {};
    const char *shot[] = {"screenshot-raw", "video", "bgr0", nullptr};
    mpv_node result;
    if (mpv_command_ret(m, shot, &result) < 0)
        return {};
    QImage image = fromScreenshot(result);
    mpv_free_node_contents(&result);
    if (image.isNull())
        return image;
    // Phone video stores its frames sideways with a rotation flag, which a
    // raw screenshot without a video output leaves to us.
    const bool sideways = m_rotate % 180 != 0;
    if (m_rotate % 360 != 0)
        image = image.transformed(QTransform().rotate(double(m_rotate)));
    // The scale filter works in stored pixels; anamorphic video (DVDs, some
    // broadcasts) needs its display aspect put back.
    const double aspect = m_aspect > 0 && sideways ? 1 / m_aspect : m_aspect;
    if (aspect > 0) {
        QSize want(kWidth, int(std::lround(kWidth / aspect / 2.0)) * 2);
        if (want.height() > kMaxHeight)
            want = QSize(int(std::lround(kMaxHeight * aspect / 2.0)) * 2, kMaxHeight);
        if (std::abs(want.width() - image.width()) > 2 || std::abs(want.height() - image.height()) > 2)
            image = image.scaled(want, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    return image;
}

void Worker::postLoaded(bool hasVideo, double duration) {
    s->postLoaded(m_generation, hasVideo, duration);
}

void Worker::post(bool request, qint64 ms) {
    if (!request)
        return;
    s->postFrame(m_generation, ms);
}

void Worker::run() {
    const bool ok = create();
    {
        QMutexLocker lock(&s->mutex);
        s->mpv = m;
        s->failed = !ok;
    }
    if (!ok) {
        m_generation = 0;
        postLoaded(false, 0);
        return;
    }

    for (;;) {
        bool request = false;
        bool prefetch = false;
        qint64 ms = 0;
        quint64 generation = 0;
        QString path, key;
        {
            QMutexLocker lock(&s->mutex);
            if (s->quit)
                break;
            generation = s->generation;
            if (generation != m_generation) {
                path = s->path;
                key = s->sourceKey;
            } else if (m_ok && s->hasRequest) {
                request = true;
                ms = s->requestMs;
                s->hasRequest = false;
            }
        }
        if (generation != m_generation) {
            load(generation, path, key);
            continue;
        }
        if (!request && m_ok && !m_prefetch.isEmpty() && m_loadedFor.elapsed() >= kPrefetchDelayMs) {
            prefetch = true;
            ms = m_prefetch.takeFirst();
        }
        if (request || prefetch) {
            const QString entry = cacheKey(m_key, ms);
            if (!cached(entry)) {
                const QImage image = grab(ms);
                if (image.isNull())
                    continue;
                QMutexLocker lock(&cache().mutex);
                cache().images.insert(entry, new QImage(image));
            }
            post(request, ms);
            continue;
        }
        // Idle: sleep until woken, or until the prefetch may begin.
        double timeout = -1;
        if (m_ok && !m_prefetch.isEmpty())
            timeout = std::max<qint64>(1, kPrefetchDelayMs - m_loadedFor.elapsed()) / 1000.0;
        mpv_wait_event(m, timeout);
    }

    {
        QMutexLocker lock(&s->mutex);
        s->mpv = nullptr;
    }
    mpv_terminate_destroy(m);
}

} // namespace

void ThumbnailerShared::run() {
    Worker worker(this);
    worker.run();
}

Thumbnailer::Thumbnailer(QObject *parent) : QObject(parent), m_shared(std::make_shared<ThumbnailerShared>()) {
    m_shared->owner = this;
}

Thumbnailer::~Thumbnailer() {
    {
        QMutexLocker lock(&m_shared->mutex);
        m_shared->quit = true;
        m_shared->wake();
    }
    if (m_shared->thread.joinable())
        m_shared->thread.join();
}

void Thumbnailer::attach(Player *player) {
    auto follow = [this, player] { setSource(player->path()); };
    connect(player, &Player::pathChanged, this, follow);
    connect(player, &Player::fileLoaded, this, follow);
    connect(player, &Player::durationChanged, this, [this, player] { setDuration(player->duration()); });
}

QQuickImageProvider *Thumbnailer::provider() { return new ThumbnailProvider; }

QImage Thumbnailer::cachedImage(const QString &urlOrId) {
    const QString id = urlOrId.startsWith(kScheme) ? urlOrId.mid(kScheme.size()) : urlOrId;
    QMutexLocker lock(&cache().mutex);
    const QImage *image = cache().images.object(id);
    return image ? *image : QImage();
}

double Thumbnailer::step() const { return std::max(1.0, m_duration / 300.0); }

double Thumbnailer::snap(double seconds) const {
    if (!std::isfinite(seconds) || seconds < 0)
        seconds = 0;
    const double grid = step();
    double snapped = std::round(seconds / grid) * grid;
    // The last grid point can lie past the end, where no frame is.
    if (m_duration > 0 && snapped >= m_duration)
        snapped = std::max(0.0, std::floor((m_duration - 0.001) / grid) * grid);
    return snapped;
}

qint64 Thumbnailer::keyFor(double seconds) const { return qRound64(snap(seconds) * 1000); }

QString Thumbnailer::urlFor(qint64 ms) const { return kScheme + cacheKey(m_sourceKey, ms); }

void Thumbnailer::setSource(const QString &location) {
    const QUrl url(location);
    QString path;
    if (url.isLocalFile())
        path = url.toLocalFile();
    else if (url.scheme().isEmpty())
        path = location;
    // Network streams have no cheap random access: no previews for them.

    QString key;
    if (!path.isEmpty()) {
        const QFileInfo info(path);
        if (!info.isFile() || isAudioOnlyName(path)) {
            path.clear();
        } else {
            // The file's identity, so a file replaced under the same name
            // never shows the old frames.
            const QByteArray identity = info.absoluteFilePath().toUtf8() + '\n' + QByteArray::number(info.size())
                                        + '\n' + QByteArray::number(info.lastModified().toMSecsSinceEpoch());
            key = QString::fromLatin1(QCryptographicHash::hash(identity, QCryptographicHash::Sha1).toHex().left(16));
        }
    }
    if (key == m_sourceKey && location == m_source)
        return;

    const bool sourceChangedNow = location != m_source;
    m_source = location;
    m_sourceKey = key;
    ++m_generation;
    setReady(false);
    if (m_duration != 0) {
        m_duration = 0;
        emit durationChanged();
    }
    if (sourceChangedNow)
        emit sourceChanged();

    QMutexLocker lock(&m_shared->mutex);
    m_shared->generation = m_generation;
    m_shared->path = path;
    m_shared->sourceKey = key;
    m_shared->duration = 0;
    m_shared->hasRequest = false;
    if (path.isEmpty() && !m_shared->thread.joinable())
        return;
    if (!m_shared->thread.joinable()) {
        // mpv refuses to start unless numbers parse the C way.
        std::setlocale(LC_NUMERIC, "C");
        m_shared->thread = std::thread([shared = m_shared.get()] { shared->run(); });
    }
    m_shared->wake();
}

void Thumbnailer::setDuration(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0)
        seconds = 0;
    if (qFuzzyCompare(1 + m_duration, 1 + seconds))
        return;
    m_duration = seconds;
    {
        QMutexLocker lock(&m_shared->mutex);
        m_shared->duration = seconds;
    }
    emit durationChanged();
}

QString Thumbnailer::cachedUrl(double seconds) const {
    if (m_sourceKey.isEmpty())
        return {};
    const qint64 ms = keyFor(seconds);
    return cached(cacheKey(m_sourceKey, ms)) ? urlFor(ms) : QString();
}

void Thumbnailer::request(double seconds) {
    if (m_sourceKey.isEmpty())
        return;
    const qint64 ms = keyFor(seconds);
    if (cached(cacheKey(m_sourceKey, ms))) {
        emit thumbnailReady(ms / 1000.0, urlFor(ms));
        return;
    }
    // Only the newest request waits: hovering across the bar replaces it.
    QMutexLocker lock(&m_shared->mutex);
    if (m_shared->failed)
        return;
    m_shared->requestMs = ms;
    m_shared->hasRequest = true;
    m_shared->wake();
}

void Thumbnailer::workerLoaded(quint64 generation, bool hasVideo, double duration) {
    if (generation != m_generation)
        return;
    if (duration > 0 && m_duration <= 0)
        setDuration(duration);
    setReady(hasVideo);
}

void Thumbnailer::workerFrame(quint64 generation, qint64 ms) {
    if (generation != m_generation)
        return;
    emit thumbnailReady(ms / 1000.0, urlFor(ms));
}

void Thumbnailer::setReady(bool ready) {
    if (m_ready == ready)
        return;
    m_ready = ready;
    emit readyChanged();
}
