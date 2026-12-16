import QtQuick
import QtQuick.Templates as T

T.ScrollIndicator {
    id: indicator
    implicitWidth: ui.s2
    minimumSize: 0.04
    visible: size < 1
    contentItem: Rectangle {
        color: indicator.active ? ui.icon : ui.fillPressed
        radius: ui.radius
    }
}
