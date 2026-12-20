import QtQuick
import Sonix.Backend

// A switch as the controls' style draws one (style/SwitchIndicator.qml),
// for the rows that are not controls.
Rectangle {
    id: track
    property bool checked: false
    implicitWidth: 42
    implicitHeight: 24
    radius: 12
    color: checked ? Appearance.accent : Appearance.surface
    border.width: checked ? 0 : 1
    border.color: Look.dim
    Rectangle {
        width: 16; height: 16; radius: 8
        y: 4
        x: track.checked ? track.width - width - 4 : 4
        color: track.checked ? "white" : Look.dim
        Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
    }
}
