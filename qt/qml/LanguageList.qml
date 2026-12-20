import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// The languages, as the Language page and the first start show them: a row
// each, the one in use ticked where a chevron would be.
ListView {
    id: list
    clip: true
    model: Config.languages
    ScrollIndicator.vertical: ScrollIndicator {}
    // Plain items, not an ItemDelegate: see SettingsLink.qml.
    delegate: Item {
        id: row
        required property var modelData
        width: list.width
        height: Look.rowHeight
        Rectangle {
            anchors.fill: parent
            visible: tap.pressed
            color: Appearance.surfacePressed
        }
        MouseArea {
            id: tap
            anchors.fill: parent
            onClicked: Config.setLanguage(row.modelData.name)
        }
        Text {
            x: Look.pad
            width: parent.width - 2 * Look.pad - 30
            anchors.verticalCenter: parent.verticalCenter
            text: row.modelData.label
            font.pixelSize: Look.menuFont
            color: Appearance.foreground
            elide: Text.ElideRight
        }
        Loader {
            active: row.modelData.name === Config.language
            anchors.right: parent.right
            anchors.rightMargin: Look.pad
            anchors.verticalCenter: parent.verticalCenter
            sourceComponent: Image {
                source: Look.tinted("check", "#2ec27e")
                sourceSize: Qt.size(22, 22)
            }
        }
    }
}
