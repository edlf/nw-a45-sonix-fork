import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import Sonix.Backend

// A notice to acknowledge: window.popup("BtNotice.qml", { text: ... }).
Dialog {
    id: dlg
    property string text

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent.width - 48
    modal: true
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#b0000000" }
    standardButtons: Dialog.Ok

    Label {
        width: dlg.availableWidth
        text: dlg.text
        wrapMode: Text.Wrap
        font.pixelSize: 17
    }
}
