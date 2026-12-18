import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Everything about a network that does not belong on the list: name,
// address, the radio's MAC, signal and security. Read once, when opened.
Page {
    id: page
    title: Look.t("wifi_network_details")
    background: null

    property string ssid: ""
    readonly property var info: Wifi.details(ssid)

    function security() {
        // Security: what the link negotiated, or what the network offers.
        if (info.security === undefined)
            // A saved network out of range: only whether it had a passphrase.
            return info.secured ? Look.t("wifi_secured") : "--"
        return info.security === "" ? Look.t("wifi_open") : info.security
    }

    ListView {
        anchors.fill: parent
        interactive: false
        model: [
            { key: "wifi_network", value: page.info.ssid || "--" },
            { key: "wifi_ip_address", value: page.info.ip || "--" },
            { key: "wifi_mac_address", value: page.info.mac || "--" },
            { key: "wifi_signal", value: page.info.signal ? Look.t("wifi_dbm").replace("%d", page.info.signal) : "--" },
            { key: "wifi_security", value: page.security() },
        ]
        delegate: Item {
            required property var modelData
            width: ListView.view.width
            height: Look.rowHeight
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Look.pad
                anchors.rightMargin: Look.pad
                spacing: 12
                Label { text: Look.t(modelData.key); font.pixelSize: Look.menuFont }
                Label {
                    Layout.fillWidth: true
                    text: modelData.value
                    font.pixelSize: Look.menuValue
                    color: Look.dim
                    horizontalAlignment: Text.AlignRight
                    elide: Text.ElideRight
                }
            }
        }
    }
}
