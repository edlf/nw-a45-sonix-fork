import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The first start's Wi-Fi step, between the language and the clock: a full
// screen over everything, opened with window.popup("WifiSetup.qml").
//
// It turns the radio on for its own time (and off again if it was off and no
// network was joined), lists what is on the air, and ends by itself once a
// network is joined -- here, or by the radio to one it already knew -- or with
// Skip. `finished(joined)` is emitted as it closes; on a device without Wi-Fi
// that happens at once.
Popup {
    id: setup
    signal finished(bool joined)

    parent: Overlay.overlay
    x: 0
    y: 0
    width: parent ? parent.width : 480
    height: parent ? parent.height : 800
    modal: true
    closePolicy: Popup.NoAutoClose
    Material.elevation: 0
    padding: Look.pad
    topPadding: Look.pad * 2
    background: Rectangle { color: setup.Material.backgroundColor }

    onOpened: Wifi.setupBegin()

    function ask(ssid) {
        window.askText({ title: ssid, placeholder: Look.t("password"), password: true }, function(psk) {
            if (psk !== "")
                Wifi.setupJoin(ssid, psk)
        })
    }

    Connections {
        target: Wifi
        function onSetupFinished(joined) {
            setup.finished(joined)
            setup.close()
        }
        function onSetupPasswordNeeded(ssid) { setup.ask(ssid) }
    }

    contentItem: ColumnLayout {
        spacing: 14

        Label {
            Layout.alignment: Qt.AlignHCenter
            text: Look.t("setupwifi_title")
            font.pixelSize: 26
            font.bold: true
        }
        Label {
            Layout.fillWidth: true
            text: Look.t("setupwifi_note")
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            color: Look.dim
            font.pixelSize: 15
        }
        Label {
            Layout.fillWidth: true
            visible: text !== ""
            text: Wifi.setupStatus
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            color: Look.dim
            font.pixelSize: 15
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            boundsBehavior: Flickable.StopAtBounds
            ScrollIndicator.vertical: ScrollIndicator {}
            // Only what is on the air: a saved network out of range cannot be
            // joined from here.
            model: Wifi.networks.filter(n => n.ssid !== "" && n.signal !== 0)
            delegate: ItemDelegate {
                id: row
                required property var modelData
                width: list.width
                height: 68
                enabled: !Wifi.setupJoining
                background: Rectangle {
                    radius: 12
                    color: row.down ? "#34343e" : "#24242c"
                }
                contentItem: RowLayout {
                    spacing: 14
                    IconImage {
                        source: Look.icon(["wifi-zero", "wifi-low", "wifi-high", "wifi-max"][Math.max(0, Math.min(3, row.modelData.bars))])
                        sourceSize: Qt.size(28, 28)
                        color: row.Material.foreground
                    }
                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.ssid
                        font.pixelSize: 18
                        elide: Text.ElideRight
                    }
                    Label {
                        text: Look.t(row.modelData.saved ? "wifi_saved" : row.modelData.secured ? "wifi_secured" : "wifi_open")
                        font.pixelSize: 14
                        color: Look.dim
                    }
                }
                // A passphrase to ask for: secured and not already known.
                onClicked: {
                    if (modelData.secured && !modelData.saved)
                        setup.ask(modelData.ssid)
                    else
                        Wifi.setupJoin(modelData.ssid, "")
                }
            }
        }

        SolidButton {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 228
            Layout.preferredHeight: 60
            text: Look.t("setupwifi_skip")
            font.pixelSize: 18
            font.capitalization: Font.MixedCase
            onClicked: Wifi.setupSkip()
        }
    }
}
