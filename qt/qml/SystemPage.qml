import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonix.Backend

// Settings > System.
Page {
    title: Look.t("system")
    background: null

    ColumnLayout {
        width: parent.width
        spacing: 2
        SettingsLink {
            text: Look.t("system_about")
            onClicked: window.open("SystemAboutPage.qml")
        }
    }
}
