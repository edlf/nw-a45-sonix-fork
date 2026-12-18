import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Now Playing: the cover, the track, where it is, and the transport.
Page {
    id: page
    title: Look.t("musicsettings_now_playing")
    readonly property bool isNowPlaying: true
    background: null

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Look.pad
        spacing: 10

        Image {
            id: cover
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Math.min(page.width - 2 * Look.pad, page.height * 0.5)
            Layout.preferredHeight: Layout.preferredWidth
            source: Player.artSource
            sourceSize: Qt.size(480, 480)
            asynchronous: true
            fillMode: Image.PreserveAspectCrop
            Rectangle {
                anchors.fill: parent
                visible: cover.status !== Image.Ready || cover.implicitWidth <= 1
                color: "#26262e"
                radius: 8
                Image {
                    anchors.centerIn: parent
                    source: Look.icon("music-note")
                    sourceSize: Qt.size(96, 96)
                    opacity: 0.35
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: Player.title
            font.pixelSize: 22
            font.bold: true
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
        }
        Label {
            Layout.fillWidth: true
            text: Player.artist
            font.pixelSize: 17
            color: Look.dim
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
        }

        Slider {
            id: seek
            Layout.fillWidth: true
            from: 0
            to: Math.max(1, Player.duration)
            // Follows the track unless a finger holds it.
            value: pressed ? value : Player.position
            onMoved: {}
            onPressedChanged: if (!pressed) Player.seek(value)
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: -12
            Label { text: Look.time(seek.pressed ? seek.value : Player.position); color: Look.dim; font.pixelSize: 13 }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: Player.format
                color: Look.dim
                font.pixelSize: 13
            }
            Label { text: "-" + Look.time(Player.duration - (seek.pressed ? seek.value : Player.position)); color: Look.dim; font.pixelSize: 13 }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 8
            ToolButton {
                icon.source: Look.icon(["repeat-off", "repeat", "repeat-1", "shuffle", "shuffle-repeat"][Player.mode] || "repeat-off")
                icon.color: Player.mode === 0 ? Look.dim : Material.accent
                onClicked: Player.cycleMode()
            }
            RoundButton {
                icon.source: Look.icon("skip-back")
                icon.width: 30; icon.height: 30
                flat: true
                onClicked: Player.previous()
            }
            RoundButton {
                id: play
                implicitWidth: 76; implicitHeight: 76
                icon.source: Look.icon(Player.playing ? "pause" : "play")
                icon.width: 36; icon.height: 36
                icon.color: "black"
                // A plain disc: Material's raised round button draws a shadow
                // through a layer.
                background: Rectangle {
                    radius: width / 2
                    color: play.down ? Qt.darker(play.Material.accentColor, 1.2) : play.Material.accentColor
                }
                onClicked: Player.playPause()
            }
            RoundButton {
                icon.source: Look.icon("skip-forward")
                icon.width: 30; icon.height: 30
                flat: true
                onClicked: Player.next()
            }
            ToolButton {
                icon.source: Look.icon(Player.favourite ? "star-filled" : "star")
                icon.color: Player.favourite ? Material.accent : Look.dim
                onClicked: Player.toggleFavourite()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Image { source: Look.icon("volume-1"); sourceSize: Qt.size(20, 20); opacity: 0.7 }
            Slider {
                Layout.fillWidth: true
                from: 0; to: 100; stepSize: 1
                value: Status.volume
                onMoved: Status.setVolume(value)
            }
            Label {
                text: Status.volume
                color: Status.volume > Look.volumeWarn ? Look.warn : Material.foreground
            }
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            visible: Player.queueCount > 1
            text: (Player.queueIndex + 1) + " / " + Player.queueCount
            color: Look.dim
            font.pixelSize: 13
        }
        Item { Layout.fillHeight: true }
    }
}
