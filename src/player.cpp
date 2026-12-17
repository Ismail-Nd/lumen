#include "player.h"

#include <QFile>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QFuture>
#include <QProcess>
#include <QStandardPaths>
#include <QMetaObject>
#include <QLocale>
#include <QSet>
#include <QThread>
#include "subtitlefinder.h"
#include <QTimer>
#include <clocale>
#include <mpv/client.h>

namespace {

QVariant fromNode(const mpv_node *node) {
    switch (node->format) {
    case MPV_FORMAT_STRING:
        return QString::fromUtf8(node->u.string);
    case MPV_FORMAT_FLAG:
        return bool(node->u.flag);
    case MPV_FORMAT_INT64:
        return qlonglong(node->u.int64);
    case MPV_FORMAT_DOUBLE:
        return node->u.double_;
    case MPV_FORMAT_NODE_ARRAY: {
        QVariantList list;
        for (int i = 0; i < node->u.list->num; ++i)
            list << fromNode(&node->u.list->values[i]);
        return list;
    }
    case MPV_FORMAT_NODE_MAP: {
        QVariantMap map;
        for (int i = 0; i < node->u.list->num; ++i)
            map.insert(QString::fromUtf8(node->u.list->keys[i]), fromNode(&node->u.list->values[i]));
        return map;
    }
    default:
        return {};
    }
}

// mpv wants option and property values as strings or typed nodes; strings
// cover every type it accepts, so values are sent in that form.
QByteArray toMpvString(const QVariant &value) {
    if (value.typeId() == QMetaType::Bool)
        return value.toBool() ? "yes" : "no";
    if (value.typeId() == QMetaType::Double || value.typeId() == QMetaType::Float)
        return QByteArray::number(value.toDouble(), 'g', 10);
    return value.toString().toUtf8();
}

// The properties with a typed Q_PROPERTY, observed by index.
const char *const kCore[] = {
    "pause", "time-pos", "duration", "volume", "mute", "speed", "media-title", "path",
    "track-list", "chapter-list", "chapter", "ab-loop-a", "ab-loop-b", "video-params",
    "paused-for-cache", "demuxer-cache-duration", "seeking", "hwdec-current", "eof-reached",
};
constexpr int kCoreCount = int(sizeof(kCore) / sizeof(kCore[0]));
constexpr quint64 kGenericBase = 1000;

double toSeconds(const QVariant &v) { return v.isValid() ? v.toDouble() : -1; }

} // namespace

Player::Player(QObject *parent) : QObject(parent) {}

Player::~Player() {
    if (m_mpv) {
        mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
        mpv_terminate_destroy(m_mpv);
    }
}

bool Player::ensure() {
    if (m_mpv)
        return true;
    // mpv parses numbers with the C locale and refuses to start otherwise;
    // Qt sets LC_NUMERIC from the environment when the app starts.
    std::setlocale(LC_NUMERIC, "C");
    m_mpv = mpv_create();
    if (!m_mpv) {
        setError(tr("The playback engine could not start."));
        return false;
    }
    auto opt = [this](const char *name, const char *value) { mpv_set_option_string(m_mpv, name, value); };
    opt("vo", "libmpv");
    // Hardware decoding where it is known to be safe; mpv falls back to the
    // CPU per file when the GPU can't take a codec.
    opt("hwdec", "auto-safe");
    opt("keep-open", "yes");
    opt("idle", "yes");
    opt("osc", "no");
    opt("input-default-bindings", "no");
    opt("input-vo-keyboard", "no");
    // LUMEN_DEBUG=1 prints mpv's own log, for diagnosing a file or a GPU.
    opt("terminal", qEnvironmentVariableIsSet("LUMEN_DEBUG") ? "yes" : "no");
    if (qEnvironmentVariableIsSet("LUMEN_DEBUG"))
        opt("msg-level", "all=v");
    opt("audio-client-name", "lumen");
    opt("title", "Lumen");
    opt("ytdl", "yes");
    // Fast, responsive seeking: a generous back buffer makes seeking
    // backwards inside what was already played instant, and hr-seek keeps
    // the frame-exact seeks the release of a drag asks for.
    opt("cache", "auto");
    opt("demuxer-max-bytes", "150MiB");
    opt("demuxer-max-back-bytes", "75MiB");
    opt("hr-seek", "default");
    opt("hr-seek-framedrop", "yes");
    opt("video-sync", "audio");
    opt("sub-auto", "fuzzy");
    opt("audio-file-auto", "fuzzy");
    opt("screenshot-format", "png");
    opt("screenshot-template", "lumen-%F-%wH.%wM.%wS-%n");
    opt("volume-max", "200");
    opt("sub-font-size", "46");
    opt("sub-outline-size", "2.5");
    opt("osd-level", "0");
    // Publish what is playing over MPRIS (shell media widgets, media keys)
    // when the mpv-mpris plugin is installed.
    for (const char *mpris : {"/usr/lib/mpv-mpris/mpris.so", "/etc/mpv/scripts/mpris.so"}) {
        if (QFile::exists(QString::fromLatin1(mpris))) {
            opt("scripts", mpris);
            break;
        }
    }

    opt("volume", QByteArray::number(m_volume).constData());
    opt("mute", m_muted ? "yes" : "no");
    opt("speed", QByteArray::number(m_speed).constData());

    if (mpv_initialize(m_mpv) < 0) {
        mpv_terminate_destroy(m_mpv);
        m_mpv = nullptr;
        setError(tr("The playback engine could not start."));
        return false;
    }

    for (int i = 0; i < kCoreCount; ++i)
        mpv_observe_property(m_mpv, quint64(i), kCore[i], MPV_FORMAT_NODE);
    for (int i = 0; i < m_observed.size(); ++i)
        mpv_observe_property(m_mpv, kGenericBase + quint64(i), m_observed[i].toUtf8().constData(), MPV_FORMAT_NODE);

    // mpv calls this from its own threads; the events themselves are read on
    // the GUI thread, where every property lives.
    mpv_set_wakeup_callback(
        m_mpv,
        [](void *self) {
            QMetaObject::invokeMethod(static_cast<Player *>(self), &Player::drainEvents, Qt::QueuedConnection);
        },
        this);
    emit activeChanged();
    return true;
}

void Player::open(const QString &location, double start) {
    if (location.isEmpty() || !ensure())
        return;
    if (m_hasMedia)
        emit aboutToUnload(m_path, m_position, m_duration);
    QString target = location;
    const QUrl url(location);
    if (url.isLocalFile())
        target = url.toLocalFile();
    setError({});
    if (!m_renderReady) {
        // The video surface is being created right now; it reports in within
        // a frame or two. Without one (no window), load anyway after a moment.
        const bool first = m_pendingTarget.isEmpty();
        m_pendingTarget = target;
        m_pendingStart = start;
        if (first)
            QTimer::singleShot(2000, this, [this] {
                if (!m_pendingTarget.isEmpty())
                    renderContextReady();
            });
        return;
    }
    loadNow(target, start);
}

void Player::renderContextReady() {
    if (QThread::currentThread() != thread()) {
        QMetaObject::invokeMethod(this, &Player::renderContextReady, Qt::QueuedConnection);
        return;
    }
    if (!m_renderReady) {
        m_renderReady = true;
        emit renderReadyChanged();
    }
    if (m_pendingTarget.isEmpty())
        return;
    const QString target = m_pendingTarget;
    m_pendingTarget.clear();
    loadNow(target, m_pendingStart);
}

void Player::loadNow(const QString &target, double start) {
    const QByteArray file = target.toUtf8();
    const QByteArray options = start > 0 ? "start=" + QByteArray::number(start, 'f', 3) : QByteArray();
    const char *args[] = {"loadfile", file.constData(), "replace", "-1", options.constData(), nullptr};
    if (options.isEmpty())
        args[3] = nullptr;
    m_changingFile = true;
    mpv_command_async(m_mpv, 0, args);
    // A keep-open pause may still be in the event queue when a user skips.
    setPaused(false);
}

void Player::stop() {
    m_pendingTarget.clear();
    m_changingFile = true;
    if (!m_mpv)
        return;
    if (m_hasMedia)
        emit aboutToUnload(m_path, m_position, m_duration);
    const char *args[] = {"stop", nullptr};
    mpv_command_async(m_mpv, 0, args);
}

void Player::togglePause() { setPaused(!m_paused); }

void Player::setPaused(bool paused) {
    m_manualPause = paused;
    if (!paused && m_endReported && !m_changingFile)
        seek(0);
    if (m_mpv)
        set("pause", paused);
    if (m_paused != paused) {
        m_paused = paused;
        emit pausedChanged();
    }
}

void Player::setVolume(double volume) {
    volume = qBound(0.0, volume, 200.0);
    if (m_mpv)
        set("volume", volume);
    if (!qFuzzyCompare(m_volume, volume)) {
        m_volume = volume;
        emit volumeChanged();
    }
}

void Player::setMuted(bool muted) {
    if (m_mpv)
        set("mute", muted);
    if (m_muted != muted) {
        m_muted = muted;
        emit mutedChanged();
    }
}

void Player::setSpeed(double speed) {
    speed = qBound(0.1, speed, 16.0);
    if (m_mpv)
        set("speed", speed);
    if (!qFuzzyCompare(m_speed, speed)) {
        m_speed = speed;
        emit speedChanged();
    }
}

void Player::seek(double seconds, bool exact) {
    if (!m_mpv || !m_hasMedia)
        return;
    const QByteArray to = QByteArray::number(qMax(0.0, seconds), 'f', 3);
    const char *args[] = {"seek", to.constData(), exact ? "absolute+exact" : "absolute+keyframes", nullptr};
    mpv_command_async(m_mpv, 0, args);
    // Moves the knob at once rather than when mpv catches up.
    m_position = qMax(0.0, seconds);
    emit positionChanged();
}

void Player::seekRelative(double seconds, bool exact) {
    if (!m_mpv || !m_hasMedia)
        return;
    const QByteArray by = QByteArray::number(seconds, 'f', 3);
    const char *args[] = {"seek", by.constData(), exact ? "relative+exact" : "relative", nullptr};
    mpv_command_async(m_mpv, 0, args);
}

void Player::frameStep(bool backwards) {
    if (!m_mpv || !m_hasMedia)
        return;
    m_manualPause = true;
    const char *args[] = {backwards ? "frame-back-step" : "frame-step", nullptr};
    mpv_command_async(m_mpv, 0, args);
}

void Player::setTrack(const QString &type, const QVariant &id) {
    // type is "video", "audio" or "sub" (also "secondary-sub"); id an mpv track
    // id, or "no" to turn the kind off.
    static const QHash<QString, QString> props = {
        {"video", "vid"}, {"audio", "aid"}, {"sub", "sid"}, {"secondary-sub", "secondary-sid"}};
    if (props.contains(type))
        set(props.value(type), id);
}

void Player::setChapter(int index) { set("chapter", index); }

void Player::cycleAbLoop() {
    if (!m_mpv || !m_hasMedia)
        return;
    const char *args[] = {"ab-loop", nullptr};
    mpv_command_async(m_mpv, 0, args);
    if (m_abA < 0)
        emit message(tr("Loop start set"));
    else if (m_abB < 0)
        emit message(tr("Loop end set"));
    else
        emit message(tr("Loop cleared"));
}

void Player::clearAbLoop() {
    set("ab-loop-a", "no");
    set("ab-loop-b", "no");
}

void Player::screenshot(const QString &folder, bool withSubtitles) {
    if (!m_mpv || !m_hasMedia)
        return;
    // mpv creates the directory on its worker when the first shot is saved.
    set("screenshot-dir", folder);
    const char *args[] = {"screenshot", withSubtitles ? "subtitles" : "video", nullptr};
    // Userdata 2 marks the reply, which tells whether the shot was written.
    mpv_command_async(m_mpv, 2, args);
}

void Player::addSubtitle(const QString &location) {
    const QUrl url(location);
    command({"sub-add", url.isLocalFile() ? url.toLocalFile() : location, "select"});
}

void Player::addAudio(const QString &location) {
    const QUrl url(location);
    command({"audio-add", url.isLocalFile() ? url.toLocalFile() : location, "select"});
}

QVariant Player::get(const QString &name) const {
    if (!m_mpv)
        return {};
    mpv_node node;
    if (mpv_get_property(m_mpv, name.toUtf8().constData(), MPV_FORMAT_NODE, &node) < 0)
        return {};
    QVariant value = fromNode(&node);
    mpv_free_node_contents(&node);
    return value;
}

void Player::set(const QString &name, const QVariant &value) {
    if (!ensure())
        return;
    const QByteArray key = name.toUtf8();
    const QByteArray text = toMpvString(value);
    mpv_node node;
    node.format = MPV_FORMAT_STRING;
    node.u.string = const_cast<char *>(text.constData());
    mpv_set_property_async(m_mpv, 0, key.constData(), MPV_FORMAT_NODE, &node);
}

void Player::command(const QVariantList &args) {
    if (args.isEmpty() || !ensure())
        return;
    QList<QByteArray> storage;
    for (const QVariant &arg : args)
        storage << toMpvString(arg);
    std::vector<const char *> argv;
    for (const QByteArray &s : storage)
        argv.push_back(s.constData());
    argv.push_back(nullptr);
    mpv_command_async(m_mpv, 0, argv.data());
}

void Player::observe(const QString &name) {
    if (m_observed.contains(name))
        return;
    m_observed << name;
    m_props.insert(name, QVariant());
    if (m_mpv)
        mpv_observe_property(m_mpv, kGenericBase + quint64(m_observed.size() - 1), name.toUtf8().constData(),
                             MPV_FORMAT_NODE);
}

void Player::setError(const QString &error) {
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
}

void Player::drainEvents() {
    while (m_mpv) {
        mpv_event *event = mpv_wait_event(m_mpv, 0);
        switch (event->event_id) {
        case MPV_EVENT_NONE:
            // Audio can report EOF while the output device still has several
            // hundred milliseconds queued. Wait for keep-open's automatic pause
            // and drain both notifications before advancing or saving history.
            if (m_hasMedia && !m_changingFile && m_eof && m_paused && !m_manualPause
                && !m_seeking && !m_endReported) {
                m_endReported = true;
                if (m_duration > 0 && m_position != m_duration) {
                    m_position = m_duration;
                    emit positionChanged();
                }
                emit endReached();
            }
            return;
        case MPV_EVENT_PROPERTY_CHANGE:
            handleProperty(static_cast<mpv_event_property *>(event->data));
            break;
        case MPV_EVENT_START_FILE:
            m_eof = m_endReported = false;
            setCoverArt({});
            if (m_visualizing || m_mpvWaves) {
                m_visualizing = m_mpvWaves = false;
                emit visualizingChanged();
                emit videoParamsChanged();
            }
            setError({});
            break;
        case MPV_EVENT_FILE_LOADED:
            m_changingFile = false;
            updateWaves();
            if (!m_hasMedia) {
                m_hasMedia = true;
                emit hasMediaChanged();
            }
            emit fileLoaded();
            findSubtitles();
            break;
        case MPV_EVENT_END_FILE: {
            const auto *end = static_cast<mpv_event_end_file *>(event->data);
            if (end->reason == MPV_END_FILE_REASON_ERROR)
                setError(tr("This file could not be played: %1").arg(QString::fromUtf8(mpv_error_string(end->error))));
            if (end->reason != MPV_END_FILE_REASON_REDIRECT && m_hasMedia && end->reason != MPV_END_FILE_REASON_EOF) {
                m_hasMedia = false;
                emit hasMediaChanged();
                // Closed: the cover and visualizer leave with it.
                setCoverArt({});
                if (m_visualizing || m_mpvWaves) {
                    m_visualizing = m_mpvWaves = false;
                    emit visualizingChanged();
                    emit videoParamsChanged();
                }
            }
            break;
        }
        case MPV_EVENT_COMMAND_REPLY:
            if (event->reply_userdata == 2)
                emit message(event->error >= 0 ? tr("Screenshot saved") : tr("The screenshot could not be saved"));
            break;
        case MPV_EVENT_SHUTDOWN:
            return;
        default:
            break;
        }
    }
}

void Player::handleProperty(const mpv_event_property *property) {
    const QVariant value =
        property->format == MPV_FORMAT_NODE ? fromNode(static_cast<mpv_node *>(property->data)) : QVariant();
    const QString name = QString::fromUtf8(property->name);

    if (int index = m_observed.indexOf(name); index >= 0)
        m_props.insert(name, value);

    if (name == "pause") {
        if (value.isValid() && value.toBool() != m_paused) {
            m_paused = value.toBool();
            emit pausedChanged();
        }
    } else if (name == "time-pos") {
        const double v = value.isValid() ? value.toDouble() : 0;
        if (v != m_position) {
            m_position = v;
            emit positionChanged();
        }
    } else if (name == "duration") {
        const double v = value.isValid() ? value.toDouble() : 0;
        if (v != m_duration) {
            m_duration = v;
            emit durationChanged();
        }
    } else if (name == "volume") {
        if (value.isValid() && !qFuzzyCompare(value.toDouble(), m_volume)) {
            m_volume = value.toDouble();
            emit volumeChanged();
        }
    } else if (name == "mute") {
        if (value.isValid() && value.toBool() != m_muted) {
            m_muted = value.toBool();
            emit mutedChanged();
        }
    } else if (name == "speed") {
        if (value.isValid() && !qFuzzyCompare(value.toDouble(), m_speed)) {
            m_speed = value.toDouble();
            emit speedChanged();
        }
    } else if (name == "media-title") {
        m_title = value.toString();
        emit titleChanged();
    } else if (name == "path") {
        m_path = value.toString();
        emit pathChanged();
    } else if (name == "track-list") {
        m_tracks = value.toList();
        emit tracksChanged();
    } else if (name == "chapter-list") {
        m_chapters = value.toList();
        emit chaptersChanged();
    } else if (name == "chapter") {
        m_chapter = value.isValid() ? value.toInt() : -1;
        emit chapterChanged();
    } else if (name == "ab-loop-a" || name == "ab-loop-b") {
        // "no" arrives as a string, a point as a number.
        const double v = value.typeId() == QMetaType::Double ? value.toDouble() : -1;
        (name == "ab-loop-a" ? m_abA : m_abB) = v;
        emit abLoopChanged();
    } else if (name == "video-params") {
        const QVariantMap params = value.toMap();
        m_videoWidth = params.value("dw").toInt();
        m_videoHeight = params.value("dh").toInt();
        emit videoParamsChanged();
    } else if (name == "paused-for-cache") {
        m_buffering = value.toBool();
        emit bufferingChanged();
    } else if (name == "demuxer-cache-duration") {
        m_cacheAhead = qMax(0.0, toSeconds(value));
        emit cacheAheadChanged();
    } else if (name == "seeking") {
        m_seeking = value.toBool();
        emit seekingChanged();
    } else if (name == "hwdec-current") {
        m_hwdec = value.toString();
        emit hwdecChanged();
    } else if (name == "eof-reached") {
        m_eof = value.toBool();
        if (!m_eof)
            m_endReported = false;
    }
}

void Player::findSubtitles() {
    const QString path = m_path;
    if (path.isEmpty() || path.contains(QStringLiteral("://")))
        return;
    // The desktop's languages first, then English, which most releases carry.
    QStringList languages;
    for (const QString &language : QLocale().uiLanguages())
        languages << language.left(2).toLower();
    languages << QStringLiteral("en");
    // A context-bound continuation is cancelled when the player goes away.
    QtFuture::makeReadyVoidFuture().then(QtFuture::Launch::Async, [path, languages] {
        const QList<SubtitleFinder::Found> found = SubtitleFinder::find(path);
        const int best = SubtitleFinder::preferred(found, languages);
        QList<QPair<QString, QString>> pairs;
        for (const auto &f : found)
            pairs.append({f.path, f.title});
        return std::pair{pairs, best};
    }).then(this, [this, path](const std::pair<QList<QPair<QString, QString>>, int> &result) {
        addFoundSubtitles(path, result.first, result.second);
    });
}

void Player::addFoundSubtitles(const QString &forPath, const QList<QPair<QString, QString>> &found, int best) {
    // The user may have moved on to another file while the folder was read.
    if (!m_hasMedia || m_changingFile || forPath != m_path)
        return;
    QSet<QString> loaded;
    bool showing = false;
    for (const QVariant &entry : std::as_const(m_tracks)) {
        const QVariantMap track = entry.toMap();
        if (track.value("type").toString() != QLatin1String("sub"))
            continue;
        loaded.insert(track.value("external-filename").toString());
        showing = showing || track.value("selected").toBool();
    }
    int added = 0;
    for (int i = 0; i < found.size(); ++i) {
        if (loaded.contains(found[i].first))
            continue;
        // Shows the best one unless a subtitle is already on screen; the rest
        // wait in the subtitle menu.
        const bool select = i == best && !showing;
        command({"sub-add", found[i].first, select ? "select" : "auto", found[i].second});
        ++added;
    }
    if (added > 0)
        emit message(tr("%n subtitle(s) found", nullptr, added));
}

void Player::setWaves(bool on) {
    if (m_waves == on)
        return;
    m_waves = on;
    emit wavesChanged();
    if (m_hasMedia)
        updateWaves();
}

void Player::setWaveColors(const QStringList &colors) {
    if (m_waveColors == colors || colors.isEmpty())
        return;
    m_waveColors = colors;
    emit wavesChanged();
    if (m_visualizing)
        updateWaves();
}

void Player::setWaveStyle(const QString &style) {
    if (m_waveStyle == style)
        return;
    m_waveStyle = style;
    emit wavesChanged();
}

void Player::setCoverArt(const QString &url) {
    if (m_coverArt == url)
        return;
    m_coverArt = url;
    emit coverArtChanged();
}

// Audio with no picture to show (cover art aside) plays over a visualizer.
// For a stream mpv draws it: showwaves traces the audio in white and a
// gradient multiplied over it lays the look's colors across. The graph is a
// file-local option, so the next file starts clean.
void Player::updateWaves() {
    if (!m_mpv)
        return;
    bool pictures = false;
    bool audio = false;
    bool cover = false;
    for (const QVariant &entry : get("track-list").toList()) {
        const QVariantMap track = entry.toMap();
        const QString type = track.value("type").toString();
        if (type == "audio")
            audio = true;
        else if (type == "video" && (track.value("albumart").toBool() || track.value("image").toBool()))
            cover = true;
        else if (type == "video")
            pictures = true;
    }
    const bool want = m_waves && audio && !pictures;
    if (want && cover)
        extractCover(m_path);

    // Local files are drawn by the window (AudioScope reads the file itself);
    // a stream gets waves that mpv draws from what it plays.
    const bool local = QFileInfo(m_path.startsWith("file://") ? QUrl(m_path).toLocalFile() : m_path).isFile();
    QString graph;
    if (want && !local) {
        QStringList stops;
        for (int i = 0; i < m_waveColors.size() && i < 8; ++i)
            stops << QStringLiteral("c%1=0x%2").arg(i).arg(QString(m_waveColors[i]).remove('#').right(6));
        graph = QStringLiteral(
            "[aid1]asplit[ao][a];"
            "[a]showwaves=s=1280x360:mode=cline:rate=50:scale=sqrt:draw=full:colors=white,format=gbrp[w];"
            "gradients=s=1280x360:r=50:n=%1:%2:x0=0:y0=0:x1=1279:y1=0:speed=0.00001,format=gbrp[g];"
            "[w][g]blend=all_mode=multiply:shortest=1[vo]")
            .arg(stops.size()).arg(stops.join(':'));
    }
    if (m_mpvWaves != !graph.isEmpty()) {
        m_mpvWaves = !graph.isEmpty();
        emit visualizingChanged();
    }
    // The window shows the cover itself; mpv must not also show it as video.
    if (want && local && cover)
        set("file-local-options/vid", "no");
    if (!graph.isEmpty() || !get("file-local-options/lavfi-complex").toString().isEmpty())
        set("file-local-options/lavfi-complex", graph);
    if (m_visualizing != want) {
        m_visualizing = want;
        emit visualizingChanged();
        emit videoParamsChanged();
    }
}

// The cover is copied out of the file once, by FFmpeg, into the cache; the
// window shows it beside the visualizer.
void Player::extractCover(const QString &path) {
    const QString local = path.startsWith("file://") ? QUrl(path).toLocalFile() : path;
    if (!QFileInfo(local).isFile())
        return;
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/covers";
    const QFileInfo info(local);
    const QByteArray identity = (info.absoluteFilePath() + QString::number(info.size())
                                 + QString::number(info.lastModified().toSecsSinceEpoch())).toUtf8();
    const QString file = folder + "/" + QString::fromLatin1(
        QCryptographicHash::hash(identity, QCryptographicHash::Sha1).toHex().left(16)) + ".jpg";
    if (QFileInfo::exists(file)) {
        setCoverArt(QUrl::fromLocalFile(file).toString());
        return;
    }
    QDir().mkpath(folder);
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, this, [this, process, file, path](int code) {
        process->deleteLater();
        if (code == 0 && QFileInfo(file).size() > 0 && path == m_path)
            setCoverArt(QUrl::fromLocalFile(file).toString());
    });
    connect(process, &QProcess::errorOccurred, process, &QObject::deleteLater);
    process->start("ffmpeg", {"-v", "error", "-y", "-i", local, "-an", "-map", "0:v:0", "-frames:v", "1",
                              "-vf", "scale='min(800,iw)':-2", "-q:v", "3", file});
}
