import QtQuick

// Keep the SVG stroke opaque. The scene graph can apply the theme's alpha
// without relying on the SVG renderer to interpret Qt's #AARRGGBB format.
Glyph {
    property color ink: ui.icon
    color: ui.alpha(ink, 1)
    opacity: ink.a
}
