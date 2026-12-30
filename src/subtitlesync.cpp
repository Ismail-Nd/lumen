#include "subtitlesync.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFuture>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>

#include "player.h"
#include "settings.h"

namespace {

using Complex = std::complex<double>;
constexpr double kPi = 3.14159265358979323846;

void fft(std::vector<Complex> &a, bool inverse) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double angle = (inverse ? 2 : -2) * kPi / double(len);
        const Complex step(std::cos(angle), std::sin(angle));
        for (size_t i = 0; i < n; i += len) {
            Complex w(1, 0);
            for (size_t k = 0; k < len / 2; ++k) {
                const Complex u = a[i + k];
                const Complex v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= step;
            }
        }
    }
    if (inverse)
        for (Complex &x : a)
            x /= double(n);
}

bool isUtf8(const QByteArray &bytes) { return QString::fromUtf8(bytes).toUtf8() == bytes; }

// Subtitles drawn as pictures carry no timings we could rewrite as text.
bool isTextCodec(const QString &codec) {
    static const QStringList pictures = {"hdmv_pgs_subtitle", "dvd_subtitle", "dvb_subtitle", "xsub", "pgs", "dvdsub", "vobsub"};
    return !pictures.contains(codec.toLower());
}

QString cacheFolder(const QString &name) {
    const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/lumen/") + name;
    QDir().mkpath(path);
    return path;
}

} // namespace

SubtitleSync::SubtitleSync(Settings *settings, QObject *parent) : QObject(parent), m_settings(settings) {
    m_automatic = !settings || settings->value("subtitles.autoAlign", true).toBool();
}

SubtitleSync::~SubtitleSync() { cancel(); }

void SubtitleSync::attach(Player *player) {
    m_player = player;
    connect(player, &Player::pathChanged, this, [this] {
        if (m_busy)
            cancel();
    });
}

void SubtitleSync::setAutomatic(bool on) {
    if (on == m_automatic)
        return;
    m_automatic = on;
    if (m_settings)
        m_settings->setValue("subtitles.autoAlign", on);
    emit automaticChanged();
}

void SubtitleSync::setStatus(bool busy, const QString &text, double progress) {
    m_busy = busy;
    m_status = text;
    m_progress = progress;
    emit changed();
}

void SubtitleSync::cancel() {
    ++m_generation;
    if (m_decoder) {
        QProcess *decoder = m_decoder;
        m_decoder = nullptr;
        decoder->disconnect(this);
        decoder->kill();
        decoder->waitForFinished(500);
        decoder->deleteLater();
    }
    if (m_busy)
        setStatus(false, {});
}

QList<SubtitleSync::Cue> SubtitleSync::parseSrt(const QByteArray &srt) {
    const QString text = isUtf8(srt) ? QString::fromUtf8(srt) : QString::fromLatin1(srt);
    static const QRegularExpression time(
        QStringLiteral("(\\d+):(\\d{1,2}):(\\d{1,2})[,.](\\d{1,3})\\s*-->\\s*(\\d+):(\\d{1,2}):(\\d{1,2})[,.](\\d{1,3})"));
    static const QRegularExpression blank(QStringLiteral("\\n[ \\t]*\\n"));
    auto ms = [](const QRegularExpressionMatch &m, int at) {
        QString fraction = m.captured(at + 3);
        while (fraction.size() < 3)
            fraction += QLatin1Char('0');
        return ((m.captured(at).toLongLong() * 60 + m.captured(at + 1).toLongLong()) * 60 + m.captured(at + 2).toLongLong()) * 1000 +
               fraction.toLongLong();
    };
    QList<Cue> cues;
    QString clean = text;
    clean.remove(QLatin1Char('\r'));
    if (clean.startsWith(QChar(0xFEFF)))
        clean.remove(0, 1);
    for (const QString &block : clean.split(blank, Qt::SkipEmptyParts)) {
        const QStringList lines = block.trimmed().split(QLatin1Char('\n'));
        for (int i = 0; i < lines.size(); ++i) {
            const QRegularExpressionMatch m = time.match(lines[i]);
            if (!m.hasMatch())
                continue;
            Cue cue;
            cue.start = ms(m, 1);
            cue.end = ms(m, 5);
            cue.text = lines.mid(i + 1).join(QLatin1Char('\n'));
            if (cue.end > cue.start)
                cues.append(cue);
            break;
        }
    }
    return cues;
}

QByteArray SubtitleSync::writeSrt(const QList<Cue> &cues, bool utf8) {
    auto stamp = [](qint64 ms) {
        ms = std::max<qint64>(0, ms);
        return QStringLiteral("%1:%2:%3,%4")
            .arg(ms / 3600000, 2, 10, QLatin1Char('0'))
            .arg(ms / 60000 % 60, 2, 10, QLatin1Char('0'))
            .arg(ms / 1000 % 60, 2, 10, QLatin1Char('0'))
            .arg(ms % 1000, 3, 10, QLatin1Char('0'));
    };
    QString out;
    for (int i = 0; i < cues.size(); ++i)
        out += QStringLiteral("%1\n%2 --> %3\n%4\n\n").arg(i + 1).arg(stamp(cues[i].start), stamp(cues[i].end), cues[i].text);
    return utf8 ? out.toUtf8() : out.toLatin1();
}

std::vector<float> SubtitleSync::speechFrames(const qint16 *samples, qsizetype count) {
    std::vector<float> energies;
    energies.reserve(size_t(count / kFrame));
    for (qsizetype at = 0; at + kFrame <= count; at += kFrame) {
        double sum = 0;
        for (int i = 0; i < kFrame; ++i)
            sum += double(samples[at + i]) * samples[at + i];
        energies.push_back(float(10 * std::log10(sum / kFrame + 1.0)));
    }
    return energies;
}

std::vector<float> SubtitleSync::speechFeature(const std::vector<float> &energies) {
    // Each frame against the 10 seconds around it, so quiet scenes and loud
    // ones both show where the voices start and stop.
    const size_t n = energies.size();
    std::vector<double> sum(n + 1, 0), squares(n + 1, 0);
    for (size_t i = 0; i < n; ++i) {
        sum[i + 1] = sum[i] + energies[i];
        squares[i + 1] = squares[i] + double(energies[i]) * energies[i];
    }
    constexpr size_t half = 500;
    std::vector<float> feature(n, 0);
    for (size_t i = 0; i < n; ++i) {
        const size_t from = i > half ? i - half : 0, to = std::min(n, i + half);
        const double count = double(to - from);
        const double mean = (sum[to] - sum[from]) / count;
        const double variance = std::max(0.0, (squares[to] - squares[from]) / count - mean * mean);
        const double z = (energies[i] - mean) / (std::sqrt(variance) + 1.0);
        feature[i] = float(std::clamp(z, -1.5, 2.0));
    }
    return feature;
}

SubtitleSync::Fit SubtitleSync::fit(const std::vector<float> &speech, const QList<Cue> &cues) {
    Fit best;
    const size_t n = speech.size();
    if (cues.size() < 5 || n < 3000)
        return best;
    // Up to 20 minutes either way.
    const qint64 range = std::min<qint64>(qint64(n) / 2, 120000);
    size_t m = 1;
    while (m < 2 * n + size_t(range))
        m <<= 1;

    double mean = 0;
    for (float v : speech)
        mean += v;
    mean /= double(n);
    std::vector<Complex> audio(m, 0);
    for (size_t i = 0; i < n; ++i)
        audio[i] = speech[i] - mean;
    fft(audio, false);

    // Films are often timed for 25 fps and released at 23.976, or back.
    const double ratios[] = {1.0, 25.0 / 23.976, 23.976 / 25.0, 24.0 / 23.976, 23.976 / 24.0, 25.0 / 24.0, 24.0 / 25.0};
    double bestScore = -1;
    for (const double ratio : ratios) {
        std::vector<double> marks(n, 0);
        for (const Cue &cue : cues) {
            const qint64 from = qint64(std::llround(double(cue.start) * ratio / 10.0));
            const qint64 to = qint64(std::llround(double(cue.end) * ratio / 10.0));
            for (qint64 i = std::max<qint64>(0, from); i < std::min<qint64>(qint64(n), to); ++i)
                marks[size_t(i)] = 1;
        }
        double average = 0;
        for (double v : marks)
            average += v;
        average /= double(n);
        std::vector<Complex> text(m, 0);
        for (size_t i = 0; i < n; ++i)
            text[i] = marks[i] - average;
        fft(text, false);
        for (size_t i = 0; i < m; ++i)
            text[i] = audio[i] * std::conj(text[i]);
        fft(text, true);
        // Correlation at lag k (speech k frames after the cue) sits at k, or m + k.
        double peak = -1e300, sum = 0, squares = 0;
        qint64 peakLag = 0;
        for (qint64 lag = -range; lag <= range; ++lag) {
            const double value = text[size_t(lag >= 0 ? lag : qint64(m) + lag)].real();
            sum += value;
            squares += value * value;
            if (value > peak) {
                peak = value;
                peakLag = lag;
            }
        }
        const double count = double(2 * range + 1);
        const double spread = std::sqrt(std::max(1e-12, squares / count - (sum / count) * (sum / count)));
        const double score = (peak - sum / count) / spread;
        // Another speed has to be clearly better than the frame rate it says.
        if (score > (ratio == 1.0 ? bestScore : bestScore * 1.15)) {
            bestScore = score;
            best.ratio = ratio;
            best.offset = peakLag * 10;
            best.confidence = score;
        }
    }
    return best;
}

QList<SubtitleSync::Cue> SubtitleSync::apply(const QList<Cue> &cues, const Fit &fit) {
    QList<Cue> out;
    for (Cue cue : cues) {
        cue.start = std::llround(double(cue.start) * fit.ratio) + fit.offset;
        cue.end = std::llround(double(cue.end) * fit.ratio) + fit.offset;
        if (cue.end > 0) {
            cue.start = std::max<qint64>(0, cue.start);
            out.append(cue);
        }
    }
    return out;
}

void SubtitleSync::alignCurrent() {
    if (!m_player || !m_player->hasMedia() || m_player->path().contains(QStringLiteral("://"))) {
        emit message(tr("Open a video file first"));
        return;
    }
    QVariantMap track;
    for (const QVariant &entry : m_player->tracks()) {
        const QVariantMap t = entry.toMap();
        if (t.value("type").toString() == QLatin1String("sub") && t.value("selected").toBool()) {
            track = t;
            break;
        }
    }
    if (track.isEmpty()) {
        emit message(tr("Turn on a subtitle to align first"));
        return;
    }
    if (!isTextCodec(track.value("codec").toString())) {
        emit message(tr("Picture subtitles can't be aligned"));
        return;
    }
    Job job;
    job.video = m_player->path();
    job.language = track.value("lang").toString();
    const QString external = track.value("external-filename").toString();
    if (!external.isEmpty() && external.endsWith(QLatin1String(".srt"), Qt::CaseInsensitive) && QFileInfo(external).isWritable()) {
        QFile file(external);
        if (file.open(QIODevice::ReadOnly))
            job.srt = file.readAll();
        job.subtitle = external;
        run(job);
        return;
    }
    // Any other text subtitle is converted to SRT and added as a new track.
    const QString source = external.isEmpty() ? job.video : external;
    const QString stream = external.isEmpty() ? QStringLiteral("0:%1").arg(track.value("ff-index").toInt()) : QStringLiteral("0:s:0");
    setStatus(true, tr("Reading the subtitle…"));
    const int generation = ++m_generation;
    QtFuture::makeReadyVoidFuture()
        .then(QtFuture::Launch::Async, [source, stream] {
            QProcess ffmpeg;
            ffmpeg.start(QStringLiteral("ffmpeg"), {"-nostdin", "-v", "error", "-i", source, "-map", stream, "-f", "srt", "-"});
            if (!ffmpeg.waitForFinished(120000))
                ffmpeg.kill();
            return ffmpeg.exitCode() == 0 ? ffmpeg.readAllStandardOutput() : QByteArray();
        })
        .then(this, [this, job, generation](const QByteArray &srt) mutable {
            if (generation != m_generation)
                return;
            job.srt = srt;
            run(job);
        });
}

void SubtitleSync::alignFile(const QString &path) {
    if (!m_player || !m_player->hasMedia())
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    Job job;
    job.video = m_player->path();
    job.subtitle = path;
    job.srt = file.readAll();
    run(job);
}

void SubtitleSync::run(Job job) {
    cancel();
    if (parseSrt(job.srt).size() < 5) {
        setStatus(false, tr("This subtitle has too few lines to align"));
        emit message(m_status);
        return;
    }
    if (m_speechFor == job.video && !m_energies.empty())
        solve(job);
    else
        decode(job);
}

void SubtitleSync::decode(const Job &job) {
    m_energies.clear();
    m_speechFor.clear();
    m_pending.clear();
    const int generation = ++m_generation;
    QString audio = QStringLiteral("0:a:0?");
    if (m_player)
        for (const QVariant &entry : m_player->tracks()) {
            const QVariantMap t = entry.toMap();
            if (t.value("type").toString() == QLatin1String("audio") && t.value("selected").toBool() && !t.value("external").toBool() &&
                t.contains("ff-index"))
                audio = QStringLiteral("0:%1").arg(t.value("ff-index").toInt());
        }
    const double duration = m_player ? m_player->duration() : 0;
    setStatus(true, tr("Listening for speech…"), 0);
    m_decoder = new QProcess(this);
    m_decoder->setReadChannel(QProcess::StandardOutput);
    connect(m_decoder, &QProcess::readyReadStandardOutput, this, [this, duration] {
        m_pending += m_decoder->readAllStandardOutput();
        const qsizetype frames = m_pending.size() / (2 * kFrame);
        if (frames == 0)
            return;
        std::vector<qint16> samples(size_t(frames * kFrame));
        std::memcpy(samples.data(), m_pending.constData(), samples.size() * 2);
        m_pending.remove(0, frames * kFrame * 2);
        const std::vector<float> energies = speechFrames(samples.data(), qsizetype(samples.size()));
        m_energies.insert(m_energies.end(), energies.begin(), energies.end());
        if (duration > 0) {
            const double progress = std::min(0.99, double(m_energies.size()) / (duration * 100));
            if (progress - m_progress >= 0.01)
                setStatus(true, tr("Listening for speech… %1%").arg(int(progress * 100)), progress);
        }
    });
    connect(m_decoder, &QProcess::finished, this, [this, job, generation](int code) {
        m_decoder->deleteLater();
        m_decoder = nullptr;
        if (generation != m_generation)
            return;
        if (code != 0 || m_energies.size() < 3000) {
            m_energies.clear();
            setStatus(false, tr("Couldn't read the video's audio"));
            emit message(m_status);
            return;
        }
        m_speechFor = job.video;
        solve(job);
    });
    m_decoder->start(QStringLiteral("ffmpeg"), {"-nostdin", "-v", "error", "-i", job.video, "-map", audio, "-vn", "-sn", "-dn",
                                                "-ac", "1", "-ar", QString::number(kRate), "-af", "highpass=f=250,lowpass=f=3500",
                                                "-f", "s16le", "-"});
}

void SubtitleSync::solve(const Job &job) {
    const int generation = ++m_generation;
    setStatus(true, tr("Matching lines to speech…"), 1);
    const std::vector<float> energies = m_energies;
    struct Outcome {
        Fit fit;
        QByteArray srt;
    };
    QtFuture::makeReadyVoidFuture()
        .then(QtFuture::Launch::Async, [energies, job] {
            const QList<Cue> cues = parseSrt(job.srt);
            const Fit found = fit(speechFeature(energies), cues);
            return Outcome{found, writeSrt(apply(cues, found), isUtf8(job.srt))};
        })
        .then(this, [this, job, generation](const Outcome &outcome) {
            if (generation != m_generation)
                return;
            finish(job, outcome.fit, outcome.srt);
        });
}

void SubtitleSync::finish(const Job &job, const Fit &found, const QByteArray &srt) {
    if (found.confidence < kSure) {
        setStatus(false, tr("Couldn't find a sure match, so the subtitle was left as it was"));
        emit message(tr("Couldn't align these subtitles with confidence"));
        return;
    }
    const bool rescaled = found.ratio != 1.0;
    if (std::abs(found.offset) < 120 && !rescaled) {
        setStatus(false, tr("Already in sync"));
        emit message(tr("Subtitles are already in sync"));
        return;
    }
    QString target = job.subtitle;
    if (target.isEmpty()) {
        const QFileInfo video(job.video);
        const QString name = video.completeBaseName() + (job.language.isEmpty() ? QString() : QLatin1Char('.') + job.language) +
                             QStringLiteral(".synced.srt");
        target = QFileInfo(video.absolutePath()).isWritable() ? video.absolutePath() + QLatin1Char('/') + name
                                                              : cacheFolder(QStringLiteral("subtitles")) + QLatin1Char('/') + name;
    } else {
        // The original stays in the cache, in case the user wants it back.
        const QString backup = cacheFolder(QStringLiteral("subtitles/original")) + QLatin1Char('/') + QFileInfo(target).fileName();
        if (!QFileInfo::exists(backup))
            QFile::copy(target, backup);
    }
    QFile file(target);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(srt) != srt.size()) {
        setStatus(false, tr("Couldn't save the aligned subtitle"));
        emit message(m_status);
        return;
    }
    file.close();

    const QString shift = tr("%1%2 s").arg(found.offset >= 0 ? QStringLiteral("+") : QString()).arg(double(found.offset) / 1000.0, 0, 'f', 1);
    const QString summary = rescaled ? tr("Aligned: moved %1 and fixed the frame rate").arg(shift) : tr("Aligned: moved %1").arg(shift);
    setStatus(false, summary);
    emit message(summary);
    if (!m_player || m_player->path() != job.video)
        return;
    m_player->set(QStringLiteral("sub-delay"), 0);
    for (const QVariant &entry : m_player->tracks()) {
        const QVariantMap t = entry.toMap();
        if (t.value("type").toString() == QLatin1String("sub") && t.value("external-filename").toString() == target) {
            m_player->command({"sub-reload", t.value("id")});
            m_player->setTrack(QStringLiteral("sub"), t.value("id"));
            return;
        }
    }
    m_player->command({"sub-add", target, "select", tr("Aligned")});
}
