import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts

// A preset of the user's on the card: tapped, it is loaded; its menu deletes
// it (after asking).
ItemDelegate {
    id: row
    property string name
    signal deleteAsked()

    Layout.fillWidth: true
    implicitHeight: Look.rowHeight
    font.pixelSize: 17

    contentItem: RowLayout {
        spacing: 14
        IconImage { source: Look.icon("equalizer"); sourceSize: Qt.size(22, 22); color: row.Material.foreground }
        Label {
            Layout.fillWidth: true
            text: row.name
            font: row.font
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
        ToolButton {
            icon.source: Look.icon("ellipsis-vertical")
            onClicked: menu.popup()
            Menu {
                id: menu
                Material.elevation: 0
                MenuItem { text: Look.t("delete"); onTriggered: row.deleteAsked() }
            }
        }
    }
}
