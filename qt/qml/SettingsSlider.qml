import QtQuick
import Sonix.Backend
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
    // Plain items, not a Slider: see SettingsLink.qml. The look is the style's.
    Item {
        id: slider
        readonly property int last: Math.max(1, row.labels.length - 1)
        // The step under the finger; -1 when it is not held.
        property int held: -1
        readonly property int value: held >= 0 ? held : row.current
        readonly property real position: Math.max(0, Math.min(1, value / last))

        Layout.fillWidth: true
        implicitHeight: 36

        function follow(x) {
            var span = width - 16 - handle.width
            var step = Math.round((x - 8 - handle.width / 2) / span * last)
            step = Math.max(0, Math.min(last, step))
            if (step === value)
                return
            held = step
            row.picked(step)
        }

        Rectangle {
            x: 8
            width: parent.width - 16
            height: 4
            anchors.verticalCenter: parent.verticalCenter
            radius: 2
            color: Qt.alpha(Appearance.foreground, 0.18)
            Rectangle {
                width: slider.position * parent.width
                height: parent.height
                radius: 2
                color: Appearance.accent
            }
        }
        Rectangle {
            id: handle
            x: 8 + slider.position * (parent.width - 16 - width)
            anchors.verticalCenter: parent.verticalCenter
            width: 20
            height: 20
            radius: 3
            scale: tap.pressed ? 1.2 : 1
            color: Appearance.accent
        }
        MouseArea {
            id: tap
            property real pressX: 0
            property bool dragging: false
            anchors.fill: parent
            // Up and down is still the page's to scroll, until the finger has
            // gone sideways.
            preventStealing: dragging
            onPressed: (mouse) => { pressX = mouse.x; dragging = false }
            onPositionChanged: (mouse) => {
                if (Math.abs(mouse.x - pressX) > 8)
                    dragging = true
                if (dragging)
                    slider.follow(mouse.x)
            }
            onReleased: (mouse) => {
                slider.follow(mouse.x)
                dragging = false
                slider.held = -1
            }
            onCanceled: { dragging = false; slider.held = -1 }
        }
    }
}
