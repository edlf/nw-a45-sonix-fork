import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// A heading between groups of settings.
Label {
    Layout.fillWidth: true
    Layout.topMargin: 18
    Layout.leftMargin: Look.pad
    font.pixelSize: 14
    font.bold: true
    color: Material.accent
}
