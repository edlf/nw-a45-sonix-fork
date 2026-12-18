import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Settings: screen, music, power and system, with Qt's own controls.
Page {
    id: page
    title: Look.t("settings")
    background: null

    component Section: Label {
        Layout.fillWidth: true
        Layout.topMargin: 18
        Layout.leftMargin: Look.pad
        font.pixelSize: 14
        font.bold: true
        color: Material.accent
    }

    component Toggle: SwitchDelegate {
        Layout.fillWidth: true
        font.pixelSize: 17
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            Section { text: Look.t("settings_screen") }
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                visible: Config.maxBrightness > 0
                Image { source: Look.icon("sun"); sourceSize: Qt.size(22, 22) }
                Slider {
                    id: brightness
                    Layout.fillWidth: true
                    from: 1
                    to: Math.max(1, Config.maxBrightness)
                    stepSize: 1
                    value: Config.brightness
                    onMoved: Config.brightness = value
                    onPressedChanged: if (!pressed) Config.setInt("screen", "brightness", value)
                }
                Label { text: Math.round(brightness.value * 100 / brightness.to) + "%" }
            }
            ChoiceRow {
                text: Look.t("power_screen_off")
                choices: Config.screenOffChoices.map(c => ({ label: Look.t(c.label) }))
                current: Config.screenOff
                onPicked: (i) => Config.screenOff = i
            }

            Section { text: Look.t("music") }
            Toggle {
                text: Look.t("musicsettings_gapless_playback")
                checked: Config.gapless
                onToggled: Config.gapless = checked
            }
            Toggle {
                text: Look.t("musicsettings_remember_track")
                checked: Config.getInt("player", "remember_track", 0) !== 0
                onToggled: Config.setInt("player", "remember_track", checked ? 1 : 0)
            }
            Toggle {
                text: Look.t("musicsettings_nowplaying_at_boot")
                checked: Config.getBool("music", "nowplaying_at_boot", false)
                onToggled: Config.setBool("music", "nowplaying_at_boot", checked)
            }
            Toggle {
                text: Look.t("musicsettings_remember_volume")
                checked: Config.getInt("player", "remember_volume", 0) !== 0
                onToggled: Config.setInt("player", "remember_volume", checked ? 1 : 0)
            }
            Toggle {
                text: Look.t("musicsettings_continuous_shuffle")
                checked: Config.getBool("player", "endless_shuffle", false)
                onToggled: Config.setBool("player", "endless_shuffle", checked)
            }
            Toggle {
                text: Look.t("musicsettings_do_not_ignore_articles")
                checked: !Config.skipArticles
                onToggled: Config.skipArticles = !checked
            }

            Section { text: Look.t("power") }
            Toggle {
                text: Look.t("power_auto_power_off")
                checked: Config.autoOff
                onToggled: Config.autoOff = checked
            }
            ChoiceRow {
                visible: Config.autoOff
                choices: Config.autoOffChoices.map(c => ({ label: Look.t(c.label) }))
                current: Config.autoOffTime
                onPicked: (i) => Config.autoOffTime = i
            }
            Toggle {
                text: Look.t("power_standby_mem")
                checked: Config.standby
                onToggled: Config.standby = checked
            }
            ChoiceRow {
                visible: Config.standby
                choices: Config.standbyChoices.map(c => ({ label: Look.t(c.label) }))
                current: Config.standbyTime
                onPicked: (i) => Config.standbyTime = i
            }
            RowLayout {
                visible: Config.chargeLimitSupported
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                Label { text: Look.t("power_charge_limit"); font.pixelSize: 17; Layout.fillWidth: true }
                Label { text: (80 + charge.value * 5) + "%" }
            }
            Slider {
                id: charge
                visible: Config.chargeLimitSupported
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                from: 0; to: 4; stepSize: 1; snapMode: Slider.SnapAlways
                value: Config.chargeLimit
                onMoved: Config.chargeLimit = value
            }
            Toggle {
                text: Look.t("power_lock_keys_screen_off")
                checked: Config.keyLock
                onToggled: Config.keyLock = checked
            }

            Section { text: Look.t("system") }
            ChoiceRow {
                text: Look.t("language")
                choices: Config.languages
                current: Config.languages.findIndex(l => l.name === Config.language)
                onPicked: (i) => Config.setLanguage(Config.languages[i].name)
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                Label { text: Look.t("settings_volume_steps"); font.pixelSize: 17; Layout.fillWidth: true }
                SpinBox {
                    from: 1; to: 5
                    value: Config.volumeStep
                    onValueModified: Config.volumeStep = value
                }
            }
            Toggle {
                text: Look.t("devoptions_enable_screenshots")
                checked: Config.screenshots
                onToggled: Config.screenshots = checked
            }
        }
    }
}
