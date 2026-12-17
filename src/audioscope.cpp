#include "audioscope.h"

#include <QFileInfo>
#include <QProcess>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>

#include "player.h"

namespace {

constexpr double kPi = 3.14159265358979323846;
// An hour of audio at kRate is about 80 MB as 16-bit samples; longer
// recordings show the first hour and then the bands rest.
constexpr qsizetype kMaxSamples = qsizetype(AudioScope::kRate) * 60 * 60;
constexpr double kLowHz = 45;
constexpr double kHighHz = 5000;

// In-place radix-2 FFT; n is a power of two.
void fft(std::vector<std::complex<float>> &a) {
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
        const double angle = -2 * kPi / double(len);
        const std::complex<float> step(float(std::cos(angle)), float(std::sin(angle)));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> w(1, 0);
            for (size_t k = 0; k < len / 2; ++k) {
                const auto u = a[i + k];
                const auto v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= step;
            }
        }
    }
}

const std::vector<float> &hann() {
    static const std::vector<float> window = [] {
        std::vector<float> w(AudioScope::kWindow);
        for (int i = 0; i < AudioScope::kWindow; ++i)
            w[i] = float(0.5 - 0.5 * std::cos(2 * kPi * i / (AudioScope::kWindow - 1)));
        return w;
    }();
    return window;
}

} // namespace

AudioScope::AudioScope(QObject *parent) : QObject(parent), m_levels(kBands, 0.f) {
    m_timer.setInterval(16);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &AudioScope::tick);
    for (int i = 0; i < kBands; ++i)
        m_levelList << 0.0;
    for (int i = 0; i < kWavePoints; ++i)
        m_waveList << 0.0;
}

AudioScope::~AudioScope() { stopDecoder(); }

void AudioScope::attach(Player *player) {
    m_player = player;
    auto follow = [this] {
        if (!m_player)
            return;
        const QString path = m_player->path();
        if (m_player->visualizing() && path != m_path)
            load(path);
        else if (!m_player->visualizing() && !m_path.isEmpty())
            clear();
        updateTimer();
    };
    connect(player, &Player::visualizingChanged, this, follow);
    connect(player, &Player::fileLoaded, this, follow);
    connect(player, &Player::positionChanged, this, [this] {
        m_lastPosition = m_player->position();
        m_since.restart();
    });
    connect(player, &Player::pausedChanged, this, &AudioScope::updateTimer);
}

void AudioScope::setRunning(bool running) {
    if (m_running == running)
        return;
    m_running = running;
    emit runningChanged();
    updateTimer();
}

void AudioScope::updateTimer() {
    const bool playing = m_player && !m_player->paused();
    if (m_running && m_ready && playing && !m_timer.isActive()) {
        m_since.restart();
        m_timer.start();
    }
    // When it pauses the timer keeps going until the bands have settled.
}

void AudioScope::clear() {
    stopDecoder();
    m_path.clear();
    m_samples.clear();
    m_samples.squeeze();
    m_pending.clear();
    m_decoded = false;
    m_timer.stop();
    std::fill(m_levels.begin(), m_levels.end(), 0.f);
    for (auto &v : m_levelList)
        v = 0.0;
    for (auto &v : m_waveList)
        v = 0.0;
    emit frame();
    if (!m_overviewList.isEmpty()) {
        m_overviewList.clear();
        emit overviewChanged();
    }
    if (m_ready) {
        m_ready = false;
        emit readyChanged();
    }
}

void AudioScope::stopDecoder() {
    if (!m_decoder)
        return;
    QProcess *decoder = m_decoder;
    m_decoder = nullptr;
    decoder->disconnect(this);
    decoder->kill();
    decoder->waitForFinished(200);
    decoder->deleteLater();
}

void AudioScope::load(const QString &path) {
    clear();
    const QString local = path.startsWith("file://") ? QUrl(path).toLocalFile() : path;
    if (!QFileInfo(local).isFile())
        return; // Streams fall back to the waves mpv draws.
    m_path = path;
    m_samples.reserve(kRate * 60 * 5);

    m_decoder = new QProcess(this);
    m_decoder->setReadChannel(QProcess::StandardOutput);
    connect(m_decoder, &QProcess::readyReadStandardOutput, this, [this] {
        m_pending += m_decoder->readAllStandardOutput();
        const qsizetype count = m_pending.size() / 2;
        const qsizetype room = std::max<qsizetype>(0, kMaxSamples - m_samples.size());
        const qsizetype take = std::min(count, room);
        if (take > 0) {
            const qsizetype at = m_samples.size();
            m_samples.resize(at + take);
            std::memcpy(m_samples.data() + at, m_pending.constData(), size_t(take) * 2);
        }
        m_pending.remove(0, count * 2);
        if (take < count)
            stopDecoder();
        if (!m_ready && m_samples.size() >= kWindow) {
            m_ready = true;
            emit readyChanged();
            updateTimer();
        }
    });
    connect(m_decoder, &QProcess::finished, this, [this] {
        m_decoded = true;
        buildOverview();
        if (m_decoder) {
            m_decoder->deleteLater();
            m_decoder = nullptr;
        }
    });
    m_decoder->start("ffmpeg", {"-v", "error", "-nostdin", "-i", local, "-vn", "-sn", "-dn",
                                "-ac", "1", "-ar", QString::number(kRate), "-f", "s16le", "-"});
}

void AudioScope::setSamples(const QVector<qint16> &samples) {
    m_samples = samples;
    m_decoded = true;
    buildOverview();
    if (!m_ready) {
        m_ready = true;
        emit readyChanged();
    }
}

void AudioScope::buildOverview() {
    m_overviewList.clear();
    if (m_samples.isEmpty()) {
        emit overviewChanged();
        return;
    }
    QVector<double> rms(kOverview, 0);
    double loudest = 0;
    const double per = double(m_samples.size()) / kOverview;
    for (int i = 0; i < kOverview; ++i) {
        const qsizetype from = qsizetype(i * per);
        const qsizetype to = std::max(from + 1, qsizetype((i + 1) * per));
        double sum = 0;
        for (qsizetype j = from; j < to && j < m_samples.size(); ++j)
            sum += double(m_samples[j]) * m_samples[j];
        rms[i] = std::sqrt(sum / double(to - from)) / 32768.0;
        loudest = std::max(loudest, rms[i]);
    }
    for (double value : rms)
        m_overviewList << (loudest > 0 ? std::pow(value / loudest, 0.8) : 0.0);
    emit overviewChanged();
}

void AudioScope::tick() {
    if (!m_player || !m_ready) {
        m_timer.stop();
        return;
    }
    const bool playing = !m_player->paused();
    if (playing) {
        // mpv reports the position a few dozen times a second; between
        // reports the clock runs on at the playback speed.
        const double ahead = std::min(0.25, m_since.elapsed() / 1000.0 * m_player->speed());
        analyze(m_lastPosition + ahead);
        return;
    }
    // Paused: let the bands fall, then rest.
    bool moving = false;
    for (int i = 0; i < kBands; ++i) {
        m_levels[i] = std::max(0.f, m_levels[i] - 0.05f);
        m_levelList[i] = m_levels[i];
        moving = moving || m_levels[i] > 0;
    }
    for (auto &v : m_waveList)
        v = v.toDouble() * 0.8;
    emit frame();
    if (!moving || !m_running)
        m_timer.stop();
}

void AudioScope::analyze(double seconds) {
    const qsizetype center = qsizetype(seconds * kRate);
    const qsizetype start = center - kWindow / 2;
    std::vector<std::complex<float>> bins(kWindow);
    const auto &window = hann();
    float peak = 0;
    for (int i = 0; i < kWindow; ++i) {
        const qsizetype at = start + i;
        const float sample = at >= 0 && at < m_samples.size() ? m_samples[at] / 32768.f : 0.f;
        peak = std::max(peak, std::abs(sample));
        bins[i] = {sample * window[i], 0};
    }
    fft(bins);

    // Bands spaced evenly in pitch; each takes its loudest bin, tilted up a
    // little toward the treble, which music carries less energy in.
    const double hzPerBin = double(kRate) / kWindow;
    for (int b = 0; b < kBands; ++b) {
        const double lo = kLowHz * std::pow(kHighHz / kLowHz, double(b) / kBands);
        const double hi = kLowHz * std::pow(kHighHz / kLowHz, double(b + 1) / kBands);
        const int from = std::max(1, int(lo / hzPerBin));
        const int to = std::max(from + 1, int(std::ceil(hi / hzPerBin)));
        float strongest = 0;
        for (int k = from; k < to && k < kWindow / 2; ++k)
            strongest = std::max(strongest, std::abs(bins[k]));
        const double amplitude = strongest / (kWindow / 4.0);
        const double mid = std::sqrt(lo * hi);
        const double db = 20 * std::log10(amplitude + 1e-9) + (mid > 200 ? 4.5 * std::log2(mid / 200) : 0);
        const float target = float(std::clamp((db + 58) / 52, 0.0, 1.0));
        float &level = m_levels[b];
        // Quick to rise, slower to fall: it reads as motion, not flicker.
        level = target > level ? level + (target - level) * 0.6f : std::max(target, level - 0.035f);
        m_levelList[b] = level;
    }

    // The waveform, gained so a quiet passage still draws a line worth seeing.
    m_gain += ((peak > 0.02f ? 0.9f / peak : 1.f) - m_gain) * 0.08f;
    const float gain = std::min(m_gain, 8.f);
    const qsizetype span = kWindow / 2;
    for (int i = 0; i < kWavePoints; ++i) {
        const qsizetype at = center - span / 2 + qsizetype(i) * span / kWavePoints;
        const float sample = at >= 0 && at < m_samples.size() ? m_samples[at] / 32768.f : 0.f;
        m_waveList[i] = std::clamp(sample * gain, -1.f, 1.f);
    }
    emit frame();
}
