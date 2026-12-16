import QtQuick
import QtQuick.Templates as T

Item {
    id: control
    required property string label
    property string name
    property real from: -100
    property real to: 100
    property real step: 1
    property real resetValue: 0
    property real value: name ? Number(player.props[name] ?? resetValue) : resetValue
    property int decimals: 0
    property string display: slider.value.toLocaleString(Qt.locale(), 'f', decimals)
    signal adjusted(real amount)
    width: parent.width
    implicitHeight: ui.row

    Component.onCompleted: { if (name) player.observe(name) }
    onAdjusted: amount => { if (name) player.set(name, amount) }

    PanelText {
        id: labelText
        anchors.left: parent.left
        anchors.leftMargin: ui.s6 - ui.s3
        anchors.verticalCenter: parent.verticalCenter
        width: 84
        color: ui.textMuted
        text: control.label
    }
    T.Slider {
        id: slider
        anchors.left: labelText.right
        anchors.right: number.left
        height: parent.height
        from: control.from
        to: control.to
        value: control.value
        stepSize: control.step
        snapMode: T.Slider.SnapAlways
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Keys.onShortcutOverride: event => {
            if (event.modifiers === Qt.NoModifier && [Qt.Key_Left, Qt.Key_Right].includes(event.key))
                event.accepted = true
        }
        Accessible.name: control.label
        onMoved: control.adjusted(value)
        TapHandler { onDoubleTapped: control.adjusted(control.resetValue) }
        background: Rectangle {
            x: knob.width / 2
            y: Math.floor((slider.height - height) / 2)
            width: slider.width - knob.width
            height: 3
            radius: ui.radius
            color: ui.fillHover
            PrismFill {
                anchors.left: parent.left
                width: parent.width * slider.position
                span: parent.width
                height: parent.height
                radius: ui.radius
            }
        }
        handle: Rectangle {
            id: knob
            x: (slider.width - width) * slider.visualPosition
            y: (slider.height - height) / 2
            width: 10
            height: width
            visible: slider.hovered || slider.pressed || slider.visualFocus
            radius: width / 2
            color: ui.text
            border.width: 2
            border.color: ui.panel
        }
    }
    PanelText {
        id: number
        anchors.right: parent.right
        anchors.rightMargin: ui.s6 - ui.s3
        anchors.verticalCenter: parent.verticalCenter
        width: 50
        horizontalAlignment: Text.AlignRight
        text: control.display
    }
}
