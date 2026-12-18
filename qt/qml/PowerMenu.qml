import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Power off and restart, each behind a slide so a pocket cannot do it.
Dialog {
    id: menu
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent.width - 40
    modal: true
    // No shadow: Material draws it through a layer, an extra render pass.
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#b0000000" }
    title: Look.t("power")
    standardButtons: Dialog.Cancel
    onOpened: App.holdScreen(true)
    onClosed: {
        App.holdScreen(false)
        off.value = 0
        restart.value = 0
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 18
        Label { text: Look.t("powermenu_slide_to_power_off"); color: Look.dim }
        Slider {
            id: off
            Layout.fillWidth: true
            Material.accent: Look.warn
            onPressedChanged: {
                if (pressed)
                    return
                if (value > 0.9)
                    App.powerOff()
                else
                    value = 0
            }
        }
        Label { text: Look.t("powermenu_slide_to_restart"); color: Look.dim }
        Slider {
            id: restart
            Layout.fillWidth: true
            Material.accent: Material.Blue
            onPressedChanged: {
                if (pressed)
                    return
                if (value > 0.9)
                    App.reboot()
                else
                    value = 0
            }
        }
    }
}
