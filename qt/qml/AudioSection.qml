import QtQuick
import Sonix.Backend
import QtQuick.Layouts

// A heading between groups of settings.
Text {
    Layout.fillWidth: true
    Layout.topMargin: 18
    Layout.leftMargin: Look.pad
    font.pixelSize: Look.headingFont
    font.bold: true
    color: Appearance.accent
}
