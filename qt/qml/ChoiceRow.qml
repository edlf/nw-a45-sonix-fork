import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// A setting with a few named values: the row shows the current one and opens
// a menu of all of them. (Material's ComboBox always draws through a layer.)
ItemDelegate {
    id: row
    property var choices: []     // [{ label: <text> }, ...]
    property int current: 0
    signal picked(int index)

    Layout.fillWidth: true
    font.pixelSize: Look.menuFont
    implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)

    contentItem: RowLayout {
        Label {
            Layout.fillWidth: true
            text: row.text
            font: row.font
            wrapMode: Text.Wrap
            visible: text !== ""
        }
        Label {
            Layout.fillWidth: row.text === ""
            text: row.choices.length > row.current && row.current >= 0 ? row.choices[row.current].label : ""
            color: Material.accent
            font.pixelSize: Look.menuValue
            horizontalAlignment: Text.AlignRight
        }
        Image { source: Look.icon("chevron-down"); sourceSize: Qt.size(24, 24); opacity: 0.6 }
    }

    onClicked: menu.popup(row, row.width - menu.width, row.height)

    Menu {
        id: menu
        Material.elevation: 0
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
