import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonix.Backend

// A row of pills, each on or off (or one of several): what the LVGL settings
// pages put under a switch. choices: [{label, on}]; picked(index).
Flow {
    id: flow
    property var choices: []
    signal picked(int index)

    Layout.fillWidth: true
    Layout.leftMargin: 16
    Layout.rightMargin: 16
    Layout.bottomMargin: 6
    spacing: 8

    Repeater {
        // Made when shown: under a switch that is off they cost nothing.
        model: flow.visible ? flow.choices : []
        // Plain items, not a Button: see Pill.qml.
        delegate: Item {
            id: pill
            required property var modelData
            required property int index
            implicitWidth: label.implicitWidth + 32
            implicitHeight: 40
            Rectangle {
                anchors.fill: parent
                radius: 20
                color: pill.modelData.on ? Appearance.accent : tap.pressed ? Appearance.surfacePressed : Appearance.surface
            }
            Text {
                id: label
                anchors.centerIn: parent
                text: pill.modelData.label
                font.pixelSize: 15
                color: pill.modelData.on ? "white" : Appearance.foreground
            }
            MouseArea {
                id: tap
                anchors.fill: parent
                onClicked: flow.picked(pill.index)
            }
        }
    }
}
