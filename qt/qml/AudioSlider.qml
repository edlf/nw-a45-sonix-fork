import QtQuick
import Sonix.Backend
import QtQuick.Controls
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
        Text { text: box.text; color: Appearance.foreground; font.pixelSize: 17; Layout.fillWidth: true; elide: Text.ElideRight }
        Text {
            text: box.valueText
            color: Appearance.accent
            font.pixelSize: 16
            visible: !box.valueTappable
        }
        // The value as a key, for a keypad (made only then).
        Loader {
            active: box.valueTappable
            visible: active
            sourceComponent: Rectangle {
                implicitWidth: valueKey.implicitWidth + 24
                implicitHeight: 36
                radius: 8
                color: valueTap.pressed ? Appearance.surfacePressed : Appearance.surface
                Text {
                    id: valueKey
                    anchors.centerIn: parent
                    text: box.valueText
                    color: Appearance.accent
                    font.pixelSize: 16
                }
                MouseArea { id: valueTap; anchors.fill: parent; onClicked: box.valueClicked() }
            }
        }
    }
    Slider {
        id: slider
        Layout.fillWidth: true
        from: box.from
        to: box.to
        stepSize: box.stepSize
        // Snapped on release; the value handed on is snapped all the same.
        snapMode: Slider.SnapOnRelease
        value: box.value
        onMoved: box.moved(box.from + Math.round((value - box.from) / box.stepSize) * box.stepSize)
        onPressedChanged: if (!pressed) box.released()
    }
}
