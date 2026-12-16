import QtQuick
import QtQuick.Effects

Item {
    id: surface
    property bool sheet: false

    RectangularShadow {
        anchors.fill: parent
        radius: ui.radius
        color: surface.sheet ? ui.alpha(ui.shadow, 0.30) : ui.shadow
        offset: Qt.vector2d(0, surface.sheet ? ui.s6 : ui.s4)
        blur: surface.sheet ? ui.rowTall : ui.s7
        spread: surface.sheet ? -ui.s4 : -ui.s2
    }
    Rectangle {
        anchors.fill: parent
        radius: ui.radius
        color: ui.surfaceRaised
        border.color: ui.border
    }
}
