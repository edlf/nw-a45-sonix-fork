import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Wireless: two tiles, Wi-Fi and Bluetooth, the size of the main menu's.
Page {
    id: page
    title: Look.t("wireless")
    background: null

    GridLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Look.pad
        // Two columns and three rows' worth of tile, as on the main menu.
        height: (parent.height - 2 * Look.pad - 2 * rowSpacing) / 3
        columns: 2
        uniformCellWidths: true
        rowSpacing: 12
        columnSpacing: 12

        Repeater {
            model: [
                { key: "wi_fi", icon: "wifi", page: "WifiPage.qml" },
                { key: "bluetooth", icon: "bluetooth", page: "BluetoothPage.qml" },
            ]
            delegate: SolidButton {
                required property var modelData
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.maximumHeight: 160
                display: AbstractButton.TextUnderIcon
                icon.source: Look.icon(modelData.icon)
                icon.width: 40
                icon.height: 40
                text: Look.t(modelData.key)
                font.pixelSize: 18
                font.capitalization: Font.MixedCase
                onClicked: window.open(modelData.page, {})
            }
        }
    }
}
