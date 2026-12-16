import QtQuick
import QtQuick.Controls

PanelBody {
    id: info
    observe: ["estimated-vf-fps", "frame-drop-count", "decoder-frame-drop-count", "video-bitrate",
              "audio-bitrate", "hwdec-current", "video-params", "audio-params", "avsync",
              "cache-buffering-state", "container-fps", "file-size", "file-format", "metadata"]
    readonly property var metadata: mediaInfo.info || {}
    readonly property var video: metadata.video || {}
    readonly property var audio: metadata.audio || {}
    readonly property var tags: metadata.tags || player.props.metadata || {}
    readonly property var picture: player.props["video-params"] || {}
    readonly property var sound: player.props["audio-params"] || {}
    readonly property var fps: player.props["estimated-vf-fps"] || video.fps || player.props["container-fps"]
    readonly property var fileSize: metadata.size || player.props["file-size"]
    readonly property var rate: sound.samplerate || audio.samplerate
    readonly property string empty: qsTr("—")

    function refresh() {
        if (typeof mediaInfo.load === "function")
            mediaInfo.load(player.path)
    }
    function bitrate(value) {
        if (!value) return empty
        return typeof mediaInfo.formatBitrate === "function" ? mediaInfo.formatBitrate(value)
            : qsTr("%1 kb/s").arg(Math.round(value / 1000))
    }
    function decimal(value, precision) {
        return Number(value).toLocaleString(Qt.locale(), 'f', precision)
    }
    Component.onCompleted: refresh()
    Connections { target: player; function onPathChanged() { info.refresh() } }
    TextEdit { id: clipboard; visible: false; textFormat: TextEdit.PlainText }

    component Fact: Item {
        id: fact
        required property string label
        property var value
        property bool copy: false
        width: parent.width
        implicitHeight: ui.rowCompact - ui.s1
        PanelText {
            id: caption
            anchors.left: parent.left
            anchors.leftMargin: ui.s6 - ui.s3
            width: 96
            height: parent.height
            text: fact.label
            color: ui.textMuted
        }
        PanelText {
            id: content
            anchors.left: caption.right
            anchors.right: parent.right
            anchors.rightMargin: ui.s6 - ui.s3 + (fact.copy ? ui.s7 : 0)
            height: parent.height
            horizontalAlignment: Text.AlignRight
            elide: Text.ElideMiddle
            text: fact.value === undefined || fact.value === null || fact.value === "" ? qsTr("—") : fact.value
            HoverHandler { id: hover }
            ToolTip.visible: truncated && hover.hovered
            ToolTip.delay: 400
            ToolTip.text: text
        }
        PanelIconButton {
            visible: fact.copy
            anchors.right: parent.right
            anchors.rightMargin: ui.s3
            anchors.verticalCenter: parent.verticalCenter
            width: 20
            height: 20
            iconSize: ui.s5
            icon: "copy"
            tip: qsTr("Copy path")
            enabled: !!player.path
            onClicked: {
                clipboard.text = player.path
                clipboard.selectAll()
                clipboard.copy()
                win.showOsd("copy", qsTr("Path copied"))
            }
        }
    }

    PanelSection { text: qsTr("File") }
    Fact { label: qsTr("Title"); value: player.title || info.metadata.name }
    Fact { label: qsTr("Path"); value: player.path; copy: true }
    Fact { label: qsTr("Container"); value: info.metadata.container || player.props["file-format"] }
    Fact {
        label: qsTr("Size")
        value: info.fileSize && typeof mediaInfo.formatBytes === "function" ? mediaInfo.formatBytes(info.fileSize) : info.empty
    }
    Fact {
        label: qsTr("Duration")
        value: player.duration || info.metadata.duration ? ui.time(player.duration || info.metadata.duration) : info.empty
    }
    Fact { label: qsTr("Bitrate"); value: info.bitrate(info.metadata.bitrate) }

    PanelSection { text: qsTr("Video") }
    Fact { label: qsTr("Codec"); value: info.video.codec || player.tracks.find(t => t.type === "video" && t.selected)?.codec }
    Fact {
        label: qsTr("Resolution")
        value: info.picture.w || info.video.width ? qsTr("%1 × %2").arg(info.picture.w || info.video.width)
                                                .arg(info.picture.h || info.video.height) : info.empty
    }
    Fact { label: qsTr("Aspect"); value: info.picture.aspect ? info.decimal(info.picture.aspect, 3) : info.empty }
    Fact { label: qsTr("Frame rate"); value: info.fps ? qsTr("%1 fps").arg(info.decimal(info.fps, 2)) : info.empty }
    Fact { label: qsTr("Pixel format"); value: info.picture.pixelformat || info.video.pixfmt }
    Fact { label: qsTr("Color"); value: [info.picture.primaries || info.video.colorSpace, info.picture.gamma].filter(Boolean).join(qsTr(" · ")) }
    Fact { label: qsTr("Bitrate"); value: info.bitrate(player.props["video-bitrate"] || info.video.bitrate) }

    PanelSection { text: qsTr("Audio") }
    Fact { label: qsTr("Codec"); value: player.tracks.find(t => t.type === "audio" && t.selected)?.codec || info.audio.codec }
    Fact { label: qsTr("Sample rate"); value: info.rate ? qsTr("%1 Hz").arg(info.rate) : info.empty }
    Fact { label: qsTr("Channels"); value: info.sound.channels || info.audio.layout || info.audio.channels }
    Fact { label: qsTr("Bitrate"); value: info.bitrate(player.props["audio-bitrate"] || info.audio.bitrate) }

    PanelSection { text: qsTr("Playback") }
    Fact { label: qsTr("Decoder"); value: player.props["hwdec-current"] || player.hwdec || qsTr("Software") }
    Fact { label: qsTr("Dropped"); value: player.props["frame-drop-count"] }
    Fact { label: qsTr("Decode drops"); value: player.props["decoder-frame-drop-count"] }
    Fact { label: qsTr("A/V sync"); value: qsTr("%1 ms").arg(Math.round((player.props.avsync || 0) * 1000)) }
    Fact { label: qsTr("Cache ahead"); value: qsTr("%1 s").arg(info.decimal(player.cacheAhead, 1)) }
    Fact { label: qsTr("Buffer"); value: qsTr("%1%").arg(player.props["cache-buffering-state"] ?? 0) }

    PanelSection { visible: player.tracks.length > 0; text: qsTr("Streams") }
    Repeater {
        model: player.tracks
        Fact {
            required property var modelData
            label: qsTr("%1 #%2").arg(modelData.type === "audio" ? qsTr("Audio")
                : modelData.type === "video" ? qsTr("Video") : qsTr("Sub")).arg(modelData.id)
            value: [modelData.lang, modelData.codec, modelData.default ? qsTr("Default") : "", modelData.title]
                .filter(Boolean).join(qsTr(" · "))
        }
    }
    PanelSection { visible: Object.keys(info.tags).length > 0; text: qsTr("Tags") }
    Repeater {
        model: Object.keys(info.tags)
        Fact {
            required property string modelData
            label: modelData
            value: info.tags[modelData]
        }
    }
}
