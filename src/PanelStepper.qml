import QtQuick

Item {
    id: stepper
    required property string label
    required property string name
    readonly property real value: Number(player.props[name] ?? 0)
    width: parent.width
    implicitHeight: ui.row
    Component.onCompleted: player.observe(name)

    function adjust(delta) {
        player.set(name, Math.round((value + delta) * 1000) / 1000)
    }

    PanelText {
        anchors.left: parent.left
        anchors.leftMargin: ui.s6 - ui.s3
        anchors.right: buttons.left
        anchors.verticalCenter: parent.verticalCenter
        text: stepper.label
        color: ui.textMuted
    }
    Row {
        id: buttons
        anchors.right: parent.right
        anchors.rightMargin: ui.s3
        anchors.verticalCenter: parent.verticalCenter
        PanelIconButton {
            icon: "minus"
            tip: qsTr("Earlier by 0.1 s")
            focusPolicy: Qt.StrongFocus
            onClicked: stepper.adjust(-0.1)
        }
        PanelText {
            width: 72
            height: ui.row
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("%1 s").arg(stepper.value.toLocaleString(Qt.locale(), 'f', 2))
        }
        PanelIconButton {
            icon: "plus"
            tip: qsTr("Later by 0.1 s")
            focusPolicy: Qt.StrongFocus
            onClicked: stepper.adjust(0.1)
        }
        PanelIconButton {
            icon: "rotate-ccw"
            tip: qsTr("Reset delay")
            focusPolicy: Qt.StrongFocus
            onClicked: player.set(stepper.name, 0)
        }
    }
}
