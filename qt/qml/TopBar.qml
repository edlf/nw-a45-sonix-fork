import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The status bar and the page's title: back, title, then the clock,
// radios, volume and battery.
ToolBar {
    id: bar
    property bool canGoBack: false
    property string title: ""
    signal back()

    height: Look.barHeight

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
        Image {
            visible: Status.bluetoothOn
            source: Look.icon("bluetooth")
            sourceSize: Qt.size(18, 18)
            opacity: Status.bluetoothConnected ? 1 : 0.4
        }
        Image {
            visible: Status.wifiOn
            source: Look.icon(Status.wifiBars < 0 ? "wifi-max"
                    : ["wifi-zero", "wifi-low", "wifi-high", "wifi-max"][Status.wifiBars])
            sourceSize: Qt.size(18, 18)
            opacity: Status.wifiBars < 0 ? 0.4 : 1
        }
        Label {
            text: Status.volume
            font.pixelSize: 15
            color: Status.volume > Look.volumeWarn ? Look.warn : Material.foreground
        }
        BatteryIcon {}
    }
}
