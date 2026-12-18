import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// Browse (browser.c): the card's folders and what can be played in them,
// a cue sheet's tracks in place of the file it cuts, tracks in the order of
// their record. A track plays with its folder as the queue, so "Play by
// folder" can walk on to the next one. Each folder is a page of its own, so
// the way back is the way up, where it was left.
//
// The bar: this folder shuffled, the way back to the card's root, and while
// rows are chosen (a long press), the queue, the favourites, a playlist --
// a chosen folder standing for everything playable under it.
Page {
    id: page
    property string path: ""
    readonly property bool isBrowserRoot: files.atRoot
    title: files.atRoot ? Look.t("browser_file_browser") : files.path.substring(files.path.lastIndexOf("/") + 1)
    background: null

    LibraryNav { id: nav }

    property bool selecting: false
    property var chosen: ({})
    property int chosenCount: 0

    FilesModel {
        id: files
        music: true
        path: page.path
        onGathered: (purpose, paths) => {
            if (paths.length === 0) {
                Library.toast("browser_no_audio_files")
                return
            }
            if (purpose === "queue")
                nav.enqueue(paths)
            else if (purpose === "fav")
                Tracks.addFavourites(paths)
            else
                nav.addToPlaylist(paths)
        }
    }

    function toggle(row) {
        var c = chosen
        if (c[row]) { delete c[row]; chosenCount-- } else { c[row] = true; chosenCount++ }
        chosen = c
        if (chosenCount === 0)
            stop()
    }

    function stop() {
        selecting = false
        chosen = ({})
        chosenCount = 0
    }

    // A folder can hold a whole collection, and walking it is card reads:
    // on a thread, and the mode is left.
    function send(purpose) {
        var rows = Object.keys(chosen).map(k => parseInt(k))
        stop()
        Library.toast("browser_gathering_tracks")
        files.gather(rows, purpose)
    }

    function toRoot() {
        var view = page.StackView.view
        var first = view.find(item => item.isBrowserRoot === true)
        if (first)
            view.pop(first)
    }

    StackView.onDeactivating: stop()

    component BarButton: ToolButton {
        property string glyph
        icon.source: Look.icon(glyph)
    }

    header: Item {
        implicitHeight: 48
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Look.pad
            anchors.rightMargin: 4
            spacing: 0
            Label {
                visible: page.selecting
                text: page.chosenCount
                color: Material.accent
                font.pixelSize: 18
            }
            Item { Layout.fillWidth: true }
            BarButton { visible: page.selecting; glyph: "list-queue"; onClicked: page.send("queue") }
            BarButton { visible: page.selecting; glyph: "star-plus"; onClicked: page.send("fav") }
            BarButton { visible: page.selecting; glyph: "list-plus"; onClicked: page.send("playlist") }
            BarButton { visible: page.selecting; glyph: "x"; onClicked: page.stop() }
            BarButton {
                visible: !page.selecting && files.hasTracks
                glyph: "shuffle"
                onClicked: if (files.shuffle()) window.openNowPlaying()
            }
            // Hidden at the root: a control that would do nothing.
            BarButton {
                visible: !page.selecting && !files.atRoot
                glyph: "folder-root"
                onClicked: page.toRoot()
            }
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        model: files
        clip: true
        reuseItems: true
        cacheBuffer: Look.rowHeight * 4
        ScrollIndicator.vertical: ScrollIndicator {}

        delegate: ItemDelegate {
            id: row
            required property int index
            required property string name
            required property string file
            required property bool isDir
            required property string art
            required property bool playing
            width: ListView.view.width
            height: Look.rowHeight
            readonly property bool chosen: page.selecting && page.chosen[index] === true

            background: Rectangle {
                color: row.chosen ? Qt.alpha(Material.accentColor, 0.25) : row.down ? Appearance.surfacePressed : "transparent"
                Rectangle {
                    visible: row.playing
                    x: 4
                    width: 5
                    height: 40
                    radius: 2.5
                    anchors.verticalCenter: parent.verticalCenter
                    color: Material.accentColor
                }
            }
            contentItem: RowLayout {
                spacing: 12
                Rectangle {
                    Layout.preferredWidth: Look.artSize
                    Layout.preferredHeight: Look.artSize
                    color: row.isDir ? "transparent" : Appearance.surface
                    radius: 4
                    IconImage {
                        color: Material.foreground
                        anchors.centerIn: parent
                        source: Look.icon(row.isDir ? "folder" : "music-note")
                        sourceSize: row.isDir ? Qt.size(30, 30) : Qt.size(22, 22)
                        opacity: row.isDir ? 1 : 0.5
                    }
                    Image {
                        anchors.fill: parent
                        visible: !row.isDir
                        source: visible ? row.art : ""
                        sourceSize: Qt.size(Look.artSize * 2, Look.artSize * 2)
                        asynchronous: true
                        fillMode: Image.PreserveAspectCrop
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: row.name
                    font.pixelSize: Look.menuFont
                    elide: Text.ElideRight
                    color: row.playing ? Material.accent : Material.foreground
                }
                IconImage {
                    color: Material.foreground
                    visible: page.selecting
                    source: Look.icon("check")
                    sourceSize: Qt.size(22, 22)
                    opacity: row.chosen ? 1 : 0.15
                }
            }
            onClicked: {
                if (page.selecting) {
                    page.toggle(index)
                } else if (isDir) {
                    window.open("FilesBrowserPage.qml", { path: file })
                } else {
                    files.play(index)
                    window.openNowPlaying()
                }
            }
            onPressAndHold: {
                if (files.gathering)
                    return
                if (!page.selecting) {
                    page.selecting = true
                    page.toggle(index)
                } else if (!row.chosen) {
                    page.toggle(index)
                }
            }
        }

        Label {
            anchors.centerIn: parent
            width: parent.width - 4 * Look.pad
            visible: list.count === 0
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: Look.t(files.loading ? "reading" : files.failed ? "browser_open_failed" : "browser_no_audio_files")
            color: Look.dim
        }
    }
}
