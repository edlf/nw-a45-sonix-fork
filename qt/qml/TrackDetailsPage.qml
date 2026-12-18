import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Everything known about a file (trackmenu.c, "Details"): its tags, its
// format, its ReplayGain, its size and where it is. `path` empty: the track
// playing, as it is being played, with the gain applied to it now.
Page {
    id: page
    property string path
    title: Look.t("details")
    background: null

    property var rows: Tracks.details(path)

    ListView {
        anchors.fill: parent
        model: page.rows
        ScrollIndicator.vertical: ScrollIndicator {}
        delegate: ColumnLayout {
            required property var modelData
            width: ListView.view.width
            spacing: 2
            Label {
                Layout.fillWidth: true
                Layout.topMargin: 10
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                text: Look.t(modelData.name)
                color: Look.dim
                font.pixelSize: 14
            }
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                Layout.bottomMargin: 8
                text: modelData.value
                wrapMode: Text.WrapAnywhere
                font.pixelSize: 18
            }
        }
    }
}
