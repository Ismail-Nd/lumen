import QtQuick

PanelBody {
    id: subs
    observe: ["sub-visibility", "secondary-sid", "secondary-sub-visibility", "sub-codepage",
              "sub-ass-override", "sub-auto", "sub-align-x", "sub-align-y", "sub-color",
              "sub-outline-color", "sub-bold", "sub-italic", "sub-back-color", "sub-border-style"]
    readonly property var alternatives: primary.streams.filter(t => t.id !== Number(primary.selectedId))
    readonly property var encodings: ["auto", "UTF-8", "cp1252", "cp1256", "cp1251", "gb18030", "big5",
                                     "shift_jis", "cp1250", "cp1253", "cp1254", "cp1255", "EUC-KR", "ISO-8859-1"]
    readonly property var colors: ["FFFFFF", "FFFF00", "00FFFF", "00FF00", "FF8080", "000000"]
    readonly property var colorNames: [qsTr("White"), qsTr("Yellow"), qsTr("Cyan"), qsTr("Green"), qsTr("Coral"), qsTr("Black")]
    readonly property string foreground: String(player.props["sub-color"] || "#FFFFFFFF").toUpperCase()
    readonly property string outline: String(player.props["sub-outline-color"] || "#FF000000").toUpperCase()
    readonly property bool secondary: Number(player.props["secondary-sid"]) > 0

    PanelSection { text: qsTr("Subtitle tracks") }
    PanelTrackList { id: primary; kind: "sub" }
    PanelButton { text: qsTr("Load external subtitles…"); onClicked: actions.run("open-subtitle") }

    PanelButton {
        text: subtitleSync.busy ? qsTr("Aligning…") : qsTr("Align to speech")
        enabled: !subtitleSync.busy && player.hasMedia
        onClicked: subtitleSync.alignCurrent()
    }
    PanelText {
        x: ui.s6 - ui.s3
        width: parent.width - 2 * x
        visible: !!subtitleSync.status
        text: subtitleSync.status
        color: ui.textMuted
        wrapMode: Text.WordWrap
    }
    PanelSection { text: qsTr("Find online") }
    PanelField {
        id: onlineQuery
        hint: onlineSubtitles.guess || qsTr("Movie or show title")
        onSubmitted: value => onlineSubtitles.search(value)
    }
    PanelChoice {
        id: onlineLanguage
        readonly property var options: onlineSubtitles.languages()
        label: qsTr("Language")
        choices: options.map(l => l.name)
        current: Math.max(0, options.findIndex(l => l.code === onlineSubtitles.language))
        onChosen: i => onlineSubtitles.language = options[i].code
    }
    PanelButton {
        text: onlineSubtitles.busy ? qsTr("Searching…") : qsTr("Search OpenSubtitles")
        enabled: !onlineSubtitles.busy && player.hasMedia
        onClicked: onlineSubtitles.search(onlineQuery.text.trim())
    }
    PanelText {
        x: ui.s6 - ui.s3
        width: parent.width - 2 * x
        visible: !!onlineSubtitles.status
        text: onlineSubtitles.status
        color: ui.textMuted
        elide: Text.ElideRight
    }
    Repeater {
        model: onlineSubtitles.results.slice(0, 12)
        PanelRow {
            required property var modelData
            required property int index
            text: modelData.file
            detail: modelData.detail
            selected: modelData.exact
            enabled: !onlineSubtitles.busy
            onClicked: onlineSubtitles.download(index)
        }
    }
    PanelSwitch {
        text: qsTr("Download automatically when a video has none")
        on: onlineSubtitles.automatic
        onChanged: value => onlineSubtitles.automatic = value
    }
    PanelSwitch {
        text: qsTr("Align downloaded subtitles to speech")
        on: subtitleSync.automatic
        onChanged: value => subtitleSync.automatic = value
    }
    PanelSwitch {
        text: qsTr("Show subtitles")
        on: player.props["sub-visibility"] ?? true
        onChanged: value => player.set("sub-visibility", value)
    }
    PanelStepper { label: qsTr("Delay"); name: "sub-delay" }
    PanelSlider { label: qsTr("Scale"); name: "sub-scale"; from: 0.5; to: 2.5; resetValue: 1; step: 0.05; decimals: 2 }
    PanelSlider { label: qsTr("Position"); name: "sub-pos"; from: 0; to: 150; resetValue: 100 }

    PanelSection { text: qsTr("Second subtitle") }
    PanelChoice {
        label: qsTr("Track")
        choices: [qsTr("Off")].concat(subs.alternatives.map(t => primary.title(t)))
        current: 1 + subs.alternatives.findIndex(t => t.id === Number(player.props["secondary-sid"]))
        onChosen: i => player.setTrack("secondary-sub", i ? subs.alternatives[i - 1].id : "no")
    }
    PanelSwitch {
        text: qsTr("Show second subtitle")
        visible: subs.secondary
        on: player.props["secondary-sub-visibility"] ?? true
        onChanged: value => player.set("secondary-sub-visibility", value)
    }
    PanelStepper { visible: subs.secondary; label: qsTr("Delay"); name: "secondary-sub-delay" }
    PanelSlider {
        visible: subs.secondary
        label: qsTr("Scale")
        name: "secondary-sub-scale"
        from: 0.5
        to: 2.5
        resetValue: 1
        step: 0.05
        decimals: 2
    }
    PanelSlider { visible: subs.secondary; label: qsTr("Position"); name: "secondary-sub-pos"; from: 0; to: 150 }

    PanelSection { text: qsTr("Text style") }
    PanelSwitch {
        text: qsTr("Override ASS styles")
        on: player.props["sub-ass-override"] === "force"
        onChanged: value => player.set("sub-ass-override", value ? "force" : "yes")
    }
    PanelOptionField { label: qsTr("Font"); name: "sub-font"; hint: qsTr("Font family") }
    PanelSlider { label: qsTr("Font size"); name: "sub-font-size"; from: 8; to: 120; resetValue: 46 }
    PanelChoice {
        label: qsTr("Color")
        choices: subs.colorNames
        current: subs.colors.indexOf(subs.foreground.slice(-6))
        onChosen: i => player.set("sub-color", subs.foreground.slice(0, 3) + subs.colors[i])
    }
    PanelSlider {
        label: qsTr("Opacity")
        from: 0
        to: 100
        resetValue: 100
        value: Math.round(parseInt(subs.foreground.slice(1, 3), 16) * 100 / 255)
        display: qsTr("%1%").arg(value)
        onAdjusted: amount => {
            const alpha = Math.round(amount * 255 / 100).toString(16).padStart(2, "0")
            player.set("sub-color", "#" + alpha + subs.foreground.slice(-6))
        }
    }
    PanelSlider {
        label: qsTr("Outline")
        name: "sub-outline-size"
        from: 0
        to: 10
        step: 0.1
        decimals: 1
        resetValue: 2.5
    }
    PanelChoice {
        label: qsTr("Edge color")
        choices: subs.colorNames
        current: subs.colors.indexOf(subs.outline.slice(-6))
        onChosen: i => player.set("sub-outline-color", "#FF" + subs.colors[i])
    }
    PanelChoice {
        label: qsTr("Background")
        choices: [qsTr("None"), qsTr("Translucent"), qsTr("Black"), qsTr("White")]
        readonly property var values: ["#00000000", "#99000000", "#FF000000", "#FFFFFFFF"]
        current: player.props["sub-border-style"] !== "background-box" ? 0
                 : Math.max(0, values.indexOf(String(player.props["sub-back-color"]).toUpperCase()))
        onChosen: i => {
            player.set("sub-border-style", i ? "background-box" : "outline-and-shadow")
            player.set("sub-back-color", values[i])
        }
    }
    PanelSlider { label: qsTr("Shadow"); name: "sub-shadow-offset"; from: 0; to: 10; step: 0.5; decimals: 1 }
    PanelSwitch { text: qsTr("Bold"); on: !!player.props["sub-bold"]; onChanged: v => player.set("sub-bold", v) }
    PanelSwitch { text: qsTr("Italic"); on: !!player.props["sub-italic"]; onChanged: v => player.set("sub-italic", v) }

    PanelSection { text: qsTr("Alignment") }
    PanelSegmented {
        choices: [qsTr("Left"), qsTr("Center"), qsTr("Right")]
        current: ["left", "center", "right"].indexOf(player.props["sub-align-x"] || "center")
        onChosen: i => player.set("sub-align-x", ["left", "center", "right"][i])
    }
    PanelSegmented {
        choices: [qsTr("Top"), qsTr("Middle"), qsTr("Bottom")]
        current: ["top", "center", "bottom"].indexOf(player.props["sub-align-y"] || "bottom")
        onChosen: i => player.set("sub-align-y", ["top", "center", "bottom"][i])
    }
    PanelSlider { label: qsTr("Margin X"); name: "sub-margin-x"; from: 0; to: 150; resetValue: 19 }
    PanelSlider { label: qsTr("Margin Y"); name: "sub-margin-y"; from: 0; to: 150; resetValue: 34 }

    PanelSection { text: qsTr("Cue timing") }
    PanelSegmented {
        choices: [qsTr("Previous cue"), qsTr("Next cue")]
        current: -1
        onChosen: i => player.command(["sub-seek", i ? 1 : -1])
    }
    PanelSegmented {
        choices: [qsTr("Align previous"), qsTr("Align next")]
        current: -1
        onChosen: i => player.command(["sub-step", i ? 1 : -1])
    }

    PanelSection { text: qsTr("External files") }
    PanelChoice {
        label: qsTr("Encoding")
        choices: [qsTr("Auto")].concat(subs.encodings.slice(1))
        current: Math.max(0, subs.encodings.indexOf(player.props["sub-codepage"]))
        onChosen: i => {
            player.set("sub-codepage", subs.encodings[i])
            for (const track of primary.streams)
                if (track.external) player.command(["sub-reload", track.id])
        }
    }
    PanelSegmented {
        label: qsTr("Auto-load")
        choices: [qsTr("Off"), qsTr("Exact"), qsTr("Fuzzy")]
        current: ["no", "exact", "fuzzy"].indexOf(player.props["sub-auto"] === false ? "no" : player.props["sub-auto"] ?? "fuzzy")
        onChosen: i => player.set("sub-auto", ["no", "exact", "fuzzy"][i])
    }
    PanelOptionField { label: qsTr("Folders"); name: "sub-file-paths"; separator: ":"; hint: qsTr("subs:captions") }
    PanelOptionField { label: qsTr("Languages"); name: "slang"; hint: qsTr("en,fr,es") }
}
