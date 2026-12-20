import QtQuick
import Sonix.Backend
import QtQuick.Controls
import QtQuick.Layouts

// A setting with a few steps: its name and the value now on one line, the
// slider under them. `labels`: one per step.
ColumnLayout {
    id: row
    property string text: ""
    property var labels: []
    property int current: 0
    signal picked(int index)

    Layout.fillWidth: true
    Layout.leftMargin: Look.pad
    Layout.rightMargin: Look.pad
    Layout.topMargin: 6
    spacing: 0
    opacity: enabled ? 1 : 0.5

    RowLayout {
        Layout.fillWidth: true
        Text {
            Layout.fillWidth: true
            color: Appearance.foreground
            text: row.text
            font.pixelSize: 17
            wrapMode: Text.Wrap
            visible: text !== ""
        }
        Text {
            Layout.fillWidth: row.text === ""
            text: row.labels.length > slider.value ? row.labels[slider.value] : ""
            color: Appearance.accent
            font.pixelSize: 16
        }
    }
    Slider {
        id: slider
        Layout.fillWidth: true
        from: 0
        to: Math.max(1, row.labels.length - 1)
        stepSize: 1
        snapMode: Slider.SnapAlways
        value: row.current
        onMoved: row.picked(value)
    }
}
