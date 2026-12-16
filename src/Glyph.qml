import QtQuick

// A Lucide icon from src/icons, painted by IconProvider in `color` at exactly
// `size` device pixels, so it is crisp at any scale and follows the theme.
Image {
    id: glyph
    property string name
    property color color: ui.icon
    property int size: ui.iconSize
    property real stroke: 1.5
    property color fill: "transparent"

    width: size
    height: size
    sourceSize: Qt.size(size * Screen.devicePixelRatio, size * Screen.devicePixelRatio)
    smooth: true
    asynchronous: false
    cache: true
    source: name === "" ? "" : "image://icon/" + name + "?color=" + encodeURIComponent(color.toString())
                              + "&stroke=" + stroke
                              + (fill.a > 0 ? "&fill=" + encodeURIComponent(fill.toString()) : "")
}
