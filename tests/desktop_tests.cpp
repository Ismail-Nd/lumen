// Mini mode's Hyprland helper and the sleep timer.

#include <QFile>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickStyle>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "player.h"
#include "playlist.h"
#include "settings.h"
#include "system.h"

namespace {

// A hyprctl that logs its arguments, one call per line, and answers `-j
// clients` and `-j monitors` from files beside it.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    QFile file(command);
    if (!file.open(QIODevice::WriteOnly))
        return {};
    file.write("#!/bin/bash\n"
               "dir=\"$(dirname \"$0\")\"\n"
               "printf '%s|' \"$@\" >> \"$dir/calls\"; echo >> \"$dir/calls\"\n"
               "if [ \"$2\" = clients ]; then cat \"$dir/clients.json\"; fi\n"
               "if [ \"$2\" = monitors ]; then cat \"$dir/monitors.json\"; fi\n"
               "if [ \"$1\" = --batch ]; then echo ok; fi\n");
    file.close();
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

void write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(contents);
}

} // namespace

class DesktopTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void offscreenLeavesHyprlandAlone() {
        System system;
        QVERIFY(!system.hyprland());
        QSignalSpy queried(&system, &System::windowQueried);
        system.queryWindow();
        QCOMPARE(queried.count(), 1);
        QVERIFY(queried.first().at(0).toMap().isEmpty());
    }

    void findsItsOwnWindowAndMonitor() {
        QTemporaryDir dir;
        const qint64 pid = QCoreApplication::applicationPid();
        write(dir.filePath("clients.json"),
              QString(R"([{"address":"0xother","pid":1,"monitor":0,"mapped":true},
                          {"address":"0xself","pid":%1,"monitor":1,"mapped":true,"floating":false,
                           "pinned":false,"at":[10,20],"size":[800,600]}])").arg(pid).toUtf8());
        write(dir.filePath("monitors.json"),
              R"([{"id":0,"name":"A","x":0,"y":0,"width":1920,"height":1080,"scale":1,"reserved":[0,0,0,0]},
                  {"id":1,"name":"B","x":1920,"y":0,"width":2560,"height":1440,"scale":2,"reserved":[0,29,0,48]}])");
        System system(fakeHyprctl(dir.path()));
        QVERIFY(system.hyprland());
        QSignalSpy queried(&system, &System::windowQueried);
        system.queryWindow();
        QVERIFY(queried.wait(5000));
        QCOMPARE(queried.first().at(0).toMap().value("address").toString(), QString("0xself"));
        QCOMPARE(queried.first().at(1).toMap().value("name").toString(), QString("B"));
    }

    void dispatchesInOneBatch() {
        QTemporaryDir dir;
        System system(fakeHyprctl(dir.path()));
        system.dispatch({R"(hl.dsp.window.float({ action = "on", window = "address:0x1" }))",
                         R"(hl.dsp.window.pin({ action = "on", window = "address:0x1" }))"});
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(dir.filePath("calls")), 5000);
        QFile calls(dir.filePath("calls"));
        QVERIFY(calls.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(calls.readAll()).trimmed(),
                 QString(R"(--batch|dispatch hl.dsp.window.float({ action = "on", window = "address:0x1" }) ; )"
                         R"(dispatch hl.dsp.window.pin({ action = "on", window = "address:0x1" })|)"));
    }

    // The sleep timer cycles through its steps, and when it fires it fades,
    // puts the volume back, says so, and disarms.
    void sleepTimerCyclesAndFires() {
        QTemporaryDir dir;
        Player player;
        Playlist playlist;
        Settings settings(dir.path());
        System system;
        QQmlEngine engine;
        auto *context = engine.rootContext();
        context->setContextProperty("player", &player);
        context->setContextProperty("playlist", &playlist);
        context->setContextProperty("settings", &settings);
        context->setContextProperty("system", &system);
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            Item {
                id: win
                property var osd: []
                function showOsd(icon, text) { osd.push(text); osd = osd.slice() }
                property alias timer: sleepTimer
                SleepTimer { id: sleepTimer }
            })", QUrl("qrc:/SleepTimerTest.qml"));
        std::unique_ptr<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto *timer = root->property("timer").value<QObject *>();
        QVERIFY(timer);

        QStringList steps;
        for (int i = 0; i < 8; ++i) {
            QMetaObject::invokeMethod(timer, "cycle");
            steps << timer->property("current").toString();
        }
        QCOMPARE(steps, QStringList({"15", "30", "45", "60", "90", "120", "file", "0"}));
        QVERIFY(!timer->property("armed").toBool());

        player.setVolume(80);
        QMetaObject::invokeMethod(timer, "set", Q_ARG(QVariant, QVariant(1.0 / 60)));
        QVERIFY(timer->property("armed").toBool());
        QVERIFY(timer->property("fading").toBool());
        QVERIFY(player.volume() < 80);
        QTRY_VERIFY_WITH_TIMEOUT(!timer->property("armed").toBool(), 3000);
        QCOMPARE(player.volume(), 80.0);
        QCOMPARE(root->property("osd").toStringList().last(), QString("Sleep timer: paused"));

        QMetaObject::invokeMethod(timer, "setThen", Q_ARG(QVariant, QVariant("suspend")));
        QCOMPARE(settings.value("sleep.then").toString(), QString("suspend"));
    }
};

QTEST_MAIN(DesktopTests)
#include "desktop_tests.moc"
