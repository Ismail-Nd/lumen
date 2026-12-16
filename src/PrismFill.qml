import QtQuick

// A fill in the look's prism (blue, lavender, pink, ember in Eclipse; the
// accent alone elsewhere). Set `span` to draw the gradient across a longer
// length than the item, so a growing fill uncovers it instead of squeezing it.
Rectangle {
    id: fill
    property bool vertical: false
    property real span: vertical ? height : width
    radius: ui.radius
    color: "transparent"
    clip: span > (vertical ? height : width) + 0.5

    Rectangle {
        x: 0
        y: fill.vertical ? fill.height - height : 0
        width: fill.vertical ? fill.width : Math.max(fill.width, fill.span)
        height: fill.vertical ? Math.max(fill.height, fill.span) : fill.height
        radius: fill.radius
        gradient: Gradient {
            orientation: fill.vertical ? Gradient.Vertical : Gradient.Horizontal
            GradientStop { position: 0.0; color: fill.vertical ? ui.prism3 : ui.prism0 }
            GradientStop { position: 0.38; color: fill.vertical ? ui.prism2 : ui.prism1 }
            GradientStop { position: 0.62; color: fill.vertical ? ui.prism1 : ui.prism2 }
            GradientStop { position: 1.0; color: fill.vertical ? ui.prism0 : ui.prism3 }
        }
    }
}
