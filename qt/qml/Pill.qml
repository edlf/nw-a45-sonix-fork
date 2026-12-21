import QtQuick
import Sonix.Backend

// One of a row of choices (AudioPills, SettingsPills): a square slab with its
// name, lit when chosen. Plain items rather than a SolidButton, a control
// that costs several times as much to make (see SettingsLink.qml).
Item {
    id: pill
    property string text: ""
    property bool highlighted: false
    property int fontSize: 16
    property int sidePadding: 16
    readonly property bool down: tap.pressed
    signal clicked()

    implicitWidth: Math.max(64, label.implicitWidth + 2 * sidePadding)
    implicitHeight: 48
    opacity: enabled ? 1 : 0.5

    Rectangle {
        anchors.fill: parent
        color: pill.highlighted ? (pill.down ? Qt.darker(Appearance.accent, 1.2) : Appearance.accent)
             : pill.down ? Appearance.surfacePressed : Appearance.surface
    }
    Text {
        id: label
        anchors.centerIn: parent
        text: pill.text
        font.pixelSize: pill.fontSize
        color: pill.highlighted ? "white" : Appearance.foreground
    }
    MouseArea {
        id: tap
        anchors.fill: parent
        onClicked: pill.clicked()
    }
}
