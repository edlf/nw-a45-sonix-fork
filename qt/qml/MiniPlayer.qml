import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// What is playing, at the foot of every page: tap it, or draw it to the left,
// for Now Playing (the LVGL player was a sheet pulled in from the right).
ToolBar {
    id: bar
    signal open()
    height: 64

    ProgressBar {
        anchors.top: parent.top
        width: parent.width
        height: 2
        from: 0
        to: Math.max(1, Player.duration)
        value: Player.position
    }

    MouseArea {
        anchors.fill: parent
        onClicked: bar.open()
    }
    DragHandler {
        target: null
        yAxis.enabled: false
        onActiveChanged: if (!active && activeTranslation.x < -bar.width / 4) bar.open()
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 4
        spacing: 10
        Rectangle {
            Layout.preferredWidth: 48
            Layout.preferredHeight: 48
            color: "#26262e"
            radius: 4
            IconImage {
                anchors.centerIn: parent
                visible: !art.visible
                source: Look.icon("music-note")
                color: Look.dim
                sourceSize: Qt.size(22, 22)
            }
            // The picture Now Playing shows, so the two change together and
            // the next track of the same record does not blink.
            Image {
                id: art
                anchors.fill: parent
                visible: CoverArt.hasCover && status === Image.Ready
                source: CoverArt.source
                sourceSize: Qt.size(96, 96)
                asynchronous: true
                fillMode: Image.PreserveAspectCrop
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label { Layout.fillWidth: true; text: Player.title; elide: Text.ElideRight; font.pixelSize: 16 }
            Label {
                Layout.fillWidth: true
                visible: text !== ""
                text: Player.artist
                elide: Text.ElideRight
                font.pixelSize: 13
                color: Look.dim
            }
        }
        ToolButton {
            icon.source: Look.icon(Player.playing ? "pause" : "play")
            onClicked: Player.playPause()
        }
        ToolButton {
            icon.source: Look.icon("skip-forward")
            onClicked: Player.next()
        }
    }
}
