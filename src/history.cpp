#include "history.h"
#include "player.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <algorithm>
#include <cmath>

namespace {

constexpr int recentLimit = 50;

// The picker supplies file URLs, but mpv reports the same files as paths.
QString mediaKey(const QString &location) {
    const QUrl url(location);
    if (url.isLocalFile() || url.scheme().isEmpty())
        return QFileInfo(url.isLocalFile() ? url.toLocalFile() : location).absoluteFilePath();
    return location;
}

} // namespace

History::History(const QString &directory, QObject *parent) : QObject(parent) {
    const QDir dir(directory.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) : directory);
    m_path = dir.filePath("history.json");
    QFile file(m_path);
    if (file.open(QIODevice::ReadOnly)) {
        const auto root = QJsonDocument::fromJson(file.readAll()).object();
        m_recent = root.value("recent").toVariant().toList().mid(0, recentLimit);
        m_bookmarks = root.value("bookmarks").toObject().toVariantMap();
    }
    m_save.setSingleShot(true);
    m_save.setInterval(1000);
    connect(&m_save, &QTimer::timeout, this, &History::flush);
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        if (m_player && m_player->hasMedia())
            record(m_player->path(), m_player->title(), m_player->position(), m_player->duration());
        if (m_save.isActive())
            flush();
    });
}

History::~History() {
    if (m_save.isActive())
        flush();
}

void History::attach(Player *player) {
    if (m_player)
        disconnect(m_player, nullptr, this, nullptr);
    m_player = player;
    if (player) {
        connect(player, &Player::aboutToUnload, this, [this, player](const QString &path, double pos, double duration) {
            record(path, player->title(), pos, duration);
        });
    }
}

int History::findRecent(const QString &url) const {
    const QString key = mediaKey(url);
    for (int i = 0; i < m_recent.size(); ++i) {
        if (mediaKey(m_recent.at(i).toMap().value("url").toString()) == key)
            return i;
    }
    return -1;
}

double History::resumePosition(const QString &url) const {
    const QVariantMap item = m_recent.value(findRecent(url)).toMap();
    const double position = item.value("position").toDouble();
    return position >= 5 && !item.value("watched").toBool() ? position : 0;
}

void History::record(const QString &url, const QString &title, double position, double duration) {
    if (url.isEmpty())
        return;
    position = std::isfinite(position) ? std::max(0.0, position) : 0;
    duration = std::isfinite(duration) ? std::max(0.0, duration) : 0;
    const int old = findRecent(url);
    if (old >= 0)
        m_recent.removeAt(old);
    QString label = title;
    if (label.isEmpty()) {
        const QUrl source(url);
        label = source.scheme().isEmpty() ? QFileInfo(url).fileName() : source.fileName();
        if (label.isEmpty())
            label = source.host();
    }
    m_recent.prepend(QVariantMap{{"url", url}, {"title", label}, {"position", position}, {"duration", duration},
                                {"watched", duration > 0 && position >= 0.95 * duration},
                                {"lastPlayed", QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)}});
    if (m_recent.size() > recentLimit)
        m_recent.removeLast();
    m_save.start();
    emit recentChanged();
}

void History::removeRecent(const QString &url) {
    const int i = findRecent(url);
    if (i < 0)
        return;
    m_recent.removeAt(i);
    m_save.start();
    emit recentChanged();
}

void History::clearRecent() {
    if (m_recent.isEmpty())
        return;
    m_recent.clear();
    m_save.start();
    emit recentChanged();
}

QVariantList History::bookmarks(const QString &url) const {
    return m_bookmarks.value(mediaKey(url)).toList();
}

void History::addBookmark(const QString &url, double time, const QString &title) {
    if (url.isEmpty() || !std::isfinite(time) || time < 0)
        return;
    auto marks = bookmarks(url);
    const auto at = std::upper_bound(marks.begin(), marks.end(), time, [](double t, const QVariant &mark) {
        return t < mark.toMap().value("time").toDouble();
    });
    marks.insert(at, QVariantMap{{"time", time}, {"title", title}});
    m_bookmarks.insert(mediaKey(url), marks);
    m_save.start();
    emit bookmarksChanged(url);
}

void History::removeBookmark(const QString &url, int index) {
    auto marks = bookmarks(url);
    if (index < 0 || index >= marks.size())
        return;
    marks.removeAt(index);
    if (marks.isEmpty())
        m_bookmarks.remove(mediaKey(url));
    else
        m_bookmarks.insert(mediaKey(url), marks);
    m_save.start();
    emit bookmarksChanged(url);
}

void History::flush() {
    m_save.stop();
    const auto json = QJsonDocument::fromVariant(QVariantMap{{"recent", m_recent}, {"bookmarks", m_bookmarks}})
                          .toJson(QJsonDocument::Compact);
    QSaveFile file(m_path);
    file.setDirectWriteFallback(false);
    if (!QDir().mkpath(QFileInfo(m_path).absolutePath()) || !file.open(QIODevice::WriteOnly)
        || file.write(json) != json.size() || !file.commit())
        qWarning() << "Could not save history" << m_path << file.errorString();
}
