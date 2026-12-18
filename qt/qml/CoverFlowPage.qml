import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Cover Flow: the albums as a column of records, the one in the middle facing
// the user and the ones above and below turned away from it, walked up and
// down with a finger. A tap on the middle record turns it round to its back:
// the album's tracks, and a tap on one plays the album from there and opens
// Now Playing. The record in the middle is remembered for the next time.
//
// The turn is a Rotation about the record's outer edge, which Qt Quick draws
// with a perspective: the inner edges converge and the column runs back
// towards the middle. No layers, no shaders.
//
// Opened with window.open("CoverFlowPage.qml"), from the Music page when
// Cover Flow is switched on ("library"/"coverflow").
Page {
    id: page
    title: Look.t("cover_flow")
    background: null

    readonly property int recordSize: 210
    readonly property int midY: Math.round(height * 0.42)
    // Where the places sit from the middle: closer between the middle and
    // its neighbours than further out, so the record beside the middle one
    // tucks behind it -- a front and a back rather than a stack of tiles.
    readonly property var offsets: [0, 118, 204]
    readonly property real lean: 64 // degrees a turned record is turned

    property color glow: "transparent"
    property string glowFor: ""

    LibraryModel {
        id: albums
        kind: 1
        onCountChanged: page.restore()
    }

    property bool restored: false
    function restore() {
        if (restored || albums.count <= 0)
            return
        restored = true
        var row = Player.rowForName(albums, Config.get("library", "coverflow_album", ""))
        if (row >= 0)
            crate.positionViewAtIndex(row, PathView.Center)
        page.centreChanged()
    }

    function centreRow() { return albums.count > 0 ? albums.rowAt(crate.currentIndex) : null }

    // The name under the crate follows the record nearest the middle; the
    // light under it is the sleeve's own colour.
    function centreChanged() {
        var row = centreRow()
        titleLabel.text = row ? albums.titleOf(row.name) : ""
        artistLabel.text = row ? row.artist : ""
        if (row && row.file && row.file !== glowFor) {
            glowFor = row.file
            CoverArt.requestTone(row.file)
        }
    }

    Connections {
        target: CoverArt
        function onToneFound(path, tone) {
            if (path === page.glowFor)
                page.glow = tone.valid ? tone : "transparent"
        }
    }

    // The light the record in the middle throws: rings of its colour fading
    // out, clearing the sleeve on every side.
    Repeater {
        model: 4
        Rectangle {
            required property int index
            readonly property int reach: 52 - index * 14
            visible: !back.visible && albums.count > 0
            x: (page.width - page.recordSize) / 2 + 12 - reach
            y: page.midY - page.recordSize / 2 + 12 - reach
            width: page.recordSize - 24 + 2 * reach
            height: width
            radius: 20 + reach
            color: Qt.rgba(page.glow.r, page.glow.g, page.glow.b, page.glow.a * 0.16)
        }
    }

    PathView {
        id: crate
        anchors.fill: parent
        model: albums
        pathItemCount: 5
        preferredHighlightBegin: 0.5
        preferredHighlightEnd: 0.5
        highlightRangeMode: PathView.StrictlyEnforceRange
        snapMode: PathView.SnapToItem
        highlightMoveDuration: 220
        flickDeceleration: 900
        maximumFlickVelocity: 3000
        dragMargin: width / 2
        interactive: !back.visible
        onCurrentIndexChanged: page.centreChanged()
        onMovementEnded: {
            var row = page.centreRow()
            if (row)
                Config.set("library", "coverflow_album", row.name)
        }

        // Five places a fifth of the way apart -- two above the middle and two
        // below -- mapped onto the offsets above, with the turn and the
        // stacking order going with them; the ends carry the record on its
        // way in or out.
        path: Path {
            startX: crate.width / 2
            startY: page.midY - page.offsets[2] - 43
            PathAttribute { name: "angle"; value: page.lean }
            PathAttribute { name: "depth"; value: 0 }
            PathLine { x: crate.width / 2; y: page.midY - page.offsets[2] }
            PathPercent { value: 0.1 }
            PathAttribute { name: "angle"; value: page.lean }
            PathAttribute { name: "depth"; value: 2 }
            PathLine { x: crate.width / 2; y: page.midY - page.offsets[1] }
            PathPercent { value: 0.3 }
            PathAttribute { name: "angle"; value: page.lean }
            PathAttribute { name: "depth"; value: 5 }
            PathLine { x: crate.width / 2; y: page.midY }
            PathPercent { value: 0.5 }
            PathAttribute { name: "angle"; value: 0 }
            PathAttribute { name: "depth"; value: 10 }
            PathLine { x: crate.width / 2; y: page.midY + page.offsets[1] }
            PathPercent { value: 0.7 }
            PathAttribute { name: "angle"; value: -page.lean }
            PathAttribute { name: "depth"; value: 5 }
            PathLine { x: crate.width / 2; y: page.midY + page.offsets[2] }
            PathPercent { value: 0.9 }
            PathAttribute { name: "angle"; value: -page.lean }
            PathAttribute { name: "depth"; value: 2 }
            PathLine { x: crate.width / 2; y: page.midY + page.offsets[2] + 43 }
            PathPercent { value: 1 }
            PathAttribute { name: "angle"; value: -page.lean }
            PathAttribute { name: "depth"; value: 0 }
        }

        // The record: the card, and on it the artwork or the album glyph. It
        // is the record that turns, so a place whose cover has not arrived
        // shows a blank record rather than somebody else's sleeve.
        delegate: Item {
            id: record
            required property int index
            required property string art
            readonly property real angle: PathView.angle !== undefined ? PathView.angle : 0
            width: page.recordSize
            height: page.recordSize
            z: PathView.depth !== undefined ? PathView.depth : 0

            // Turned about its outer edge: that edge stays as wide as the
            // middle record, the inner one recedes.
            transform: Rotation {
                origin.x: record.width / 2
                origin.y: record.angle > 0 ? 0 : record.height
                axis { x: 1; y: 0; z: 0 }
                angle: -record.angle
            }

            Rectangle {
                anchors.fill: parent
                color: "#26262e"
                IconImage {
                    anchors.centerIn: parent
                    visible: !sleeve.visible
                    source: Look.icon("album")
                    color: Look.dim
                    sourceSize: Qt.size(72, 72)
                }
                Image {
                    id: sleeve
                    anchors.fill: parent
                    visible: status === Image.Ready && implicitWidth > 1
                    source: record.art
                    sourceSize: Qt.size(page.recordSize, page.recordSize)
                    asynchronous: true
                    fillMode: Image.PreserveAspectCrop
                }
                // The light falls off towards the edge turning away.
                Rectangle {
                    anchors.fill: parent
                    opacity: Math.abs(record.angle) / page.lean
                    visible: opacity > 0
                    gradient: Gradient {
                        GradientStop { position: 0; color: record.angle > 0 ? "transparent" : "#50000000" }
                        GradientStop { position: 1; color: record.angle > 0 ? "#50000000" : "transparent" }
                    }
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (record.index === crate.currentIndex)
                        back.show()
                    else
                        crate.currentIndex = record.index
                }
            }
        }
    }

    // The name under the crate.
    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
        width: parent.width - 2 * Look.pad
        spacing: 2
        visible: albums.count > 0
        PlayerMarquee {
            id: titleLabel
            width: parent.width
            centred: true
            font.pixelSize: 22
            active: page.StackView.status === StackView.Active
        }
        Label {
            id: artistLabel
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            color: Look.dim
            font.pixelSize: 17
        }
    }

    Label {
        anchors.centerIn: parent
        width: parent.width - 60
        visible: albums.loaded && albums.count === 0
        text: Look.t("library_empty_note")
        color: Look.dim
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
    }

    // --- The back of the record ----------------------------------------------

    Item {
        id: back
        anchors.fill: parent
        visible: false
        property string album: ""

        function show() {
            var row = page.centreRow()
            if (!row)
                return
            album = row.name
            visible = true
            turn.start()
        }
        function hide() { unturn.start() }

        LibraryModel {
            id: tracks
            kind: 0
            filter: 1
            value: back.album
        }

        // Around the card: a tap turns the record back.
        Rectangle {
            anchors.fill: parent
            color: "#b0000000"
            MouseArea { anchors.fill: parent; onClicked: back.hide() }
        }

        Rectangle {
            id: card
            width: Math.min(380, page.width - 40)
            height: Math.max(120, Math.min(page.height - 60, body.implicitHeight + 36))
            anchors.centerIn: parent
            radius: 16
            color: "#24242c"
            transform: Scale { id: cardScale; origin.x: card.width / 2; xScale: 0 }
            MouseArea { anchors.fill: parent } // a press on the card is not a press on the veil

            ColumnLayout {
                id: body
                anchors.fill: parent
                anchors.margins: 18
                spacing: 4
                Label {
                    Layout.fillWidth: true
                    text: back.album !== "" ? tracks.titleOf(back.album) : ""
                    font.pixelSize: 21
                    font.bold: true
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: tracks.count > 0 ? (tracks.rowAt(0).artist || "") : ""
                    color: Look.dim
                    font.pixelSize: 16
                    elide: Text.ElideRight
                }
                ListView {
                    id: trackList
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(400, tracks.count * 50)
                    Layout.topMargin: 8
                    clip: true
                    model: tracks
                    ScrollIndicator.vertical: ScrollIndicator {}
                    // The running number stands in for artwork the rows do
                    // not carry: the back of one record, not a fragment of the
                    // library.
                    delegate: ItemDelegate {
                        required property int index
                        required property string name
                        width: trackList.width
                        height: 50
                        leftPadding: 0
                        contentItem: RowLayout {
                            spacing: 12
                            Label {
                                Layout.preferredWidth: 26
                                horizontalAlignment: Text.AlignRight
                                text: index + 1
                                color: Look.dim
                                font.pixelSize: 16
                            }
                            Label {
                                Layout.fillWidth: true
                                text: name
                                elide: Text.ElideRight
                                font.pixelSize: 18
                            }
                        }
                        // The queue is this album, so next and previous walk
                        // the record; the album is named to the queue for
                        // "Play albums back to back".
                        onClicked: {
                            if (!tracks.playRow(index))
                                return
                            var view = page.StackView.view
                            if (view)
                                view.pop(null, StackView.Immediate)
                            window.openNowPlaying()
                        }
                    }
                }
            }
        }

        SequentialAnimation {
            id: turn
            NumberAnimation { target: cardScale; property: "xScale"; from: 0; to: 1; duration: 130; easing.type: Easing.OutQuad }
        }
        SequentialAnimation {
            id: unturn
            NumberAnimation { target: cardScale; property: "xScale"; to: 0; duration: 130; easing.type: Easing.InQuad }
            ScriptAction { script: back.visible = false }
        }
    }
}
