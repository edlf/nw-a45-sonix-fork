import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Developer options: ADB, the logs on the card, the database trace, the
// shutdown log, and the pages for the processes and the hardware's readings.
Page {
    title: Look.t("developer_options")
    background: null

    // ADB's switch follows what is really running while the page is up.
    Component.onCompleted: DevOptions.active = true
    Component.onDestruction: DevOptions.active = false

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            SettingsToggle {
                text: Look.t("devoptions_adb")
                checked: DevOptions.adb
                onToggled: DevOptions.adb = checked
            }
            // The path only while the log is being written: the first thing
            // anybody needs when asked to send it.
            SettingsToggle {
                text: Look.t("devoptions_log_to_microsd")
                subtitle: DevOptions.logPath
                checked: DevOptions.logToCard
                onToggled: DevOptions.logToCard = checked
            }
            // The scan names every file it reads, which pins a crash during a
            // scan to the file that caused it.
            SettingsToggle {
                text: Look.t("devoptions_database_log")
                checked: DevOptions.databaseLog
                onToggled: DevOptions.databaseLog = checked
            }
            SettingsNote { text: Look.t("devoptions_dbtrace_note") }
            SettingsToggle {
                text: Look.t("devoptions_bluetooth_log")
                subtitle: DevOptions.bluetoothLogPath
                checked: DevOptions.bluetoothLog
                onToggled: DevOptions.bluetoothLog = checked
            }
            SettingsNote { text: Look.t("devoptions_bluetooth_log_note") }
            SettingsToggle {
                text: Look.t("devoptions_shutdown_log")
                checked: DevOptions.shutdownLog
                onToggled: DevOptions.shutdownLog = checked
            }
            SettingsNote { text: Look.t("devoptions_shutdown_log_note") }

            SettingsLink {
                text: Look.t("processes")
                onClicked: window.open("ProcessesPage.qml")
            }
            SettingsLink {
                text: Look.t("debug")
                onClicked: window.open("DebugPage.qml")
            }
        }
    }
}
