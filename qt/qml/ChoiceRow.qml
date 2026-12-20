import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonix.Backend

// A setting with a few named values: the row shows the current one and opens
// a menu of all of them, made the first time it is opened.
//
// Plain items, not an ItemDelegate: see SettingsLink.qml.
Item {
    id: row
    property string text: ""
    property var choices: []     // [{ label: <text> }, ...]
    property int current: 0
    signal picked(int index)

    Layout.fillWidth: true
    implicitWidth: 200
    implicitHeight: Math.max(Look.menuRow, name.implicitHeight + 16)
    opacity: enabled ? 1 : 0.4

    Rectangle {
        anchors.fill: parent
        visible: tap.pressed
        color: Appearance.surfacePressed
    }
    MouseArea {
        id: tap
        anchors.fill: parent
        onClicked: {
            if (!row.menu)
                row.menu = menuMaker.createObject(row)
            row.menu.popup(row, row.width - row.menu.width, row.height)
        }
    }

    Text {
        id: name
        x: Look.pad
        width: Math.max(0, value.x - x - 12)
        anchors.verticalCenter: parent.verticalCenter
        visible: text !== ""
        text: row.text
        font.pixelSize: Look.menuFont
        color: Appearance.foreground
        wrapMode: Text.Wrap
    }
    Text {
        id: value
        anchors.right: glyph.left
        anchors.rightMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        text: row.choices.length > row.current && row.current >= 0 ? row.choices[row.current].label : ""
        color: Appearance.accent
        font.pixelSize: Look.menuValue
    }
    Image {
        id: glyph
        anchors.right: parent.right
        anchors.rightMargin: Look.pad - 4
        anchors.verticalCenter: parent.verticalCenter
        source: Look.tinted("chevron-down", Appearance.foreground)
        sourceSize: Qt.size(24, 24)
        opacity: 0.6
    }

    property Menu menu: null
    Component {
        id: menuMaker
        Menu {
            Repeater {
                model: row.choices
                delegate: MenuItem {
                    required property var modelData
                    required property int index
                    text: modelData.label
                    checkable: true
                    checked: index === row.current
                    onTriggered: row.picked(index)
                }
            }
        }
    }
}
