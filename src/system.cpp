#include "system.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>

System::System(const QString &hyprctl, QObject *parent) : QObject(parent) {
    if (!hyprctl.isEmpty()) {
        m_hyprctl = hyprctl;
        m_hyprland = true;
    } else {
        // Offscreen runs (tests, `omarchy agent look`) have no window for
        // the compositor to move, so they leave Hyprland alone.
        m_hyprctl = "hyprctl";
        m_hyprland = !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE")
                     && QGuiApplication::platformName() != "offscreen";
    }
}

qint64 System::pid() const {
    return QCoreApplication::applicationPid();
}

void System::run(const QStringList &arguments, std::function<void(const QByteArray &)> done) {
    auto *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::SeparateChannels);
    connect(process, &QProcess::finished, this, [process, done](int code, QProcess::ExitStatus status) {
        const QByteArray out = process->readAllStandardOutput();
        if (status != QProcess::NormalExit || code != 0)
            qWarning("lumen: hyprctl failed: %s", process->readAllStandardError().trimmed().constData());
        if (done)
            done(status == QProcess::NormalExit && code == 0 ? out : QByteArray());
        process->deleteLater();
    });
    connect(process, &QProcess::errorOccurred, this, [process, done](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        qWarning("lumen: could not start hyprctl");
        if (done)
            done({});
        process->deleteLater();
    });
    process->start(m_hyprctl, arguments);
}

void System::queryWindow() {
    if (!m_hyprland) {
        emit windowQueried({}, {});
        return;
    }
    run({"-j", "clients"}, [this](const QByteArray &clients) {
        QJsonObject window;
        const qint64 self = pid();
        for (const auto &value : QJsonDocument::fromJson(clients).array()) {
            const QJsonObject client = value.toObject();
            // A child process could share the pid only if it had a window;
            // the mapped, visible one is ours.
            if (client.value("pid").toInteger() == self && client.value("mapped").toBool(true)) {
                window = client;
                break;
            }
        }
        if (window.isEmpty()) {
            emit windowQueried({}, {});
            return;
        }
        run({"-j", "monitors"}, [this, window](const QByteArray &monitors) {
            QJsonObject monitor;
            const auto list = QJsonDocument::fromJson(monitors).array();
            for (const auto &value : list) {
                if (value.toObject().value("id").toInt(-1) == window.value("monitor").toInt(-2)) {
                    monitor = value.toObject();
                    break;
                }
            }
            if (monitor.isEmpty())
                for (const auto &value : list)
                    if (value.toObject().value("focused").toBool())
                        monitor = value.toObject();
            emit windowQueried(window.toVariantMap(), monitor.toVariantMap());
        });
    });
}

void System::dispatch(const QStringList &dispatchers) {
    if (!m_hyprland || dispatchers.isEmpty())
        return;
    QStringList commands;
    for (QString expression : dispatchers) {
        // hyprctl --batch splits on ';', so a literal one must be escaped.
        expression.replace('\\', "\\\\").replace(';', "\\;");
        commands << "dispatch " + expression;
    }
    run({"--batch", commands.join(" ; ")}, [](const QByteArray &out) {
        if (out.contains("error"))
            qWarning("lumen: hyprctl: %s", out.trimmed().constData());
    });
}

void System::suspend() {
    if (!QProcess::startDetached("systemctl", {"suspend"}))
        qWarning("lumen: could not run systemctl suspend");
}
