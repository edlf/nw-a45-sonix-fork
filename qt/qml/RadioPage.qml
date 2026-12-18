import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// FM radio: on while the page is open, off when it closes. The dial, the
// four tuning buttons, the step and six presets.
AudioPage {
    id: page
    title: Look.t("fm_radio")

    Component.onCompleted: Radio.powerOn()
    Component.onDestruction: Radio.powerOff()

    AudioToggle {
        text: Look.t("fm_radio_power")
        checked: Radio.on
        onToggled: {
            if (checked)
                Radio.powerOn()
            else
                Radio.powerOff()
            checked = Qt.binding(() => Radio.on)
        }
    }

    // The dial: the frequency large, the unit beside it, the reception under.
    Rectangle {
        Layout.fillWidth: true
        Layout.leftMargin: 8
        Layout.rightMargin: 8
        implicitHeight: dial.implicitHeight + 40
        color: "#1a1a20"
        radius: 12

        ColumnLayout {
            id: dial
            x: 20; y: 20
            width: parent.width - 40
            spacing: 14

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 10
                opacity: Radio.on ? 1 : 0.4
                Label { text: Radio.mhz; font.pixelSize: 64; font.bold: true }
                Label {
                    Layout.alignment: Qt.AlignBottom
                    Layout.bottomMargin: 12
                    text: "MHz"; font.pixelSize: 26; color: Look.dim
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 16
                Label {
                    Layout.minimumWidth: 90
                    color: Look.dim
                    font.pixelSize: 18
                    text: !Radio.on || Radio.signal < 0 ? "" : Look.t(Radio.stereo ? "fm_radio_stereo" : "fm_radio_mono")
                }
                ProgressBar {
                    Layout.fillWidth: true
                    from: 0; to: 100
                    value: Radio.on && Radio.signal > 0 ? Radio.signal : 0
                }
            }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                color: Look.dim
                font.pixelSize: 16
                text: !Radio.on ? Look.t("fm_radio_off_note")
                    : Radio.seeking ? Look.t("fm_radio_seeking")
                    : Look.t("fm_radio_antenna_note")
            }
        }
    }

    // Seek down, a step down, a step up, seek up; the steps repeat when held.
    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: 8
        Layout.rightMargin: 8
        Layout.topMargin: 12
        spacing: 12
        Repeater {
            model: [-2, -1, 1, 2]
            delegate: SolidButton {
                required property int modelData
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                implicitHeight: 72
                icon.source: modelData === -2 ? Look.icon("skip-back")
                           : modelData === 2 ? Look.icon("skip-forward") : ""
                text: modelData === -1 ? "−" : modelData === 1 ? "+" : ""
                font.pixelSize: 30
                autoRepeat: modelData === -1 || modelData === 1
                onClicked: Radio.tune(modelData)
            }
        }
    }

    // A choice of step only where the tuner's raster is 50 kHz: on a coarser
    // one the step is the raster.
    AudioSection { visible: Radio.stepChoice; text: Look.t("fm_radio_step") }
    AudioPills {
        visible: Radio.stepChoice
        choices: ["0.05 MHz", "0.1 MHz"]
        current: Radio.step === 50 ? 0 : 1
        onPicked: (i) => Radio.step = i === 0 ? 50 : 100
    }

    // A tap tunes to the preset, or keeps the station in it when it is empty;
    // a long press keeps the station whatever it held.
    AudioSection { text: Look.t("fm_radio_presets") }
    GridLayout {
        Layout.fillWidth: true
        Layout.leftMargin: Look.pad
        Layout.rightMargin: Look.pad
        columns: 3
        rowSpacing: 8
        columnSpacing: 8
        Repeater {
            model: Radio.presets
            delegate: SolidButton {
                required property int modelData
                required property int index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                implicitHeight: 52
                text: modelData > 0 ? Radio.format(modelData) : (index + 1)
                opacity: modelData > 0 ? 1 : 0.6
                highlighted: modelData > 0 && modelData === Radio.khz && Radio.on
                font.pixelSize: 17
                property bool held: false
                onPressed: held = false
                onPressAndHold: {
                    held = true
                    Radio.preset(index, true)
                }
                onClicked: if (!held) Radio.preset(index, false)
            }
        }
    }
    AudioNote { text: Look.t("fm_radio_presets_note") }
}
