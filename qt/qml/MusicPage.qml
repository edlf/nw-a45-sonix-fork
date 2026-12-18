import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Music: the ways into the library, shuffle, and the scan.
Page {
    id: page
    title: Look.t("music")
    background: null

    // library_list_t
    readonly property var lists: [
        { key: "music_all_tracks", icon: "list-music", kind: 0 },
        { key: "albums", icon: "album", kind: 1 },
        { key: "artists", icon: "artist", kind: 2 },
        { key: "music_album_artists", icon: "artist-album", kind: 3 },
        { key: "music_genres", icon: "genre", kind: 4 },
        { key: "music_year", icon: "calendar", kind: 7 },
        { key: "favourites", icon: "star", kind: 5 },
    ]

    ListView {
        anchors.fill: parent
        model: page.lists
        header: ColumnLayout {
            width: ListView.view.width
            spacing: 0
            Label {
                visible: !Library.open || Library.trackCount === 0
                Layout.fillWidth: true
                Layout.margins: Look.pad
                wrapMode: Text.Wrap
                color: Look.dim
                text: Look.t("music_no_database")
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.margins: Look.pad
                spacing: 12
                SolidButton {
                    Layout.fillWidth: true
                    icon.source: Look.icon("shuffle")
                    display: AbstractButton.IconOnly
                    enabled: Library.trackCount > 0
                    highlighted: true
                    onClicked: if (Player.shuffleAll()) window.openNowPlaying()
                }
                SolidButton {
                    Layout.fillWidth: true
                    icon.source: Look.icon(Library.scanning ? "loader-circle" : "database-search")
                    text: Library.scanning ? Library.scanFound + "" : Look.t("scan")
                    onClicked: Library.scanning ? Library.stopScan() : Library.scan()
                }
            }
            Label {
                visible: Library.scanning
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                elide: Text.ElideMiddle
                color: Look.dim
                font.pixelSize: 13
                text: Library.scanFolder
            }
        }
        delegate: ItemDelegate {
            required property var modelData
            width: ListView.view.width
            height: Look.rowHeight
            icon.source: Look.icon(modelData.icon)
            text: Look.t(modelData.key)
            font.pixelSize: 18
            onClicked: window.open("ListPage.qml", { title: text, kind: modelData.kind })
        }
    }
}
