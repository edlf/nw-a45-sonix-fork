import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonix.Backend

// A row of pills, each on or off (or one of several): what the LVGL settings
// pages put under a switch. choices: [{label, on}]; picked(index).
Flow {
    id: flow
    property var choices: []
    signal picked(int index)

    Layout.fillWidth: true
    Layout.leftMargin: 16
    Layout.rightMargin: 16
    Layout.bottomMargin: 6
    spacing: 8

    Repeater {
        model: flow.choices
        delegate: Button {
            id: pill
            required property var modelData
            required property int index
            flat: true
            text: modelData.label
            font.pixelSize: 15
            topInset: 0
            bottomInset: 0
            implicitHeight: 40
            palette.accent: modelData.on ? "white" : Appearance.foreground
            background: Rectangle {
                radius: 20
                color: pill.modelData.on ? Appearance.accent : pill.down ? Appearance.surfacePressed : Appearance.surface
            }
            onClicked: flow.picked(index)
        }
    }
}
