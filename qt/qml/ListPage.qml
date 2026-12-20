import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// One library list (medialist.c): all tracks, the albums, the artists, a
// genre's records, one album's tracks, the favourites, a playlist ...
//
// A list of tracks plays from the row tapped, with the list as the queue;
// any other row opens what it stands for. The bar over the list holds what
// this list has a use for: the sort, the play menu, the disc button that
// swaps an artist's tracks for their records, the favourites reversed, a
// playlist's hand order. A long press chooses rows, and the bar then acts on
// the chosen ones. One album can open under a head with its cover.
Page {
    id: page

    property int kind: 0
    property int filter: 0
    property string value: ""
    background: null

    LibraryNav { id: nav }

    readonly property bool isTracks: kind === 0 || kind === 5 || kind === 6
    readonly property bool isAlbum: kind === 0 && filter === 1
    // An album list narrowed to an artist, a genre or a year.
    readonly property bool artistAlbums: kind === 1 && (filter === 2 || filter === 3 || filter === 4 || filter === 6)
    readonly property bool artistTracks: kind === 0 && (filter === 2 || filter === 3)
    readonly property bool sortable: (kind === 0 && filter === 0) || (kind === 1 && !artistAlbums) || kind === 2 || kind === 3
    readonly property bool headLayout: isAlbum && Library.albumHead
    readonly property bool wantAlbum: artistTracks || (artistAlbums && (filter === 2 || filter === 3))
    readonly property bool wantPlay: !headLayout && (artistAlbums || (kind === 1 && filter === 0) || kind === 5 || kind === 6
                                     || (kind === 0 && (filter === 0 || filter === 2 || filter === 3 || filter === 1)))
    readonly property bool wantReverse: kind === 5
    readonly property bool wantReorder: kind === 6
    readonly property bool selectable: kind === 0 || kind === 1 || kind === 2 || kind === 3 || kind === 5 || kind === 6
    readonly property bool byDate: Library.sortCanDate(kind, filter) && sortChoice >= 2

    // The colours the rows use, looked up once for the page rather than
    // through Material's attached object on every row.
    readonly property color foreground: Appearance.foreground
    readonly property color accentColour: Appearance.accent
    readonly property color accent: Appearance.accent
    readonly property color rippleColour: Qt.alpha(Appearance.foreground, 0.12)

    property int sortChoice: Library.sortChoice(kind, filter)
    readonly property bool barShown: selecting || wantAlbum || (wantReorder && libModel.count > 1)
                                     || (wantPlay && libModel.count > 0) || wantReverse || sortable
    property bool reordering: false
    property bool selecting: false
    property var chosen: ({})
    property int chosenCount: 0
    // One album: who it is credited to, its genre and year.
    property var albumInfo: isAlbum ? Library.albumInfo(value) : ({})

    LibraryModel {
        id: libModel
        kind: page.kind
        filter: page.filter
        value: page.value
        // An album's tracks in disc order; the rest as the list was left.
        // (sortChoice is read so the binding follows a re-sort.)
        order: page.isAlbum || page.sortChoice < 0 ? 0 : Library.sortOrder(page.kind, page.filter)
        desc: (page.sortable && page.sortChoice >= 0 && Library.sortReversed(page.kind, page.filter))
              || (page.kind === 5 && Library.favReversed)
    }

    Connections {
        target: Library
        function onViewChanged() { page.sortChoice = Library.sortChoice(page.kind, page.filter) }
    }

    // "Show artist", on the lists it is picked for (panel_shows_artist).
    readonly property bool showsArtist: {
        if (!Library.showArtist)
            return false
        var l = Library.artistLists
        if (kind === 0 && filter === 0)
            return (l & 1) !== 0
        if ((kind === 1 && (filter === 0 || filter === 6)) || (kind === 0 && (filter === 1 || filter === 6)))
            return (l & 2) !== 0
        if ((kind === 0 || kind === 1) && filter === 4)
            return (l & 4) !== 0
        if (kind === 5)
            return (l & 8) !== 0
        if (kind === 6)
            return (l & 16) !== 0
        return false
    }

    // --- Opening -------------------------------------------------------------

    // The list opens on what is playing ("Go to the current track"), in the
    // middle of the screen so the rows around it show where in the list it
    // is; after a re-sort, at the top.
    property bool placed: false
    property real keepY: -1
    Connections {
        target: libModel
        function onModelAboutToBeReset() { page.keepY = page.placed ? list.contentY : -1 }
        function onModelReset() {
            if (!page.placed) {
                page.placed = true
                if (Library.goToCurrent) {
                    var r = libModel.currentRow()
                    if (r >= 0)
                        Qt.callLater(() => list.positionViewAtIndex(r, ListView.Center))
                }
            } else if (page.keepY >= 0) {
                var y = page.keepY
                Qt.callLater(() => { list.contentY = Math.min(y, Math.max(0, list.contentHeight - list.height)) })
            }
        }
    }

    function resorted() {
        sortChoice = Library.sortChoice(kind, filter)
        placed = true
        keepY = -1
        list.positionViewAtBeginning()
    }

    // --- Choosing rows ----------------------------------------------------------

    function startSelection() {
        reordering = false
        selecting = true
        chosen = ({})
        chosenCount = 0
    }

    function stopSelection() {
        selecting = false
        chosen = ({})
        chosenCount = 0
    }

    // Letting go of the last one leaves the mode.
    function toggleRow(row) {
        // A copy: assigning the same object back changes nothing in QML's
        // eyes, and no row would see that it was chosen.
        var c = Object.assign({}, chosen)
        if (c[row]) {
            delete c[row]
            chosenCount--
        } else {
            c[row] = true
            chosenCount++
        }
        chosen = c
        if (chosenCount === 0)
            stopSelection()
    }

    function chosenRows() {
        return Object.keys(chosen).map(k => parseInt(k))
    }

    // The tracks behind the chosen rows; leaves the mode, as every action
    // on them does.
    function takeChosen() {
        var paths = libModel.gather(chosenRows())
        stopSelection()
        return paths
    }

    function removeChosen() {
        var rows = chosenRows()
        var playlist = kind === 6
        stopSelection()
        var q = window.popup("LibraryConfirm.qml", {
            title: Look.t(playlist ? "medialist_remove_from_playlist_2" : "remove_from_favourites_2"),
            text: nav.tracksCount(rows.length), action: "remove"
        })
        if (!q)
            return
        q.confirmed.connect(() => {
            var removed = libModel.removeRows(rows)
            if (removed === rows.length)
                Library.toast(removed === 1 ? "medialist_track_removed" : "medialist_tracks_removed")
            else if (removed > 0)
                Library.toast("medialist_some_tracks_not_removed")
            else
                Library.toast("medialist_remove_failed")
        })
    }

    // Off the card and out of the library, after asking: the one button on
    // these lists that cannot be undone.
    function deleteChosen() {
        var paths = takeChosen()
        if (paths.length === 0)
            return
        var q = window.popup("LibraryConfirm.qml", {
            title: Look.t("medialist_delete_tracks_question"), text: nav.tracksCount(paths.length), action: "delete"
        })
        if (!q)
            return
        q.confirmed.connect(() => {
            var deleted = Tracks.deleteFiles(paths)
            if (deleted === paths.length)
                Library.toast(deleted === 1 ? "medialist_track_deleted" : "medialist_tracks_deleted")
            else if (deleted > 0)
                Library.toast("medialist_some_tracks_not_deleted")
            else
                Library.toast("medialist_delete_failed")
        })
    }

    // --- Playing ----------------------------------------------------------------

    function playAll(shuffled) {
        if (libModel.playAll(shuffled))
            window.openNowPlaying()
    }

    function queueRandom() {
        if (libModel.queueRandomTrack())
            Library.toast("medialist_random_track_queued")
    }

    function rowClicked(row, name, key) {
        if (reordering)
            return // arranged, not listened to
        if (selecting) {
            toggleRow(row)
            return
        }
        if (isTracks) {
            if (libModel.playRow(row))
                window.openNowPlaying()
            else if (key !== "")
                Player.playFile(key)
            return
        }
        nav.openEntry(kind, name, key)
    }

    // The disc button: an artist's tracks become their records or back, in
    // this page's place, so the way back leads to where the artist was
    // opened from.
    function swapArtistView() {
        var toRecords = kind === 0
        Library.artistRecords = toRecords
        page.StackView.view.replace(Qt.resolvedUrl("ListPage.qml"), {
            title: page.title, kind: toRecords ? 1 : 0, filter: filter, value: value
        })
    }

    // A name list has one other way to run, so the button flips to it; the
    // lists with dates have a menu.
    function sortClicked(button) {
        if (!Library.sortCanDate(kind, filter)) {
            Library.setSortChoice(kind, sortChoice === 1 ? 0 : 1)
            resorted()
            return
        }
        var menu = page.menuOf("sortMenu", sortMenuMaker)
        menu.popup(button, button.width - menu.width, button.height)
    }

    readonly property var sortLabels: ["medialist_sort_name_az", "medialist_sort_name_za", "medialist_sort_added_new",
                                       "medialist_sort_added_old", "medialist_sort_year_up", "medialist_sort_year_down"]
    readonly property var sortIcons: ["list-a-z", "list-z-a", "calendar-arrow-down", "calendar-arrow-up",
                                      "year-arrow-up", "year-arrow-down"]

    StackView.onDeactivating: reordering = false

    // The kept album page (Main.qml keptAlbum) with another album: filled
    // now, before it is shown, at the top, its rows' items reused.
    function refill(newTitle, newValue) {
        stopSelection()
        reordering = false
        placed = false
        keepY = -1
        title = newTitle
        value = newValue
        libModel.emptyRows()
        list.forceLayout()
        libModel.fillRows()
        placed = true
        list.positionViewAtBeginning()
    }

    // Put up again when kept (Main.qml keptLists): as a new one opens, out
    // of choosing or reordering, on what is playing ("Go to the current
    // track") or at the top.
    function opened() {
        stopSelection()
        reordering = false
        var r = Library.goToCurrent ? libModel.currentRow() : -1
        if (r >= 0)
            list.positionViewAtIndex(r, ListView.Center)
        else
            list.positionViewAtBeginning()
    }

    // --- The bar over the list ----------------------------------------------------

    // A button of the bar, made only while it is on show: eleven of them
    // and a Material ToolButton costs about 5 ms to make on the device,
    // while a list shows two or three at a time.
    component BarButton: Loader {
        id: slot
        property string glyph
        property bool lit: false
        property bool shown: false
        signal clicked()
        active: shown
        visible: shown
        sourceComponent: Component {
            ToolButton {
                icon.source: Look.icon(slot.glyph)
                icon.color: slot.lit ? Appearance.accent : Appearance.foreground
                onClicked: slot.clicked()
            }
        }
    }

    header: Item {
        implicitHeight: page.barShown ? 48 : 0
        visible: page.barShown
        RowLayout {
            id: bar
            anchors.fill: parent
            anchors.leftMargin: Look.pad
            anchors.rightMargin: 4
            spacing: 0
            Label {
                visible: page.selecting
                text: page.chosenCount
                font.pixelSize: 18
                color: Appearance.accent
            }
            Item { Layout.fillWidth: true }

            // Choosing: the queue first, close last, and between them what
            // fits the list.
            BarButton {
                shown: page.selecting
                glyph: "list-queue"
                onClicked: nav.enqueue(page.takeChosen())
            }
            BarButton {
                shown: page.selecting && page.kind !== 5
                glyph: "star-plus"
                onClicked: {
                    var paths = page.takeChosen()
                    if (paths.length === 0)
                        Library.toast("favourites_cannot_add_the_tracks")
                    else
                        Tracks.addFavourites(paths)
                }
            }
            BarButton {
                shown: page.selecting && page.kind === 5
                glyph: "star-x"
                onClicked: page.removeChosen()
            }
            BarButton {
                shown: page.selecting && page.kind !== 6
                glyph: "list-plus"
                onClicked: nav.addToPlaylist(page.takeChosen())
            }
            BarButton {
                shown: page.selecting && page.kind === 6
                glyph: "list-x"
                onClicked: page.removeChosen()
            }
            BarButton {
                shown: page.selecting
                glyph: "x"
                onClicked: page.stopSelection()
            }

            // The usual ones.
            BarButton {
                shown: !page.selecting && page.wantAlbum
                glyph: "album"
                lit: page.kind === 1
                onClicked: page.swapArtistView()
            }
            BarButton {
                shown: !page.selecting && page.wantReorder && libModel.count > 1
                glyph: "move-vertical"
                lit: page.reordering
                onClicked: {
                    if (page.reordering && reorder.moved)
                        Library.toast("medialist_playlist_order_saved")
                    reorder.moved = false
                    page.reordering = !page.reordering
                }
            }
            BarButton {
                id: playButton
                shown: !page.selecting && !page.reordering && page.wantPlay && libModel.count > 0
                glyph: "circle-play"
                onClicked: {
                    var menu = page.menuOf("playMenu", playMenuMaker)
                    menu.popup(playButton, playButton.width - menu.width, playButton.height)
                }
            }
            BarButton {
                shown: !page.selecting && page.wantReverse
                glyph: "arrow-down-up"
                lit: Library.favReversed
                onClicked: {
                    Library.favReversed = !Library.favReversed
                    page.resorted()
                }
            }
            BarButton {
                id: sortButton
                shown: !page.selecting && page.sortable
                glyph: page.sortIcons[Math.max(0, page.sortChoice)]
                onClicked: page.sortClicked(sortButton)
            }
        }
    }

    // The menus, made the first time they are opened: a Menu of four items
    // costs about 60 ms to make on the device, and most visits never open one.
    property var menus: ({})
    function menuOf(name, maker) {
        if (!menus[name])
            menus[name] = maker.createObject(page)
        return menus[name]
    }

    // The three ways to start the list, and records at random where there
    // are records to choose between and album chaining to carry on.
    Component {
        id: playMenuMaker
        Menu {
            id: playMenu
            MenuItem { text: Look.t("medialist_play_in_random_order"); onTriggered: page.playAll(true) }
            MenuItem { text: Look.t("medialist_play_in_sequence"); onTriggered: page.playAll(false) }
            MenuItem {
                text: Look.t("medialist_play_albums_in_random_order")
                visible: page.kind === 1 && libModel.count >= 2 && Library.albumChaining
                height: visible ? implicitHeight : 0
                onTriggered: if (libModel.playRandomAlbums()) window.openNowPlaying()
            }
            MenuItem { text: Look.t("medialist_queue_random_track"); onTriggered: page.queueRandom() }
        }
    }

    Component {
        id: sortMenuMaker
        Menu {
            id: sortMenu
            Repeater {
                model: Library.sortCanYear(page.kind, page.filter) ? 6 : 4
                delegate: MenuItem {
                    required property int index
                    text: Look.t(page.sortLabels[index])
                    checkable: true
                    checked: index === page.sortChoice
                    onTriggered: {
                        Library.setSortChoice(page.kind, index)
                        page.resorted()
                    }
                }
            }
        }
    }

    // --- The album head -------------------------------------------------------------

    Component {
        id: albumHead
        ColumnLayout {
            width: list.width
            spacing: 6
            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 8
                Layout.preferredWidth: Math.min(300, list.width - 4 * Look.pad)
                Layout.preferredHeight: Layout.preferredWidth
                color: Appearance.surface
                radius: 6
                Image {
                    anchors.centerIn: parent
                    source: Look.tinted("album", Appearance.foreground)
                    sourceSize: Qt.size(64, 64)
                    opacity: 0.4
                }
                Image {
                    anchors.fill: parent
                    source: libModel.count > 0 ? libModel.rowAt(0).art : ""
                    sourceSize: Qt.size(300, 300)
                    asynchronous: true
                    fillMode: Image.PreserveAspectCrop
                }
            }
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                Layout.topMargin: 10
                text: page.title
                font.pixelSize: 24
                font.bold: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                visible: text !== ""
                text: page.albumInfo.artist || ""
                font.pixelSize: 18
                color: Appearance.accent
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                visible: text !== ""
                text: [page.albumInfo.genre || "", page.albumInfo.year > 0 ? page.albumInfo.year : ""]
                      .filter(s => s !== "").join(" · ")
                color: Look.dim
                horizontalAlignment: Text.AlignHCenter
            }
            // Shuffle, play, and a track at random into the queue: what the
            // play menu offers on the other lists, out where the thumb is.
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 6
                Layout.bottomMargin: 18
                spacing: 20
                ToolButton {
                    icon.source: Look.icon("shuffle")
                    onClicked: page.playAll(true)
                }
                SolidButton {
                    highlighted: true
                    text: Look.t("medialist_play")
                    icon.source: Look.icon("play")
                    leftPadding: 32
                    rightPadding: 32
                    onClicked: page.playAll(false)
                }
                ToolButton {
                    icon.source: Look.icon("list-plus")
                    onClicked: page.queueRandom()
                }
            }
        }
    }

    // --- The list -----------------------------------------------------------------

    // A playlist's rows moved by hand, by their grip: the row is put where the
    // line shows when the finger lifts, and written down at once.
    QtObject {
        id: reorder
        property int from: -1
        property int to: -1
        property bool moved: false
    }

    ListView {
        id: list
        anchors.fill: parent
        anchors.rightMargin: letterBar.visible ? letterBar.width : 0
        model: libModel
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        reuseItems: true
        cacheBuffer: Look.rowHeight * 4
        bottomMargin: deleteButton.visible ? 100 : 0
        ScrollIndicator.vertical: ScrollIndicator {}
        header: page.headLayout ? albumHead : null

        section.property: libModel.multiDisc ? "disc" : ""
        section.delegate: Label {
            required property string section
            width: ListView.view.width
            height: 44
            leftPadding: Look.pad
            verticalAlignment: Text.AlignBottom
            bottomPadding: 6
            text: Look.t("medialist_disc") + " " + section
            color: Look.dim
            font.pixelSize: 15
            font.bold: true
        }

        // A row. Plain items rather than an ItemDelegate, Labels and layouts:
        // it is made eight times before a list first shows, and a Material
        // Label costs twice a Text to make, an IconImage or a Layout most of a
        // millisecond -- about 21 ms a row that way, on this core. What a row
        // shows only in some lists, or only while choosing, is made only
        // there (Loaders), and the colours are the page's, not looked up row
        // by row.
        delegate: Item {
            id: row
            required property int index
            required property string name
            required property string key
            required property string subtitle
            required property string art
            required property int trackNo
            required property string duration
            required property int quality
            required property bool playing
            width: ListView.view.width
            height: Look.rowHeight
            opacity: reorder.from === index ? 0.4 : 1
            readonly property bool chosen: page.selecting && page.chosen[index] === true
            readonly property bool down: tap.pressed
            // Inside an album, only a track by someone else than its artist.
            readonly property string shownArtist: !page.showsArtist ? ""
                : page.isAlbum && subtitle.toLowerCase() === (page.albumInfo.artist || "").toLowerCase() ? ""
                : subtitle
            readonly property bool artistLine: quality > 0 || shownArtist !== ""

            Rectangle {
                anchors.fill: parent
                color: row.chosen ? Qt.alpha(page.accentColour, 0.25) : row.down ? Appearance.surfacePressed : "transparent"
                // The now-playing mark: a short bar down the left edge.
                Rectangle {
                    visible: row.playing
                    x: 4
                    width: 5
                    height: 40
                    radius: 2.5
                    anchors.verticalCenter: parent.verticalCenter
                    color: page.accentColour
                }
            }

            MouseArea {
                id: tap
                anchors.fill: parent
                onClicked: page.rowClicked(row.index, row.name, row.key)
                onPressAndHold: {
                    if (!page.selectable || page.reordering)
                        return
                    if (!page.selecting) {
                        page.startSelection()
                        page.toggleRow(row.index)
                    } else if (!row.chosen) {
                        page.toggleRow(row.index)
                    }
                }
            }

            // What stands left of the words: the track number under the album
            // head (one picture at the top says whose record it is), the cover
            // elsewhere.
            Row {
                id: lead
                anchors.left: parent.left
                anchors.leftMargin: 16
                height: parent.height
                spacing: 12
                Loader {
                    active: page.headLayout
                    visible: active
                    anchors.verticalCenter: parent.verticalCenter
                    sourceComponent: Component {
                        Text {
                            width: 32
                            text: row.trackNo > 0 ? row.trackNo : ""
                            horizontalAlignment: Text.AlignRight
                            color: row.playing ? page.accent : Look.dim
                            font.pixelSize: Look.menuFont
                        }
                    }
                }
                Rectangle {
                    width: Look.artSize
                    height: Look.artSize
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !page.headLayout && page.kind !== 4 && page.kind !== 7
                    color: Appearance.surface
                    radius: 4
                    Image {
                        anchors.centerIn: parent
                        source: Look.tinted(page.isTracks ? "music-note" : page.kind === 2 || page.kind === 3 ? "artist" : "album", page.foreground)
                        sourceSize: Qt.size(22, 22)
                        opacity: 0.5
                    }
                    Image {
                        anchors.fill: parent
                        visible: page.kind !== 2 && page.kind !== 3
                        source: visible ? row.art : ""
                        sourceSize: Qt.size(Look.artSize * 2, Look.artSize * 2)
                        asynchronous: true
                        fillMode: Image.PreserveAspectCrop
                    }
                }
            }

            Column {
                anchors.left: lead.right
                anchors.leftMargin: lead.width > 0 ? 12 : 0
                anchors.right: tail.left
                anchors.rightMargin: tail.width > 0 ? 12 : 0
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                Text {
                    width: parent.width
                    text: row.name
                    font.pixelSize: Look.menuFont
                    elide: Text.ElideRight
                    color: row.playing ? page.accent : page.foreground
                }
                Loader {
                    width: parent.width
                    active: row.artistLine
                    visible: active
                    // The quality badge only on a row that has one.
                    sourceComponent: Component {
                        Item {
                            implicitHeight: artistText.implicitHeight
                            Loader {
                                id: qualityIcon
                                active: row.quality > 0
                                anchors.verticalCenter: parent.verticalCenter
                                sourceComponent: Image {
                                    source: Look.icon(["", "lossy-quality", "cd-quality", "hifi-quality", "dsd-quality"][row.quality])
                                    sourceSize: Qt.size(34, 16)
                                }
                            }
                            Text {
                                id: artistText
                                x: qualityIcon.width > 0 ? qualityIcon.width + 6 : 0
                                width: parent.width - x
                                anchors.verticalCenter: parent.verticalCenter
                                text: row.shownArtist
                                font.pixelSize: Look.menuSub
                                color: Look.dim
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }

            // What stands right of the words: the length, the check while
            // choosing, the chevron into what the row stands for, the
            // ellipsis.
            Row {
                id: tail
                anchors.right: parent.right
                anchors.rightMargin: 16
                height: parent.height
                spacing: 12
                // On the track lists only: made for the rows that show it.
                Loader {
                    anchors.verticalCenter: parent.verticalCenter
                    active: page.isTracks && row.duration !== "" && !page.selecting && !page.reordering
                    visible: active
                    sourceComponent: Component {
                        Text {
                            text: row.duration
                            color: Look.dim
                            font.pixelSize: Look.menuSub
                        }
                    }
                }
                Loader {
                    anchors.verticalCenter: parent.verticalCenter
                    active: page.selecting
                    visible: active
                    sourceComponent: Component {
                        Image {
                            source: Look.tinted("check", page.foreground)
                            sourceSize: Qt.size(22, 22)
                            opacity: row.chosen ? 1 : 0.15
                        }
                    }
                }
                Loader {
                    anchors.verticalCenter: parent.verticalCenter
                    active: !page.isTracks && !page.selecting
                    visible: active
                    sourceComponent: Component {
                        Image {
                            source: Look.tinted("chevron-right", page.foreground)
                            sourceSize: Qt.size(20, 20)
                            opacity: 0.5
                        }
                    }
                }
                // The ellipsis, or the grip while reordering, on the track
                // lists only: a pressed tint as the ToolButton it replaces drew.
                Loader {
                    active: page.isTracks && !page.selecting
                    visible: active
                    anchors.verticalCenter: parent.verticalCenter
                    sourceComponent: Component {
                        Item {
                            width: 44
                            height: Look.rowHeight - 24
                            Rectangle {
                                anchors.centerIn: parent
                                width: 40
                                height: 40
                                radius: 3
                                color: page.rippleColour
                                visible: menuArea.pressed && !page.reordering
                            }
                            Image {
                                anchors.centerIn: parent
                                source: Look.tinted(page.reordering ? "grip-horizontal" : "ellipsis-vertical", page.foreground)
                                sourceSize: Qt.size(24, 24)
                            }
                            MouseArea {
                                id: menuArea
                                anchors.fill: parent
                                preventStealing: page.reordering
                                onClicked: if (!page.reordering) window.openTrackMenu({
                                    path: row.key, name: row.name, artist: row.subtitle,
                                    playlist: page.kind === 6 ? page.value : "",
                                    album: page.isAlbum ? page.value : "",
                                    favourites: page.kind === 5
                                })
                                onPressed: if (page.reordering) { reorder.from = row.index; reorder.to = row.index }
                                onPositionChanged: (m) => {
                                    if (!page.reordering || reorder.from < 0)
                                        return
                                    var p = mapToItem(list.contentItem, m.x, m.y)
                                    var at = list.indexAt(10, p.y)
                                    if (at < 0)
                                        at = p.y < list.contentY + 10 ? 0 : libModel.count - 1
                                    reorder.to = at
                                    var v = mapToItem(list, m.x, m.y)
                                    edgeScroll.step = v.y < 70 ? -18 : v.y > list.height - 70 ? 18 : 0
                                }
                                onReleased: {
                                    if (reorder.from < 0)
                                        return
                                    edgeScroll.step = 0
                                    var from = reorder.from, to = reorder.to
                                    reorder.from = -1
                                    if (from >= 0 && to >= 0 && from !== to) {
                                        if (libModel.moveRow(from, to))
                                            reorder.moved = true
                                        else
                                            Library.toast("medialist_reorder_failed")
                                    }
                                }
                                onCanceled: { edgeScroll.step = 0; reorder.from = -1 }
                            }
                        }
                    }
                }
            }
        }

        // Where a carried row would land.
        Rectangle {
            visible: reorder.from >= 0 && reorder.to !== reorder.from
            parent: list.contentItem
            width: list.width
            height: 3
            color: Appearance.accent
            y: {
                var item = list.itemAtIndex(reorder.to)
                return item ? (reorder.to > reorder.from ? item.y + item.height - 2 : item.y - 1) : -10
            }
        }

        Label {
            anchors.centerIn: parent
            width: parent.width - 4 * Look.pad
            visible: libModel.loaded && libModel.count === 0
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: Look.t(Library.scanning ? "searching" : "library_empty_note")
            color: Look.dim
        }
    }

    // The list follows the finger when a carried row nears either end.
    Timer {
        id: edgeScroll
        property int step: 0
        interval: 30
        repeat: true
        running: step !== 0 && App.rendering
        onTriggered: list.contentY = Math.max(0, Math.min(list.contentHeight - list.height, list.contentY + step))
    }

    // The bin, on the lists of tracks while "Allow deleting tracks" is on.
    // Made only while it shows (a RoundButton is some 13 ms to make).
    Loader {
        id: deleteButton
        visible: page.selecting && page.isTracks && Library.allowDelete && page.chosenCount > 0
        active: visible
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 20
        width: 72
        height: 72
        sourceComponent: Component {
            RoundButton {
                id: bin
                icon.source: Look.icon("trash")
                icon.color: "white"
                background: Rectangle { radius: 3; color: bin.down ? "#a8322b" : Look.warn }
                onClicked: page.deleteChosen()
            }
        }
    }

    // The A-Z strip, on the long flat lists by name: a letter jumps to where
    // its run starts. '#' first, '...' for what the collation files past Z.
    Item {
        id: letterBar
        readonly property var asc: ["#", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
                                    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "…"]
        readonly property var letters: libModel.desc ? asc.slice().reverse() : asc
        readonly property real step: Math.min(22, height / letters.length)
        visible: libModel.count > 30 && !page.byDate && !page.selecting
                 && ((page.kind === 0 && page.filter === 0) || (page.kind === 1 && !page.artistAlbums)
                     || page.kind === 2 || page.kind === 3)
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        width: 26

        // One Text, a line a letter, and only while the strip shows:
        // twenty-eight Labels were some 60 ms of making every list.
        Loader {
            anchors.centerIn: parent
            active: letterBar.visible
            sourceComponent: Component {
                Text {
                    width: letterBar.width
                    height: letterBar.step * letterBar.letters.length
                    text: letterBar.letters.join("\n")
                    font.pixelSize: 11
                    lineHeightMode: Text.FixedHeight
                    lineHeight: letterBar.step
                    topPadding: Math.floor((letterBar.step - fontInfo.pixelSize * 1.15) / 2)
                    horizontalAlignment: Text.AlignHCenter
                    color: Look.dim
                }
            }
        }
        // The letter under the finger, large, where the hand is not.
        Rectangle {
            id: hint
            parent: page
            anchors.centerIn: parent
            width: 120
            height: 112
            radius: 16
            color: Appearance.accent
            visible: letterArea.pressed && hintLabel.text !== ""
            Label {
                id: hintLabel
                anchors.centerIn: parent
                font.pixelSize: 56
                font.bold: true
                color: "white"
            }
        }
        MouseArea {
            id: letterArea
            anchors.fill: parent
            preventStealing: true
            function jump(y) {
                var top = (height - letterBar.step * letterBar.letters.length) / 2
                var i = Math.max(0, Math.min(letterBar.letters.length - 1, Math.floor((y - top) / letterBar.step)))
                var l = letterBar.letters[i]
                hintLabel.text = l
                var r = libModel.rowForLetter(l === "…" ? "~" : l)
                if (r >= 0)
                    list.positionViewAtIndex(r, ListView.Beginning)
            }
            onPressed: (m) => jump(m.y)
            onPositionChanged: (m) => jump(m.y)
        }
    }
}
