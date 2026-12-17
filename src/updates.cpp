#include "updates.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QDesktopServices>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QVersionNumber>

#include "settings.h"

Updates::Updates(const QString &current, Settings *settings, QObject *parent)
    : QObject(parent), m_current(current), m_settings(settings) {}

bool Updates::isNewer(const QString &current, const QString &tag) {
    QString version = tag.trimmed();
    if (version.startsWith('v') || version.startsWith('V'))
        version.remove(0, 1);
    const QVersionNumber latest = QVersionNumber::fromString(version);
    return !latest.isNull() && latest > QVersionNumber::fromString(current);
}

void Updates::checkSoon() {
    if (qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT") || qEnvironmentVariableIsSet("LUMEN_NO_UPDATE_CHECK"))
        return;
    if (m_settings && m_settings->value("updates.check", true) == QVariant(false))
        return;
    // Not on the way to the first frame.
    QTimer::singleShot(4000, this, [this] { request(false); });
}

void Updates::check() { request(true); }

void Updates::skip() {
    if (m_settings && !m_latest.isEmpty())
        m_settings->setValue("updates.skip", m_latest);
    if (m_available) {
        m_available = false;
        emit changed();
    }
}

bool Updates::takeReply(const QByteArray &json) {
    const QJsonObject release = QJsonDocument::fromJson(json).object();
    const QString tag = release.value("tag_name").toString();
    if (tag.isEmpty() || release.value("draft").toBool() || release.value("prerelease").toBool())
        return false;
    m_latest = tag.startsWith('v') ? tag.mid(1) : tag;
    m_url = release.value("html_url").toString();
    const bool skipped = m_settings && m_settings->value("updates.skip").toString() == m_latest;
    m_available = isNewer(m_current, tag) && !skipped;
    emit changed();
    return true;
}

void Updates::request(bool manual) {
    if (m_checking)
        return;
    if (!m_network)
        m_network = new QNetworkAccessManager(this);
    QNetworkRequest request(QUrl(QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(kRepository)));
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Lumen/%1").arg(m_current));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setTransferTimeout(10000);
    m_checking = true;
    emit changed();
    QNetworkReply *reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, manual] {
        reply->deleteLater();
        m_checking = false;
        const bool ok = reply->error() == QNetworkReply::NoError && takeReply(reply->readAll());
        if (!ok)
            emit changed();
        if (!manual)
            return;
        if (!ok)
            emit message(tr("Could not check for updates"));
        else if (isNewer(m_current, m_latest))
            emit message(tr("Lumen %1 is available").arg(m_latest));
        else
            emit message(tr("Lumen is up to date"));
    });
}

void Updates::install() {
    const QString terminal = QStandardPaths::findExecutable("xdg-terminal-exec");
    if (terminal.isEmpty()) {
        QDesktopServices::openUrl(QUrl(m_url.isEmpty() ? QStringLiteral("https://github.com/%1/releases/latest").arg(kRepository) : m_url));
        return;
    }
    const QString script = QStringLiteral(
        "curl -fsSL https://raw.githubusercontent.com/%1/master/install.sh | bash; "
        "echo; read -rp 'Press Enter to close. Reopen Lumen to use the new version.'").arg(kRepository);
    if (!QProcess::startDetached(terminal, {"bash", "-c", script}))
        QDesktopServices::openUrl(QUrl(m_url));
}
