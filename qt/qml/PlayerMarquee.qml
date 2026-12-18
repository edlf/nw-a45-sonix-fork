import QtQuick
import QtQuick.Controls
import Sonix.Backend

// One line of text that scrolls when it does not fit, rather than ending in
// an ellipsis: on a 480 px panel a good half of real album titles do not fit,
// and the tail is usually the part that tells them apart. It waits, runs to
// the end, waits, and starts over. Still while the screen is dark or `active`
// is false, so a page nobody sees draws nothing.
Item {
    id: marquee
    property alias text: label.text
    property alias color: label.color
    property alias font: label.font
    property bool centred: false
    property bool active: true
    // Its own width when the text fits, up to what the parent allows.
    property real maxWidth: -1

    implicitHeight: label.implicitHeight
    implicitWidth: maxWidth >= 0 ? Math.min(maxWidth, label.implicitWidth) : label.implicitWidth
    clip: overflow > 0

    readonly property real overflow: Math.max(0, label.implicitWidth - width)

    Label {
        id: label
        x: marquee.overflow > 0 ? -marquee.shift
           : marquee.centred ? (marquee.width - implicitWidth) / 2 : 0
        anchors.verticalCenter: parent.verticalCenter
    }

    property real shift: 0

    SequentialAnimation {
        id: run
        loops: Animation.Infinite
        running: marquee.overflow > 0 && marquee.active && App.rendering && marquee.visible
        onRunningChanged: if (!running) marquee.shift = 0
        PauseAnimation { duration: 2000 }
        NumberAnimation {
            target: marquee; property: "shift"
            from: 0; to: marquee.overflow
            duration: Math.max(600, marquee.overflow * 25)
        }
        PauseAnimation { duration: 1500 }
        PropertyAction { target: marquee; property: "shift"; value: 0 }
    }
    onTextChanged: { shift = 0; if (run.running) run.restart() }
}
