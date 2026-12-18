import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts

// A row that opens a page of its own. Its chevron is lit while what lies
// behind it is on; `value` is shown before it.
ItemDelegate {
    id: row
    property bool active: false
    property string value: ""

    Layout.fillWidth: true
    font.pixelSize: Look.menuFont
    implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)

    contentItem: RowLayout {
        spacing: 8
        Label {
            Layout.fillWidth: true
            text: row.text
            font: row.font
            elide: Text.ElideRight
        }
        Label {
            visible: row.value !== ""
            text: row.value
            color: Material.accent
            font.pixelSize: Look.menuValue
        }
        IconImage {
            source: Look.icon("chevron-right")
            sourceSize: Qt.size(20, 20)
            color: row.active ? row.Material.accent : Look.dim
        }
    }
}
