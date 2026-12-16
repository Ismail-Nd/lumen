#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantMap>

class Player;

class Settings : public QObject {
    Q_OBJECT

public:
    explicit Settings(const QString &directory = {}, QObject *parent = nullptr);
    ~Settings() override;

    void apply(Player *player);
    Q_INVOKABLE QVariantMap defaults() const;
    Q_INVOKABLE QVariant value(const QString &key, const QVariant &fallback = {}) const;
    Q_INVOKABLE void setValue(const QString &key, const QVariant &value);

signals:
    void changed(const QString &key);

private:
    void flush();

    QString m_path;
    QVariantMap m_values;
    QTimer m_save;
    QPointer<Player> m_player;
};
