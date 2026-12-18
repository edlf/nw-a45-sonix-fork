import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// A group's heading on a settings page.
Label {
    Layout.fillWidth: true
    Layout.topMargin: 18
    Layout.leftMargin: Look.pad
    Layout.rightMargin: Look.pad
    font.pixelSize: 14
    font.bold: true
    color: Material.accent
}
