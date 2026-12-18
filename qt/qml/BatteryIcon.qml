import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The battery: a cell filled to the level, green while charging.
RowLayout {
    spacing: 4
    Label {
        text: Status.battery >= 0 ? Status.battery + "%" : ""
        font.pixelSize: 15
    }
    Item {
        implicitWidth: 26
        implicitHeight: 13
        Rectangle {
            anchors.fill: parent
            anchors.rightMargin: 2
            radius: 3
            color: "transparent"
            border.color: Material.foreground
            border.width: 1.5
            Rectangle {
                x: 2.5; y: 2.5
                height: parent.height - 5
                width: Math.max(0, (parent.width - 5) * Math.max(0, Status.battery) / 100)
                radius: 1.5
                color: Status.charge === 2 ? "#4cd964" : Status.battery >= 0 && Status.battery <= 15 ? Look.warn : Material.foreground
            }
        }
        Rectangle {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: 2; height: 5
            color: Material.foreground
        }
    }
}
