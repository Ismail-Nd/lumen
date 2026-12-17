import QtQuick
import QtQuick.Controls

// Build the cascading menus on first use, keeping their delegates and track
// bindings out of the startup path.
QtObject {
    id: host
    property CmdMenu popupMenu
    readonly property bool visible: popupMenu?.visible ?? false

    function popupAt(x, y) {
        if (!popupMenu)
            popupMenu = factory.createObject(win.contentItem)
        popupMenu.popup(win.contentItem, Qt.point(x, y))
    }

    component Separator: MenuSeparator {
        implicitHeight: 1 + 2 * ui.s2
        enabled: false
        verticalPadding: ui.s2
        padding: ui.s2
        horizontalPadding: ui.s4
        background: null
        contentItem: Rectangle { implicitHeight: 1; color: ui.border }
    }

    component TrackMenu: CmdMenu {
        id: tracks
        required property string kind
        readonly property var options: player.tracks.filter(t => t.type === kind)
        width: 290
        Instantiator {
            model: tracks.options
            delegate: CmdMenuItem {
                required property var modelData
                text: actions.trackName(modelData)
                selected: !!modelData.selected
                onTriggered: actions.selectTrack(tracks.kind, modelData)
            }
            onObjectAdded: (index, object) => tracks.insertItem(index + (tracks.kind === "sub" ? 1 : 0), object)
            onObjectRemoved: (index, object) => tracks.removeItem(object)
        }
    }

    component ChoiceMenu: CmdMenu {
        id: choices
        required property var options
        required property var current
        signal chosen(var value, string label)
        width: 220
        Instantiator {
            model: choices.options
            delegate: CmdMenuItem {
                required property var modelData
                text: modelData[1]
                selected: modelData[0] === choices.current
                onTriggered: choices.chosen(modelData[0], text)
            }
            onObjectAdded: (index, object) => choices.insertItem(index, object)
            onObjectRemoved: (index, object) => choices.removeItem(object)
        }
    }

    readonly property Component factory: Component {
        CmdMenu {
            id: context
            onAboutToShow: {
                win.chromeHolds++
                win.poke()
            }
            onClosed: {
                win.chromeHolds--
                win.poke()
            }

            CmdMenuItem {
                command: "play-pause"
                text: player.paused || !player.hasMedia ? qsTr("Play") : qsTr("Pause")
                glyph: player.paused || !player.hasMedia ? "play" : "pause"
            }
            CmdMenuItem { command: "open-file" }
            CmdMenuItem { command: "open-url" }
            CmdMenuItem { command: "open-folder" }
            Separator {}
            TrackMenu {
                kind: "audio"
                title: qsTr("Audio track")
                icon.name: "audio-lines"
                enabled: options.length > 0
            }
            TrackMenu {
                id: subtitles
                kind: "sub"
                title: qsTr("Subtitle track")
                icon.name: "captions"
                CmdMenuItem {
                    text: qsTr("Off")
                    selected: !subtitles.options.some(t => t.selected)
                    onTriggered: actions.selectTrack("sub", null)
                }
                CmdMenuItem { command: "open-subtitle" }
            }
            ChoiceMenu {
                title: qsTr("Speed")
                icon.name: "gauge"
                options: [0.25, 0.5, 0.75, 1, 1.25, 1.5, 1.75, 2, 2.5, 3, 4].map(v => [v, qsTr("%1×").arg(v)])
                current: player.speed
                onChosen: value => actions.speed(value)
            }
            ChoiceMenu {
                title: qsTr("Aspect")
                icon.name: "ratio"
                options: [[-2, qsTr("Original")], [4/3, qsTr("4:3")], [16/9, qsTr("16:9")], [16/10, qsTr("16:10")],
                          [1, qsTr("1:1")], [21/9, qsTr("21:9")], [2.35, qsTr("2.35:1")]]
                current: {
                    const ratio = Number(player.props["video-aspect-override"] ?? -2)
                    return options.find(pair => Math.abs(pair[0] - ratio) < 0.001)?.[0] ?? ratio
                }
                onChosen: (value, label) => {
                    player.set("video-aspect-override", value < 0 ? "no" : value)
                    win.showOsd("ratio", qsTr("Aspect %1").arg(label))
                }
            }
            CmdMenu {
                title: qsTr("Zoom")
                icon.name: "zoom-in"
                width: 220
                CmdMenuItem { command: "zoom-in" }
                CmdMenuItem { command: "zoom-out" }
                CmdMenuItem { command: "zoom-reset" }
            }
            ChoiceMenu {
                title: qsTr("Rotate")
                icon.name: "rotate-cw-square"
                options: [0, 90, 180, 270].map(v => [v, qsTr("%1°").arg(v)])
                current: Number(player.props["video-rotate"] || 0)
                onChosen: (value, label) => {
                    player.set("video-rotate", value)
                    win.showOsd("rotate-cw-square", qsTr("Rotation %1").arg(label))
                }
            }
            Separator {}
            CmdMenuItem { command: "screenshot" }
            CmdMenuItem { command: "copy-timestamp" }
            CmdMenuItem { command: "add-bookmark" }
            CmdMenuItem { command: "ab-loop"; selected: player.abLoopA >= 0 }
            Separator {}
            CmdMenuItem { command: "panel-playlist" }
            CmdMenuItem { command: "panel-video" }
            CmdMenuItem { command: "panel-audio" }
            CmdMenuItem { command: "panel-equalizer" }
            CmdMenuItem { command: "panel-info" }
            Separator {}
            CmdMenuItem {
                command: "fullscreen"
                glyph: win.fullscreen ? "minimize" : "maximize"
                text: win.fullscreen ? qsTr("Exit fullscreen") : qsTr("Fullscreen")
            }
            CmdMenuItem { command: "always-on-top"; selected: !!(win.flags & Qt.WindowStaysOnTopHint) }
            CmdMenuItem {
                command: "mini-mode"
                text: win.mini ? qsTr("Exit mini player") : qsTr("Mini player")
                selected: win.mini
            }
            SleepTimer.Choices {
                title: sleepTimer.armed && sleepTimer.shortText !== ""
                       ? qsTr("Sleep timer · %1").arg(sleepTimer.shortText) : qsTr("Sleep timer")
            }
            Separator {}
            CmdMenuItem { command: "quit" }
        }
    }
}
