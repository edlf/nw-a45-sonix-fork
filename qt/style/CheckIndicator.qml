import QtQuick
import QtQuick.Controls.impl

// A tick in the accent; nothing when off (a list of choices).
Item {
    id: box
    property Item control
    property bool round: false
    implicitWidth: 24
    implicitHeight: 24
    opacity: control.enabled ? 1 : 0.4
    Rectangle {
        anchors.fill: parent
        visible: box.round
        radius: width / 2
        color: "transparent"
        border.width: 2
        border.color: box.control.checked ? box.control.palette.accent : box.control.palette.placeholderText
        Rectangle {
            anchors.centerIn: parent
            width: 12; height: 12; radius: 6
            visible: box.control.checked
            color: box.control.palette.accent
        }
    }
    ColorImage {
        anchors.centerIn: parent
        visible: !box.round && box.control.checked
        source: "qrc:/icons/check.svg"
        sourceSize: Qt.size(24, 24)
        color: box.control.palette.accent
    }
}
