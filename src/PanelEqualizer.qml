import QtQuick
import QtQuick.Templates as T

PanelBody {
    id: equalizer
    readonly property PanelEqState stateEq: panelHost.eq
    readonly property var presets: [
        ["flat", qsTr("Flat"), [0, 0, 0, 0, 0, 0, 0, 0, 0, 0]],
        ["rock", qsTr("Rock"), [5, 4, 2, 0, -2, -1, 2, 4, 5, 4]],
        ["pop", qsTr("Pop"), [-1, 1, 3, 4, 4, 2, 0, -1, 1, 2]],
        ["jazz", qsTr("Jazz"), [3, 2, 1, 2, -1, -1, 0, 2, 3, 4]],
        ["classical", qsTr("Classical"), [3, 3, 2, 1, -1, -1, 0, 2, 3, 3]],
        ["bass", qsTr("Bass boost"), [7, 6, 5, 3, 1, 0, 0, 0, 0, 0]],
        ["treble", qsTr("Treble boost"), [0, 0, 0, 0, 0, 1, 3, 5, 6, 7]],
        ["vocal", qsTr("Vocal"), [-4, -3, -2, 1, 3, 5, 4, 2, -1, -2]],
        ["dance", qsTr("Dance"), [5, 6, 4, 1, -2, -2, 0, 2, 4, 3]],
        ["electronic", qsTr("Electronic"), [5, 4, 1, 0, -2, 2, 1, 3, 5, 4]],
        ["loudness", qsTr("Loudness"), [6, 4, 2, 1, 0, 0, 0, 2, 4, 6]],
        ["soft", qsTr("Soft"), [1, 0, -1, 0, 2, 3, 2, 0, -1, -2]]
    ]
    property var saved: stateEq.read("saved", null)
    readonly property int presetIndex: presets.findIndex(p => p[0] === stateEq.preset)

    PanelSwitch {
        text: qsTr("Equalizer")
        on: stateEq.enabled
        onChanged: value => stateEq.update(stateEq.bands, stateEq.preamp, stateEq.preset, value)
    }
    PanelChoice {
        label: qsTr("Preset")
        choices: equalizer.presets.map(p => p[1]).concat(equalizer.saved ? [qsTr("Saved")] : [], qsTr("Custom"))
        current: equalizer.presetIndex >= 0 ? equalizer.presetIndex
                 : stateEq.preset === "saved" && equalizer.saved ? choices.length - 2 : choices.length - 1
        onChosen: index => {
            const preset = equalizer.presets[index]
            if (preset)
                stateEq.update(preset[2].slice(), 0, preset[0], true)
            else if (index === choices.length - 2 && equalizer.saved)
                stateEq.update(equalizer.saved.bands, equalizer.saved.preamp, "saved", true)
            else
                stateEq.update(stateEq.bands, stateEq.preamp, "custom", true)
        }
    }

    PanelSection { text: qsTr("Gain (dB)") }
    Item {
        width: parent.width
        height: Math.max(168, Math.min(260, equalizer.height - 244))
        Rectangle {
            anchors.centerIn: parent
            width: parent.width - 2 * ui.s4
            height: 1
            color: ui.hairline
        }
        Row {
            anchors.fill: parent
            anchors.leftMargin: ui.s3
            anchors.rightMargin: ui.s3
            Repeater {
                model: stateEq.frequencies
                delegate: Item {
                    id: band
                    required property int index
                    required property int modelData
                    width: parent.width / stateEq.frequencies.length
                    height: parent.height
                    PanelText {
                        anchors.horizontalCenter: parent.horizontalCenter
                        height: ui.rowCompact
                        text: Number(fader.value).toLocaleString(Qt.locale(), 'f', 0)
                        font.pixelSize: ui.caption
                        color: fader.value ? ui.text : ui.textMuted
                    }
                    T.Slider {
                        id: fader
                        anchors.fill: parent
                        anchors.topMargin: ui.rowCompact
                        anchors.bottomMargin: ui.rowCompact
                        orientation: Qt.Vertical
                        from: -12
                        to: 12
                        stepSize: 1
                        snapMode: T.Slider.SnapAlways
                        value: stateEq.bands[band.index] ?? 0
                        hoverEnabled: true
                        focusPolicy: Qt.StrongFocus
                        Keys.onShortcutOverride: event => {
                            if (event.modifiers === Qt.NoModifier && [Qt.Key_Up, Qt.Key_Down].includes(event.key))
                                event.accepted = true
                        }
                        Accessible.name: qsTr("%1 Hz").arg(band.modelData)
                        function setGain(db) {
                            const gains = stateEq.bands.slice()
                            gains[band.index] = db
                            stateEq.update(gains, stateEq.preamp, "custom", true)
                        }
                        onMoved: setGain(value)
                        TapHandler { onDoubleTapped: fader.setGain(0) }
                        background: Rectangle {
                            width: ui.s1
                            height: fader.height - thumb.height
                            x: Math.round((fader.width - width) / 2)
                            y: thumb.height / 2
                            color: ui.fillHover
                            Rectangle {
                                width: parent.width
                                height: Math.abs(fader.visualPosition - 0.5) * parent.height
                                y: Math.min(0.5, fader.visualPosition) * parent.height
                                color: fader.visualPosition < 0.5 ? ui.prism3 : ui.prism0
                            }
                        }
                        handle: Rectangle {
                            id: thumb
                            width: 10
                            height: width
                            x: Math.round((fader.width - width) / 2)
                            y: fader.visualPosition * (fader.height - height)
                            radius: width / 2
                            color: fader.hovered || fader.visualFocus || fader.pressed ? ui.accent : ui.text
                        }
                    }
                    PanelText {
                        anchors.bottom: parent.bottom
                        anchors.horizontalCenter: parent.horizontalCenter
                        height: ui.rowCompact
                        text: band.modelData >= 1000 ? qsTr("%1k").arg(band.modelData / 1000) : band.modelData
                        color: ui.textMuted
                        font.pixelSize: ui.caption
                    }
                }
            }
        }
    }
    PanelSlider {
        label: qsTr("Preamp")
        from: -12
        to: 12
        value: stateEq.preamp
        display: qsTr("%1 dB").arg(value)
        onAdjusted: amount => stateEq.update(stateEq.bands, amount, "custom", true)
    }
    Row {
        x: ui.s6 - ui.s3
        spacing: ui.s3
        topPadding: ui.s3
        PanelButton {
            text: qsTr("Save preset")
            onClicked: {
                equalizer.saved = {bands: stateEq.bands.slice(), preamp: stateEq.preamp}
                if (typeof settings.setValue === "function")
                    settings.setValue("eq.saved", equalizer.saved)
                stateEq.update(stateEq.bands, stateEq.preamp, "saved", stateEq.enabled)
            }
        }
        PanelButton {
            text: qsTr("Reset")
            onClicked: stateEq.update(equalizer.presets[0][2].slice(), 0, "flat", stateEq.enabled)
        }
    }
}
