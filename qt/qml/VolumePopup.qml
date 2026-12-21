import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonix.Backend

// The volume, shown for a moment when a key moves it.
Popup {
    id: pop
    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: 70
    width: parent.width - 60
    modal: false
    closePolicy: Popup.NoAutoClose
    padding: 16
    background: Rectangle { color: Look.raised; radius: 16 }

    contentItem: RowLayout {
        spacing: 12
        Image { source: Look.tinted("volume-2", Appearance.foreground); sourceSize: Qt.size(24, 24) }
        ProgressBar {
            Layout.fillWidth: true
            from: 0; to: 100
            value: Status.volume
            palette.accent: Status.volume > Look.volumeWarn ? Look.warn : "#009688"
        }
        Label {
            text: Status.volume
            font.pixelSize: 20
            color: Status.volume > Look.volumeWarn ? Look.warn : Appearance.foreground
        }
    }

    function show() {
        open()
        timer.restart()
    }
    Timer { id: timer; interval: 1500; onTriggered: pop.close() }
}
