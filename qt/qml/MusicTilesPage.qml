import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// Rearrange the Music page (musictiles.c): the tiles on the page, in their
// order, and the ones left out. A row is carried by its grip -- up and down
// its own list, or across into the other -- and lands where the line shows.
// At least one tile stays on the page.
Page {
    id: page
    title: Look.t("musicsettings_rearrange_main_page")
    background: null

    readonly property var tiles: ({
        all: { key: "music_all_tracks", icon: "list-music" },
        albums: { key: "albums", icon: "album" },
        artists: { key: "artists", icon: "artist" },
        album_artists: { key: "music_album_artists", icon: "artist-album" },
        genres: { key: "music_genres", icon: "genre" },
        years: { key: "music_year", icon: "calendar" },
        favourites: { key: "favourites", icon: "star" },
        playlists: { key: "playlists", icon: "files-playlist" },
        browse: { key: "music_browse", icon: "folder" },
    })

    // Both lists as one: a heading, the tiles in use, a heading, the rest.
    readonly property var rows: {
        var out = [{ heading: Look.t("in_use") + "  " + MusicTiles.inUse.length + "/9" }]
        MusicTiles.inUse.forEach((t, i) => out.push({ tile: t, inUse: true, at: i }))
        out.push({ heading: Look.t("controlcentre_not_in_use") })
        MusicTiles.hidden.forEach((t, i) => out.push({ tile: t, inUse: false, at: i }))
        return out
    }

    property string carried: ""
    property int dropRow: -1

    // Where a row lands, from the row of the page in front of which it goes.
    function drop() {
        var tile = carried
        carried = ""
        if (tile === "" || dropRow < 1)
            return
        var inUseCount = MusicTiles.inUse.length
        // Rows 1..inUseCount are the tiles in use; the second heading follows.
        if (dropRow <= inUseCount + 1) {
            var at = dropRow - 1
            var from = MusicTiles.inUse.indexOf(tile)
            if (from >= 0 && from < at)
                at--
            MusicTiles.moveInUse(tile, at)
        } else {
            var hat = dropRow - inUseCount - 2
            var hfrom = MusicTiles.hidden.indexOf(tile)
            if (hfrom >= 0 && hfrom < hat)
                hat--
            if (!MusicTiles.moveHidden(tile, hat))
                Library.toast("musictiles_keep_one")
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        model: page.rows
        ScrollIndicator.vertical: ScrollIndicator {}

        delegate: Item {
            id: row
            required property var modelData
            required property int index
            width: ListView.view.width
            height: modelData.heading !== undefined ? 48 : Look.rowHeight
            opacity: page.carried !== "" && page.carried === modelData.tile ? 0.4 : 1

            Label {
                visible: row.modelData.heading !== undefined
                anchors.left: parent.left
                anchors.leftMargin: Look.pad
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 6
                text: row.modelData.heading || ""
                color: Material.accent
                font.bold: true
                font.pixelSize: 14
            }
            RowLayout {
                visible: row.modelData.tile !== undefined
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 4
                spacing: 20
                IconImage {
                    color: Material.foreground
                    source: row.modelData.tile ? Look.icon(page.tiles[row.modelData.tile].icon) : ""
                    sourceSize: Qt.size(26, 26)
                    opacity: row.modelData.inUse ? 1 : 0.5
                }
                Label {
                    Layout.fillWidth: true
                    text: row.modelData.tile ? Look.t(page.tiles[row.modelData.tile].key) : ""
                    font.pixelSize: 18
                    color: row.modelData.inUse ? Material.foreground : Look.dim
                }
                // The handle, and the only part of the row that can be taken.
                Item {
                    Layout.preferredWidth: 56
                    Layout.fillHeight: true
                    IconImage {
                        color: Material.foreground
                        anchors.centerIn: parent
                        source: Look.icon("grip-horizontal")
                        sourceSize: Qt.size(24, 24)
                        opacity: 0.7
                    }
                    MouseArea {
                        anchors.fill: parent
                        preventStealing: true
                        onPressed: { page.carried = row.modelData.tile; page.dropRow = row.index }
                        onPositionChanged: (m) => {
                            var p = mapToItem(list.contentItem, m.x, m.y)
                            var at = list.indexAt(10, p.y)
                            if (at < 0)
                                at = p.y < 0 ? 1 : page.rows.length
                            var it = list.itemAtIndex(at)
                            if (it && p.y > it.y + it.height / 2)
                                at++
                            page.dropRow = Math.max(1, at)
                        }
                        onReleased: page.drop()
                        onCanceled: page.carried = ""
                    }
                }
            }
        }

        // Where the carried row would land.
        Rectangle {
            visible: page.carried !== ""
            parent: list.contentItem
            width: list.width
            height: 3
            color: Material.accentColor
            y: {
                var item = list.itemAtIndex(Math.min(page.dropRow, page.rows.length - 1))
                return item ? (page.dropRow >= page.rows.length ? item.y + item.height - 2 : item.y - 1) : -10
            }
        }
    }
}
