import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Settings > Power: standby, the charge limit, the key lock and the automatic
// power-off. The screen-off time lives on the Screen page, by the brightness.
Page {
    title: Look.t("power")
    background: null

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            // Suspend to RAM a while after the screen goes dark; the wait is
            // there only while standby is on.
            SettingsToggle {
                text: Look.t("power_standby_mem")
                checked: Config.standby
                onToggled: Config.standby = checked
            }
            SettingsSlider {
                visible: Config.standby
                labels: Config.standbyChoices.map(c => Look.t(c.label))
                current: Config.standbyTime
                onPicked: (i) => Config.standbyTime = i
            }
            SettingsNote { text: Look.t("power_standby_mem_note") }

            // Stopping short of full keeps the cell healthy on a charger.
            SettingsSlider {
                visible: Config.chargeLimitSupported
                text: Look.t("power_charge_limit")
                labels: ["80%", "85%", "90%", "95%", "100%"]
                current: Config.chargeLimit
                onPicked: (i) => Config.chargeLimit = i
            }

            SettingsToggle {
                text: Look.t("power_lock_keys_screen_off")
                checked: Config.keyLock
                onToggled: Config.keyLock = checked
            }
            SettingsNote { text: Look.t("power_lock_keys_screen_off_note") }

            SettingsToggle {
                text: Look.t("power_auto_power_off")
                checked: Config.autoOff
                onToggled: Config.autoOff = checked
            }
            SettingsSlider {
                visible: Config.autoOff
                labels: Config.autoOffChoices.map(c => Look.t(c.label))
                current: Config.autoOffTime
                onPicked: (i) => Config.autoOffTime = i
            }
            SettingsNote { text: Look.t("power_auto_off_note") }
        }
    }
}
