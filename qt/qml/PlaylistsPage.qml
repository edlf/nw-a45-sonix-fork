import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// The playlists (playlistpage.c): a new one first -- the only way the first
// can be made -- then each with its number of tracks and a menu to rename,
// delete or back it up, and in the corner the import of the playlist files
// on the card.
//
// With `pending` set, the page is choosing where tracks go ("Add to
// playlist"): a tap files them there and goes straight back.
Page {
    id: page
    property var pending: []
    readonly property bool picking: pending.length > 0
    title: Look.t(picking ? "playlist_add_to_playlist_2" : "playlists")
    background: null

    LibraryNav { id: nav }

    property var rows: Playlists.revision >= 0 ? Playlists.list() : []

    function fileInto(name) {
        if (pending.length === 1) {
            if (Playlists.addTrack(name, pending[0]))
                Library.toast("playlist_track_added")
            else {
                Library.toast("playlist_cannot_add_the_track")
                return
            }
        } else {
            Playlists.addTracks(name, pending)
        }
        page.StackView.view.pop() // straight back to where the tracks were chosen
    }

    function open(name, count) {
        if (count <= 0) {
            Library.toast("playlist_empty_playlist")
            return
        }
        nav.openList(name, 6, 0, name)
    }

    function create() {
        window.askText({ title: Look.t("playlist_name"), placeholder: Look.t("name"), maxLength: 200 }, function (text) {
            var error = Playlists.create(text)
            if (error !== "") {
                Library.toast(error)
                return
            }
            if (page.picking)
                page.fileInto(text.replace(/ +$/, ""))
        })
    }

    function rename(name) {
        window.askText({ title: Look.t("playlist_name"), text: name, placeholder: Look.t("name"), maxLength: 200 },
                       function (text) {
            var error = Playlists.rename(name, text)
            if (error !== "")
                Library.toast(error)
        })
    }

    // Asked first: a playlist is something the user built by hand.
    function remove(name) {
        var q = window.popup("LibraryConfirm.qml", {
            title: Look.t("delete_the_playlist"),
            text: Look.t("playlist_will_be_removed_its_backup_stays").replace("%s", name),
            action: "delete"
        })
        if (q)
            q.confirmed.connect(() => { if (!Playlists.remove(name)) Library.toast("playlist_cannot_delete_the_playlist") })
    }

    // While choosing where a track goes the page is not somewhere to import
    // from.
    header: Item {
        implicitHeight: page.picking ? 0 : 48
        visible: !page.picking
        ToolButton {
            anchors.right: parent.right
            anchors.rightMargin: 4
            icon.source: Look.icon("import")
            onClicked: window.popup("PlaylistImportDialog.qml", {})
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        model: page.rows
        ScrollIndicator.vertical: ScrollIndicator {}

        header: ItemDelegate {
            width: ListView.view.width
            height: Look.rowHeight
            icon.source: Look.icon("plus")
            text: Look.t("playlist_new_playlist")
            font.pixelSize: 18
            Material.foreground: Material.accent
            onClicked: page.create()
        }

        delegate: ItemDelegate {
            id: row
            required property var modelData
            width: ListView.view.width
            height: Look.rowHeight
            onClicked: page.picking ? page.fileInto(modelData.name) : page.open(modelData.name, modelData.count)
            contentItem: RowLayout {
                spacing: 12
                IconImage {
                    color: Material.foreground
                    source: Look.icon("files-playlist")
                    sourceSize: Qt.size(26, 26)
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.name
                        font.pixelSize: Look.menuFont
                        elide: Text.ElideRight
                    }
                    Label {
                        text: Look.t(row.modelData.count === 1 ? "playlist_track_2" : "playlist_tracks")
                              .replace("%d", row.modelData.count)
                        font.pixelSize: Look.menuSub
                        color: Look.dim
                    }
                }
                ToolButton {
                    visible: !page.picking
                    icon.source: Look.icon("ellipsis-vertical")
                    onClicked: rowMenu.popup()
                    Menu {
                        id: rowMenu
                        Material.elevation: 0
                        MenuItem { text: Look.t("rename"); onTriggered: page.rename(row.modelData.name) }
                        MenuItem { text: Look.t("delete"); onTriggered: page.remove(row.modelData.name) }
                        MenuItem {
                            text: Look.t("playlist_backup")
                            onTriggered: Library.toast(Playlists.backup(row.modelData.name)
                                                       ? "playlist_backed_up" : "playlist_cannot_write_the_backup")
                        }
                    }
                }
            }
        }

        footer: Label {
            width: ListView.view.width
            visible: page.rows.length === 0
            height: visible ? implicitHeight + 40 : 0
            padding: 2 * Look.pad
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            text: Look.t("playlist_empty_note")
            color: Look.dim
        }
    }
}
