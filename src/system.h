#pragma once

#include <QObject>

#include <functional>
#include <QStringList>
#include <QVariantMap>

class QProcess;

// The desktop around Lumen: Hyprland window placement for mini mode and the
// sleep timer's suspend. Every call is asynchronous; nothing here ever waits
// for a process on the GUI thread.
class System : public QObject {
    Q_OBJECT
    // Running under Hyprland on a real display (not offscreen), so the
    // compositor can float, pin and place the window.
    Q_PROPERTY(bool hyprland READ hyprland CONSTANT)
    Q_PROPERTY(qint64 pid READ pid CONSTANT)

public:
    // An empty hyprctl means the one on PATH, and only on a real Hyprland
    // session; tests pass a fake one, which also turns Hyprland support on.
    explicit System(const QString &hyprctl = {}, QObject *parent = nullptr);

    bool hyprland() const { return m_hyprland; }
    qint64 pid() const;

    // Looks up this process's window and the monitor it is on, then emits
    // windowQueried(window, monitor): hyprctl's client and monitor objects,
    // both empty when the window isn't found.
    Q_INVOKABLE void queryWindow();
    // Runs Lua dispatcher expressions (`hl.dsp.window.pin({...})`) in one
    // `hyprctl --batch`, in order.
    Q_INVOKABLE void dispatch(const QStringList &dispatchers);
    Q_INVOKABLE void suspend();

signals:
    void windowQueried(const QVariantMap &window, const QVariantMap &monitor);

private:
    void run(const QStringList &arguments, std::function<void(const QByteArray &)> done);

    QString m_hyprctl;
    bool m_hyprland = false;
};
