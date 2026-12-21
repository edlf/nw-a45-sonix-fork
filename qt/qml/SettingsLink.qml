import QtQuick
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// A row that opens a page (or does something) of its own: an optional glyph,
// the name, an optional value, and the chevron. `info`: a line of information
// that is not a door (no chevron).
//
// Plain items, not an ItemDelegate: a settings page is a column of these, and
// a control costs several times a row of items to make (9 ms against 2.5).
Item {
    id: row
    property string text: ""
    property string value: ""
    property string glyph: ""
    property bool info: false
    property bool hairline: true
    property color chevronColor: Look.dim
    readonly property bool down: tap.pressed
    signal clicked()

    Layout.fillWidth: true
    implicitWidth: 200
    implicitHeight: Math.max(Look.menuRow, name.implicitHeight + 16)
    opacity: enabled ? 1 : 0.4

    Rectangle {
        anchors.fill: parent
        visible: row.down
        color: Appearance.surfacePressed
    }
    Rectangle {
        x: Look.pad
        width: parent.width - 2 * Look.pad
        height: 1
        visible: row.hairline
        anchors.bottom: parent.bottom
        color: Qt.alpha(Appearance.foreground, 0.08)
    }
    MouseArea {
        id: tap
        anchors.fill: parent
        onClicked: row.clicked()
    }

    Loader {
        id: icon
        active: row.glyph !== ""
        visible: active
        x: Look.pad
        anchors.verticalCenter: parent.verticalCenter
        sourceComponent: Image {
            source: Look.tinted(row.glyph, Appearance.foreground)
            sourceSize: Qt.size(Look.menuGlyph, Look.menuGlyph)
        }
    }
    Text {
        id: name
        anchors.left: icon.active ? icon.right : parent.left
        anchors.leftMargin: icon.active ? 12 : Look.pad
        anchors.right: valueText.active ? valueText.left : chevron.left
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        text: row.text
        font.pixelSize: Look.menuFont
        color: Appearance.foreground
        elide: Text.ElideRight
    }
    Loader {
        id: valueText
        active: row.value !== ""
        anchors.right: row.info ? parent.right : chevron.left
        anchors.rightMargin: row.info ? Look.pad : 8
        anchors.verticalCenter: parent.verticalCenter
        sourceComponent: Text {
            width: Math.min(implicitWidth, row.width * 0.55)
            text: row.value
            color: row.info ? Look.dim : Appearance.accent
            font.pixelSize: Look.menuValue
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignRight
        }
    }
    Chevron {
        id: chevron
        color: row.chevronColor
        visible: !row.info
        width: row.info ? 0 : implicitWidth
        anchors.right: parent.right
        anchors.rightMargin: Look.pad
        anchors.verticalCenter: parent.verticalCenter
    }
}
