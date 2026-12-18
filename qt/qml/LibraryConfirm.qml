import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import Sonix.Backend

// A question asked before something that cannot be undone: deleting, taking
// rows out of a list. window.popup("LibraryConfirm.qml", {title, text,
// action}); `confirmed` when the action is chosen. `title` and `text` are
// shown as given (translate them first); `action` is a translation key.
Dialog {
    id: dlg
    property string text
    property string action: "ok"
    property bool danger: true
    signal confirmed()

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent.width - 40
    modal: true
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#b0000000" }

    Label {
        width: parent.width
        visible: text !== ""
        wrapMode: Text.Wrap
        color: Look.dim
        text: dlg.text
    }

    footer: DialogButtonBox {
        Button {
            text: Look.t("cancel")
            flat: true
            onClicked: dlg.close()
        }
        Button {
            text: Look.t(dlg.action)
            flat: true
            Material.foreground: dlg.danger ? Look.warn : Material.accent
            onClicked: {
                dlg.confirmed()
                dlg.close()
            }
        }
    }
}
