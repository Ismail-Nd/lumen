import QtQuick

PanelBody {
    id: audio
    observe: ["audio-pitch-correction", "audio-channels", "audio-device", "audio-device-list",
              "af", "replaygain", "audio-normalize-downmix"]
    readonly property var devices: player.props["audio-device-list"] || []
    readonly property var channels: ["auto", "stereo", "mono", "5.1", "7.1"]

    PanelSection { text: qsTr("Audio tracks") }
    PanelTrackList { kind: "audio" }
    PanelButton {
        text: qsTr("Load external audio…")
        enabled: player.hasMedia
        onClicked: {
            attachment.visible = !attachment.visible
            if (attachment.visible) attachment.edit()
        }
    }
    PanelField {
        id: attachment
        visible: false
        hint: qsTr("Audio file path or URL")
        onSubmitted: value => {
            if (value) player.addAudio(value)
            text = ""
            visible = false
        }
    }
    PanelSection { text: qsTr("Playback") }
    PanelStepper { label: qsTr("Audio delay"); name: "audio-delay" }
    PanelSlider {
        label: qsTr("Volume")
        from: 0
        to: 200
        resetValue: 100
        value: player.volume
        display: qsTr("%1%").arg(Math.round(player.volume))
        onAdjusted: amount => player.volume = amount
    }
    PanelText {
        visible: player.volume > 100
        leftPadding: audio.inset
        text: qsTr("Boosting above 100% may cause clipping.")
        font.pixelSize: ui.caption
        color: ui.textMuted
    }
    PanelSwitch { text: qsTr("Mute"); on: player.muted; onChanged: value => player.muted = value }
    PanelSwitch {
        text: qsTr("Pitch correction")
        on: player.props["audio-pitch-correction"] ?? true
        onChanged: value => player.set("audio-pitch-correction", value)
    }
    PanelSwitch {
        text: qsTr("Dynamic normalization")
        on: (player.props.af || []).some(f => f.label === "norm" && f.enabled !== false)
        onChanged: player.command(["af", "toggle", "@norm:lavfi=[dynaudnorm=f=250:g=15]"])
    }
    PanelSegmented {
        label: qsTr("ReplayGain")
        choices: [qsTr("Off"), qsTr("Track"), qsTr("Album")]
        current: Math.max(0, ["no", "track", "album"].indexOf(player.props.replaygain))
        onChosen: i => {
            player.set("replaygain-clip", false)
            player.set("replaygain", ["no", "track", "album"][i])
        }
    }
    PanelButton { text: qsTr("Equalizer…"); onClicked: win.openPanel("equalizer") }

    PanelSection { text: qsTr("Output") }
    PanelChoice {
        label: qsTr("Channels")
        choices: [qsTr("Auto"), qsTr("Stereo"), qsTr("Mono"), qsTr("5.1"), qsTr("7.1")]
        current: Math.max(0, audio.channels.indexOf(String(player.props["audio-channels"])))
        onChosen: i => player.set("audio-channels", audio.channels[i])
    }
    PanelSwitch {
        text: qsTr("Normalize downmix")
        on: player.props["audio-normalize-downmix"] ?? true
        onChanged: value => player.set("audio-normalize-downmix", value)
    }
    PanelChoice {
        label: qsTr("Device")
        choices: audio.devices.length ? audio.devices.map(d => d.name === "auto" ? qsTr("Auto") : d.description || d.name)
                                      : [qsTr("Auto")]
        current: Math.max(0, audio.devices.findIndex(d => d.name === player.props["audio-device"]))
        onChosen: i => player.set("audio-device", audio.devices[i]?.name || "auto")
    }
    PanelSection { text: qsTr("Language preference") }
    PanelOptionField { label: qsTr("Languages"); name: "alang"; hint: qsTr("en,fr,es") }
}
