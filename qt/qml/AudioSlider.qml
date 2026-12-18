import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// A named value on a slider: the name and the value above, the slider below.
// `moved(value)` follows the finger; `released()` when it lets go.
// `valueClicked()` when the value is tapped (for a keypad), if `valueTappable`.
ColumnLayout {
    id: box
    property string text
    property string valueText
    property real from: 0
    property real to: 100
    property real stepSize: 1
    property real value: 0
    property bool valueTappable: false
    readonly property bool pressed: slider.pressed
    signal moved(real value)
    signal released()
    signal valueClicked()

    Layout.fillWidth: true
    Layout.leftMargin: Look.pad
    Layout.rightMargin: Look.pad
    Layout.topMargin: 8
    spacing: 0

    RowLayout {
        Layout.fillWidth: true
        Label { text: box.text; font.pixelSize: 17; Layout.fillWidth: true; elide: Text.ElideRight }
        Label {
            text: box.valueText
            color: Material.accent
            font.pixelSize: 16
            visible: !box.valueTappable
        }
        ItemDelegate {
            visible: box.valueTappable
            text: box.valueText
            font.pixelSize: 16
            Material.foreground: Material.accent
            topPadding: 4; bottomPadding: 4
            leftPadding: 12; rightPadding: 12
            implicitHeight: 36
            background: Rectangle { color: parent.down ? "#34343e" : "#24242c"; radius: 8 }
            onClicked: box.valueClicked()
        }
    }
    Slider {
        id: slider
        Layout.fillWidth: true
        from: box.from
        to: box.to
        stepSize: box.stepSize
        // Not SnapAlways: Material draws a dot for every step then. The value
        // handed on is snapped all the same.
        snapMode: Slider.SnapOnRelease
        value: box.value
        onMoved: box.moved(box.from + Math.round((value - box.from) / box.stepSize) * box.stepSize)
        onPressedChanged: if (!pressed) box.released()
    }
}
