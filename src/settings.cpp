#include "settings.h"
#include "player.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QJSValue>

Settings::Settings(const QString &directory, QObject *parent) : QObject(parent) {
    const QDir dir(directory.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) : directory);
    m_path = dir.filePath("settings.json");
    QFile file(m_path);
    if (file.open(QIODevice::ReadOnly))
        m_values = QJsonDocument::fromJson(file.readAll()).object().toVariantMap();
    m_save.setSingleShot(true);
    m_save.setInterval(500);
    connect(&m_save, &QTimer::timeout, this, &Settings::flush);
}

Settings::~Settings() {
    if (m_save.isActive())
        flush();
}

QVariantMap Settings::defaults() const {
    static const QVariantMap values{
        {"volume", 100.0}, {"muted", false}, {"eq.bands", QVariantList(10, 0.0)},
        {"eq.preamp", 0.0}, {"eq.preset", "flat"}, {"seek.small", 5}, {"seek.large", 30},
        {"screenshot.folder", QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + "/Lumen"},
        {"sub.scale", 1.0}, {"sub.font", QString()}, {"panel.last", QString()}, {"remainingTime", false}};
    return values;
}

QVariant Settings::value(const QString &key, const QVariant &fallback) const {
    const auto it = m_values.constFind(key);
    return it != m_values.cend() ? it.value() : defaults().value(key, fallback);
}

void Settings::setValue(const QString &key, const QVariant &value) {
    // QML arrays must survive the engine that created them.
    const QVariant stored = value.metaType() == QMetaType::fromType<QJSValue>()
        ? value.value<QJSValue>().toVariant() : value;
    if (this->value(key) == stored)
        return;
    m_values.insert(key, stored);
    m_save.start();
    emit changed(key);
}

void Settings::apply(Player *player) {
    if (m_player)
        disconnect(m_player, nullptr, this, nullptr);
    m_player = player;
    if (!player)
        return;
    player->setVolume(value("volume").toDouble());
    player->setMuted(value("muted").toBool());
    connect(player, &Player::volumeChanged, this, [this, player] { setValue("volume", player->volume()); });
    connect(player, &Player::mutedChanged, this, [this, player] { setValue("muted", player->muted()); });
}

void Settings::flush() {
    const auto json = QJsonDocument::fromVariant(m_values).toJson(QJsonDocument::Compact);
    QSaveFile file(m_path);
    file.setDirectWriteFallback(false);
    if (!QDir().mkpath(QFileInfo(m_path).absolutePath()) || !file.open(QIODevice::WriteOnly)
        || file.write(json) != json.size() || !file.commit())
        qWarning() << "Could not save settings" << m_path << file.errorString();
}
