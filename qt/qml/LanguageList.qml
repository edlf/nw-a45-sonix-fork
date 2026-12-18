import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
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
    delegate: ItemDelegate {
        required property var modelData
        width: list.width
        height: Look.rowHeight
        font.pixelSize: Look.menuFont
        text: modelData.label
        contentItem: RowLayout {
            Label {
                Layout.fillWidth: true
                text: modelData.label
                font.pixelSize: Look.menuFont
                elide: Text.ElideRight
            }
            IconImage {
                visible: modelData.name === Config.language
                source: Look.icon("check")
                sourceSize: Qt.size(22, 22)
                color: "#2ec27e"
            }
        }
        onClicked: Config.setLanguage(modelData.name)
    }
}
