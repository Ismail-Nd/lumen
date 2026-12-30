#include "onlinesubtitles.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFuture>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTimer>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <zlib.h>

#include "player.h"
#include "settings.h"

namespace {

const QString kApi = QStringLiteral("https://rest.opensubtitles.org/search");

// Lowercase letters and digits only, so "After (2019)" and "after.2019" meet.
QString normalized(const QString &text) {
    QString out;
    for (const QChar c : text.toLower())
        if (c.isLetterOrNumber())
            out += c;
    return out;
}

// Search terms go in the path, as lowercase words joined by %20.
QString pathTerm(const QString &text) {
    return QString::fromLatin1(QUrl::toPercentEncoding(text.toLower().simplified()));
}

const QStringList &offered() {
    // OpenSubtitles' codes: ISO 639-2/B, plus pob for Brazilian Portuguese.
    static const QStringList codes = {
        "eng", "spa", "fre", "ger", "ita", "por", "pob", "dut", "swe", "nor", "dan", "fin", "pol", "cze",
        "slo", "hun", "rum", "bul", "gre", "tur", "rus", "ukr", "ara", "heb", "per", "hin", "ben", "ind",
        "may", "tha", "vie", "chi", "jpn", "kor", "swa", "hrv", "srp", "slv", "est", "lav", "lit"};
    return codes;
}

} // namespace

OnlineSubtitles::OnlineSubtitles(const QString &version, Settings *settings, QObject *parent)
    : QObject(parent), m_version(version), m_settings(settings) {
    QString language = settings ? settings->value("subtitles.language").toString() : QString();
    if (!offered().contains(language)) {
        language = QLocale::languageToCode(QLocale().language(), QLocale::ISO639Part2B);
        if (!offered().contains(language))
            language = QStringLiteral("eng");
    }
    m_language = language;
    m_automatic = settings && settings->value("subtitles.online", false).toBool();
}

void OnlineSubtitles::attach(Player *player) {
    m_player = player;
    connect(player, &Player::fileLoaded, this, &OnlineSubtitles::videoLoaded);
}

void OnlineSubtitles::setLanguage(const QString &code) {
    if (code == m_language || !offered().contains(code))
        return;
    m_language = code;
    if (m_settings)
        m_settings->setValue("subtitles.language", code);
    emit languageChanged();
}

void OnlineSubtitles::setAutomatic(bool on) {
    if (on == m_automatic)
        return;
    m_automatic = on;
    if (m_settings)
        m_settings->setValue("subtitles.online", on);
    emit automaticChanged();
}

QVariantList OnlineSubtitles::languages() const {
    QVariantList list;
    for (const QString &code : offered()) {
        QString name;
        if (code == QLatin1String("pob")) {
            name = QLocale(QLocale::Portuguese, QLocale::Brazil).nativeLanguageName() + QStringLiteral(" (Brasil)");
        } else {
            const QLocale locale(QLocale::codeToLanguage(code, QLocale::ISO639Part2B));
            name = locale.nativeLanguageName();
        }
        if (!name.isEmpty())
            name[0] = name[0].toUpper();
        list.append(QVariantMap{{"code", code}, {"name", name}});
    }
    return list;
}

OnlineSubtitles::Guess OnlineSubtitles::guessFromFileName(const QString &fileName) {
    Guess guess;
    QString name = QFileInfo(fileName).fileName();
    static const QRegularExpression extension(QStringLiteral("\\.(mkv|mp4|m4v|avi|mov|wmv|webm|ts|m2ts|mpg|mpeg|flv|ogv)$"),
                                              QRegularExpression::CaseInsensitiveOption);
    name.remove(extension);
    // Bracketed tags carry the release group and site, never the title.
    static const QRegularExpression brackets(QStringLiteral("\\[[^\\]]*\\]|\\{[^}]*\\}"));
    name.replace(brackets, QStringLiteral(" "));
    name.replace(QRegularExpression(QStringLiteral("[._]+")), QStringLiteral(" "));

    static const QRegularExpression episode(QStringLiteral("\\bS(\\d{1,2})\\s?E(\\d{1,3})\\b|\\b(\\d{1,2})x(\\d{2,3})\\b"),
                                            QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression year(QStringLiteral("\\(?\\b(19[2-9]\\d|20[0-4]\\d)\\b\\)?"));
    static const QRegularExpression tag(
        QStringLiteral("\\b(2160p|1080p|720p|576p|480p|4k|uhd|hdr|web-?dl|web-?rip|webrip|web|bluray|blu-ray|brrip|bdrip|"
                       "dvdrip|dvd|hdrip|hdtv|hdcam|cam|x264|x265|h ?264|h ?265|hevc|avc|xvid|aac\\d?|ac3|dts|ddp?5|"
                       "atmos|10bit|remux|proper|repack|extended|unrated|imax|multi|subbed|dubbed)\\b"),
        QRegularExpression::CaseInsensitiveOption);

    int cut = name.size();
    const QRegularExpressionMatch e = episode.match(name);
    if (e.hasMatch()) {
        guess.season = (e.captured(1).isEmpty() ? e.captured(3) : e.captured(1)).toInt();
        guess.episode = (e.captured(2).isEmpty() ? e.captured(4) : e.captured(2)).toInt();
        cut = std::min<int>(cut, e.capturedStart());
    }
    // The last year before the tags, so "2001 A Space Odyssey 1968" keeps its title.
    QRegularExpressionMatchIterator years = year.globalMatch(name);
    while (years.hasNext()) {
        const QRegularExpressionMatch y = years.next();
        if (y.capturedStart() == 0 || y.capturedStart() > cut)
            continue;
        guess.year = y.captured(1).toInt();
        cut = std::min<int>(cut, y.capturedStart());
    }
    const QRegularExpressionMatch t = tag.match(name);
    if (t.hasMatch() && t.capturedStart() > 0)
        cut = std::min<int>(cut, t.capturedStart());
    QString title = name.left(cut);
    title.replace(QRegularExpression(QStringLiteral("[\\-–(]+\\s*$")), QString());
    guess.title = title.simplified();
    if (guess.title.isEmpty())
        guess.title = name.simplified();
    return guess;
}

QString OnlineSubtitles::fileHash(const QString &path) {
    QFile file(path);
    const qint64 size = file.size();
    constexpr qint64 chunk = 65536;
    if (size < chunk || !file.open(QIODevice::ReadOnly))
        return {};
    quint64 hash = quint64(size);
    for (const qint64 offset : {qint64(0), size - chunk}) {
        if (!file.seek(offset))
            return {};
        const QByteArray data = file.read(chunk);
        if (data.size() != chunk)
            return {};
        for (qint64 i = 0; i < chunk; i += 8)
            hash += qFromLittleEndian<quint64>(data.constData() + i);
    }
    return QStringLiteral("%1").arg(hash, 16, 16, QLatin1Char('0'));
}

QVariantList OnlineSubtitles::rank(const QByteArray &json, const Guess &guess) {
    static const QSet<QString> formats = {"srt", "ass", "ssa", "vtt", "sub", "smi"};
    const QString wanted = normalized(guess.title);
    struct Scored {
        double score;
        QVariantMap map;
    };
    QList<Scored> scored;
    QSet<QString> seen;
    for (const QJsonValue &value : QJsonDocument::fromJson(json).array()) {
        const QJsonObject r = value.toObject();
        const QString id = r.value("IDSubtitleFile").toString();
        const QString format = r.value("SubFormat").toString().toLower();
        const QString link = r.value("SubDownloadLink").toString();
        if (id.isEmpty() || seen.contains(id) || !formats.contains(format) || !link.startsWith(QLatin1String("https://")))
            continue;
        if (r.value("SubSumCD").toString().toInt() > 1)
            continue;
        seen.insert(id);

        const bool exact = r.value("MatchedBy").toString() == QLatin1String("moviehash");
        const bool isEpisode = r.value("MovieKind").toString() == QLatin1String("episode");
        // An episode's MovieName is `"Show" Episode title`; the show is quoted.
        QString name = r.value("MovieName").toString();
        static const QRegularExpression quoted(QStringLiteral("^\"([^\"]+)\""));
        const QRegularExpressionMatch show = quoted.match(name);
        const QString series = show.hasMatch() ? show.captured(1) : name;
        const int year = r.value("MovieYear").toString().toInt();
        const int season = r.value("SeriesSeason").toString().toInt();
        const int episode = r.value("SeriesEpisode").toString().toInt();
        const qint64 downloads = r.value("SubDownloadsCnt").toString().toLongLong();
        const bool impaired = r.value("SubHearingImpaired").toString() == QLatin1String("1");

        const bool titleMatch = !wanted.isEmpty() && normalized(series) == wanted;
        bool fits = titleMatch;
        double score = std::log10(double(downloads) + 1.0) * 20.0;
        if (exact)
            score += 1000;
        if (titleMatch)
            score += 300;
        else if (!wanted.isEmpty() && normalized(series).contains(wanted))
            score += 40;
        if (guess.episode > 0) {
            const bool same = isEpisode && season == guess.season && episode == guess.episode;
            score += same ? 300 : -500;
            fits = fits && same;
        } else {
            if (isEpisode)
                score -= 200;
            if (guess.year > 0) {
                const bool sameYear = std::abs(year - guess.year) <= 1;
                score += year == guess.year ? 200 : sameYear ? 100 : -400;
                fits = fits && sameYear && !isEpisode;
            }
        }
        if (impaired)
            score -= 8;
        if (r.value("SubBad").toString() == QLatin1String("1"))
            score -= 150;

        QString title = series;
        if (isEpisode && season > 0)
            title += QStringLiteral(" · S%1E%2").arg(season, 2, 10, QLatin1Char('0')).arg(episode, 2, 10, QLatin1Char('0'));
        else if (year > 0)
            title += QStringLiteral(" (%1)").arg(year);
        QStringList detail;
        if (exact)
            detail << OnlineSubtitles::tr("Matches this file");
        detail << OnlineSubtitles::tr("%L1 downloads").arg(downloads);
        if (impaired)
            detail << OnlineSubtitles::tr("SDH");
        scored.append({score, QVariantMap{
                                  {"id", id},
                                  {"title", title},
                                  {"file", r.value("SubFileName").toString()},
                                  {"detail", detail.join(OnlineSubtitles::tr(" · "))},
                                  {"language", r.value("LanguageName").toString()},
                                  {"iso", r.value("ISO639").toString()},
                                  {"format", format},
                                  {"link", link},
                                  {"exact", exact},
                                  // Close enough to load without asking.
                                  {"good", exact || fits},
                              }});
    }
    std::stable_sort(scored.begin(), scored.end(), [](const Scored &a, const Scored &b) { return a.score > b.score; });
    QVariantList out;
    for (const Scored &s : std::as_const(scored))
        out.append(s.map);
    return out;
}

QByteArray OnlineSubtitles::removeAds(const QByteArray &srt) {
    static const QRegularExpression ad(
        QStringLiteral("osdb\\.link|opensubtitles|www\\.|https?://|become (a )?vip|advertise your product|"
                       "subtitles? (downloaded|ripped) (from|by)|api\\.|\\bOSDb\\b"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression blank(QStringLiteral("\\n[ \\t]*\\n"));
    QString text = QString::fromUtf8(srt);
    const bool utf8 = text.toUtf8() == srt;
    if (!utf8)
        text = QString::fromLatin1(srt); // Kept byte for byte; mpv guesses the codepage.
    text.remove(QLatin1Char('\r'));
    const QStringList blocks = text.split(blank, Qt::SkipEmptyParts);
    QStringList kept;
    for (const QString &block : blocks) {
        QStringList lines = block.trimmed().split(QLatin1Char('\n'));
        const int arrow = lines.indexOf(QRegularExpression(QStringLiteral(".*-->.*")));
        if (arrow < 0)
            continue;
        const QString body = lines.mid(arrow + 1).join(QLatin1Char('\n'));
        if (ad.match(body).hasMatch())
            continue;
        kept << QStringLiteral("%1\n%2\n%3").arg(kept.size() + 1).arg(lines[arrow], body);
    }
    if (kept.isEmpty())
        return srt;
    const QString out = kept.join(QStringLiteral("\n\n")) + QLatin1Char('\n');
    return utf8 ? out.toUtf8() : out.toLatin1();
}

QByteArray OnlineSubtitles::gunzip(const QByteArray &data) {
    z_stream stream{};
    if (inflateInit2(&stream, 16 + MAX_WBITS) != Z_OK)
        return {};
    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(data.constData()));
    stream.avail_in = uInt(data.size());
    QByteArray out;
    char buffer[65536];
    int status = Z_OK;
    while (status == Z_OK) {
        stream.next_out = reinterpret_cast<Bytef *>(buffer);
        stream.avail_out = sizeof buffer;
        status = inflate(&stream, Z_NO_FLUSH);
        if (status != Z_OK && status != Z_STREAM_END)
            break;
        out.append(buffer, int(sizeof buffer - stream.avail_out));
        if (out.size() > 32 * 1024 * 1024)
            break;
    }
    inflateEnd(&stream);
    return status == Z_STREAM_END ? out : QByteArray();
}

void OnlineSubtitles::videoLoaded() {
    if (!m_player)
        return;
    const QString path = m_player->path();
    ++m_generation;
    for (const auto &reply : std::as_const(m_pending))
        if (reply)
            reply->abort();
    m_pending.clear();
    m_video = path;
    m_guess = guessFromFileName(path.contains(QStringLiteral("://")) ? m_player->title() : path);
    m_results.clear();
    setStatus(false, {});
    emit guessChanged();
    if (!m_automatic || path.contains(QStringLiteral("://")))
        return;
    // After the subtitles beside the video have had their turn.
    QTimer::singleShot(2500, this, [this, path] {
        if (!m_player || m_player->path() != path || !m_player->hasVideo() || m_busy)
            return;
        for (const QVariant &track : m_player->tracks())
            if (track.toMap().value("type").toString() == QLatin1String("sub"))
                return;
        start({}, Then::LoadBest);
    });
}

void OnlineSubtitles::search(const QString &query) { start(query, Then::List); }

void OnlineSubtitles::fetchBest() { start({}, Then::LoadBest); }

void OnlineSubtitles::setStatus(bool busy, const QString &text) {
    if (busy == m_busy && text == m_status)
        return;
    m_busy = busy;
    m_status = text;
    emit changed();
}

void OnlineSubtitles::request(const QString &url, std::function<void(const QByteArray &)> done) {
    if (!m_network)
        m_network = new QNetworkAccessManager(this);
    QNetworkRequest request{QUrl(url)};
    const QByteArray agent = QStringLiteral("Lumen v%1").arg(m_version).toUtf8();
    request.setRawHeader("X-User-Agent", agent);
    request.setHeader(QNetworkRequest::UserAgentHeader, agent);
    request.setTransferTimeout(20000);
    QNetworkReply *reply = m_network->get(request);
    m_pending.append(reply);
    const int generation = m_generation;
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, done] {
        reply->deleteLater();
        m_pending.removeAll(reply);
        if (generation != m_generation)
            return;
        done(reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray());
    });
}

void OnlineSubtitles::start(const QString &query, Then then) {
    if (!m_player || !m_player->hasMedia()) {
        emit message(tr("Open a video first"));
        return;
    }
    const int generation = ++m_generation;
    for (const auto &reply : std::as_const(m_pending))
        if (reply)
            reply->abort();
    m_pending.clear();
    m_collected.clear();
    m_results.clear();
    const Guess guess = query.trimmed().isEmpty() ? m_guess : guessFromFileName(query.trimmed());
    if (guess.title.isEmpty()) {
        setStatus(false, tr("Type a title to search for"));
        return;
    }
    setStatus(true, tr("Searching OpenSubtitles…"));
    const QString language = QStringLiteral("sublanguageid-") + m_language;

    // The title search; its path parts must be in alphabetical order.
    auto byTitle = [this, guess, language, then, generation] {
        if (generation != m_generation)
            return;
        QString path = kApi;
        if (guess.episode > 0)
            path += QStringLiteral("/episode-%1").arg(guess.episode);
        QString terms = guess.title;
        if (guess.year > 0 && guess.episode == 0)
            terms += QStringLiteral(" %1").arg(guess.year);
        path += QStringLiteral("/query-") + pathTerm(terms);
        if (guess.episode > 0)
            path += QStringLiteral("/season-%1").arg(guess.season);
        path += QLatin1Char('/') + language;
        request(path, [this, guess, then](const QByteArray &body) {
            if (!body.isEmpty())
                m_collected.append(QJsonDocument::fromJson(body).array().toVariantList());
            const QByteArray all = QJsonDocument(QJsonArray::fromVariantList(m_collected)).toJson(QJsonDocument::Compact);
            m_results = rank(all, guess);
            finish(then);
        });
    };

    const QString video = m_player->path();
    if (!query.trimmed().isEmpty() || video.contains(QStringLiteral("://"))) {
        byTitle();
        return;
    }
    // The fingerprint reads the file's ends: off the GUI thread for slow drives.
    QtFuture::makeReadyVoidFuture()
        .then(QtFuture::Launch::Async, [video] { return fileHash(video); })
        .then(this, [this, video, language, generation, byTitle](const QString &hash) {
            if (generation != m_generation)
                return;
            if (hash.isEmpty()) {
                byTitle();
                return;
            }
            const qint64 size = QFileInfo(video).size();
            request(QStringLiteral("%1/moviebytesize-%2/moviehash-%3/%4").arg(kApi).arg(size).arg(hash, language),
                    [this, byTitle](const QByteArray &body) {
                        if (!body.isEmpty())
                            m_collected.append(QJsonDocument::fromJson(body).array().toVariantList());
                        byTitle();
                    });
        });
}

void OnlineSubtitles::finish(Then then) {
    if (m_results.isEmpty()) {
        setStatus(false, tr("No subtitles found in this language"));
        if (then == Then::LoadBest)
            emit message(tr("No subtitles found online"));
        return;
    }
    if (then == Then::List) {
        setStatus(false, tr("%n result(s)", nullptr, int(m_results.size())));
        return;
    }
    if (!m_results.first().toMap().value("good").toBool()) {
        setStatus(false, tr("No exact match. Pick one from the list."));
        emit message(tr("No exact subtitle match. Choose one in Subtitles."));
        return;
    }
    download(0);
}

QString OnlineSubtitles::savePath(const QVariantMap &result) const {
    const QString format = result.value("format").toString();
    QString language = result.value("iso").toString();
    if (language.isEmpty())
        language = m_language;
    const QFileInfo video(m_video);
    if (!m_video.contains(QStringLiteral("://")) && QFileInfo(video.absolutePath()).isWritable()) {
        // Beside the video, where mpv finds it again next time.
        const QString base = video.absolutePath() + QLatin1Char('/') + video.completeBaseName() + QLatin1Char('.') + language;
        QString path = base + QLatin1Char('.') + format;
        for (int n = 2; QFileInfo::exists(path); ++n)
            path = base + QStringLiteral("-%1.").arg(n) + format;
        return path;
    }
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/lumen/subtitles");
    QDir().mkpath(cache);
    return cache + QLatin1Char('/') + result.value("id").toString() + QLatin1Char('.') + format;
}

void OnlineSubtitles::download(int index) {
    if (index < 0 || index >= m_results.size() || !m_player)
        return;
    const QVariantMap result = m_results.at(index).toMap();
    const int generation = ++m_generation;
    setStatus(true, tr("Downloading…"));
    const QString video = m_video;
    request(result.value("link").toString(), [this, result, video, generation](const QByteArray &body) {
        if (generation != m_generation)
            return;
        QByteArray data = gunzip(body);
        if (data.isEmpty()) {
            setStatus(false, tr("The download failed"));
            emit message(tr("The subtitle download failed"));
            return;
        }
        if (result.value("format").toString() == QLatin1String("srt"))
            data = removeAds(data);
        // The same subtitle downloaded again reuses its file.
        QString path = savePath(result);
        const QFileInfo saved(path);
        static const QRegularExpression numbered(QStringLiteral("-\\d+$"));
        const QString base = saved.completeBaseName().remove(numbered);
        const QStringList patterns{base + QLatin1Char('.') + saved.suffix(), base + QStringLiteral("-*.") + saved.suffix()};
        for (const QFileInfo &other : QDir(saved.absolutePath()).entryInfoList(patterns, QDir::Files)) {
            QFile existing(other.absoluteFilePath());
            if (existing.size() == data.size() && existing.open(QIODevice::ReadOnly) && existing.readAll() == data) {
                path = other.absoluteFilePath();
                break;
            }
        }
        if (!QFileInfo::exists(path)) {
            QFile file(path);
            if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size()) {
                setStatus(false, tr("Could not save the subtitles"));
                return;
            }
        }
        if (!m_player || m_player->path() != video)
            return;
        const QString title = result.value("language").toString() + tr(" · OpenSubtitles");
        bool loaded = false;
        for (const QVariant &entry : m_player->tracks()) {
            const QVariantMap track = entry.toMap();
            if (track.value("external-filename").toString() == path) {
                m_player->setTrack(QStringLiteral("sub"), track.value("id"));
                loaded = true;
            }
        }
        if (!loaded)
            m_player->command({"sub-add", path, "select", title});
        setStatus(false, tr("Loaded %1").arg(result.value("file").toString()));
        emit message(tr("%1 subtitles loaded").arg(result.value("language").toString()));
        emit downloaded(path, result.value("exact").toBool());
    });
}
