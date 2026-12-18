import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// A Material button with a plain background. Material's own raised button
// draws through a layer and a shader for its shadow: an extra render pass for
// every button on screen, which the Mali-450's single pixel processor pays for
// on every frame.
Button {
    id: control
    Material.elevation: 0
    background: Rectangle {
        implicitWidth: 64
        implicitHeight: 48
        radius: 12
        color: control.highlighted ? control.Material.accentColor
             : control.down ? "#34343e" : "#24242c"
        opacity: control.enabled ? 1 : 0.5
    }
}
