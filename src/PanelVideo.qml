import QtQuick

PanelBody {
    id: video
    observe: ["video-aspect-override", "keepaspect", "panscan", "video-crop", "video-rotate",
              "vf", "hwdec", "deinterlace", "tone-mapping", "target-peak", "video-params"]
    readonly property var ratios: [-2, 16/9, 4/3, 21/9, 1]
    readonly property var aspect: player.props["video-aspect-override"] ?? -2
    readonly property var sizes: player.props["video-params"] || {}
    readonly property string decoder: String(player.props.hwdec ?? "auto-safe")
    readonly property var colors: [
        [qsTr("Brightness"), "brightness"], [qsTr("Contrast"), "contrast"],
        [qsTr("Saturation"), "saturation"], [qsTr("Gamma"), "gamma"], [qsTr("Hue"), "hue"]
    ]
    readonly property var effects: [
        [qsTr("Flip horizontally"), "hflip", "hflip"],
        [qsTr("Flip vertically"), "vflip", "vflip"],
        [qsTr("Sharpen"), "sharpen", "lavfi=[unsharp]"],
        [qsTr("Denoise"), "denoise", "lavfi=[hqdn3d]"]
    ]
    function crop(ratio) {
        const w = sizes.w || player.videoWidth, h = sizes.h || player.videoHeight
        if (ratio <= 0 || !w || !h)
            return ""
        const cw = Math.floor(Math.min(w, h * ratio) / 2) * 2
        const ch = Math.floor(Math.min(h, w / ratio) / 2) * 2
        return cw + "x" + ch + "+" + Math.floor((w - cw) / 2) + "+" + Math.floor((h - ch) / 2)
    }
    function resetPan() {
        player.set("video-pan-x", 0)
        player.set("video-pan-y", 0)
    }
    function reset() {
        for (const item of colors)
            player.set(item[1], 0)
        for (const filter of player.props.vf || []) {
            if (effects.some(e => e[1] === filter.label))
                player.command(["vf", "remove", "@" + filter.label])
        }
        resetPan()
        const defaults = {"video-zoom": 0, "video-aspect-override": "no", "video-crop": "", "video-rotate": 0,
                          keepaspect: true, panscan: 0, deinterlace: false, hwdec: "auto-safe",
                          "tone-mapping": "auto", "target-peak": "auto"}
        for (const key in defaults)
            player.set(key, defaults[key])
    }

    PanelSection { text: qsTr("Aspect ratio") }
    PanelSegmented {
        choices: [qsTr("Auto"), qsTr("16:9"), qsTr("4:3"), qsTr("21:9"), qsTr("1:1")]
        current: video.ratios.findIndex(r => Math.abs(r - video.aspect) < 0.001)
        onChosen: i => player.set("video-aspect-override", i ? video.ratios[i] : "no")
    }
    PanelSegmented {
        choices: [qsTr("Fit"), qsTr("Fill"), qsTr("Stretch")]
        current: player.props.keepaspect === false ? 2 : player.props.panscan > 0 ? 1 : 0
        onChosen: i => {
            player.set("keepaspect", i !== 2)
            player.set("panscan", i === 1 ? 1 : 0)
        }
    }
    PanelSegmented {
        label: qsTr("Crop")
        choices: [qsTr("Off"), qsTr("16:9"), qsTr("4:3"), qsTr("21:9")]
        current: video.ratios.findIndex(r => video.crop(r) === (player.props["video-crop"] || ""))
        onChosen: i => player.set("video-crop", video.crop(video.ratios[i]))
    }
    PanelSegmented {
        label: qsTr("Rotate")
        choices: [qsTr("0°"), qsTr("90°"), qsTr("180°"), qsTr("270°")]
        current: Number(player.props["video-rotate"] || 0) / 90
        onChosen: i => player.set("video-rotate", i * 90)
    }
    PanelSlider { label: qsTr("Zoom"); name: "video-zoom"; from: -2; to: 2; step: 0.01; decimals: 2 }
    PanelSlider { label: qsTr("Pan X"); name: "video-pan-x"; from: -1; to: 1; step: 0.01; decimals: 2 }
    PanelSlider { label: qsTr("Pan Y"); name: "video-pan-y"; from: -1; to: 1; step: 0.01; decimals: 2 }
    PanelButton { text: qsTr("Recenter"); onClicked: video.resetPan() }

    PanelSection { text: qsTr("Picture") }
    Repeater {
        model: video.colors
        PanelSlider {
            required property var modelData
            label: modelData[0]
            name: modelData[1]
        }
    }
    PanelButton { text: qsTr("Reset all"); onClicked: video.reset() }

    PanelSection { text: qsTr("Processing") }
    PanelSwitch {
        text: qsTr("Deinterlace")
        on: player.props.deinterlace === true || player.props.deinterlace === "yes"
        onChanged: value => player.set("deinterlace", value)
    }
    Repeater {
        model: video.effects
        PanelSwitch {
            required property var modelData
            text: modelData[0]
            on: (player.props.vf || []).some(f => f.label === modelData[1] && f.enabled !== false)
            onChanged: player.command(["vf", "toggle", "@" + modelData[1] + ":" + modelData[2]])
        }
    }
    PanelSwitch {
        text: qsTr("Hardware decoding")
        trailing: player.hwdec && player.hwdec !== "no" ? player.hwdec : qsTr("Software")
        on: video.decoder !== "no"
        onChanged: value => player.set("hwdec", value ? "auto-safe" : "no")
    }
    PanelChoice {
        visible: video.decoder !== "no"
        label: qsTr("Decoder")
        readonly property var values: ["auto-safe", "vaapi", "nvdec", "vaapi-copy", "nvdec-copy"]
        choices: [qsTr("Auto"), qsTr("VA-API"), qsTr("NVDEC"), qsTr("VA-API copy"), qsTr("NVDEC copy")]
        current: Math.max(0, values.indexOf(video.decoder))
        onChosen: i => player.set("hwdec", values[i])
    }
    PanelSection { text: qsTr("HDR to SDR") }
    PanelChoice {
        label: qsTr("Tone map")
        readonly property var values: ["auto", "bt.2390", "hable", "reinhard", "mobius", "clip"]
        choices: [qsTr("Auto"), qsTr("BT.2390"), qsTr("Hable"), qsTr("Reinhard"), qsTr("Mobius"), qsTr("Clip")]
        current: Math.max(0, values.indexOf(player.props["tone-mapping"]))
        onChosen: i => player.set("tone-mapping", values[i])
    }
    PanelChoice {
        label: qsTr("Peak")
        readonly property var values: ["auto", "100", "200", "300", "400", "600", "1000"]
        choices: values.map(v => v === "auto" ? qsTr("Auto") : qsTr("%1 nits").arg(v))
        current: Math.max(0, values.indexOf(String(player.props["target-peak"])))
        onChosen: i => player.set("target-peak", values[i])
    }
    PanelSection { text: qsTr("Custom framing") }
    PanelOptionField { name: "video-aspect-override"; label: qsTr("Ratio"); hint: qsTr("Width:height") }
    PanelOptionField { name: "video-crop"; label: qsTr("Crop"); hint: qsTr("Width×height+X+Y") }
}
