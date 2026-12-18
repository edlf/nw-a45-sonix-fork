import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The music sleep timer: its switch and its length, hours and minutes, as the
// LVGL Playback page set them (sleeptimer.h, SLEEPTIMER_MUSIC). The stretch
// counts only while music plays, and starts again at every press of play.
// window.popup("SleepTimerDialog.qml"); Now Playing opens it from its chip.
Dialog {
    id: dialog
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent.width - 40
    modal: true
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#b0000000" }
    title: Look.t("sleep_timer")
    standardButtons: Dialog.Close

    // Moving a wheel is choosing a new stretch: whoever sets thirty minutes
    // means thirty minutes from now (sleeptimer_set_minutes restarts it).
    function apply() {
        Player.sleepMinutes = hours.value * 60 + minutes.value
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        SwitchDelegate {
            Layout.fillWidth: true
            text: Look.t("sleep_timer")
            font.pixelSize: Look.menuFont
            implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
            checked: Player.sleepEnabled
            onToggled: Player.sleepEnabled = checked
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            enabled: Player.sleepEnabled
            spacing: 8
            SpinBox {
                id: hours
                from: 0; to: 23
                value: Math.floor(Player.sleepMinutes / 60)
                onValueModified: dialog.apply()
            }
            Label { text: "h"; color: Look.dim }
            SpinBox {
                id: minutes
                from: 0; to: 59
                value: Player.sleepMinutes % 60
                onValueModified: dialog.apply()
            }
            Label { text: "min"; color: Look.dim }
        }

        // The switch is on but no length is chosen: that arms nothing.
        Label {
            Layout.fillWidth: true
            visible: Player.sleepEnabled && Player.sleepMinutes === 0
            text: Look.t("quickpanel_sleep_no_length")
            color: Look.dim
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            visible: Player.sleepRunning
            text: Look.time(Player.sleepRemaining)
            font.pixelSize: 28
            horizontalAlignment: Text.AlignHCenter
        }
    }
}
