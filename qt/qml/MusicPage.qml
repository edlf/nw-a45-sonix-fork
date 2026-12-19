import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// Music (music.c): the search bar, then the ways into the library in the
// order the user arranged them (MusicTiles), the gear to the music settings,
// and the pull down from the top that looks for new music. Without the card
// -- pulled, or at a computer over USB -- the page says so; with nothing
// indexed it asks for a scan instead of offering lists that would be empty.
Page {
    id: page
    title: Look.t("music")
    background: null

    LibraryNav { id: nav }

    // Every tile, by its name in the config.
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

    function openTile(id) {
        var t = tiles[id]
        switch (id) {
        case "all": nav.openList(Look.t(t.key), 0); break
        case "albums": nav.openList(Look.t(t.key), 1); break
        case "artists": nav.openList(Look.t(t.key), 2); break
        case "album_artists": nav.openList(Look.t(t.key), 3); break
        case "genres": nav.openList(Look.t(t.key), 4); break
        case "years": nav.openList(Look.t(t.key), 7); break
        case "favourites": nav.openList(Look.t(t.key), 5); break
        case "playlists": window.open("PlaylistsPage.qml", {}); break
        case "browse": window.open("FilesBrowserPage.qml", {}); break
        }
    }

    readonly property bool empty: Library.cardAvailable && !Library.scanning && Library.trackCount === 0

    header: Item {
        implicitHeight: 52
        visible: Library.cardAvailable && !page.empty
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: 4
            spacing: 4
            // The search page's field as it looks before anything is typed.
            ItemDelegate {
                Layout.fillWidth: true
                Layout.fillHeight: true
                icon.source: Look.icon("search")
                text: Look.t("search")
                font.pixelSize: Look.menuFont
                implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
                Material.foreground: Look.dim
                onClicked: window.open("SearchPage.qml", {})
            }
            ToolButton {
                icon.source: Look.icon("music-settings")
                onClicked: window.open("MusicSettingsPage.qml", {})
            }
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        visible: Library.cardAvailable && !page.empty
        model: MusicTiles.inUse
        ScrollIndicator.vertical: ScrollIndicator {}

        delegate: ItemDelegate {
            required property string modelData
            width: ListView.view.width
            height: Look.rowHeight
            icon.source: Look.icon(page.tiles[modelData].icon)
            icon.width: 28
            icon.height: 28
            text: Look.t(page.tiles[modelData].key)
            font.pixelSize: 19
            leftPadding: 20
            spacing: 20
            onClicked: page.openTile(modelData)
        }
    }

    // The pull down from the top that looks for new music.
    LibraryPull { list: list; allowed: list.visible }

    // "More below": a chevron that drops off the bottom edge as the page
    // opens with tiles under the fold.
    IconImage {
        id: moreHint
        color: Material.foreground
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20 - travel
        property real travel: 0
        opacity: 1 - travel / 40
        visible: false
        source: Look.icon("chevron-down")
        sourceSize: Qt.size(28, 28)
        SequentialAnimation {
            id: moreAnim
            PauseAnimation { duration: 150 }
            NumberAnimation { target: moreHint; property: "travel"; from: 0; to: 40; duration: 450; easing.type: Easing.InQuad }
            ScriptAction { script: moreHint.visible = false }
        }
    }

    // Put up again from the home screen (Main.qml keeps the page): at the
    // top, as a page made afresh would be.
    function opened() { list.positionViewAtBeginning() }

    StackView.onActivated: {
        if (list.visible && list.contentHeight > list.height + 1) {
            moreHint.travel = 0
            moreHint.visible = true
            moreAnim.restart()
        }
    }

    // The pull up from the bottom edge that opens Cover Flow, when it is on.
    MouseArea {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 36
        visible: list.visible && Library.coverFlow
        preventStealing: true
        property real startY: 0
        onPressed: (m) => startY = m.y
        onReleased: (m) => { if (startY - m.y > 60) window.open("CoverFlowPage.qml", {}) }
    }

    // What stands in for the tiles: the card is missing (no button: the
    // index lives on it), or nothing is indexed and a scan is needed.
    ColumnLayout {
        anchors.centerIn: parent
        width: parent.width - 4 * Look.pad
        spacing: 22
        visible: !list.visible
        IconImage {
            color: Material.foreground
            Layout.alignment: Qt.AlignHCenter
            source: Look.icon(Library.cardAvailable ? "music-note" : "sd-card")
            sourceSize: Qt.size(64, 64)
        }
        Label {
            Layout.fillWidth: true
            text: Look.t(Library.cardAvailable ? "music_no_database" : "sd_card_missing")
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            color: Look.dim
            font.pixelSize: 20
        }
        SolidButton {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 240
            visible: Library.cardAvailable
            highlighted: true
            text: Look.t("scan")
            onClicked: nav.chooseFolders()
        }
    }
}
