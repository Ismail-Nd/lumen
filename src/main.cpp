// lumen — a fast, keyboard-first media player for Omarchy, built on libmpv.

#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QElapsedTimer>
#include <cstdio>
#include <QUrl>

#include <QFontDatabase>
#include <QQmlEngine>
#include <QSGRendererInterface>
#include <QStandardPaths>

#include "audioscope.h"
#include "filepicker.h"
#include "history.h"
#include "iconprovider.h"
#include "mediainfo.h"
#include "mpvvideo.h"
#include "player.h"
#include "playlist.h"
#include "settings.h"
#include "system.h"
#include "thumbnailer.h"
#include "theme.h"
#include "translator.h"
#include "updates.h"
#include "onlinesubtitles.h"
#include "subtitlesync.h"

int main(int argc, char *argv[]) {
    QElapsedTimer startup;
    startup.start();
    // --version and --help answer without a display, before Qt opens one.
    for (int i = 1; i < argc; ++i) {
        const QByteArray arg(argv[i]);
        if (arg == "--version" || arg == "-v") {
            std::printf("lumen %s\n", LUMEN_VERSION);
            return 0;
        }
        if (arg == "--help" || arg == "-h") {
            std::printf("Usage: lumen [file or URL ...]\n\nA fast, keyboard-first media player. Press ? in the window for shortcuts.\n");
            return 0;
        }
    }
    // mpv renders through OpenGL, so the scene graph must use it too; it has
    // to be chosen before the first window exists.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    // A translucent window, so the compositor can blur the desktop behind
    // Lumen's glass. Video itself is always drawn opaque.
    QQuickWindow::setDefaultAlphaBuffer(true);
    QGuiApplication app(argc, argv);
    app.setApplicationName("lumen");
    app.setApplicationVersion(QStringLiteral(LUMEN_VERSION));

    // Matches the window to lumen.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("lumen");
    app.setWindowIcon(QIcon::fromTheme("lumen", QIcon(":/lumen.png")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Player player;
    Playlist playlist;
    // A screenshot run (`omarchy agent look app`) works on a copy of the
    // user's history and settings, so pressing keys in it never changes them.
    QTemporaryDir sandbox;
    QString historyDir, settingsDir;
    if (qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT") && sandbox.isValid()) {
        historyDir = sandbox.filePath("data");
        settingsDir = sandbox.filePath("config");
        QDir().mkpath(historyDir);
        QDir().mkpath(settingsDir);
        QFile::copy(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/history.json",
                    historyDir + "/history.json");
        QFile::copy(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/settings.json",
                    settingsDir + "/settings.json");
    }
    History history(historyDir);
    Settings settings(settingsDir);
    Thumbnailer thumbnails;
    MediaInfo mediaInfo;
    FilePicker picker;

    playlist.setPlayer(&player);
    playlist.setHistory(&history);
    history.attach(&player);
    settings.apply(&player);
    thumbnails.attach(&player);
    Updates updates(QStringLiteral(LUMEN_VERSION), &settings);
    updates.checkSoon();
    OnlineSubtitles onlineSubtitles(QStringLiteral(LUMEN_VERSION), &settings);
    onlineSubtitles.attach(&player);
    QObject::connect(&onlineSubtitles, &OnlineSubtitles::message, &player, &Player::message);
    SubtitleSync subtitleSync(&settings);
    subtitleSync.attach(&player);
    QObject::connect(&subtitleSync, &SubtitleSync::message, &player, &Player::message);
    // Found by title, a subtitle may be timed for another release: align it.
    QObject::connect(&onlineSubtitles, &OnlineSubtitles::downloaded, &subtitleSync, [&](const QString &path, bool exact) {
        if (!exact && subtitleSync.automatic() && path.endsWith(QLatin1String(".srt")))
            subtitleSync.alignFile(path);
    });
    AudioScope audioScope;
    audioScope.attach(&player);
    QObject::connect(&player, &Player::pathChanged, &picker, [&] { picker.followFile(player.path()); });

    // IBM Plex Sans and Lilex, the faces Monodrive sets its interface in on
    // Linux, ship inside the binary so Lumen looks the same on every machine.
    // The desktop's monospace stays available for the Omarchy look.
    QString uiFamily = "IBM Plex Sans", codeFamily = "Lilex";
    for (const char *face : {"IBMPlexSans-Regular", "IBMPlexSans-Medium", "IBMPlexSans-SemiBold", "Lilex-Regular", "Lilex-Medium"}) {
        const int id = QFontDatabase::addApplicationFont(QString(":/fonts/%1.ttf").arg(face));
        if (id < 0)
            qWarning("lumen: could not load the %s font", face);
    }
    const QString mono = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
    QFont font(uiFamily);
    font.setPixelSize(13);
    font.setHintingPreference(QFont::PreferNoHinting);
    app.setFont(font);

    qmlRegisterType<MpvVideo>("Lumen", 1, 0, "MpvVideo");
    qmlRegisterType<MpvSoftwareVideo>("Lumen", 1, 0, "MpvSoftwareVideo");
    qmlRegisterUncreatableType<Player>("Lumen", 1, 0, "Player", "Player is provided by the app");

    // Destroy the window and its render contexts before terminating libmpv.
    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.addImageProvider("icon", new IconProvider);
    engine.addImageProvider("thumb", Thumbnailer::provider());
    engine.rootContext()->setContextProperty("monoFamily", mono);
    engine.rootContext()->setContextProperty("uiFamily", uiFamily);
    engine.rootContext()->setContextProperty("codeFamily", codeFamily);
    engine.rootContext()->setContextProperty("player", &player);
    engine.rootContext()->setContextProperty("playlist", &playlist);
    engine.rootContext()->setContextProperty("history", &history);
    engine.rootContext()->setContextProperty("settings", &settings);
    engine.rootContext()->setContextProperty("thumbnails", &thumbnails);
    engine.rootContext()->setContextProperty("mediaInfo", &mediaInfo);
    engine.rootContext()->setContextProperty("picker", &picker);
    engine.rootContext()->setContextProperty("system", new System({}, &engine));
    engine.rootContext()->setContextProperty("audioScope", &audioScope);
    engine.rootContext()->setContextProperty("updates", &updates);
    engine.rootContext()->setContextProperty("onlineSubtitles", &onlineSubtitles);
    engine.rootContext()->setContextProperty("subtitleSync", &subtitleSync);
    // Files given on the command line, as absolute URLs, for Main.qml to play.
    QStringList startFiles;
    for (const QString &arg : app.arguments().mid(1))
        if (!arg.startsWith('-'))
            startFiles << (QUrl(arg).scheme().size() > 1 ? arg : QUrl::fromUserInput(arg, QDir::currentPath(), QUrl::AssumeLocalFile).toString());
    engine.rootContext()->setContextProperty("startFiles", startFiles);
    if (qEnvironmentVariableIsSet("LUMEN_STARTUP"))
        std::fprintf(stderr, "lumen: ready to load QML at %lld ms\n", static_cast<long long>(startup.elapsed()));
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // LUMEN_STARTUP=1 prints how long the window took to load and to show
    // its first frame, then quits: a quick check that startup stays fast.
    if (qEnvironmentVariableIsSet("LUMEN_STARTUP")) {
        std::fprintf(stderr, "lumen: QML loaded in %lld ms\n", static_cast<long long>(startup.elapsed()));
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
            QObject::connect(window, &QQuickWindow::frameSwapped, &app, [&startup] {
                std::fprintf(stderr, "lumen: first frame at %lld ms\n", static_cast<long long>(startup.elapsed()));
                QCoreApplication::quit();
            }, Qt::SingleShotConnection);
    }

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
