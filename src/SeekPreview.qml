import QtQuick

// The seek hover card (design.md §4.3): a 160×90 thumbnail when the
// thumbnailer has one, over a time bubble and the chapter name. Until a
// frame arrives only the bubble shows; there is no spinner.
Item {
    id: preview
    property bool shown: false
    property real time: 0
    property string chapterTitle: ""
    property string imageUrl: ""
    readonly property bool canThumb: player.hasVideo && typeof thumbnails !== "undefined"
                                     && typeof thumbnails.request === "function"
    readonly property bool hasImage: canThumb && imageUrl !== ""

    width: card.width
    height: card.height
    opacity: shown ? 1 : 0
    visible: opacity > 0
    Behavior on opacity {
        NumberAnimation {
            duration: preview.shown ? ui.enter : ui.exit
            easing.type: Easing.Bezier
            easing.bezierCurve: ui.easeOut
        }
    }

    // Snap requests to whole seconds so a slow drag doesn't flood the thumbnailer.
    readonly property int requestSecond: Math.floor(time)
    onRequestSecondChanged: if (shown && canThumb) thumbnails.request(requestSecond)
    onShownChanged: if (shown && canThumb) thumbnails.request(requestSecond)

    Connections {
        target: player
        function onPathChanged() { preview.imageUrl = "" }
    }
    Connections {
        target: typeof thumbnails !== "undefined" ? thumbnails : null
        ignoreUnknownSignals: true
        function onThumbnailReady(seconds, imageUrl) {
            // A slow decode can finish after the pointer returned to a cache hit.
            if (Math.abs(seconds - thumbnails.snap(preview.requestSecond)) < 0.001)
                preview.imageUrl = imageUrl
        }
    }

    ChromeShadow { anchors.fill: card }

    Rectangle {
        id: card
        width: preview.hasImage ? 160 + 8 : bubble.implicitWidth + 16
        height: (preview.hasImage ? 90 + 4 : 0) + 24 + (preview.chapterTitle !== "" ? 14 : 0) + 4
        radius: ui.radius
        color: ui.surfaceRaised
        border.width: 1
        border.color: ui.border

        Rectangle {
            id: thumb
            visible: preview.hasImage
            x: 4
            y: 4
            width: 160
            height: 90
            radius: ui.radiusThumb
            color: "black"
            clip: ui.radiusThumb > 0
            Image {
                anchors.fill: parent
                source: preview.hasImage ? preview.imageUrl : ""
                fillMode: Image.PreserveAspectFit
                asynchronous: false
                cache: false
                smooth: true
            }
            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                color: "transparent"
                border.width: 1
                border.color: ui.border
            }
        }

        Column {
            id: bubble
            anchors.horizontalCenter: parent.horizontalCenter
            y: preview.hasImage ? 98 : 4
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                height: 24
                verticalAlignment: Text.AlignVCenter
                text: ui.time(preview.time)
                color: ui.text
                font.family: ui.font
                font.pixelSize: ui.small
                font.features: { "tnum": 1 }
            }
            Text {
                visible: preview.chapterTitle !== ""
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(implicitWidth, preview.hasImage ? 152 : 200)
                height: 14
                text: preview.chapterTitle
                elide: Text.ElideRight
                color: ui.textMuted
                font.family: ui.font
                font.pixelSize: ui.caption
            }
        }
    }
}
