import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// What is playing, at the foot of every page; tap it for Now Playing.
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
            Image {
                anchors.centerIn: parent
                source: Look.icon("music-note")
                sourceSize: Qt.size(22, 22)
                opacity: 0.5
            }
            Image {
                anchors.fill: parent
                source: Player.artSource
                sourceSize: Qt.size(96, 96)
                asynchronous: true
                fillMode: Image.PreserveAspectCrop
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label { Layout.fillWidth: true; text: Player.title; elide: Text.ElideRight; font.pixelSize: 16 }
            Label { Layout.fillWidth: true; text: Player.artist; elide: Text.ElideRight; font.pixelSize: 13; color: Look.dim }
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
