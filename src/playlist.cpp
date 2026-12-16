#include "playlist.h"
#include "history.h"
#include "player.h"

#include <QCollator>
#include <QDateTime>
#include <QDir>
#include <QEventLoopLocker>
#include <QFile>
#include <QFuture>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QSet>
#include <QTextStream>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <memory>

namespace {

QString localPath(const QString &location) {
    const QUrl url(location);
    if (url.isLocalFile())
        return url.toLocalFile();
    return url.scheme().isEmpty() ? location : QString();
}

bool isMedia(const QString &path) {
    static const QSet<QString> extensions{
        "mkv", "mp4", "webm", "avi", "mov", "wmv", "flv", "m4v", "ts", "m2ts", "mpg",
        "mpeg", "3gp", "ogv", "mp3", "flac", "wav", "ogg", "opus", "m4a", "aac", "wma",
        "ape", "alac", "aiff", "aif", "mka", "mts", "vob", "asf", "m4b", "oga", "av1"};
    return extensions.contains(QFileInfo(path).suffix().toLower());
}

bool isPlaylist(const QString &path) {
    const auto suffix = QFileInfo(path).suffix().toLower();
    return suffix == "m3u" || suffix == "m3u8" || suffix == "pls";
}

QCollator naturalOrder() {
    QCollator collator(QLocale().language() == QLocale::C ? QLocale(QLocale::English) : QLocale());
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    return collator;
}

// A context-bound continuation cannot touch a playlist that has gone away.
template<typename Work, typename Done>
void inBackground(QObject *context, Work work, Done done) {
    QtFuture::makeReadyVoidFuture()
        .then(QtFuture::Launch::Async, [work = std::move(work), lock = std::make_unique<QEventLoopLocker>()] {
            return work();
        })
        .then(context, std::move(done));
}

} // namespace

Playlist::Playlist(QObject *parent) : QAbstractListModel(parent) {}

QHash<int, QByteArray> Playlist::roleNames() const {
    return {{UrlRole, "url"}, {TitleRole, "title"}, {DurationRole, "duration"},
            {CurrentRole, "current"}, {IndexRole, "index"}};
}

int Playlist::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : count();
}

QVariant Playlist::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.model() != this || index.row() >= count())
        return {};
    const auto &item = m_entries.at(index.row());
    switch (role) {
    case UrlRole: return item.url;
    case Qt::DisplayRole:
    case TitleRole: return item.title;
    case DurationRole: return item.duration;
    case CurrentRole: return index.row() == m_current;
    case IndexRole: return index.row();
    default: return {};
    }
}

void Playlist::setPlayer(Player *player) {
    if (m_player)
        disconnect(m_player, nullptr, this, nullptr);
    m_player = player;
    if (!player)
        return;
    connect(player, &Player::endReached, this, [this] {
        if (m_current < 0 || m_entries.at(m_current).pending)
            return;
        // A completed item has to restart at zero even if its old resume point
        // is still in history until Player::open emits aboutToUnload.
        if (m_repeat == "one" || (m_repeat == "all" && count() == 1))
            m_player->open(m_entries.at(m_current).url);
        else
            next();
    });
    // mpv can publish the duration and stream title after fileLoaded.
    connect(player, &Player::fileLoaded, this, &Playlist::updateMetadata);
    connect(player, &Player::pathChanged, this, &Playlist::updateMetadata);
    connect(player, &Player::durationChanged, this, &Playlist::updateMetadata);
    connect(player, &Player::titleChanged, this, &Playlist::updateMetadata);
}

void Playlist::updateMetadata() {
    if (m_current < 0 || !m_player->hasMedia())
        return;
    auto &item = m_entries[m_current];
    const QString path = localPath(item.url);
    if (item.pending || m_player->path() != (path.isEmpty() ? item.url : path))
        return;
    if (path.isEmpty() && !m_player->title().isEmpty() && item.title != m_player->title()) {
        item.title = m_player->title();
        emit dataChanged(index(m_current), index(m_current), {TitleRole, Qt::DisplayRole});
    }
    if (m_player->duration() > 0)
        setDuration(m_current, m_player->duration());
}

void Playlist::setHistory(History *history) {
    m_history = history;
}

void Playlist::setRepeat(const QString &repeat) {
    if (m_repeat == repeat || (repeat != "off" && repeat != "one" && repeat != "all"))
        return;
    m_repeat = repeat;
    emit repeatChanged();
}

void Playlist::setShuffle(bool shuffle) {
    if (m_shuffle == shuffle)
        return;
    m_shuffle = shuffle;
    resetOrder();
    emit shuffleChanged();
}

Playlist::Entry Playlist::entry(const QString &location) {
    const QString path = localPath(location);
    if (!path.isEmpty())
        return {location, QFileInfo(path).fileName()};
    const QUrl remote(location);
    QString label = remote.host();
    if (!remote.fileName().isEmpty())
        label += "/" + remote.fileName();
    return {location, label};
}

QList<Playlist::Entry> Playlist::readList(const QString &location) {
    const QString path = localPath(location);
    QFile file(path);
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly))
        return {};
    const QDir base = QFileInfo(path).absoluteDir();
    const bool pls = path.endsWith(".pls", Qt::CaseInsensitive);
    QList<Entry> entries;
    QMap<int, Entry> tracks;
    Entry info;
    auto resolve = [&base](const QString &url) {
        return QUrl(url).scheme().isEmpty() ? QDir::cleanPath(base.absoluteFilePath(url)) : url;
    };
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    while (!stream.atEnd()) {
        const QString line = stream.readLine().trimmed();
        if (line.isEmpty())
            continue;
        if (pls) {
            const int equal = line.indexOf('=');
            if (equal < 1)
                continue;
            QString key = line.left(equal).trimmed().toLower();
            const QString value = line.mid(equal + 1).trimmed();
            int split = key.size();
            while (split > 0 && key.at(split - 1).isDigit())
                --split;
            const int number = key.mid(split).toInt();
            key.truncate(split);
            if (number <= 0)
                continue;
            if (key == "file" && !value.isEmpty())
                tracks[number].url = resolve(value);
            else if (key == "title")
                tracks[number].title = value;
            else if (key == "length")
                tracks[number].duration = value.toDouble();
        } else if (line.startsWith("#EXT-X-")) {
            // An HLS manifest is one stream. Its segments belong to mpv.
            return {entry(location)};
        } else if (line.startsWith("#EXTINF:")) {
            const int comma = line.indexOf(',');
            info.duration = line.mid(8, comma - 8).toDouble();
            info.title = comma >= 0 ? line.mid(comma + 1).trimmed() : QString();
        } else if (!line.startsWith('#')) {
            info.url = resolve(line);
            entries.append(info);
            info = {};
        }
    }
    if (pls)
        entries = tracks.values();
    entries.removeIf([](const Entry &item) { return item.url.isEmpty(); });
    for (auto &item : entries) {
        if (item.title.isEmpty())
            item.title = entry(item.url).title;
        if (item.duration < 0 || !std::isfinite(item.duration))
            item.duration = 0;
    }
    return entries;
}

QList<Playlist::Entry> Playlist::expand(const QStringList &urls) {
    QList<Entry> result;
    const auto collator = naturalOrder();
    for (const QString &url : urls) {
        const QString path = localPath(url);
        if (!path.isEmpty() && QFileInfo(path).isDir()) {
            const QDir dir(path);
            auto files = dir.entryList(QDir::Files | QDir::Readable, QDir::NoSort);
            files.removeIf([](const QString &name) { return !isMedia(name); });
            std::sort(files.begin(), files.end(), collator);
            for (const QString &name : std::as_const(files))
                result.append(entry(QUrl::fromLocalFile(dir.absoluteFilePath(name)).toString()));
        } else if (isPlaylist(path)) {
            result.append(readList(url));
        } else {
            result.append(entry(url));
        }
    }
    return result;
}

int Playlist::addUrls(const QStringList &urls, bool replace) {
    QStringList sources = urls;
    sources.removeAll(QString());
    if (sources.isEmpty())
        return -1;
    if (replace)
        clear();
    const int first = count();
    const bool scan = sources.size() > 1000 || std::any_of(sources.cbegin(), sources.cend(), [](const QString &url) {
        const QString path = localPath(url);
        return !path.isEmpty() && !isMedia(path);
    });
    if (!scan) {
        QList<Entry> entries;
        entries.reserve(sources.size());
        for (const QString &url : std::as_const(sources))
            entries.append(entry(url));
        insertEntries(first, std::move(entries));
    } else {
        // Reserve a stable target for playIndex(first) while this batch is being read.
        Entry pending = entry(sources.first());
        pending.pending = true;
        const quint64 id = m_nextId;
        insertEntries(first, {pending});
        inBackground(this, [sources] { return expand(sources); },
                     [this, id](QList<Entry> entries) { finishExpansion(id, std::move(entries)); });
    }
    return first;
}

void Playlist::insertEntries(int row, QList<Entry> entries) {
    if (entries.isEmpty())
        return;
    ++m_revision;
    const int oldCurrent = m_current;
    const double oldTotal = m_total;
    const int size = entries.size();
    beginInsertRows({}, row, row + size - 1);
    for (auto &item : entries) {
        item.id = m_nextId++;
        m_total += item.duration;
    }
    if (row == count()) {
        m_entries.append(std::move(entries));
    } else {
        m_entries.insert(row, size, Entry{});
        std::move(entries.begin(), entries.end(), m_entries.begin() + row);
    }
    if (m_current >= row)
        m_current += size;
    if (m_shuffle) {
        const int start = m_current < 0 ? 0 : m_order.indexOf(m_entries.at(m_current).id) + 1;
        for (int i = row; i < row + size; ++i)
            m_order.append(m_entries.at(i).id);
        std::shuffle(m_order.begin() + start, m_order.end(), *QRandomGenerator::global());
    }
    endInsertRows();
    if (row + size < count())
        emit dataChanged(index(row + size), index(count() - 1), {IndexRole});
    emit countChanged();
    if (oldCurrent != m_current)
        emit currentIndexChanged();
    if (oldTotal != m_total)
        emit totalDurationChanged();
}

void Playlist::finishExpansion(quint64 id, QList<Entry> entries) {
    const int row = rowForId(id);
    if (row < 0)
        return;
    if (entries.isEmpty()) {
        remove(row);
        return;
    }
    ++m_revision;
    Entry first = entries.takeFirst();
    first.id = id;
    m_total += first.duration;
    m_entries[row] = first;
    emit dataChanged(index(row), index(row));
    if (first.duration > 0)
        emit totalDurationChanged();
    insertEntries(row + 1, std::move(entries));
    if (m_current == row)
        selectRow(row);
}

int Playlist::rowForId(quint64 id) const {
    for (int i = 0; i < count(); ++i) {
        if (m_entries.at(i).id == id)
            return i;
    }
    return -1;
}

void Playlist::resetOrder() {
    m_order.clear();
    if (!m_shuffle)
        return;
    // Shuffle identities so moving a row or repeating a URL never changes what was visited.
    if (m_current >= 0)
        m_order.append(m_entries.at(m_current).id);
    for (int i = 0; i < count(); ++i) {
        if (i != m_current)
            m_order.append(m_entries.at(i).id);
    }
    std::shuffle(m_order.begin() + (m_current >= 0 ? 1 : 0), m_order.end(), *QRandomGenerator::global());
}

void Playlist::playIndex(int row) {
    if (row < 0 || row >= count())
        return;
    selectRow(row);
    if (m_shuffle)
        resetOrder();
}

void Playlist::selectRow(int row) {
    const int before = m_current;
    m_current = row;
    const Entry item = m_entries.at(row);
    if (before != row) {
        if (before >= 0)
            emit dataChanged(index(before), index(before), {CurrentRole});
        emit dataChanged(index(row), index(row), {CurrentRole});
        emit currentIndexChanged();
    }
    if (m_player && !item.pending)
        m_player->open(item.url, m_history ? m_history->resumePosition(item.url) : -1);
}

void Playlist::advance(int step) {
    if (count() == 0)
        return;
    int pos = m_current;
    if (m_shuffle && pos >= 0)
        pos = m_order.indexOf(m_entries.at(pos).id);
    if (pos < 0)
        pos = step > 0 ? 0 : count() - 1;
    else if (m_repeat != "one")
        pos += step;
    if (pos < 0 || pos >= count()) {
        if (m_repeat != "all")
            return;
        pos = pos < 0 ? count() - 1 : 0;
    }
    selectRow(m_shuffle ? rowForId(m_order.at(pos)) : pos);
}

void Playlist::next() {
    advance(1);
}

void Playlist::previous() {
    advance(-1);
}

void Playlist::remove(int row) {
    if (row < 0 || row >= count())
        return;
    ++m_revision;
    const int old = m_current;
    beginRemoveRows({}, row, row);
    const Entry item = m_entries.takeAt(row);
    m_order.removeOne(item.id);
    m_total = count() ? std::max(0.0, m_total - item.duration) : 0;
    if (old == row)
        m_current = -1;
    else if (old > row)
        --m_current;
    endRemoveRows();
    if (row < count())
        emit dataChanged(index(row), index(count() - 1), {IndexRole});
    emit countChanged();
    if (item.duration > 0)
        emit totalDurationChanged();
    if (old == row && count() && !item.pending)
        playIndex(std::min(row, count() - 1));
    else if (m_current != old)
        emit currentIndexChanged();
}

void Playlist::move(int from, int to) {
    if (from < 0 || from >= count() || to < 0 || to >= count() || from == to)
        return;
    ++m_revision;
    const int old = m_current;
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_entries.move(from, to);
    if (old == from)
        m_current = to;
    else if (from < old && old <= to)
        --m_current;
    else if (to <= old && old < from)
        ++m_current;
    endMoveRows();
    emit dataChanged(index(std::min(from, to)), index(std::max(from, to)), {IndexRole});
    if (m_current != old)
        emit currentIndexChanged();
}

void Playlist::clear() {
    if (m_entries.isEmpty())
        return;
    ++m_revision;
    const int old = m_current;
    const double total = m_total;
    beginResetModel();
    m_entries.clear();
    m_order.clear();
    m_current = -1;
    m_total = 0;
    endResetModel();
    emit countChanged();
    if (old >= 0)
        emit currentIndexChanged();
    if (total > 0)
        emit totalDurationChanged();
}

void Playlist::sortBy(const QString &key) {
    if (count() < 2 || (key != "name" && key != "date" && key != "random"))
        return;
    const quint64 revision = ++m_revision;
    auto sorted = [items = m_entries, key] {
        QList<int> rows;
        QList<QDateTime> dates;
        for (int i = 0; i < items.size(); ++i) {
            rows.append(i);
            if (key == "date") {
                const QString path = localPath(items.at(i).url);
                dates.append(path.isEmpty() ? QDateTime() : QFileInfo(path).lastModified());
            }
        }
        if (key == "random") {
            std::shuffle(rows.begin(), rows.end(), *QRandomGenerator::global());
        } else {
            const auto collator = naturalOrder();
            std::stable_sort(rows.begin(), rows.end(), [&](int a, int b) {
                if (key == "date")
                    return dates.at(a) > dates.at(b);
                return collator(items.at(a).title, items.at(b).title);
            });
        }
        return rows;
    };
    auto apply = [this, revision](const QList<int> &rows) {
        // A later edit takes precedence over a sort still waiting on filesystem metadata.
        if (revision != m_revision)
            return;
        const int old = m_current;
        QList<Entry> result;
        result.reserve(count());
        for (int row : rows)
            result.append(m_entries.at(row));
        beginResetModel();
        m_entries = std::move(result);
        m_current = rows.indexOf(old);
        endResetModel();
        if (old != m_current)
            emit currentIndexChanged();
    };
    if (key == "date" || count() > 1000)
        inBackground(this, sorted, apply);
    else
        apply(sorted());
}

void Playlist::setDuration(int row, double seconds) {
    if (row < 0 || row >= count() || !std::isfinite(seconds) || seconds < 0)
        return;
    auto &item = m_entries[row];
    if (item.pending || item.duration == seconds)
        return;
    m_total += seconds - item.duration;
    item.duration = seconds;
    emit dataChanged(index(row), index(row), {DurationRole});
    emit totalDurationChanged();
}

bool Playlist::save(const QString &m3uPath) const {
    const QString path = localPath(m3uPath);
    if (path.isEmpty())
        return false;
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << "#EXTM3U\n";
    for (const auto &item : m_entries) {
        if (item.pending || item.url.contains('\n') || item.url.contains('\r'))
            return false;
        QString title = item.title;
        title.replace('\n', ' ').replace('\r', ' ');
        const QString url = QUrl(item.url).scheme().isEmpty() ? QFileInfo(item.url).absoluteFilePath() : item.url;
        out << "#EXTINF:" << QString::number(item.duration > 0 ? item.duration : -1, 'g', 15)
            << ',' << title << '\n' << url << '\n';
    }
    out.flush();
    return out.status() == QTextStream::Ok && file.commit();
}

bool Playlist::load(const QString &m3uPath) {
    const QString path = localPath(m3uPath);
    if (path.isEmpty())
        return false;
    auto entries = readList(m3uPath);
    if (entries.isEmpty())
        return false;
    clear();
    insertEntries(0, std::move(entries));
    return true;
}
