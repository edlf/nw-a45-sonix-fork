import QtQuick

// The switch: a small square-cornered track and knob, the accent when on.
Rectangle {
    id: track
    property Item control
    implicitWidth: 42
    implicitHeight: 24
    radius: 3
    color: control.checked ? control.palette.accent : control.palette.button
    border.width: control.checked ? 0 : 1
    border.color: control.palette.placeholderText
    opacity: control.enabled ? 1 : 0.4
    Rectangle {
        width: 16
        height: 16
        radius: 2
        y: 4
        x: track.control.checked ? track.width - width - 4 : 4
        color: track.control.checked ? track.control.palette.highlightedText : track.control.palette.placeholderText
        Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
    }
}
