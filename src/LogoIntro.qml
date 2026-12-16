import QtQuick
import QtQuick.Effects

// The opening (design.md §4.2): the logo lights up large above the drop
// zone, a ring of its prism spreading from it, then glides on a soft arc to
// its place in the top bar, where the wordmark takes over. Nothing waits on
// it: the window is live underneath from the first frame.
Item {
    id: intro
    anchors.fill: parent
    z: 1000
    visible: false

    property Item target      // the top-bar logo it lands on
    property Item above       // the drop zone it rises over
    property real bigSize: 76
    signal flying()
    signal landed()
    readonly property bool running: seq.running

    property real fromX: 0
    property real fromY: 0
    property real toX: 0
    property real toY: 0
    property real toSize: 18
    property real fly: 0      // 0 at the center, 1 landed

    function aim() {
        const t = target.mapToItem(intro, 0, 0)
        toX = t.x
        toY = t.y
        toSize = target.width
    }
    function play() {
        const a = above.mapToItem(intro, above.width / 2, 0)
        fromX = a.x - bigSize / 2
        fromY = Math.max(ui.barHeight + ui.s4, a.y - bigSize - ui.s7)
        aim()
        fly = 0
        visible = true
        seq.start()
    }
    function skip() {
        if (!seq.running)
            return
        seq.stop()
        visible = false
        landed()
    }
    onWidthChanged: if (seq.running) aim()
    onHeightChanged: if (seq.running) aim()

    Item {
        id: logo
        // x eases in and out; y leads, so the path bows up into an arc.
        x: intro.fromX + (intro.toX - intro.fromX) * intro.fly
        y: intro.fromY + (intro.toY - intro.fromY) * Math.pow(intro.fly, 0.7)
        width: intro.bigSize + (intro.toSize - intro.bigSize) * intro.fly
        height: width
        opacity: 0
        scale: 0.6

        // The light around it: ember above, blue below, as in the logo.
        Item {
            id: glow
            anchors.fill: parent
            opacity: 0
            RectangularShadow {
                anchors.fill: parent
                anchors.margins: parent.width * 0.12
                offset: Qt.vector2d(-parent.width * 0.10, -parent.width * 0.10)
                radius: width * 0.25
                blur: parent.width * 0.55
                spread: parent.width * 0.02
                color: ui.alpha(ui.eclipse ? "#ffa313" : ui.accent, ui.light ? 0.35 : 0.55)
            }
            RectangularShadow {
                anchors.fill: parent
                anchors.margins: parent.width * 0.12
                offset: Qt.vector2d(-parent.width * 0.06, parent.width * 0.14)
                radius: width * 0.25
                blur: parent.width * 0.55
                spread: parent.width * 0.02
                color: ui.alpha(ui.prism0, ui.light ? 0.30 : 0.50)
            }
            RectangularShadow {
                anchors.fill: parent
                anchors.margins: parent.width * 0.12
                offset: Qt.vector2d(parent.width * 0.14, parent.width * 0.06)
                radius: width * 0.25
                blur: parent.width * 0.55
                spread: parent.width * 0.02
                color: ui.alpha(ui.prism2, ui.light ? 0.30 : 0.45)
            }
        }

        // A ring that spreads out once as it lights up.
        Rectangle {
            id: ring
            anchors.centerIn: parent
            width: parent.width * 1.05
            height: width
            radius: width * 0.26
            color: "transparent"
            border.width: 1.5
            border.color: ui.alpha(ui.prism1, 0.9)
            opacity: 0
        }

        Image {
            anchors.fill: parent
            source: "qrc:/lumen.svg"
            sourceSize: Qt.size(intro.bigSize * 2, intro.bigSize * 2)
            smooth: true
            mipmap: true
        }
    }

    SequentialAnimation {
        id: seq
        PauseAnimation { duration: 120 }
        ParallelAnimation {
            NumberAnimation { target: logo; property: "opacity"; to: 1; duration: 420; easing.type: Easing.OutCubic }
            NumberAnimation { target: logo; property: "scale"; from: 0.6; to: 1; duration: 640; easing.type: Easing.OutBack; easing.overshoot: 1.3 }
            NumberAnimation { target: glow; property: "opacity"; from: 0; to: 1; duration: 700; easing.type: Easing.OutCubic }
            SequentialAnimation {
                PauseAnimation { duration: 200 }
                ParallelAnimation {
                    NumberAnimation { target: ring; property: "scale"; from: 1; to: 2.3; duration: 950; easing.type: Easing.OutCubic }
                    NumberAnimation { target: ring; property: "opacity"; from: 0.7; to: 0; duration: 950; easing.type: Easing.OutQuad }
                }
            }
        }
        PauseAnimation { duration: 260 }
        ScriptAction { script: { intro.aim(); intro.flying() } }
        ParallelAnimation {
            NumberAnimation { target: intro; property: "fly"; from: 0; to: 1; duration: 760; easing.type: Easing.InOutCubic }
            NumberAnimation { target: glow; property: "opacity"; to: 0; duration: 520; easing.type: Easing.InQuad }
        }
        ScriptAction { script: { intro.visible = false; intro.landed() } }
    }
}
