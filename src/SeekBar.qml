import QtQuick

// The seek bar (design.md §4.3): a 16px hit area around a 3px track that
// grows to 5px on hover. Played in the prism (accent outside Eclipse), the demuxer cache ahead in
// seekBuffered, chapters cut in as 2px gaps, the A-B loop tinted. Click
// jumps exactly, a drag scrubs on keyframes (at most every 50 ms) and lands
// exactly on release, the wheel steps 5 s. Seek bars stay left to right.
Item {
    id: seek
    property real restThickness: 3
    readonly property bool active: mouse.containsMouse || dragging
    readonly property bool dragging: mouse.pressed
    readonly property real duration: player.duration > 0 ? player.duration : 0

    // The time the bar shows: the pointer's while dragging, and the target
    // for a moment after release until mpv has caught up.
    property real dragTime: 0
    property bool settling: false
    readonly property real shownTime: dragging || settling ? dragTime : visible ? player.position : 0
    readonly property real playedX: duration > 0 ? Math.max(0, Math.min(1, shownTime / duration)) * width : 0
    readonly property real bufferedX: visible && duration > 0
        ? Math.max(0, Math.min(1, (player.position + player.cacheAhead) / duration)) * width : 0
    readonly property real thickness: active ? 5 : restThickness

    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: true
    implicitHeight: 16

    function timeAt(x) {
        return duration > 0 ? Math.max(0, Math.min(1, x / width)) * duration : 0
    }

    // Segments between chapter starts, as [from, to] fractions; recomputed
    // only when the chapters or the duration change.
    readonly property var segments: {
        const out = []
        const chapters = player.chapters
        const marks = []
        if (duration > 0) {
            for (let i = 0; i < chapters.length; ++i) {
                const f = chapters[i].time / duration
                if (f > 0.002 && f < 0.998)
                    marks.push(f)
            }
        }
        marks.sort((a, b) => a - b)
        let from = 0
        for (let i = 0; i < marks.length; ++i) {
            out.push([from, marks[i]])
            from = marks[i]
        }
        out.push([from, 1])
        return out
    }

    function chapterTitleAt(t) {
        const chapters = player.chapters
        let title = ""
        for (let i = 0; i < chapters.length; ++i) {
            if (chapters[i].time <= t)
                title = chapters[i].title || ""
            else
                break
        }
        return title
    }

    // ── Track ────────────────────────────────────────────────────────────
    Item {
        id: track
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: seek.thickness

        Repeater {
            model: seek.segments
            Item {
                required property var modelData
                required property int index
                readonly property real segX: modelData[0] * track.width
                x: segX
                width: Math.max(0, modelData[1] * track.width - segX - (index < seek.segments.length - 1 ? 2 : 0))
                height: track.height
                clip: true

                Rectangle {
                    anchors.fill: parent
                    radius: height / 2
                    color: ui.fillHover
                }
                Rectangle {
                    x: -parent.segX
                    width: seek.bufferedX
                    height: parent.height
                    radius: height / 2
                    color: ui.seekBuffered
                }
                // Played: the prism spans the whole track and playback
                // uncovers it, blue at the start to ember at the end.
                Item {
                    x: -parent.segX
                    width: seek.playedX
                    height: parent.height
                    clip: true
                    Rectangle {
                        width: track.width
                        height: parent.height
                        radius: height / 2
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: ui.prism0 }
                            GradientStop { position: 0.38; color: ui.prism1 }
                            GradientStop { position: 0.7; color: ui.prism2 }
                            GradientStop { position: 1.0; color: ui.prism3 }
                        }
                    }
                }
            }
        }
    }

    // ── A-B loop ─────────────────────────────────────────────────────────
    Rectangle {
        readonly property bool hasA: player.abLoopA >= 0 && seek.duration > 0
        readonly property real ax: hasA ? player.abLoopA / seek.duration * seek.width : 0
        readonly property real bx: player.abLoopB >= 0 && seek.duration > 0
                                   ? player.abLoopB / seek.duration * seek.width : ax + 2
        visible: hasA
        x: ax
        width: Math.max(2, bx - ax)
        height: seek.thickness + 6
        anchors.verticalCenter: parent.verticalCenter
        radius: ui.radiusThumb
        color: ui.alpha(ui.accent, 0.28)
        border.width: 1
        border.color: ui.alpha(ui.accent, 0.7)
    }

    // ── Handle ───────────────────────────────────────────────────────────
    Item {
        visible: seek.active && seek.duration > 0
        x: seek.playedX - 6
        anchors.verticalCenter: parent.verticalCenter
        width: 12
        height: 12
        Rectangle {
            x: -1; y: 1
            width: 14; height: 14
            radius: 7
            color: Qt.rgba(0, 0, 0, 0.18)
        }
        Rectangle {
            anchors.fill: parent
            radius: 6
            color: ui.light ? "white" : ui.text
            border.width: ui.light ? 1 : 0
            border.color: ui.border
        }
    }

    // ── Input ────────────────────────────────────────────────────────────
    property double lastSeekAt: 0
    Timer {
        id: scrubTimer
        interval: 50
        onTriggered: {
            seek.lastSeekAt = Date.now()
            player.seek(seek.dragTime, false)
        }
    }
    Timer {
        id: settleTimer
        interval: 600
        onTriggered: seek.settling = false
    }
    Connections {
        target: player
        function onHasMediaChanged() {
            if (!player.hasMedia) {
                scrubTimer.stop()
                settleTimer.stop()
                seek.settling = false
                mouse.release()
            }
        }
        function onSeekingChanged() {
            if (seek.settling && !player.seeking)
                seek.settling = false
        }
    }

    function scrubTo(x) {
        dragTime = timeAt(x)
        const now = Date.now()
        if (now - lastSeekAt >= 50) {
            scrubTimer.stop()
            lastSeekAt = now
            player.seek(dragTime, false)
        } else if (!scrubTimer.running) {
            scrubTimer.start()
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        anchors.topMargin: -2
        anchors.bottomMargin: -2
        hoverEnabled: true
        preventStealing: true
        cursorShape: Qt.PointingHandCursor
        enabled: seek.duration > 0

        property bool held: false
        function release() {
            if (!held)
                return
            held = false
            win.chromeHolds = Math.max(0, win.chromeHolds - 1)
        }

        onPressed: m => {
            held = true
            win.chromeHolds += 1
            seek.settling = false
            seek.dragTime = seek.timeAt(m.x)
            seek.lastSeekAt = 0
        }
        onPositionChanged: m => {
            if (held)
                seek.scrubTo(m.x)
        }
        onReleased: m => {
            if (!held)
                return
            scrubTimer.stop()
            seek.dragTime = seek.timeAt(m.x)
            player.seek(seek.dragTime, true)
            seek.settling = true
            settleTimer.restart()
            release()
        }
        onCanceled: {
            scrubTimer.stop()
            release()
        }
        onWheel: w => {
            const d = w.angleDelta.y !== 0 ? w.angleDelta.y : -w.angleDelta.x
            if (d !== 0)
                player.seekRelative(d > 0 ? 5 : -5)
        }
    }

    // ── Hover preview ────────────────────────────────────────────────────
    SeekPreview {
        id: preview
        readonly property real pointerX: seek.dragging ? seek.playedX : Math.max(0, Math.min(seek.width, mouse.mouseX))
        shown: seek.active && seek.duration > 0
        time: seek.dragging ? seek.dragTime : seek.timeAt(pointerX)
        chapterTitle: player.chapters.length > 0 ? seek.chapterTitleAt(time) : ""
        x: Math.max(0, Math.min(seek.width - width, pointerX - width / 2))
        y: -height - ui.s4 + (seek.height - 16) / 2
    }
}
