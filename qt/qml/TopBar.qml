import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// The status bar and the page's title: back, title, then the clock, what the
// sound goes out of, the radios, the volume and the battery. A drag down from
// anywhere on the bar pulls the control centre in (ShellOverlays.qml), the
// handle under it says so.
ToolBar {
    id: bar
    property bool canGoBack: false
    property string title: ""
    signal back()

    height: Look.barHeight

    // The pull. Under the bar's contents, so the back button keeps its own
    // presses; everything else on the bar is part of the handle.
    MouseArea {
        id: pull
        anchors.fill: parent
        z: -1
        preventStealing: true
        property real startY: 0
        property bool dragging: false
        readonly property var shell: typeof shellOverlays !== "undefined" ? shellOverlays : null
        onPressed: (mouse) => {
            startY = mouse.y
            dragging = false
        }
        onPositionChanged: (mouse) => {
            var dy = mouse.y - startY
            if (!shell)
                return
            if (!dragging && dy > 12) {
                dragging = shell.pullBegin()
            }
            if (dragging)
                shell.pullUpdate(dy)
        }
        onReleased: (mouse) => {
            if (!shell)
                return
            if (dragging)
                shell.pullEnd()
            dragging = false
        }
        onCanceled: {
            if (dragging && shell)
                shell.pullEnd()
            dragging = false
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.rightMargin: 10
        spacing: 6

        ToolButton {
            visible: bar.canGoBack
            icon.source: Look.icon("chevron-left")
            onClicked: bar.back()
        }
        Label {
            Layout.leftMargin: bar.canGoBack ? 0 : 12
            text: bar.canGoBack ? bar.title : Status.time + Status.timeSuffix
            font.pixelSize: 18
            font.bold: bar.canGoBack
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Label {
            visible: bar.canGoBack
            text: Status.time + Status.timeSuffix
            font.pixelSize: 15
            color: Look.dim
        }
        // Where the sound goes: a DAC on the USB-C port wins over whatever is
        // in the jacks.
        IconImage {
            visible: Shell.usbAudio || Shell.headphones
            source: Look.icon(Shell.usbAudio ? "usb-audio-out" : "headphones")
            sourceSize: Qt.size(18, 18)
            color: Material.foreground
        }
        // The radios: hidden while off, faded while on with nothing on the
        // other end; Bluetooth in the colour of the codec it carries.
        IconImage {
            visible: Status.bluetoothOn
            source: Look.icon("bluetooth")
            sourceSize: Qt.size(18, 18)
            color: Shell.codecColor !== "" ? Shell.codecColor : Material.foreground
            opacity: Status.bluetoothConnected ? 1 : 0.4
        }
        IconImage {
            visible: Status.wifiOn
            source: Look.icon(Status.wifiBars < 0 ? "wifi-max"
                    : ["wifi-zero", "wifi-low", "wifi-high", "wifi-max"][Status.wifiBars])
            sourceSize: Qt.size(18, 18)
            color: Material.foreground
            opacity: Status.wifiBars < 0 ? 0.4 : 1
        }
        Label {
            text: Status.volume
            font.pixelSize: 15
            color: Status.volume > Look.volumeWarn ? Look.warn : Material.foreground
        }
        BatteryIcon {}
    }

    // The handle: a short line under the clock.
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 3
        width: 36
        height: 4
        radius: 2
        color: Look.dim
        opacity: 0.6
    }
}
