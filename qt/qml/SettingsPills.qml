import QtQuick
import Sonix.Backend
import QtQuick.Controls
import QtQuick.Layouts

// A choice between a few named values, all in sight: the name above, a row of
// buttons under it, the chosen one lit. choices: [labels]; picked(index).
ColumnLayout {
    id: pills
    property string text: ""
    property var choices: []
    property int current: -1
    signal picked(int index)

    Layout.fillWidth: true
    Layout.leftMargin: Look.pad
    Layout.rightMargin: Look.pad
    Layout.topMargin: 8
    Layout.bottomMargin: 8
    spacing: 8

    Text {
        visible: pills.text !== ""
        text: pills.text
        font.pixelSize: 17
        color: Appearance.foreground
    }
    Flow {
        Layout.fillWidth: true
        spacing: 8
        Repeater {
            model: pills.choices
            delegate: Pill {
                required property var modelData
                required property int index
                text: modelData
                highlighted: index === pills.current
                fontSize: 16
                sidePadding: 22
                onClicked: pills.picked(index)
            }
        }
    }
}
