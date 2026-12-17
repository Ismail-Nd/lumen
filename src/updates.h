#pragma once

#include <QObject>
#include <QPointer>
#include <QString>

class QNetworkAccessManager;
class Settings;

// Tells the user when a newer Lumen is out. Once per launch, a few seconds
// after the window opens, it asks GitHub for the latest release of the
// project and compares its tag with the running version. It sends nothing
// about the user: a plain request with a generic "Lumen/<version>" agent.
// Turned off with the setting "updates.check": false, and never in tests or
// screenshot runs. Installing stays with the package manager (yay -Syu).
class Updates : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString current READ current CONSTANT)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString latest READ latest NOTIFY changed)
    Q_PROPERTY(QString url READ url NOTIFY changed)
    Q_PROPERTY(bool checking READ checking NOTIFY changed)

public:
    static constexpr auto kRepository = "Ismail-Nd/lumen";

    explicit Updates(const QString &current, Settings *settings = nullptr, QObject *parent = nullptr);

    QString current() const { return m_current; }
    bool available() const { return m_available; }
    QString latest() const { return m_latest; }
    QString url() const { return m_url; }
    bool checking() const { return m_checking; }

    // A check on start, unless turned off.
    void checkSoon();
    // A check the user asked for: says so even when Lumen is up to date.
    Q_INVOKABLE void check();
    // Stop showing this version's notice.
    Q_INVOKABLE void skip();
    // Installs the latest release: install.sh in a terminal, where pacman
    // can ask for the password. Without a terminal launcher, the release page.
    Q_INVOKABLE void install();

    // Whether the release tagged `tag` ("v0.2.0" or "0.2.0") is newer.
    static bool isNewer(const QString &current, const QString &tag);
    // Reads a GitHub "latest release" reply; false if it isn't one.
    bool takeReply(const QByteArray &json);

signals:
    void changed();
    // The answer to a check the user asked for, in their language.
    void message(const QString &text);

private:
    void request(bool manual);

    QString m_current;
    QPointer<Settings> m_settings;
    QNetworkAccessManager *m_network = nullptr;
    bool m_available = false;
    bool m_checking = false;
    QString m_latest;
    QString m_url;
};
