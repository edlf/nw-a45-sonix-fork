import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A setting that is on or off.
SwitchDelegate {
    Layout.fillWidth: true
    font.pixelSize: Look.menuFont
    implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
}
