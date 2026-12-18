import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Settings > Appearance: the theme, the accent, the tint made from it, the
// text size and the battery percentage. Each applies at once.
Page {
    title: Look.t("appearance")
    background: null

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            SettingsPills {
                text: Look.t("appearance_theme")
                choices: [Look.t("appearance_dark"), Look.t("appearance_light")]
                current: Appearance.dark ? 0 : 1
                onPicked: (i) => Appearance.dark = i === 0
            }

            // The accent: a row of coloured circles, the one in force ringed.
            Label {
                Layout.leftMargin: Look.pad
                Layout.topMargin: 10
                text: Look.t("appearance_accent_colour")
                font.pixelSize: 17
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                Layout.topMargin: 6
                Layout.bottomMargin: 8
                Repeater {
                    model: Appearance.accents
                    delegate: Item {
                        required property color modelData
                        required property int index
                        Layout.fillWidth: true
                        implicitHeight: 52
                        Rectangle {
                            anchors.centerIn: parent
                            width: 48; height: 48; radius: 24
                            color: "transparent"
                            border.width: 3
                            border.color: Material.foreground
                            visible: index === Appearance.accentIndex
                        }
                        Rectangle {
                            anchors.centerIn: parent
                            width: 38; height: 38; radius: 19
                            color: modelData
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Appearance.accentIndex = index
                        }
                    }
                }
            }

            // Straight under the accent, because it is what the tint is made of.
            SettingsToggle {
                text: Look.t("appearance_dynamic_tint")
                checked: Appearance.dynamicTint
                onToggled: Appearance.dynamicTint = checked
            }
            SettingsNote { text: Look.t("appearance_dynamic_tint_note") }

            SettingsPills {
                text: Look.t("appearance_text_size")
                choices: [Look.t("appearance_text_normal"), Look.t("appearance_text_large")]
                current: Appearance.largeText ? 1 : 0
                onPicked: (i) => Appearance.largeText = i === 1
            }

            // The bar draws the battery either way; this is the number beside it.
            SettingsToggle {
                text: Look.t("appearance_battery_percentage")
                checked: Appearance.batteryPercent
                onToggled: Appearance.batteryPercent = checked
            }
        }
    }
}
