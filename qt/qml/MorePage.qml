import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// More: the USB DAC and the file manager.
Page {
    id: page
    title: Look.t("more")
    background: null

    GridLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Look.pad
        columns: 2
        uniformCellWidths: true
        rowSpacing: 12
        columnSpacing: 12

        Repeater {
            model: [
                { key: "dac", icon: "usb-audio-out", page: "DacPage.qml" },
                { key: "file_explorer", icon: "folder", page: "FilesPage.qml" },
            ]
            delegate: SolidButton {
                required property var modelData
                Layout.fillWidth: true
                Layout.preferredHeight: 150
                display: AbstractButton.TextUnderIcon
                icon.source: Look.icon(modelData.icon)
                icon.width: 40
                icon.height: 40
                text: Look.t(modelData.key)
                font.pixelSize: 18
                font.capitalization: Font.MixedCase
                onClicked: window.open(modelData.page, {})
            }
        }
    }
}
