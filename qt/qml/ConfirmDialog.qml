import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// The "are you sure?" every page asks with: a title, an optional message, and
// Cancel beside the accent button (`okText`, "OK" when empty). With `notice`
// it is something the user is told rather than asked: one button.
//
//   var d = window.popup("ConfirmDialog.qml", { title: ..., message: ..., okText: ... })
//   d.accepted.connect(function() { ... })
//
// `accepted` comes once the card has closed, so it may switch pages or start a
// long job without pulling the dialog out from under itself.
Dialog {
    id: dlg
    property string message: ""
    property string okText: ""
    property bool notice: false

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent.width - 40
    modal: true
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#b0000000" }
    closePolicy: notice ? Popup.CloseOnEscape | Popup.CloseOnPressOutside : Popup.CloseOnEscape

    Label {
        width: parent.width
        visible: dlg.message !== ""
        text: dlg.message
        wrapMode: Text.Wrap
        color: Look.dim
        font.pixelSize: 16
    }

    footer: DialogButtonBox {
        Button {
            visible: !dlg.notice
            text: Look.t("cancel")
            flat: true
            onClicked: dlg.reject()
        }
        Button {
            text: dlg.okText !== "" ? dlg.okText : Look.t("ok")
            flat: true
            highlighted: true
            onClicked: dlg.accept()
        }
    }
}
