import QtQuick

// The `popover` elevation (design.md §3.6: 0 8 24 −4, black .25) drawn as a
// few stacked translucent rounded rectangles instead of a blur, so it costs
// nothing per frame. Place it as the first child of a card and fill the card.
Item {
    id: shadow
    property real cardRadius: ui.radius
    property real strength: 1

    Repeater {
        model: 6
        Rectangle {
            required property int index
            readonly property real grow: index * 3 - 4
            x: -grow
            y: -grow + 6 + index
            width: shadow.width + grow * 2
            height: shadow.height + grow * 2
            radius: shadow.cardRadius + Math.max(0, grow)
            color: Qt.rgba(0, 0, 0, 0.055 * shadow.strength * (1 - index / 7))
        }
    }
}
