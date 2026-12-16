#include "mediainfo.h"

#include "player.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QProcess>
#include <QTimer>
#include <QUrl>

namespace {

// ffprobe writes most numbers as strings ("44100", "1.5e6"); both forms count.
double number(const QJsonValue &value) {
    if (value.isDouble())
        return value.toDouble();
    bool ok = false;
    const double parsed = value.toString().toDouble(&ok);
    return ok ? parsed : 0;
}

qint64 integer(const QJsonValue &value) { return qint64(number(value)); }

// "30000/1001" -> 29.97; "0/0" -> 0.
double rate(const QString &text) {
    const QStringList parts = text.split('/');
    if (parts.size() != 2)
        return text.toDouble();
    const double denominator = parts[1].toDouble();
    return denominator > 0 ? parts[0].toDouble() / denominator : 0;
}

QString tag(const QJsonObject &stream, const char *name) {
    return stream.value("tags").toObject().value(QLatin1String(name)).toString();
}

bool disposition(const QJsonObject &stream, const char *name) {
    return stream.value("disposition").toObject().value(QLatin1String(name)).toInt() != 0;
}

QVariantMap videoMap(const QJsonObject &s) {
    QVariantMap v;
    v["codec"] = s.value("codec_name").toString();
    v["codecLong"] = s.value("codec_long_name").toString();
    v["profile"] = s.value("profile").toString();
    v["width"] = s.value("width").toInt();
    v["height"] = s.value("height").toInt();
    double fps = rate(s.value("avg_frame_rate").toString());
    if (fps <= 0 || fps > 1000)
        fps = rate(s.value("r_frame_rate").toString());
    v["fps"] = fps > 0 && fps <= 1000 ? fps : 0.0;
    const QString pixfmt = s.value("pix_fmt").toString();
    v["pixfmt"] = pixfmt;
    qint64 bitrate = integer(s.value("bit_rate"));
    if (bitrate <= 0) // Matroska keeps it as a tag.
        bitrate = tag(s, "BPS").toLongLong();
    v["bitrate"] = bitrate;
    int depth = int(integer(s.value("bits_per_raw_sample")));
    if (depth <= 0)
        depth = pixfmt.contains("p10") || pixfmt.contains("10le") ? 10 : pixfmt.contains("p12") ? 12 : 8;
    v["bitDepth"] = depth;
    v["colorSpace"] = s.value("color_space").toString();
    const QString transfer = s.value("color_transfer").toString();
    bool dolbyVision = false;
    for (const QJsonValue &side : s.value("side_data_list").toArray())
        if (side.toObject().value("side_data_type").toString().contains("DOVI"))
            dolbyVision = true;
    // PQ (HDR10, HDR10+) and HLG are the HDR transfer curves.
    v["hdr"] = transfer == "smpte2084" || transfer == "arib-std-b67" || dolbyVision;
    v["hdrFormat"] = dolbyVision ? "Dolby Vision" : transfer == "smpte2084" ? "HDR10" : transfer == "arib-std-b67" ? "HLG" : "";
    return v;
}

QVariantMap audioMap(const QJsonObject &s) {
    QVariantMap a;
    a["codec"] = s.value("codec_name").toString();
    a["codecLong"] = s.value("codec_long_name").toString();
    a["profile"] = s.value("profile").toString();
    a["channels"] = s.value("channels").toInt();
    a["layout"] = s.value("channel_layout").toString();
    a["samplerate"] = int(integer(s.value("sample_rate")));
    qint64 bitrate = integer(s.value("bit_rate"));
    if (bitrate <= 0)
        bitrate = tag(s, "BPS").toLongLong();
    a["bitrate"] = bitrate;
    a["language"] = tag(s, "language");
    a["title"] = tag(s, "title");
    a["default"] = disposition(s, "default");
    return a;
}

} // namespace

MediaInfo::MediaInfo(QObject *parent) : QObject(parent), m_timeout(new QTimer(this)) {
    // A network stream that never answers must not leave the panel loading.
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(15000);
    connect(m_timeout, &QTimer::timeout, this, [this] {
        stopProbe();
        setError(tr("Reading the media information took too long."));
        setLoading(false);
        emit finished();
    });
}

MediaInfo::~MediaInfo() { stopProbe(); }

void MediaInfo::attach(Player *player) {
    connect(player, &Player::fileLoaded, this, [this, player] { load(player->path()); });
    connect(player, &Player::pathChanged, this, [this, player] {
        if (player->path().isEmpty())
            clear();
    });
}

void MediaInfo::stopProbe() {
    m_timeout->stop();
    if (!m_process)
        return;
    QProcess *process = m_process;
    m_process = nullptr;
    process->disconnect(this);
    if (process->state() != QProcess::NotRunning) {
        // Reaped once it is gone; never waited for here.
        connect(process, &QProcess::finished, process, &QObject::deleteLater);
        process->kill();
    } else {
        process->deleteLater();
    }
}

void MediaInfo::clear() {
    stopProbe();
    setLoading(false);
    setError({});
    if (!m_source.isEmpty()) {
        m_source.clear();
        emit sourceChanged();
    }
    if (!m_info.isEmpty()) {
        m_info.clear();
        emit infoChanged();
    }
}

void MediaInfo::load(const QString &location) {
    if (location.isEmpty()) {
        clear();
        return;
    }
    const QUrl url(location);
    const QString target = url.isLocalFile() ? url.toLocalFile() : location;
    if (target == m_source && (m_loading || !m_info.isEmpty()))
        return;

    stopProbe();
    m_source = target;
    emit sourceChanged();
    setError({});
    if (!m_info.isEmpty()) {
        m_info.clear();
        emit infoChanged();
    }
    setLoading(true);

    auto *process = new QProcess(this);
    m_process = process;
    process->setProgram(m_program);
    QStringList args = {"-v", "quiet", "-print_format", "json", "-show_format", "-show_streams", "-show_chapters"};
    if (!QUrl(target).isRelative() && !QFileInfo(target).isAbsolute())
        args << "-rw_timeout" << "10000000";
    args << "--" << target;
    process->setArguments(args);
    process->setStandardErrorFile(QProcess::nullDevice());

    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (process != m_process || error != QProcess::FailedToStart)
            return;
        stopProbe();
        setError(tr("ffprobe is not installed, so the media information can't be read."));
        setLoading(false);
        emit finished();
    });
    connect(process, &QProcess::finished, this, [this, process](int exitCode, QProcess::ExitStatus status) {
        if (process != m_process)
            return;
        const QByteArray output = process->readAllStandardOutput();
        stopProbe();
        const QVariantMap parsed = status == QProcess::NormalExit && exitCode == 0 ? parse(output) : QVariantMap();
        if (parsed.isEmpty()) {
            setError(tr("This file's media information can't be read."));
        } else {
            m_info = parsed;
            m_info["path"] = m_source;
            m_info["name"] = QFileInfo(m_source).fileName().isEmpty() ? m_source : QFileInfo(m_source).fileName();
            if (m_info.value("size").toLongLong() <= 0 && QFileInfo(m_source).isFile())
                m_info["size"] = QFileInfo(m_source).size();
            emit infoChanged();
        }
        setLoading(false);
        emit finished();
    });
    m_timeout->start();
    process->start(QIODevice::ReadOnly);
}

QVariantMap MediaInfo::parse(const QByteArray &json) {
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QJsonObject format = root.value("format").toObject();
    if (format.isEmpty() && root.value("streams").toArray().isEmpty())
        return {};

    QVariantMap info;
    info["container"] = format.value("format_name").toString();
    info["containerLong"] = format.value("format_long_name").toString();
    info["duration"] = number(format.value("duration"));
    info["bitrate"] = integer(format.value("bit_rate"));
    info["size"] = integer(format.value("size"));
    info["chapters"] = root.value("chapters").toArray().size();

    QVariantMap tags;
    const QJsonObject formatTags = format.value("tags").toObject();
    for (auto it = formatTags.begin(); it != formatTags.end(); ++it)
        tags.insert(it.key().toLower(), it.value().toVariant());
    info["tags"] = tags;

    QVariantMap video;
    QVariantMap audio;
    QVariantList audioTracks;
    QVariantList subtitles;
    int videoStreams = 0;
    for (const QJsonValue &value : root.value("streams").toArray()) {
        const QJsonObject s = value.toObject();
        const QString type = s.value("codec_type").toString();
        if (type == "video") {
            // Cover art in a music file is a picture, not a video stream.
            if (disposition(s, "attached_pic"))
                continue;
            ++videoStreams;
            if (video.isEmpty() || (disposition(s, "default") && !video.value("default").toBool())) {
                video = videoMap(s);
                video["default"] = disposition(s, "default");
            }
        } else if (type == "audio") {
            const QVariantMap a = audioMap(s);
            audioTracks << a;
            if (audio.isEmpty() || (a.value("default").toBool() && !audio.value("default").toBool()))
                audio = a;
        } else if (type == "subtitle") {
            QVariantMap sub;
            sub["codec"] = s.value("codec_name").toString();
            sub["language"] = tag(s, "language");
            sub["title"] = tag(s, "title");
            sub["forced"] = disposition(s, "forced");
            sub["default"] = disposition(s, "default");
            subtitles << sub;
        }
    }
    info["video"] = video;
    info["audio"] = audio;
    info["videoStreams"] = videoStreams;
    info["audioStreams"] = audioTracks.size();
    info["audioTracks"] = audioTracks;
    info["subtitles"] = subtitles;
    return info;
}

QString MediaInfo::formatBytes(qint64 bytes) const {
    if (bytes <= 0)
        return {};
    return QLocale().formattedDataSize(bytes, bytes < 1000 * 1000 ? 0 : 1, QLocale::DataSizeSIFormat);
}

QString MediaInfo::formatBitrate(qint64 bitsPerSecond) const {
    if (bitsPerSecond <= 0)
        return {};
    const QLocale locale;
    if (bitsPerSecond >= 1000 * 1000)
        return tr("%1 Mb/s").arg(locale.toString(bitsPerSecond / 1e6, 'f', bitsPerSecond >= 100e6 ? 0 : 1));
    if (bitsPerSecond >= 1000)
        return tr("%1 kb/s").arg(locale.toString(qRound64(bitsPerSecond / 1e3)));
    return tr("%1 b/s").arg(locale.toString(bitsPerSecond));
}

void MediaInfo::setLoading(bool loading) {
    if (m_loading == loading)
        return;
    m_loading = loading;
    emit loadingChanged();
}

void MediaInfo::setError(const QString &error) {
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
}
