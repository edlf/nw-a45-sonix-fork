import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import Sonix.Backend

// The menu of a track: window.openTrackMenu(props).
//
// props:
//   path        the track's file. Empty: the track playing, and the menu is
//               the player's own (trackmenu.c): the queue, add to playlist,
//               show album, details, settings.
//   name        its title, as listed (for the favourites).
//   artist      its artist, as listed.
//   playlist    the playlist the menu was opened in: offers to take the
//               track out of it instead of to file it in another.
//   album       the album value of the list it was opened in: "Show album"
//               is not offered for the page already on screen.
//   findPlaylists  look up which playlists hold the track and offer to take
//               it out of one of them (the search's menu).
//
// From a list (medialist.c): favourite, add to queue, add to / remove from
// playlist, show album, details.
Menu {
    id: menu
    property string path
    property string name
    property string artist
    property string playlist
    property string album
    property bool findPlaylists: false

    Material.elevation: 0
    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: (parent.height - height) / 2
    width: Math.min(parent.width - 60, 360)
    modal: true
    Overlay.modal: Rectangle { color: "#60000000" }

    readonly property bool fromPlayer: path === ""
    readonly property string file: fromPlayer ? Tracks.playingPath() : path
    readonly property bool favourite: Tracks.isFavourite(file)
    readonly property string albumValue: Tracks.albumOf(file)
    readonly property var holding: findPlaylists && !fromPlayer ? Tracks.playlistsHolding(file) : []

    LibraryNav { id: nav }

    function showAlbum() {
        if (albumValue === "") {
            Library.toast("trackmenu_no_album")
            return
        }
        nav.openAlbum(albumValue)
    }

    function removeFrom(name) {
        Library.toast(Playlists.removeTrack(name, file) ? "medialist_track_removed" : "medialist_remove_failed")
    }

    MenuEntry {
        visible: menu.fromPlayer
        height: visible ? implicitHeight : 0
        text: Look.t("trackmenu_queue")
        onTriggered: window.open("QueuePage.qml", {})
    }
    MenuEntry {
        visible: !menu.fromPlayer
        height: visible ? implicitHeight : 0
        text: Look.t(menu.favourite ? "remove_from_favourites" : "medialist_add_to_favourites")
        // No notice: the change itself is the feedback.
        onTriggered: Tracks.toggleFavourite(menu.file, menu.name, menu.artist)
    }
    MenuEntry {
        visible: !menu.fromPlayer
        height: visible ? implicitHeight : 0
        text: Look.t("add_to_queue")
        onTriggered: nav.enqueue([menu.file])
    }
    // Inside a playlist the useful action is the opposite one.
    MenuEntry {
        visible: menu.playlist !== ""
        height: visible ? implicitHeight : 0
        text: Look.t("medialist_remove_from_playlist")
        onTriggered: menu.removeFrom(menu.playlist)
    }
    MenuEntry {
        visible: menu.playlist === "" && menu.file !== ""
        height: visible ? implicitHeight : 0
        text: Look.t("add_to_playlist")
        onTriggered: nav.addToPlaylist([menu.file])
    }
    // One playlist holds it: it leaves that one; several: a second menu
    // names them.
    MenuEntry {
        visible: menu.holding.length > 0
        height: visible ? implicitHeight : 0
        text: Look.t("medialist_remove_from_playlist")
        onTriggered: {
            if (menu.holding.length === 1)
                menu.removeFrom(menu.holding[0])
            else
                window.popup("TrackPlaylistsMenu.qml", { names: menu.holding, path: menu.file })
        }
    }
    // Not when this list already is that album.
    MenuEntry {
        visible: menu.file !== "" && (menu.fromPlayer || (menu.albumValue !== "" && menu.albumValue !== menu.album))
        height: visible ? implicitHeight : 0
        text: Look.t("show_album")
        onTriggered: menu.showAlbum()
    }
    MenuEntry {
        text: Look.t("details")
        onTriggered: window.open("TrackDetailsPage.qml", { path: menu.path })
    }
    MenuEntry {
        visible: menu.fromPlayer
        height: visible ? implicitHeight : 0
        text: Look.t("settings")
        onTriggered: window.open("AudioSettingsPage.qml", {})
    }
}
