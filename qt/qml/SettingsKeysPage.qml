import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Settings > Buttons: what the side buttons do, how far a volume press moves,
// and the screenshot keys.
Page {
    title: Look.t("settings_keys")
    background: null

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            SettingsLink {
                text: Look.t("remap_buttons")
                onClicked: window.open("RemapPage.qml")
            }
            // How far one press of a volume key moves the volume.
            SettingsSlider {
                text: Look.t("settings_volume_steps")
                labels: ["1", "2", "3", "4", "5"]
                current: Config.volumeStep - 1
                onPicked: (i) => Config.volumeStep = i + 1
            }
            // The key combination as a fixed subtitle: without it the switch
            // would enable something without saying how to use it.
            SettingsToggle {
                text: Look.t("devoptions_enable_screenshots")
                subtitle: Look.t("devoptions_screenshot_keys")
                checked: Config.screenshots
                onToggled: Config.screenshots = checked
            }
        }
    }
}
