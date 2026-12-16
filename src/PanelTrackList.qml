import QtQuick

Column {
    id: tracks
    required property string kind
    property bool allowOff: true
    readonly property string key: kind === "video" ? "vid" : kind === "audio" ? "aid" : "sid"
    readonly property var streams: player.tracks.filter(t => t.type === kind)
    readonly property var selectedId: player.props[key] ?? streams.find(t => t.selected)?.id
    width: parent.width
    spacing: ui.s1
    Component.onCompleted: player.observe(key)

    function title(track) {
        const parts = [track.lang || qsTr("Track %1").arg(track.id)]
        if (track.codec)
            parts.push(track.codec.toUpperCase())
        if (track["demux-channel-count"])
            parts.push(qsTr("%1 ch").arg(track["demux-channel-count"]))
        if (track["demux-w"] && track["demux-h"])
            parts.push(qsTr("%1 × %2").arg(track["demux-w"]).arg(track["demux-h"]))
        return parts.join(qsTr(" · "))
    }

    PanelRow {
        visible: tracks.allowOff
        text: qsTr("Off")
        selected: !tracks.selectedId || tracks.selectedId === "no"
        radio: true
        onClicked: player.setTrack(tracks.kind, "no")
    }
    Repeater {
        model: tracks.streams
        PanelRow {
            id: stream
            required property var modelData
            text: tracks.title(modelData)
            detail: modelData.title || (modelData.external ? qsTr("External") : "")
            radio: true
            selected: Number(tracks.selectedId) === modelData.id
            reserve: remove.visible ? ui.s7 : 0
            onClicked: player.setTrack(tracks.kind, modelData.id)
            PanelIconButton {
                id: remove
                visible: !!stream.modelData.external && tracks.kind !== "video"
                anchors.right: parent.right
                anchors.rightMargin: ui.s3
                anchors.verticalCenter: parent.verticalCenter
                width: 20
                height: 20
                iconSize: ui.s5
                icon: "x"
                tip: qsTr("Remove external track")
                onClicked: player.command([tracks.kind + "-remove", stream.modelData.id])
            }
        }
    }
}
