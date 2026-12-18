import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// A question before something that cannot be taken back: window.popup(
// "AudioConfirm.qml", { title, text, action }) and connect to `confirmed`.
Dialog {
    id: dlg
    property alias text: body.text
    property string action: "ok"
    signal confirmed()

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent.width - 48
    modal: true
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#b0000000" }

    contentItem: Label {
        id: body
        wrapMode: Text.Wrap
        color: Look.dim
    }
    footer: DialogButtonBox {
        Button { flat: true; text: Look.t("cancel"); DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
        Button { flat: true; text: Look.t(dlg.action); DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole }
    }
    onAccepted: confirmed()
}
