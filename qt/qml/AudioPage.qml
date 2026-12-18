import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The shape of the audio pages: a column of settings that scrolls, and a row
// of round buttons over its top right (reset, presets...) when the page has
// any.
Page {
    id: page
    background: null
    default property alias content: column.data
    property alias actions: actionRow.data
    property alias flickable: flick

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        boundsBehavior: Flickable.StopAtBounds
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            RowLayout {
                id: actionRow
                Layout.alignment: Qt.AlignRight
                Layout.rightMargin: 6
                visible: children.length > 0
                spacing: 0
            }
        }
    }
}
