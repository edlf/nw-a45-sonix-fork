import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Settings: in groups, like Music -- how it looks, how it is driven, the
// device. Every row opens a page of its own.
Page {
    id: page
    title: Look.t("settings")
    background: null

    // "Language" in the language now in use, then the English word: somebody
    // who has just set a language they cannot read must find the way back.
    readonly property string languageTitle: Look.t("language") === "Language"
            ? "Language" : Look.t("language") + "/Language"

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            SettingsSection { text: Look.t("settings_section_personal") }
            SettingsLink {
                text: Look.t("appearance")
                onClicked: window.open("AppearancePage.qml")
            }
            SettingsLink {
                text: Look.t("settings_screen")
                onClicked: window.open("SettingsScreenPage.qml")
            }
            SettingsLink {
                text: page.languageTitle
                onClicked: window.open("LanguagePage.qml")
            }

            SettingsSection { text: Look.t("settings_section_controls") }
            SettingsLink {
                text: Look.t("settings_keys")
                onClicked: window.open("SettingsKeysPage.qml")
            }
            SettingsLink {
                text: Look.t("control_centre")
                onClicked: window.open("QuickPanelSettingsPage.qml")
            }
            SettingsLink {
                text: Look.t("settings_keyboard")
                onClicked: window.open("SettingsKeyboardPage.qml")
            }

            SettingsSection { text: Look.t("settings_section_device") }
            SettingsLink {
                text: Look.t("date_and_time")
                onClicked: window.open("TimePage.qml")
            }
            SettingsLink {
                text: Look.t("power")
                onClicked: window.open("PowerSettingsPage.qml")
            }
            SettingsLink {
                text: Look.t("system")
                onClicked: window.open("SystemPage.qml")
            }
            // Hidden until the build number in System > About is tapped five
            // times.
            SettingsLink {
                visible: SystemInfo.devOptionsUnlocked
                text: Look.t("developer_options")
                onClicked: window.open("DevOptionsPage.qml")
            }
        }
    }
}
