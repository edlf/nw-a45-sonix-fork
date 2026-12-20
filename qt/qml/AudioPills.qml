import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One of a few named values, all in sight: a row of buttons, the chosen one
// lit. choices: [labels]; picked(index).
Flow {
    id: pills
    property var choices: []
    property int current: -1
    signal picked(int index)

    Layout.fillWidth: true
    Layout.leftMargin: Look.pad
    Layout.rightMargin: Look.pad
    Layout.topMargin: 4
    Layout.bottomMargin: 8
    spacing: 8

    Repeater {
        // Made when shown: a hidden row of pills (replay gain while it is
        // off) costs nothing.
        model: pills.visible ? pills.choices : []
        delegate: SolidButton {
            required property var modelData
            required property int index
            text: modelData
            highlighted: index === pills.current
            font.pixelSize: 15
            implicitHeight: 44
            onClicked: pills.picked(index)
        }
    }
}
