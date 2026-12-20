import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonix.Backend

// Text from the on-screen keyboard: window.askText(). A heading, the field,
// and the keys (KeyboardPanel.qml) at the foot of the screen. `entered(text)`
// with what was typed when the accent key is pressed; nothing when cancelled.
// Main.qml keeps one, made in the background after start-up, and puts it up
// again with ask(): making it is some 160 ms, most of it the keys.
Popup {
    id: entry
    property string title: ""
    property string text: ""
    property string placeholder: ""
    property bool password: false
    property int maxLength: 256
    // The passphrase shown as typed (the eye by the field).
    property bool revealed: false
    signal entered(string text)
    // The kept one's caller, for this time only: called as entered is.
    property var answer: null
    readonly property alias engine: kbEngine

    parent: Overlay.overlay
    x: 0
    y: 0
    width: parent ? parent.width : 480
    height: parent ? parent.height : 800
    modal: true
    padding: 0
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { color: Appearance.background }

    // The screen must not blank while somebody is typing.
    onOpened: App.holdScreen(true)
    onClosed: {
        App.holdScreen(false)
        answer = null
        keys.hideBubble()
        keys.closeVariants()
    }

    // Up again, for another question: props as window.askText() takes them.
    function ask(props) {
        title = props.title || ""
        placeholder = props.placeholder || ""
        password = props.password === true
        maxLength = props.maxLength || 256
        revealed = false
        text = props.text || ""
        kbEngine.reset()
        kbEngine.text = text
        kbEngine.cursor = text.length
        syncField()
        open()
    }

    KeyboardEngine {
        id: kbEngine
        password: entry.password && !entry.revealed
        maxLength: entry.maxLength
        onTextChanged: entry.syncField()
    }

    Component.onCompleted: {
        kbEngine.text = entry.text
        kbEngine.cursor = entry.text.length
        syncField()
    }

    // The field follows the engine: setting its text moves its caret to the
    // end, so the caret is put back afterwards, and the field's own moves of
    // the caret (a tap in it) go the other way.
    property bool syncing: false
    function syncField() {
        syncing = true
        field.text = kbEngine.text
        field.cursorPosition = kbEngine.cursor
        syncing = false
    }

    function done() {
        kbEngine.flush()
        var call = answer
        entry.entered(kbEngine.text)
        entry.close()
        if (call)
            call(kbEngine.text)
    }

    contentItem: Item {
        id: content

        ColumnLayout {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Look.pad
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                ToolButton {
                    icon.source: Look.icon("chevron-left")
                    onClicked: entry.close()
                }
                Label {
                    Layout.fillWidth: true
                    text: entry.title
                    font.pixelSize: 22
                    font.bold: true
                    elide: Text.ElideRight
                }
            }
            RowLayout {
                Layout.fillWidth: true
                TextField {
                    id: field
                    Layout.fillWidth: true
                    font.pixelSize: 22
                    placeholderText: entry.placeholder
                    echoMode: entry.password && !entry.revealed ? TextInput.Password : TextInput.Normal
                    maximumLength: entry.maxLength
                    focus: true
                    onCursorPositionChanged: if (!entry.syncing) kbEngine.cursor = cursorPosition
                    onTextEdited: if (!entry.syncing) {
                        kbEngine.text = text
                        kbEngine.cursor = cursorPosition
                    }
                    onAccepted: entry.done()
                }
                // The passphrase, readable (made only for one).
                Loader {
                    visible: entry.password
                    active: entry.password
                    sourceComponent: ToolButton {
                        checkable: true
                        checked: entry.revealed
                        onToggled: entry.revealed = checked
                        icon.source: Look.icon(checked ? "eye-off" : "eye")
                    }
                }
            }
        }

        KeyboardPanel {
            id: keys
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            engine: kbEngine
            onAccept: entry.done()
        }
    }
}
