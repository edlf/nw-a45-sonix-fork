import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Developer options > Debug: what the charger, the DAC and the PMIC report,
// once a second while the page is in front and the screen lit. The names are
// signal and register names, not translated.
Page {
    id: page
    title: Look.t("debug")
    background: null

    // The page is in front when it is the StackView's current item.
    readonly property bool shown: StackView.status === StackView.Active
    Binding {
        target: DebugInfo
        property: "active"
        value: page.shown && App.rendering
    }
    Component.onDestruction: DebugInfo.active = false

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        Column {
            id: column
            width: parent.width
            // By count, so a refresh with the same rows only changes the text.
            Repeater {
                model: DebugInfo.rows.length
                delegate: Item {
                    required property int index
                    readonly property var row: DebugInfo.rows[index] || ({})
                    width: column.width
                    height: row.heading ? 48 : 40
                    Label {
                        visible: !!row.heading
                        anchors.left: parent.left
                        anchors.leftMargin: Look.pad
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 6
                        text: row.heading ? Look.t(row.heading) : ""
                        font.pixelSize: 14
                        font.bold: true
                        color: Material.accent
                    }
                    RowLayout {
                        visible: !row.heading
                        anchors.fill: parent
                        anchors.leftMargin: Look.pad
                        anchors.rightMargin: Look.pad
                        Label {
                            Layout.fillWidth: true
                            text: row.name || ""
                            font.pixelSize: 15
                            elide: Text.ElideRight
                        }
                        Label {
                            text: row.value || ""
                            color: Look.dim
                            font.pixelSize: 15
                        }
                    }
                }
            }
        }
    }
}
