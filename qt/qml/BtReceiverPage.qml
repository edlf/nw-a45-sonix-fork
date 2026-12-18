import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Bluetooth receiver: the player as a pair of headphones for a phone or a
// computer. Opening the page is the switch -- the mode runs for as long as it
// is on screen, starting as soon as a sender is connected -- and leaving it
// ends the mode. The page shows the codec and rate the sender chose, and what
// it says it is playing; the corner button moves the link onto another codec.
Page {
    id: page
    title: Look.t("btreceiver_title")
    background: null

    // Every way out ends the mode, the deliberate ones and the others (Now
    // Playing opened over it, the page popped).
    StackView.onActivated: BtReceiver.open()
    StackView.onDeactivated: BtReceiver.close()
    Component.onDestruction: BtReceiver.close()

    // The back button: leaving stops the audio, and that is worth one
    // question. True means "handled, stay".
    function backGuard() {
        if (!BtReceiver.active)
            return false
        leaveDialog.open()
        return true
    }

    // "44100" -> "44.1 kHz"; the rates that divide evenly lose the decimal.
    function rate(hz) {
        if (!hz)
            return "--"
        return (hz % 1000 === 0 ? hz / 1000 : (hz / 1000).toFixed(1)) + " kHz"
    }

    function openCodecs() {
        var list = BtReceiver.codecs()
        if (list.length === 0) {
            window.popup("BtNotice.qml", { text: Look.t("btreceiver_no_codecs") })
            return
        }
        codecMenu.codecs = list
        var p = codecButton.mapToItem(page, codecButton.width, codecButton.height)
        codecMenu.popup(page, Math.max(0, p.x - codecMenu.width), p.y)
    }

    ToolButton {
        id: codecButton
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 4
        icon.source: Look.icon("change_codec_receiver")
        onClicked: page.openCodecs()
    }

    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 56
        anchors.leftMargin: Look.pad
        anchors.rightMargin: Look.pad
        spacing: 10

        IconImage {
            Layout.alignment: Qt.AlignHCenter
            source: Look.icon("bluetooth-receiver")
            sourceSize: Qt.size(160, 160)
            color: page.Material.foreground
        }
        // The codec and the rate: the sender chose both, and this is the only
        // place the choice is visible.
        Label {
            Layout.fillWidth: true
            Layout.topMargin: 14
            visible: BtReceiver.active && BtReceiver.error === ""
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: (BtReceiver.codec !== "" ? BtReceiver.codec + "  " : "") + page.rate(BtReceiver.sampleRate)
            font.pixelSize: 24
            font.bold: true
        }
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: BtReceiver.device
            color: Look.dim
            font.pixelSize: 18
        }
        // What the sender says it is playing; a laptop sending system audio
        // usually names nothing.
        Label {
            Layout.fillWidth: true
            Layout.topMargin: 8
            visible: BtReceiver.title !== "" && BtReceiver.error === ""
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: BtReceiver.title
            font.pixelSize: 20
        }
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            font.pixelSize: 17
            color: BtReceiver.error !== "" ? Qt.rgba(224 / 255, 27 / 255, 36 / 255, 1) : Look.dim
            text: {
                if (BtReceiver.error !== "")
                    return BtReceiver.error
                if (!BtReceiver.active)
                    return BtReceiver.hasSource ? Look.t("btreceiver_connecting") : Look.t("btreceiver_no_source_note")
                if (BtReceiver.title !== "") {
                    // Artist and album on one line, with whichever there is.
                    if (BtReceiver.artist !== "" && BtReceiver.album !== "")
                        return BtReceiver.artist + "  --  " + BtReceiver.album
                    return BtReceiver.artist !== "" ? BtReceiver.artist : BtReceiver.album
                }
                return BtReceiver.streaming ? Look.t("btreceiver_playing") : Look.t("btreceiver_waiting")
            }
        }
    }

    // The codecs the two ends have in common on the link that is up. Nothing
    // is remembered: the next connection negotiates again.
    Menu {
        id: codecMenu
        property var codecs: []
        Material.elevation: 0
        Repeater {
            model: codecMenu.codecs
            delegate: MenuItem {
                required property var modelData
                text: modelData.name
                checkable: true
                checked: modelData.selected
                onTriggered: BtReceiver.setCodec(modelData.name)
            }
        }
    }

    Dialog {
        id: leaveDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: parent.width - 48
        modal: true
        Material.elevation: 0
        Overlay.modal: Rectangle { color: "#b0000000" }
        title: Look.t("btreceiver_leave_confirm")
        Label {
            width: leaveDialog.availableWidth
            text: Look.t("btreceiver_leave_confirm_note")
            wrapMode: Text.Wrap
            color: Look.dim
        }
        footer: DialogButtonBox {
            Button { flat: true; text: Look.t("cancel"); DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            Button { flat: true; text: Look.t("leave"); DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole }
        }
        onAccepted: {
            BtReceiver.close()
            page.StackView.view.pop()
        }
    }
}
