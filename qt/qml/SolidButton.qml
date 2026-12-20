import QtQuick
import Sonix.Backend
import QtQuick.Controls

// A button on a square slab of the surface (the style's own is rounded).
Button {
    id: control
    background: Rectangle {
        implicitWidth: 64
        implicitHeight: 48
        radius: 0
        color: control.highlighted ? Appearance.accent
             : control.down ? "#34343e" : "#24242c"
        opacity: control.enabled ? 1 : 0.5
    }
}
