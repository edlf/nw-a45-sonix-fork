import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts

// A row that opens a page (or does something) of its own: an optional glyph,
// the name, an optional value, and the chevron. `info`: a line of information
// that is not a door (no chevron).
ItemDelegate {
    id: row
    property string value: ""
    property string glyph: ""
    property bool info: false

    Layout.fillWidth: true
    font.pixelSize: Look.menuFont
    implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)

    contentItem: RowLayout {
        spacing: 12
        IconImage {
            visible: row.glyph !== ""
            source: row.glyph !== "" ? Look.icon(row.glyph) : ""
            sourceSize: Qt.size(Look.menuGlyph, Look.menuGlyph)
            color: row.Material.foreground
        }
        Label {
            Layout.fillWidth: true
            text: row.text
            font: row.font
            elide: Text.ElideRight
        }
        Label {
            visible: row.value !== ""
            Layout.maximumWidth: row.width * 0.55
            text: row.value
            color: row.info ? Look.dim : Material.accent
            font.pixelSize: Look.menuValue
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignRight
        }
        IconImage {
            visible: !row.info
            source: Look.icon("chevron-right")
            sourceSize: Qt.size(24, 24)
            color: Look.dim
        }
    }
}
