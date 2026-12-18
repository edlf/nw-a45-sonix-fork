import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Settings > Keyboard: the alphabets, then the shape of the keys. The letters
// matter more than whether they come ten to a row or three to a key.
Page {
    title: Look.t("settings_keyboard")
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
                text: Look.t("keyboard_layout")
                value: KeyboardLayouts.inUse.length > 0 ? KeyboardLayouts.inUse[0].name : ""
                onClicked: window.open("KeyboardLayoutPage.qml")
            }
            // Every keyboard in the player, from the next one opened.
            SettingsPills {
                text: Look.t("settings_keyboard_type")
                choices: ["QWERTY", "T9"]
                current: KeyboardLayouts.t9 ? 1 : 0
                onPicked: (i) => KeyboardLayouts.t9 = i === 1
            }
        }
    }
}
