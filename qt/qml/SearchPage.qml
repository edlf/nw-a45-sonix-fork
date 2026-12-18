import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// Search (search.c): the query is typed in full on the keyboard, and its hits
// come back as four lists -- tracks, albums, artists, album artists -- each
// whole, with a tab per list showing how many it holds. A list holds row ids,
// not rows, so a query that matches most of the card costs nothing to keep.
//
// A track plays with the hits as the queue; a long press opens its menu. An
// album, an artist or an album artist opens its page.
Page {
    id: page
    title: Look.t("search_2")
    background: null

    property string query: ""
    // On the page's first showing the keyboard comes up by itself.
    property bool asked: false

    LibraryNav { id: nav }

    readonly property var kinds: [0, 1, 2, 3]
    readonly property var labels: ["search_tracks_2", "albums", "artists", "music_album_artists"]
    readonly property var models: [tracksModel, albumsModel, artistsModel, albumArtistsModel]
    readonly property var current: models[tabs.currentIndex]

    LibraryModel { id: tracksModel; kind: 0; filter: 5; value: page.query }
    LibraryModel { id: albumsModel; kind: 1; filter: 5; value: page.query }
    LibraryModel { id: artistsModel; kind: 2; filter: 5; value: page.query }
    LibraryModel { id: albumArtistsModel; kind: 3; filter: 5; value: page.query }

    function ask() {
        window.askText({ title: Look.t("search_2"), text: page.query, placeholder: Look.t("search"), maxLength: 120 },
                       function (text) {
            text = text.trim()
            if (text !== "" && !Library.open) {
                Library.toast("sd_card_missing")
                return
            }
            page.query = text
            list.positionViewAtBeginning()
        })
    }

    StackView.onActivated: {
        if (!asked) {
            asked = true
            ask()
        }
    }

    header: ColumnLayout {
        spacing: 0
        ItemDelegate {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            icon.source: Look.icon("search")
            text: page.query !== "" ? page.query : Look.t("search")
            font.pixelSize: 19
            Material.foreground: page.query !== "" ? Material.foreground : Look.dim
            onClicked: page.ask()
            ToolButton {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: page.query !== ""
                icon.source: Look.icon("x")
                onClicked: page.query = ""
            }
        }
        TabBar {
            id: tabs
            Layout.fillWidth: true
            visible: page.query !== ""
            Repeater {
                model: 4
                delegate: TabButton {
                    required property int index
                    text: Look.t(page.labels[index]) + "\n" + page.models[index].count
                    font.pixelSize: 13
                }
            }
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        visible: page.query !== ""
        model: page.current
        clip: true
        reuseItems: true
        ScrollIndicator.vertical: ScrollIndicator {}

        delegate: ItemDelegate {
            id: row
            required property int index
            required property string name
            required property string key
            required property string subtitle
            required property string art
            readonly property int kind: page.kinds[tabs.currentIndex]
            readonly property bool people: kind === 2 || kind === 3
            width: ListView.view.width
            height: Look.rowHeight
            contentItem: RowLayout {
                spacing: 12
                Rectangle {
                    Layout.preferredWidth: Look.artSize
                    Layout.preferredHeight: Look.artSize
                    color: Appearance.surface
                    radius: 4
                    IconImage {
                        color: Material.foreground
                        anchors.centerIn: parent
                        source: Look.icon(row.kind === 0 ? "music-2" : row.kind === 1 ? "album" : "artist")
                        sourceSize: Qt.size(22, 22)
                        opacity: 0.5
                    }
                    // An artist row never carries artwork.
                    Image {
                        anchors.fill: parent
                        visible: !row.people
                        source: visible ? row.art : ""
                        sourceSize: Qt.size(Look.artSize * 2, Look.artSize * 2)
                        asynchronous: true
                        fillMode: Image.PreserveAspectCrop
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label { Layout.fillWidth: true; text: row.name; font.pixelSize: Look.menuFont; elide: Text.ElideRight }
                    Label {
                        Layout.fillWidth: true
                        visible: !row.people && text !== ""
                        text: row.subtitle
                        font.pixelSize: Look.menuSub
                        color: Look.dim
                        elide: Text.ElideRight
                    }
                }
                IconImage {
                    color: Material.foreground
                    visible: row.kind !== 0
                    source: Look.icon("chevron-right")
                    sourceSize: Qt.size(20, 20)
                    opacity: 0.5
                }
            }
            onClicked: {
                switch (row.kind) {
                case 0:
                    // The queue is the whole list of hits.
                    if (tracksModel.playRow(index))
                        window.openNowPlaying()
                    break
                case 1: nav.openAlbum(key); break
                case 2: nav.openArtist(key, false); break
                case 3: nav.openArtist(key, true); break
                }
            }
            onPressAndHold: if (row.kind === 0) window.openTrackMenu({
                path: key, name: name, artist: subtitle, findPlaylists: true
            })
        }

        Label {
            anchors.centerIn: parent
            visible: page.current.loaded && page.current.count === 0
            text: Look.t("no_results")
            color: Look.dim
        }
    }
}
