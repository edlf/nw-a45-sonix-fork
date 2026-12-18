import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// USB DAC mode: the player as a sound card for a computer. The mode is a
// switch, not a side effect of arriving: the page can be looked at, and the
// charging button read, without the cable being taken over.
AudioPage {
    id: page
    title: Look.t("dac")

    Component.onCompleted: Dac.watching = true
    Component.onDestruction: Dac.watching = false

    // Leaving with a computer streaming through the cable is not something to
    // do by accident: asked first, and DAC mode goes off with the page. True:
    // stay (Main.qml's back asks this before it pops).
    property bool leaving: false
    function backGuard() {
        if (leaving || !Dac.active)
            return false
        var d = window.popup("AudioConfirm.qml", {
            title: Look.t("dac_leave_dac_mode"),
            text: Look.t("dac_leave_confirm_note"),
            action: "leave" })
        if (d)
            d.confirmed.connect(() => {
                Dac.setOn(false)
                page.leaving = true
                Qt.callLater(() => page.StackView.view.pop())
            })
        return true
    }

    // A bolt when the cable may charge, struck through when not; dimmed while
    // the mode is off, but still tappable, to say why it does nothing.
    actions: ToolButton {
        icon.source: Look.icon(Dac.charging ? "zap" : "zap-off")
        opacity: Dac.active ? 1 : 0.4
        onClicked: Dac.toggleCharging()
    }

    // The switch follows the mode rather than the finger: a start that failed
    // does not leave it on.
    AudioToggle {
        text: Look.t("dac_mode")
        checked: Dac.on
        onToggled: {
            Dac.setOn(checked)
            checked = Qt.binding(() => Dac.on)
        }
    }

    IconImage {
        color: Material.foreground
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: 40
        source: Look.icon("usb-audio-out")
        sourceSize: Qt.size(160, 160)
        opacity: Dac.state >= 2 ? 1 : 0.5
    }
    Label {
        Layout.fillWidth: true
        Layout.topMargin: 20
        visible: text !== ""
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        font.pixelSize: 24
        font.bold: true
        text: Dac.format
    }
    Label {
        Layout.fillWidth: true
        Layout.topMargin: 10
        Layout.leftMargin: Look.pad
        Layout.rightMargin: Look.pad
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        font.pixelSize: 18
        color: Dac.state === 4 ? Look.warn : Look.dim
        text: Dac.state === 4 ? Dac.error
            : Dac.state === 1 ? Look.t("dac_turning_on_2")
            : Dac.state === 0 ? Look.t("dac_note")
            : Dac.state === 2 ? Look.t("dac_waiting")
            : Look.t("dac_playing")
    }
}
