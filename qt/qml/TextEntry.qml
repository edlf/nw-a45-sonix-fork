import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// STUB (system group): text from the on-screen keyboard. window.askText().
Dialog {
    id: dlg
    property string text
    property string placeholder
    property bool password: false
    property int maxLength: 256
    signal entered(string text)

    modal: true
    Material.elevation: 0
    anchors.centerIn: parent
    width: parent.width - 32
    standardButtons: Dialog.Ok | Dialog.Cancel
    TextField {
        id: field
        width: parent.width
        text: dlg.text
        placeholderText: dlg.placeholder
        echoMode: dlg.password ? TextInput.Password : TextInput.Normal
        maximumLength: dlg.maxLength
    }
    onAccepted: entered(field.text)
}
