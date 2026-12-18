import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A dim paragraph that explains the settings around it.
Label {
    Layout.fillWidth: true
    Layout.leftMargin: Look.pad
    Layout.rightMargin: Look.pad
    Layout.topMargin: 6
    Layout.bottomMargin: 6
    wrapMode: Text.Wrap
    color: Look.dim
    font.pixelSize: 14
    visible: text !== ""
}
