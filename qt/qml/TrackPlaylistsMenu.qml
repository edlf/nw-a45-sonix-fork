import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import Sonix.Backend

// Which playlist to take a track out of, when several hold it (search.c).
Menu {
    id: menu
    property var names: []
    property string path

    Material.elevation: 0
    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: (parent.height - height) / 2
    modal: true
    Overlay.modal: Rectangle { color: "#60000000" }

    Repeater {
        model: menu.names
        delegate: MenuItem {
            required property string modelData
            text: modelData
            onTriggered: Library.toast(Playlists.removeTrack(modelData, menu.path)
                                       ? "medialist_track_removed" : "medialist_remove_failed")
        }
    }
}
