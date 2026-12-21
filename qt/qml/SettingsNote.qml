import QtQuick
import QtQuick.Layouts

// A sentence under a setting: when to use it, what it does.
Text {
    Layout.fillWidth: true
    Layout.leftMargin: Look.pad
    Layout.rightMargin: Look.pad
    Layout.bottomMargin: 6
    color: Look.dim
    font.pixelSize: 14
    wrapMode: Text.Wrap
}
