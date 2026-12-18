import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// The battery: a cell filled to the level, red when low; while charging the
// bolt over it says what is happening and the number how far along. The
// number is Appearance > Battery percentage's.
RowLayout {
    spacing: 4
    Label {
        visible: Appearance.batteryPercent && Status.battery >= 0
        text: Status.battery + "%"
        font.pixelSize: 15
    }
    Item {
        implicitWidth: 26
        implicitHeight: 13
        opacity: Status.battery >= 0 ? 1 : 0.5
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
        // The cable is in: a bolt while charging, a plug while it is held
        // (full, or at the charge limit).
        IconImage {
            visible: Status.charge > 0
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: -1
            source: Look.icon(Status.charge === 2 ? "zap" : "zap-off")
            sourceSize: Qt.size(12, 12)
            color: Status.charge === 2 ? "white" : Material.foreground
        }
    }
}
