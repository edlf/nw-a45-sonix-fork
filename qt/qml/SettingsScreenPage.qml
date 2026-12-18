import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// Settings > Screen: the panel's brightness, and how long it waits before it
// goes dark.
Page {
    title: Look.t("settings_screen")
    background: null

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            Label {
                Layout.leftMargin: Look.pad
                Layout.topMargin: 14
                visible: Config.maxBrightness > 0
                text: Look.t("brightness")
                font.pixelSize: 17
            }
            // Live while the finger moves; kept when it lifts.
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                visible: Config.maxBrightness > 0
                IconImage {
                    source: Look.icon("sun")
                    sourceSize: Qt.size(22, 22)
                    color: Material.foreground
                }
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

            // Straight under the brightness: both are about the panel.
            SettingsSlider {
                text: Look.t("power_screen_off")
                labels: Config.screenOffChoices.map(c => Look.t(c.label))
                current: Config.screenOff
                onPicked: (i) => Config.screenOff = i
            }
        }
    }
}
