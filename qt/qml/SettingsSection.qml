import QtQuick
import Sonix.Backend
import QtQuick.Layouts

// A group's heading on a settings page.
Text {
    Layout.fillWidth: true
    Layout.topMargin: 18
    Layout.leftMargin: Look.pad
    Layout.rightMargin: Look.pad
    font.pixelSize: Look.headingFont
    font.bold: true
    color: Appearance.accent
}
