import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// The time zones, over the Date and time page (which may itself be the first
// start's panel). Opens on the chosen entry: scrolling from Baker Island to
// find one's own is a test of patience.
Popup {
    id: popup
    parent: Overlay.overlay
    x: 0
    y: 0
    width: parent ? parent.width : 480
    height: parent ? parent.height : 800
    modal: true
    padding: 0
    Material.elevation: 0
    background: Rectangle { color: Appearance.background }

    onOpened: if (ClockSettings.zoneIndex >= 0) list.positionViewAtIndex(ClockSettings.zoneIndex, ListView.Center)

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            ToolButton {
                icon.source: Look.icon("chevron-left")
                onClicked: popup.close()
            }
            Label {
                Layout.fillWidth: true
                text: Look.t("timeset_time_zone")
                font.pixelSize: 20
                font.bold: true
                elide: Text.ElideRight
            }
        }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: ClockSettings.zones
            ScrollIndicator.vertical: ScrollIndicator {}
            delegate: ItemDelegate {
                required property var modelData
                required property int index
                width: list.width
                height: Look.rowHeight
                contentItem: RowLayout {
                    spacing: 12
                    Label {
                        text: modelData.offset
                        font.pixelSize: Look.menuValue
                        font.family: "monospace"
                        color: Look.dim
                    }
                    Label {
                        Layout.fillWidth: true
                        text: Look.t(modelData.places)
                        font.pixelSize: Look.menuFont
                        elide: Text.ElideRight
                    }
                    IconImage {
                        visible: index === ClockSettings.zoneIndex
                        source: Look.icon("check")
                        sourceSize: Qt.size(22, 22)
                        color: "#2ec27e"
                    }
                }
                onClicked: {
                    ClockSettings.setZone(index)
                    popup.close()
                }
            }
        }
    }
}
