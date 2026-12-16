import QtCore
import QtQuick
import QtQuick.Effects
import QtQuick.Shapes

// The start screen (design.md §4.2): a dashed drop zone with Open File and
// Open URL, then the recent files as Monodrive rows with progress, date and
// a remove button. ↑/↓ move, ↩ plays, Delete removes when the list has focus.
Item {
    id: idle
    property bool dragActive: false

    readonly property var recent: typeof history !== "undefined" && history.recent !== undefined ? history.recent : []
    readonly property string home: StandardPaths.writableLocation(StandardPaths.HomeLocation).toString().replace(/^file:\/\//, "")
    readonly property var audioExtensions: ["mp3", "flac", "m4a", "aac", "ogg", "oga", "opus", "wav", "wma", "alac", "ape", "aiff", "mka"]

    function iconFor(url) {
        if (/^(https?|rtmp|rtsp|ftp):/.test(url))
            return "globe"
        const m = /\.([a-z0-9]+)$/i.exec(url)
        return m && audioExtensions.indexOf(m[1].toLowerCase()) >= 0 ? "music" : "film"
    }
    function fileName(url) {
        const clean = decodeURIComponent(String(url).replace(/[?#].*$/, ""))
        const parts = clean.split("/")
        return parts[parts.length - 1] || clean
    }
    function folderOf(url) {
        const s = String(url)
        const local = s.startsWith("file://") || s.startsWith("/")
        if (!local)
            return s.replace(/^[a-z]+:\/\//i, "").replace(/\/[^\/]*$/, "")
        let path = s.startsWith("file://") ? decodeURIComponent(s.substring(7)) : s
        path = path.substring(0, path.lastIndexOf("/")) || "/"
        if (home !== "" && path.startsWith(home))
            path = "~" + path.substring(home.length)
        return path
    }
    function relative(iso) {
        const then = Date.parse(iso)
        if (isNaN(then))
            return ""
        const minutes = Math.max(0, (Date.now() - then) / 60000)
        if (minutes < 1) return qsTr("now")
        if (minutes < 60) return qsTr("%1m").arg(Math.floor(minutes))
        const hours = minutes / 60
        if (hours < 24) return qsTr("%1h").arg(Math.floor(hours))
        const days = hours / 24
        if (days < 7) return qsTr("%1d").arg(Math.floor(days))
        if (days < 35) return qsTr("%1w").arg(Math.floor(days / 7))
        if (days < 365) return qsTr("%1mo").arg(Math.floor(days / 30))
        return qsTr("%1y").arg(Math.floor(days / 365))
    }
    function play(index) {
        if (index >= 0 && index < recent.length)
            win.openFiles([recent[index].url], false)
    }
    function remove(index) {
        if (index >= 0 && index < recent.length && typeof history.removeRecent === "function")
            history.removeRecent(recent[index].url)
    }

    // A soft pool of shade under the content, so it reads over whatever the
    // glass lets through (a bright wallpaper, a video in the window behind).
    RectangularShadow {
        x: column.x - ui.s7
        y: column.y - ui.s7
        width: column.width + ui.s7 * 2
        height: column.height + ui.s7 * 2
        radius: ui.radius * 3
        blur: 72
        spread: 8
        color: Qt.rgba(0, 0, 0, ui.light ? 0.10 : 0.45)
        visible: ui.glassWindow
    }

    Column {
        id: column
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.max(ui.barHeight + ui.s7, Math.round(idle.height * 0.22))
        width: Math.min(ui.palette, idle.width - ui.s6 * 2)
        spacing: 0

        // ── Drop zone ────────────────────────────────────────────────────
        Item {
            id: drop
            width: parent.width
            height: 160

            Shape {
                anchors.fill: parent
                ShapePath {
                    strokeWidth: 1
                    strokeColor: idle.dragActive ? ui.accent : dropArea.containsMouse ? ui.fillPressed : ui.border
                    strokeStyle: ShapePath.DashLine
                    dashPattern: [4, 4]
                    fillColor: idle.dragActive ? ui.mix(ui.bg, ui.accent, 0.06) : ui.alpha(ui.surface, 0.7)
                    joinStyle: ShapePath.MiterJoin
                    PathRectangle {
                        x: 0.5
                        y: 0.5
                        width: drop.width - 1
                        height: drop.height - 1
                        radius: ui.radius
                    }
                }
            }

            MouseArea {
                id: dropArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: actions.run("open-file")
            }

            Column {
                anchors.centerIn: parent
                spacing: ui.s5

                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 32
                    height: 32
                    radius: 16
                    color: idle.dragActive ? ui.buttonHover : ui.buttonRest
                    border.width: 1
                    border.color: ui.buttonBorder
                    Glyph {
                        anchors.centerIn: parent
                        name: idle.dragActive ? "import" : "circle-plus"
                        color: idle.dragActive ? ui.accent : ui.buttonInk
                    }
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: idle.dragActive ? qsTr("Release to play") : qsTr("Drop a file or folder to play")
                    color: ui.text
                    font.family: ui.font
                    font.pixelSize: ui.body
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: ui.s4
                    opacity: idle.dragActive ? 0 : 1
                    ChromeTextButton {
                        text: qsTr("Open File")
                        primary: true
                        keys: qsTr("Ctrl+O")
                        onClicked: actions.run("open-file")
                    }
                    ChromeTextButton {
                        text: qsTr("Open URL")
                        keys: qsTr("Ctrl+U")
                        onClicked: actions.run("open-url")
                    }
                }
            }
        }

        Item { width: 1; height: ui.s7 }

        // ── Recent ───────────────────────────────────────────────────────
        Item {
            width: parent.width
            height: ui.row
            Text {
                anchors.left: parent.left
                anchors.leftMargin: ui.s4
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("RECENT")
                color: ui.sectionLabel
                font.family: ui.font
                font.pixelSize: ui.caption
                font.weight: Font.Medium
                font.letterSpacing: 0.5
            }
            ChromeTextButton {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: idle.recent.length > 0
                ghost: true
                fontSize: ui.caption
                text: qsTr("Clear")
                tip: qsTr("Clear recent files")
                onClicked: if (typeof history.clearRecent === "function") history.clearRecent()
            }
        }

        Item { width: 1; height: ui.s2 }

        Column {
            visible: idle.recent.length === 0
            width: parent.width
            topPadding: ui.s4
            spacing: ui.s2
            Text {
                x: ui.s4
                text: qsTr("No recent files")
                color: ui.textMuted
                font.family: ui.font
                font.pixelSize: ui.body
            }
            Text {
                x: ui.s4
                width: parent.width - ui.s4 * 2
                text: qsTr("Files you play show up here, with where you left off.")
                wrapMode: Text.Wrap
                color: ui.textMuted
                font.family: ui.font
                font.pixelSize: ui.caption
            }
        }

        ListView {
            id: list
            objectName: "recentList"
            visible: idle.recent.length > 0
            width: parent.width
            height: Math.max(0, Math.min(contentHeight, idle.height - column.y - y - ui.s6))
            clip: true
            spacing: ui.s1
            model: idle.recent
            currentIndex: -1
            activeFocusOnTab: true
            boundsBehavior: Flickable.StopAtBounds
            keyNavigationEnabled: false

            Keys.onShortcutOverride: e => {
                if (e.key === Qt.Key_Up || e.key === Qt.Key_Down || e.key === Qt.Key_Return
                        || e.key === Qt.Key_Enter || e.key === Qt.Key_Delete)
                    e.accepted = true
            }
            Keys.onPressed: e => {
                if (e.key === Qt.Key_Down) {
                    currentIndex = Math.min(count - 1, currentIndex + 1)
                } else if (e.key === Qt.Key_Up) {
                    currentIndex = Math.max(0, currentIndex - 1)
                } else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter) {
                    idle.play(currentIndex)
                } else if (e.key === Qt.Key_Delete) {
                    const i = currentIndex
                    idle.remove(i)
                    currentIndex = Math.min(i, count - 2)
                } else {
                    return
                }
                e.accepted = true
            }
            onActiveFocusChanged: if (activeFocus && currentIndex < 0 && count > 0) currentIndex = 0

            delegate: Item {
                id: row
                required property var modelData
                required property int index
                readonly property string url: modelData.url || ""
                readonly property real duration: modelData.duration || 0
                readonly property real position: modelData.position || 0
                readonly property bool partial: !modelData.watched && duration > 0 && position > 5
                                                && position < duration * 0.95
                readonly property bool selected: ListView.isCurrentItem && list.activeFocus
                readonly property bool hot: rowArea.containsMouse || removeButton.hovered

                width: list.width
                height: ui.rowTall

                Rectangle {
                    anchors.fill: parent
                    radius: ui.radius
                    color: row.selected ? ui.selection : row.hot ? ui.fillRest : "transparent"
                    border.width: row.selected ? 1 : 0
                    border.color: ui.accent
                }

                MouseArea {
                    id: rowArea
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: idle.play(row.index)
                }

                Glyph {
                    id: kind
                    anchors.left: parent.left
                    anchors.leftMargin: ui.s4
                    anchors.verticalCenter: parent.verticalCenter
                    name: idle.iconFor(row.url)
                    color: row.hot || row.selected ? ui.text : ui.icon
                }

                Text {
                    id: titleText
                    anchors.left: kind.right
                    anchors.leftMargin: ui.s5
                    anchors.right: trailing.left
                    anchors.rightMargin: ui.s5
                    y: 5
                    text: row.modelData.title || idle.fileName(row.url)
                    elide: Text.ElideMiddle
                    color: ui.text
                    font.family: ui.font
                    font.pixelSize: ui.body
                }

                Row {
                    anchors.left: titleText.left
                    anchors.right: titleText.right
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 5
                    spacing: ui.s3

                    Rectangle {
                        visible: row.partial
                        anchors.verticalCenter: parent.verticalCenter
                        width: 48
                        height: 2
                        radius: 1
                        color: ui.fillHover
                        Rectangle {
                            width: parent.width * Math.min(1, row.position / Math.max(1, row.duration))
                            height: 2
                            radius: 1
                            color: ui.alpha(ui.accent, 0.8)
                        }
                    }
                    Glyph {
                        visible: !!row.modelData.watched
                        anchors.verticalCenter: parent.verticalCenter
                        name: "check"
                        size: 12
                        color: ui.textMuted
                    }
                    Text {
                        width: parent.width - x
                        text: (row.partial ? ui.time(row.position) + " / " + ui.time(row.duration) + "  ·  "
                               : row.modelData.watched ? qsTr("Watched") + "  ·  " : "") + idle.folderOf(row.url)
                        elide: Text.ElideMiddle
                        color: ui.textMuted
                        font.family: ui.font
                        font.pixelSize: ui.caption
                        font.features: { "tnum": 1 }
                    }
                }

                Item {
                    id: trailing
                    anchors.right: parent.right
                    anchors.rightMargin: ui.s3
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(24, dateText.implicitWidth)
                    height: 24
                    Text {
                        id: dateText
                        visible: !row.hot
                        anchors.right: parent.right
                        anchors.rightMargin: ui.s1
                        anchors.verticalCenter: parent.verticalCenter
                        text: idle.relative(row.modelData.lastPlayed || "")
                        color: ui.textMuted
                        font.family: ui.font
                        font.pixelSize: ui.caption
                    }
                    IconButton {
                        id: removeButton
                        visible: row.hot
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: 20
                        height: 20
                        iconSize: 12
                        icon: "x"
                        tip: qsTr("Remove from recents (Del)")
                        onClicked: idle.remove(row.index)
                    }
                }
            }
        }
    }
}
