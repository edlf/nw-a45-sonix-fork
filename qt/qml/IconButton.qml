import QtQuick
import QtQuick.Controls.impl
import Sonix.Backend

// A round icon button of plain items: what a ToolButton looks like, at a
// fraction of its making (see SettingsLink.qml). Faded when disabled.
Item {
    id: button
    property string glyph: ""
    property color color: Appearance.foreground
    readonly property alias pressed: tap.pressed
    signal clicked()

    implicitWidth: 48
    implicitHeight: 48
    opacity: enabled ? 1 : 0.4

    Rectangle {
        anchors.centerIn: parent
        width: 40
        height: 40
        radius: 20
        visible: tap.pressed
        color: Appearance.surfacePressed
    }
    Image {
        anchors.centerIn: parent
        source: Look.tinted(button.glyph, button.color)
        sourceSize: Qt.size(24, 24)
    }
    MouseArea {
        id: tap
        anchors.fill: parent
        onClicked: button.clicked()
    }
}
