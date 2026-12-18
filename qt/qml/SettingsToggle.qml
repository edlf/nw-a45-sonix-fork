import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// A setting that is on or off, with an optional line under its name.
SwitchDelegate {
    id: row
    property string subtitle: ""

    Layout.fillWidth: true
    font.pixelSize: Look.menuFont
    implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)

    contentItem: ColumnLayout {
        spacing: 2
        Label {
            Layout.fillWidth: true
            Layout.rightMargin: row.indicator.width + row.spacing
            text: row.text
            font: row.font
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            Layout.rightMargin: row.indicator.width + row.spacing
            visible: row.subtitle !== ""
            text: row.subtitle
            color: Look.dim
            font.pixelSize: Look.menuSub
            wrapMode: Text.WrapAnywhere
        }
    }
}
