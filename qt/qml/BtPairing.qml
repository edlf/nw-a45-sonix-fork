import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The notice over a pairing: up until the device is really connected (not
// merely paired), however long bluez takes, and on whatever page is on screen
// by then. window.popup("BtPairing.qml") right after Bluetooth.pair().
Dialog {
    id: dlg
    property bool failed: false

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent.width - 48
    modal: true
    closePolicy: Popup.NoAutoClose
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#b0000000" }
    standardButtons: failed ? Dialog.Ok : Dialog.NoButton

    Connections {
        target: Bluetooth
        function onPairingFailed() { dlg.failed = true }
        function onPairingChanged() {
            if (!Bluetooth.pairing && !dlg.failed)
                Qt.callLater(dlg.close)
        }
    }

    ColumnLayout {
        width: dlg.availableWidth
        spacing: 14

        IconImage {
            Layout.alignment: Qt.AlignHCenter
            visible: !dlg.failed
            source: Look.icon("bluetooth-connecting")
            sourceSize: Qt.size(56, 56)
            // The Bluetooth blue, whatever the accent: here the colour
            // identifies the radio.
            color: "#3584e4"
        }
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: dlg.failed ? Look.t("bt_pairing_failed") : Look.t("pairing")
            font.pixelSize: 20
            font.bold: !dlg.failed
        }
        Label {
            Layout.fillWidth: true
            visible: !dlg.failed && text !== ""
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: Bluetooth.pairingName
            color: Look.dim
            font.pixelSize: 17
        }
        BusyIndicator {
            Layout.alignment: Qt.AlignHCenter
            visible: !dlg.failed
            running: visible && App.rendering
        }
    }

    Component.onCompleted: {
        if (!Bluetooth.pairing)
            Qt.callLater(dlg.close)
    }
}
