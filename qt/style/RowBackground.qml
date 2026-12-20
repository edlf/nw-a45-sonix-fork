import QtQuick

// The ground of a list row: the pressed (or current) tint and the hairline
// under the row.
Rectangle {
    id: bg
    property Item control
    property bool lit: false
    property bool divider: true
    implicitHeight: 48
    color: lit ? control.palette.mid : "transparent"
    Rectangle {
        visible: bg.divider
        x: bg.control.leftPadding
        width: parent.width - bg.control.leftPadding - bg.control.rightPadding
        height: 1
        anchors.bottom: parent.bottom
        color: bg.control.palette.alternateBase
    }
}
