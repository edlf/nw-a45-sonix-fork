import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// Developer options > Processes: the RAM, and the processes by resident
// memory. Read on opening, and again from the corner button.
Page {
    title: Look.t("processes")
    background: null

    Component.onCompleted: Processes.refresh()

    ListView {
        id: list
        anchors.fill: parent
        model: Processes.list
        ScrollIndicator.vertical: ScrollIndicator {}
        header: ColumnLayout {
            width: list.width
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: 4
                Layout.topMargin: 10
                Label {
                    Layout.fillWidth: true
                    text: Processes.ram
                    font.pixelSize: 16
                    lineHeight: 1.2
                }
                ToolButton {
                    Layout.alignment: Qt.AlignTop
                    icon.source: Look.icon("refresh")
                    onClicked: Processes.refresh()
                }
            }
            Label {
                Layout.leftMargin: Look.pad
                Layout.topMargin: 8
                Layout.bottomMargin: 4
                text: Look.t("processes_running_processes")
                color: Look.dim
                font.pixelSize: 14
            }
        }
        delegate: Item {
            required property var modelData
            width: list.width
            height: 44
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Look.pad
                anchors.rightMargin: Look.pad
                Label {
                    Layout.fillWidth: true
                    text: modelData.name
                    font.pixelSize: 16
                    elide: Text.ElideRight
                }
                Label {
                    text: modelData.memory
                    color: Look.dim
                    font.pixelSize: 15
                }
            }
        }
    }
}
