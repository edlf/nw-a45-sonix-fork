import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Now Playing: the sleeve, the track, where it is, and the transport, in one
// of three arrangements (Music settings > Now Playing, Player.layout):
//
//  - Standard: the sleeve as wide as the screen, and under it a block with
//    the title, the star, the format, a bar and the transport.
//  - Waveform: the title and the artist in two pills on one bottom corner of
//    the sleeve, the star in a disc in the other, and the bar turned into the
//    shape of the track, all of it in the sleeve's own colour. For a file on
//    the card only: the shape comes from decoding it.
//  - Studio ("Alternative"): the sleeve smaller in the middle, the title
//    across the top and the format under it, over a blurred copy of the same
//    picture filling the screen.
//
// One set of controls, placed by the arrangement: the title, the star and the
// transport each have behaviour behind them, and a second copy of each would
// be a second place for it to go wrong.
//
// Gestures on the sleeve: right to left pulls the lyrics in (on a track
// without any it says so), left to right puts them away again; with no
// lyrics up, left to right puts the player away. The bar and the buttons stay
// where they are throughout.
Page {
    id: page
    title: Look.t("musicsettings_now_playing")
    readonly property bool isNowPlaying: true
    background: null

    readonly property bool active: StackView.status === StackView.Active

    // --- Geometry ------------------------------------------------------------

    // The sleeve is a square as wide as the screen; the controls get the rest,
    // never less than 240: on a short panel the sleeve gives up the
    // difference. A taller panel spreads what is spare over the rows rather
    // than leaving it empty above and below them: a fifth to each end and a
    // fifth to each of the three gaps.
    readonly property int coverSize: Math.max(64, Math.min(width, height - 240))
    readonly property int menuH: height - coverSize
    readonly property int spare: Math.max(0, menuH - 240)
    readonly property int menuPad: 10 + Math.floor(spare / 5)
    readonly property int menuGap: 12 + Math.floor(spare / 5)

    // Studio keeps only the bar, the clocks and the transport at the bottom;
    // the panel with the sleeve takes the rest of the screen.
    readonly property int studioControlsH: 172 + 2 * (menuGap - 12)
    readonly property int studioBoxH: Math.max(coverSize, height - studioControlsH)
    readonly property int studioMargin: 14
    readonly property int studioHeadTop: 4
    readonly property int studioHeadH: 78
    readonly property int studioCoverTop: studioHeadTop + studioHeadH + 24
    readonly property int studioRoom: studioBoxH - studioCoverTop - 10 - 30 - 10
    // Never wider than 83% of the panel: a sleeve from edge to edge crowds
    // the title above it and reads as the standard arrangement.
    readonly property int studioCoverSize: Math.max(64, Math.min(Math.floor(width * 0.83), studioRoom))
    readonly property int studioCoverY: studioCoverTop + Math.floor((studioRoom - studioCoverSize) / 2)

    // The shape of the track.
    readonly property int waveH: 64
    readonly property int altPad: 16
    readonly property int altFavSize: 64

    // --- Which arrangement --------------------------------------------------

    // The setting says what the user wants for their music; whether what is
    // playing can have it is asked here. Waveform is built around a file on
    // the card; Studio takes whatever is playing.
    readonly property bool studio: Player.layout === 2
    readonly property bool wave: Player.layout === 1 && Player.hasTrack
    readonly property bool hasArt: CoverArt.hasCover

    // The picture the sleeve draws. The page is kept from one visit to the
    // next (Main.qml), and an Image loads whether shown or not: while the
    // page is away and the screen dark, it does not follow the track, so a
    // record changing in the pocket decodes nothing. It catches up when
    // either comes back.
    property string artSource: ""
    function syncArt() {
        if (App.rendering || page.active)
            artSource = CoverArt.source
    }
    Connections {
        target: CoverArt
        function onChanged() { page.syncArt() }
    }
    Connections {
        target: App
        function onRenderingChanged() { page.syncArt() }
    }

    function syncWave() { Player.waveActive = page.wave && page.active }
    onWaveChanged: syncWave()
    onActiveChanged: { syncWave(); syncHold() }

    // --- Colours ------------------------------------------------------------

    function luma(c) { return (c.r * 299 + c.g * 587 + c.b * 114) / 1000 * 255 }

    // The sleeve's colour with its strength cut to `sat` per cent of the
    // distance from grey and its brightness moved to `want` (0..255). The hue
    // is kept and everything else is pinned, so every album looks like the
    // same player rather than like a different skin.
    function shaped(c, sat, want) {
        var r = c.r * 255, g = c.g * 255, b = c.b * 255
        var grey = (r * 299 + g * 587 + b * 114) / 1000
        r = grey + (r - grey) * sat / 100
        g = grey + (g - grey) * sat / 100
        b = grey + (b - grey) * sat / 100
        var l = (r * 299 + g * 587 + b * 114) / 1000
        if (l > want && l > 0) {
            r = r * want / l; g = g * want / l; b = b * want / l
        } else if (l < want && l < 255) {
            var step = (want - l) * 255 / (255 - l)
            r += (255 - r) * step / 255
            g += (255 - g) * step / 255
            b += (255 - b) * step / 255
        }
        return Qt.rgba(r / 255, g / 255, b / 255, 1)
    }

    readonly property color baseTone: CoverArt.hasTone ? CoverArt.tone : Material.accent
    // What the pills and the disc are filled with, and the mark the shape of
    // the track is drawn in.
    readonly property color altSurface: shaped(baseTone, 34, 58)
    readonly property color altMark: shaped(baseTone, 72, 196)
    readonly property color altInk: luma(altSurface) > 140 ? "#1a1a1a" : "white"
    // The accent of the moment: the sleeve's colour in Waveform, and in the
    // other two as well when the setting asks for it and there is a sleeve.
    readonly property color accent: (wave || (Player.coverAccent && CoverArt.hasTone)) ? altMark : Material.accent
    // The words and the controls are light only in Studio over the blurred
    // picture; elsewhere they are on the page's own colour.
    readonly property bool lightChrome: studio && hasArt
    readonly property color ink: lightChrome ? "white" : Material.foreground
    readonly property color inkDim: lightChrome ? Qt.rgba(200 / 255, 200 / 255, 200 / 255, 1) : Look.dim
    readonly property color pageColour: Material.background
    // What the words fade into at the column's ends: the darkened sleeve,
    // or whatever surface is behind them without one.
    readonly property color fadeColour: hasArt ? "#cc000000" : studio ? pageColour : "#26262e"

    // --- Where playback is ---------------------------------------------------

    // The poll asks the playback thread where it is a few times a second; in
    // between, the position is worked out from the clock (playback runs in
    // real time), so the bar and the shape of the track move smoothly.
    property real pos: Player.position
    readonly property bool seeking: seekSlider.pressed
    // In whole pixels of the bar: a bar that moves by a fraction of a pixel
    // is a frame drawn for nothing, four times a second from the poll alone.
    readonly property real fraction: {
        if (Player.duration <= 0)
            return 0
        var w = Math.max(1, seekArea.width)
        return Math.round(Math.max(0, Math.min(1, pos / Player.duration)) * w) / w
    }
    readonly property real shownSeconds: seeking ? seekSlider.value * Player.duration : pos

    Connections {
        target: Player
        function onPositionChanged() {
            // Away, the page has nothing to keep up: opened() catches up.
            if (!page.active)
                return
            if (!page.seeking)
                page.pos = Player.position
            page.follow(page.pos)
        }
        function onTrackChanged() {
            page.settleLyrics()
        }
        function onLyricsWantedChanged() { page.settleLyrics() }
    }

    // As often as the bar moves by a pixel -- once in most of a second on a
    // song of a few minutes, where the poll alone would do -- and every 60 ms
    // while synced words are on show, so a line lights up when it is sung.
    Timer {
        interval: page.lyricsProgress > 0 ? 60
                  : Math.max(60, Math.min(1000, Player.duration * 1000 / Math.max(1, seekArea.width)))
        repeat: true
        running: App.rendering && page.active && Player.playing && Player.duration > 0 && !page.seeking
        onTriggered: {
            var s = Player.position + (Date.now() - Player.positionTime) / 1000
            page.pos = Math.min(s, Player.duration)
            page.follow(page.pos)
        }
    }

    // --- Lyrics state ---------------------------------------------------------

    // 0 the sleeve, 1 the words. Moved by the finger, or by slideTo().
    property real lyricsProgress: 0
    // On screen: wanted, a file playing, and the file has words. While the
    // words of a new track are still being read it stays as it was, so a
    // track change does not take the page down and up again.
    property bool lyricsNow: false
    property int lit: -1          // the line drawn as being sung
    property bool centred: false  // the lit line is where it belongs
    property real userUntil: 0    // a finger is reading: no following till then
    property int tapMs: -1        // a line tapped: where it plays from...
    property real tapUntil: 0     // ...and until when the column waits for it
    readonly property bool lyricsReady: Lyrics.loaded && Lyrics.path === Player.path

    NumberAnimation {
        id: slide
        target: page; property: "lyricsProgress"
        duration: 220; easing.type: Easing.OutQuad
    }

    function slideTo(p) {
        slide.stop()
        if (lyricsProgress === p)
            return
        slide.from = lyricsProgress
        slide.to = p
        slide.start()
    }

    function settleLyrics() {
        var allowed = Player.lyricsWanted && Player.hasTrack
        var now = lyricsNow
        if (!allowed)
            now = false
        else if (lyricsReady)
            now = Lyrics.hasWords
        if (now === lyricsNow)
            return
        lyricsNow = now
        if (!swipe.active)
            slideTo(now ? 1 : 0)
        if (now) {
            centred = false
            follow(pos)
        }
    }

    // Brings the page up, or puts it away, and remembers it either way: it
    // stays up from one track to the next.
    function commitLyrics(on) {
        Player.lyricsWanted = on
        settleLyrics()
        slideTo(lyricsNow ? 1 : 0)
    }

    Connections {
        target: Lyrics
        function onChanged() {
            page.lit = -1
            page.centred = false
            page.userUntil = 0
            lyricsView.contentY = lyricsView.originY
            page.settleLyrics()
            page.follow(page.pos)
        }
    }

    // The line being sung, lit and held in the middle of the column. Once a
    // finger has scrolled the words, the column comes back to it a few
    // seconds after the finger stops -- or, with the music paused, once it
    // plays again.
    function follow(seconds) {
        if (lyricsProgress <= 0 || !Lyrics.synced || !lyricsReady || Lyrics.lines.length === 0)
            return
        var ms = seconds * 1000
        if (tapMs >= 0) {
            // Until the player reports a position near the tapped line, the
            // one it reports is from before the jump.
            if (Date.now() < tapUntil && Math.abs(ms - tapMs) > 1500)
                return
            tapMs = -1
        }
        var line = Lyrics.lineAt(seconds)
        if (line !== lit) {
            lit = line
            centred = false
        }
        if (centred)
            return
        if (userUntil > 0 && (Date.now() < userUntil || !Player.playing))
            return
        userUntil = 0
        centred = true
        centreOn(line >= 0 ? line : 0)
    }

    // Brings line `i` to the middle of the column, always in the same short
    // time whatever the distance, so the words step up like a typewriter's
    // paper.
    function centreOn(i) {
        var item = lyricsView.itemAtIndex(i)
        if (!item) {
            lyricsView.positionViewAtIndex(i, ListView.Center)
            return
        }
        var to = item.y + item.height / 2 - lyricsView.height / 2
        to = Math.max(lyricsView.originY, Math.min(to, lyricsView.originY + lyricsView.contentHeight - lyricsView.height))
        step.stop()
        if (Math.abs(to - lyricsView.contentY) < 1)
            return
        step.from = lyricsView.contentY
        step.to = to
        step.start()
    }

    NumberAnimation {
        id: step
        target: lyricsView; property: "contentY"
        duration: 320; easing.type: Easing.OutQuad
    }

    // Words being read are not an idle screen.
    function syncHold() { Player.holdScreenForView(page.active && page.lyricsProgress > 0) }
    onLyricsProgressChanged: {
        syncHold()
        if (lyricsProgress > 0 && !centred)
            follow(pos)
    }

    // Each time the page is put up (Main.qml keeps one and pushes it again):
    // what a page made afresh would start from.
    function opened() {
        slide.stop()
        lyricsNow = Player.lyricsWanted && Player.hasTrack && lyricsReady && Lyrics.hasWords
        lyricsProgress = lyricsNow ? 1 : 0
        centred = false
        pos = Player.position
        syncArt()
        syncWave()
        follow(pos)
    }
    Component.onCompleted: opened()
    Component.onDestruction: {
        Player.waveActive = false
        Player.holdScreenForView(false)
    }

    // --- Pieces shared by the arrangements -------------------------------------

    component StarButton: ToolButton {
        id: star
        property color idle: Qt.rgba(150 / 255, 150 / 255, 150 / 255, 1)
        enabled: Player.hasTrack
        icon.source: Look.icon(Player.favourite ? "star-filled" : "star")
        icon.width: 28; icon.height: 28
        // Filled, the star keeps its yellow on every arrangement: that says
        // "favourite" rather than "here is the album's colour again".
        icon.color: Player.favourite ? "#f6d32d" : idle
        // No notice: the star filling in is the whole feedback.
        onClicked: Player.toggleFavourite()
    }

    component MoreButton: ToolButton {
        implicitWidth: 56; implicitHeight: 56
        enabled: Player.hasTrack
        icon.source: Look.icon("ellipsis-vertical")
        icon.color: Qt.rgba(150 / 255, 150 / 255, 150 / 255, 1)
    }

    // The track menu (the library group's TrackMenu.qml): no path means the
    // track playing.
    function openMenu() { window.openTrackMenu({}) }

    // --- Studio's background -------------------------------------------------

    // The sleeve blurred behind the whole screen: the picture asked for tiny
    // and drawn large, which the GPU's filtering turns into a blur, then
    // dimmed so the words over it read.
    Image {
        id: studioBackdrop
        anchors.fill: parent
        visible: page.studio && page.hasArt && status === Image.Ready
        source: page.studio ? page.artSource : ""
        sourceSize: Qt.size(24, 24)
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        smooth: true
    }
    Rectangle {
        anchors.fill: parent
        visible: studioBackdrop.visible
        color: "#a0000000"
    }

    // --- The sleeve ----------------------------------------------------------

    Item {
        id: coverPanel
        width: page.width
        height: page.studio ? page.studioBoxH : page.coverSize

        // Standard and Waveform: the picture across the whole width, on a
        // panel that is always there, so the layout does not jump between a
        // track with a cover and one without.
        Rectangle {
            anchors.fill: parent
            visible: !page.studio
            color: "#26262e"
        }
        IconImage {
            id: placeholder
            anchors.centerIn: parent
            visible: !page.studio && !sleeve.visible
            source: Look.icon("music-note")
            color: Look.dim
            sourceSize: Qt.size(96, 96)
            // What has no picture to darken goes out to the left as the words
            // come in.
            transform: Translate { x: -page.width * page.lyricsProgress }
        }
        Image {
            id: sleeve
            anchors.fill: parent
            visible: !page.studio && page.hasArt && status === Image.Ready
            source: page.studio ? "" : page.artSource
            sourceSize: Qt.size(480, 480)
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
        }
        // The sleeve stays where it is under the words, darkened: put on in
        // one step when they start to come in, not faded with the finger.
        Rectangle {
            anchors.fill: sleeve
            visible: sleeve.visible && page.lyricsProgress > 0
            color: "#99000000"
        }

        // Waveform: the title and the artist in a pill each (each only as wide
        // as its own words, and each scrolling on its own), stacked at the
        // foot of the sleeve; the star in a disc in the other corner.
        Column {
            id: pills
            visible: page.wave
            x: page.altPad
            anchors.bottom: parent.bottom
            anchors.bottomMargin: page.altPad
            spacing: 6
            transform: Translate { x: -page.width * page.lyricsProgress }
            readonly property real room: page.width - 2 * page.altPad - page.altFavSize - 2 * 18 - 24

            Rectangle {
                color: page.altSurface
                width: titlePill.width + 36
                height: titlePill.height + 16
                PlayerMarquee {
                    id: titlePill
                    x: 18; y: 8
                    width: implicitWidth
                    maxWidth: pills.room
                    text: Player.hasTrack ? Player.title : Look.t("player_no_track_loaded")
                    color: page.altInk
                    font.pixelSize: 24
                    active: page.active
                }
            }
            // No pill at all without an artist: an empty pill is a blank
            // lozenge on the sleeve for no reason.
            Rectangle {
                visible: Player.artist !== ""
                color: page.altSurface
                width: artistPill.width + 36
                height: artistPill.height + 16
                PlayerMarquee {
                    id: artistPill
                    x: 18; y: 8
                    width: implicitWidth
                    maxWidth: pills.room
                    text: Player.artist
                    color: Qt.rgba(page.altInk.r, page.altInk.g, page.altInk.b, 0.8)
                    font.pixelSize: 20
                    active: page.active
                }
            }
        }
        Rectangle {
            visible: page.wave && page.lyricsProgress < 1
            width: page.altFavSize; height: page.altFavSize
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: page.altPad
            color: page.altSurface
            transform: Translate { x: -page.width * page.lyricsProgress }
            // The button is the whole disc: that is what a finger aims at.
            StarButton {
                anchors.fill: parent
                idle: page.altInk
            }
        }

        // Studio: the title and the artist across the top, between the left
        // edge and the ellipsis, which moves here beside the title it is
        // about; the sleeve in the middle; the format under it.
        Item {
            id: studioHead
            visible: page.studio
            x: page.studioMargin
            y: page.studioHeadTop
            width: page.width - 2 * page.studioMargin
            height: page.studioHeadH
            Column {
                anchors.centerIn: parent
                width: parent.width - 2 * 68
                spacing: 4
                PlayerMarquee {
                    width: parent.width
                    centred: true
                    text: Player.hasTrack ? Player.title : Look.t("player_no_track_loaded")
                    color: page.ink
                    font.pixelSize: 24
                    active: page.active
                }
                PlayerMarquee {
                    width: parent.width
                    centred: true
                    visible: text !== ""
                    text: Player.artist
                    color: page.inkDim
                    font.pixelSize: 20
                    active: page.active
                }
            }
            MoreButton {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                onClicked: page.openMenu()
            }
        }
        // The same square stands in when the track has no artwork, so the
        // arrangement keeps its shape rather than leaving a bare screen.
        Rectangle {
            visible: page.studio && !studioSleeve.visible
            x: (page.width - page.studioCoverSize) / 2
            y: page.studioCoverY
            width: page.studioCoverSize; height: width
            color: "#26262e"
            transform: Translate { x: -page.width * page.lyricsProgress }
            IconImage {
                anchors.centerIn: parent
                source: Look.icon("music-note")
                color: Look.dim
                sourceSize: Qt.size(96, 96)
            }
        }
        Image {
            id: studioSleeve
            visible: page.studio && page.hasArt && status === Image.Ready
            x: (page.width - page.studioCoverSize) / 2
            y: page.studioCoverY
            width: page.studioCoverSize; height: width
            source: page.studio ? page.artSource : ""
            sourceSize: Qt.size(480, 480)
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            Rectangle {
                anchors.fill: parent
                visible: page.lyricsProgress > 0
                color: "#99000000"
            }
        }
        // The quality mark and the format line: "16/44.1 FLAC", "320 kbps
        // MP3", "DSD256". The marks carry their own colours.
        Row {
            visible: page.studio
            anchors.horizontalCenter: parent.horizontalCenter
            y: page.studioCoverY + page.studioCoverSize + 10
            height: 30
            spacing: 8
            transform: Translate { x: -page.width * page.lyricsProgress }
            Image {
                anchors.verticalCenter: parent.verticalCenter
                visible: Player.qualityIcon !== ""
                source: Player.qualityIcon !== "" ? Look.icon(Player.qualityIcon) : ""
                sourceSize: Qt.size(24, 24)
            }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: Player.format
                color: page.inkDim
                font.pixelSize: 18
            }
        }

        // --- The words ------------------------------------------------------

        // Where the page goes: in Studio from under the head to above the
        // controls, over the sleeve; with the shape of the track from under
        // the head that takes the names; in the standard arrangement over the
        // whole square.
        Item {
            id: lyricsPane
            readonly property int paneTop: page.wave || page.studio ? page.studioHeadTop + page.studioHeadH + 6 : 12
            readonly property int restX: page.studio ? page.studioMargin : 0
            readonly property int viewX: page.studio ? 0 : page.studioMargin
            visible: page.lyricsProgress > 0
            x: restX + (coverPanel.width - restX) * (1 - page.lyricsProgress)
            y: paneTop
            width: page.studio ? page.width - 2 * page.studioMargin : page.width
            height: (page.studio ? page.studioBoxH - 10 : coverPanel.height) - paneTop

            ListView {
                id: lyricsView
                x: lyricsPane.viewX
                width: parent.width - 2 * x
                height: parent.height
                model: page.lyricsReady ? Lyrics.lines : []
                clip: true // the words end where the column does, not over the controls
                spacing: 16
                cacheBuffer: 4000
                boundsBehavior: Flickable.StopAtBounds
                // Timed lines have room above the first and below the last,
                // so either can be brought to the middle; untimed ones read
                // from the top.
                header: Item { width: 1; height: Lyrics.synced ? lyricsView.height / 2 - 20 : 28 }
                footer: Item { width: 1; height: Lyrics.synced ? lyricsView.height / 2 - 20 : 56 }

                delegate: Label {
                    required property string modelData
                    required property int index
                    readonly property bool isLit: index === page.lit
                    width: lyricsView.width
                    text: modelData !== "" ? modelData : " "
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                    font.pixelSize: 24
                    color: isLit ? page.accent : (page.hasArt ? "white" : Material.foreground)
                    opacity: !Lyrics.synced || isLit ? 1 : 0.4

                    // A tap on a timed line plays from where it is sung. A
                    // swipe that started here is not a tap: the swipe takes
                    // the press away.
                    MouseArea {
                        anchors.fill: parent
                        anchors.bottomMargin: -lyricsView.spacing // the gap belongs to the line above
                        enabled: Lyrics.synced
                        onClicked: {
                            var ms = Lyrics.times[index]
                            if (ms === undefined || ms < 0)
                                return
                            Player.seek(ms / 1000)
                            page.userUntil = 0
                            page.centred = false
                            page.pos = ms / 1000
                            page.follow(ms / 1000)
                            page.tapMs = ms
                            page.tapUntil = Date.now() + 2000
                        }
                    }
                }

                // A finger, not the column following the music: it takes over
                // for a few seconds.
                onMovementStarted: {
                    step.stop()
                    page.userUntil = Date.now() + 4000
                    page.centred = false
                }
            }

            // The column fades out at its top and bottom edges.
            Rectangle {
                width: parent.width; height: 56
                gradient: Gradient {
                    GradientStop { position: 0; color: page.fadeColour }
                    GradientStop { position: 1; color: "transparent" }
                }
            }
            Rectangle {
                width: parent.width; height: 56
                anchors.bottom: lyricsView.bottom
                gradient: Gradient {
                    GradientStop { position: 0; color: "transparent" }
                    GradientStop { position: 1; color: page.fadeColour }
                }
            }

            Label {
                x: lyricsView.x
                width: lyricsView.width
                y: lyricsView.height / 2 - 20
                visible: page.lyricsReady && !Lyrics.hasWords
                text: Look.t("lyrics_none")
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 22
                color: "white"
                opacity: 0.7
            }
        }

        // With the shape of the track the names are pills on the sleeve, so
        // they go with it, and come up at the top, with the star, once the
        // words are in.
        Item {
            visible: page.wave && page.lyricsProgress >= 1
            x: page.studioMargin
            y: page.studioHeadTop
            width: page.width - 2 * page.studioMargin
            height: page.studioHeadH
            Column {
                anchors.centerIn: parent
                width: parent.width - 2 * 68
                spacing: 4
                PlayerMarquee {
                    width: parent.width
                    centred: true
                    text: Player.title
                    color: page.hasArt ? "white" : Material.foreground
                    font.pixelSize: 24
                    active: page.active
                }
                PlayerMarquee {
                    width: parent.width
                    centred: true
                    text: Player.artist
                    color: page.hasArt ? Qt.rgba(200 / 255, 200 / 255, 200 / 255, 1) : Look.dim
                    font.pixelSize: 20
                    active: page.active
                }
            }
            StarButton {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: 56; implicitHeight: 56
            }
        }

        // --- The swipes ------------------------------------------------------

        // Over everything on the sleeve, taking nothing on a press: buttons,
        // the words' scrolling and their taps all still work, and only a
        // sideways movement makes it take over.
        Item {
            anchors.fill: parent
            DragHandler {
                id: swipe
                target: null
                yAxis.enabled: false
                property string mode: ""
                property real dx: 0

                onActiveChanged: {
                    if (active) {
                        dx = activeTranslation.x
                        if (page.lyricsNow)
                            mode = dx > 0 ? "words-out" : ""
                        else if (dx < 0)
                            mode = !Player.hasTrack || !page.lyricsReady ? ""
                                 : Lyrics.hasWords ? "words-in" : "ask"
                        else
                            mode = "close"
                        if (mode === "words-in" || mode === "words-out") {
                            slide.stop()
                            if (mode === "words-in") {
                                page.centred = false
                                page.lyricsProgress = 0.001
                                page.follow(page.pos)
                            }
                        }
                        return
                    }
                    // Let go: the page comes or goes once the finger has
                    // carried it a quarter of the way; short of it, it goes
                    // back.
                    var far = Math.abs(dx) > page.width / 4
                    if (mode === "words-in")
                        page.commitLyrics(far)
                    else if (mode === "words-out")
                        page.commitLyrics(!far)
                    else if (mode === "ask") {
                        if (far)
                            App.toast(Look.t("lyrics_none"))
                    } else if (mode === "close") {
                        if (Math.abs(dx) > page.width / 3 && page.StackView.view)
                            page.StackView.view.pop()
                    }
                    mode = ""
                }
                onActiveTranslationChanged: {
                    if (!active)
                        return
                    dx = activeTranslation.x
                    var moved = dx / page.width
                    if (mode === "words-in")
                        page.lyricsProgress = Math.max(0.001, Math.min(1, -moved))
                    else if (mode === "words-out")
                        page.lyricsProgress = Math.max(0, Math.min(1, 1 - moved))
                }
            }
        }
    }

    // --- The controls ---------------------------------------------------------

    ColumnLayout {
        id: controls
        x: Look.pad
        width: page.width - 2 * Look.pad
        y: page.studio ? page.height - implicitHeight - 10
                       : page.coverSize + Math.max(0, (page.menuH - implicitHeight) / 2)
        spacing: page.menuGap

        // The title and the artist, and beside them the star over the format.
        RowLayout {
            id: songRow
            visible: !page.studio && !page.wave
            Layout.fillWidth: true
            spacing: 10
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                PlayerMarquee {
                    Layout.fillWidth: true
                    text: Player.hasTrack ? Player.title : Look.t("player_no_track_loaded")
                    color: page.ink
                    font.pixelSize: 25
                    active: page.active
                }
                PlayerMarquee {
                    Layout.fillWidth: true
                    text: Player.artist
                    color: page.inkDim
                    font.pixelSize: 21
                    active: page.active
                }
            }
            ColumnLayout {
                spacing: 2
                StarButton {
                    Layout.alignment: Qt.AlignRight
                    implicitWidth: 48; implicitHeight: 44
                }
                Label {
                    Layout.alignment: Qt.AlignRight
                    text: Player.format
                    color: page.inkDim
                    font.pixelSize: 17
                }
            }
        }

        // The progress bar: flat and square, the played part in the accent,
        // no knob, with a touch area well past the line. In Waveform it is
        // laid over the shape of the track, every part of it drawn as
        // nothing: what is seen is the waveform, what is dragged is the
        // slider.
        Item {
            id: seekArea
            Layout.fillWidth: true
            Layout.preferredHeight: page.wave ? page.waveH : 6

            Item {
                id: waveBox
                anchors.fill: parent
                visible: page.wave
                // The bars all start at the same place and are all the same
                // width; wide and well apart with rounded ends, so a silent
                // stretch is a row of dots rather than a comb of hairlines.
                readonly property int barW: Math.max(1, Math.floor(width / 48))
                readonly property int barsX: Math.floor((width - barW * 48) / 2)
                readonly property int solid: Math.max(1, barW - 3)
                readonly property int reach: Math.max(3, Math.floor(height / 2 - 1 - solid / 2))
                readonly property real playedPx: barsX + page.fraction * barW * 48
                readonly property real shownPx: page.seeking ? barsX + seekSlider.value * barW * 48 : playedPx

                Repeater {
                    model: 48
                    Rectangle {
                        required property int index
                        readonly property int value: index < Player.waveReady ? Player.wave[index] : 0
                        readonly property int half: Math.max(3, Math.floor(value * waveBox.reach / 255))
                        x: waveBox.barsX + index * waveBox.barW
                        y: waveBox.height / 2 - half
                        width: waveBox.solid
                        height: 2 * half + 1
                        radius: width / 2
                        color: Qt.rgba(page.altMark.r, page.altMark.g, page.altMark.b, 80 / 255)
                    }
                }
                // The part already played, lit up to the playhead rather than a
                // bar at a time.
                Item {
                    width: Math.max(0, waveBox.shownPx)
                    height: parent.height
                    clip: true
                    Repeater {
                        model: 48
                        Rectangle {
                            required property int index
                            readonly property int value: index < Player.waveReady ? Player.wave[index] : 0
                            readonly property int half: Math.max(3, Math.floor(value * waveBox.reach / 255))
                            visible: x < waveBox.shownPx
                            x: waveBox.barsX + index * waveBox.barW
                            y: waveBox.height / 2 - half
                            width: waveBox.solid
                            height: 2 * half + 1
                            radius: width / 2
                            color: page.altMark
                        }
                    }
                }
            }

            Slider {
                id: seekSlider
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: page.wave ? page.waveH : 6 + 2 * 16
                padding: 0
                from: 0; to: 1
                enabled: Player.hasTrack && Player.duration > 0
                Binding on value { when: !seekSlider.pressed; value: page.fraction; restoreMode: Binding.RestoreNone }
                onPressedChanged: {
                    if (pressed || Player.duration <= 0)
                        return
                    page.pos = value * Player.duration
                    Player.seek(page.pos)
                }
                background: Item {
                    visible: !page.wave
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width; height: 6
                        color: Qt.rgba(Look.dim.r, Look.dim.g, Look.dim.b, 0.3)
                    }
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: seekSlider.visualPosition * parent.width; height: 6
                        color: page.accent
                    }
                }
                handle: Item {}
            }
        }

        // Elapsed and total time under the two ends of the bar -- the left one
        // previews where a drag would land -- and between them where this track
        // sits in the queue (a tap opens the queue), and the sleep timer while
        // it is on.
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 28
            Label {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: Look.time(page.shownSeconds)
                color: page.ink
                font.pixelSize: 20
            }
            Row {
                anchors.centerIn: parent
                spacing: 14
                Label {
                    id: queueLabel
                    anchors.verticalCenter: parent.verticalCenter
                    visible: Player.queueCount > 1 && Player.queueEntry >= 0
                    text: (Player.queueEntry + 1) + "/" + Player.queueCount
                    color: page.inkDim
                    font.pixelSize: 17
                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -12
                        onClicked: window.open("QueuePage.qml")
                    }
                }
                Item {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: Player.sleepEnabled
                    width: sleepChip.implicitWidth
                    height: sleepChip.implicitHeight
                  Row {
                    id: sleepChip
                    spacing: 4
                    IconImage {
                        anchors.verticalCenter: parent.verticalCenter
                        source: Look.icon("sleep-timer-music")
                        color: page.inkDim
                        sourceSize: Qt.size(18, 18)
                        opacity: Player.sleepRunning ? 1 : 0.5
                    }
                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        text: Player.sleepRunning ? Look.time(Player.sleepRemaining)
                                                  : Look.time(Player.sleepMinutes * 60)
                        color: page.inkDim
                        font.pixelSize: 17
                    }
                  }
                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -12
                        onClicked: window.popup("SleepTimerDialog.qml")
                    }
                }
            }
            Label {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: Look.time(Player.duration)
                color: page.ink
                font.pixelSize: 20
            }
        }

        // The transport, with the repeat/shuffle mode parked on the left and
        // the track menu on the right (in Studio the star takes that corner and
        // the menu goes up beside the title).
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 84

            ToolButton {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: 56; implicitHeight: 56
                // Normal, loop the queue, loop the track, shuffle once
                // through, shuffle round and round.
                icon.source: Look.icon(["repeat-off", "repeat", "repeat-1", "shuffle", "shuffle-repeat"][Player.mode] || "repeat-off")
                icon.width: 28; icon.height: 28
                icon.color: Player.mode === 0 ? Qt.rgba(100 / 255, 100 / 255, 100 / 255, 1) : page.accent
                onClicked: Player.cycleMode()
            }

            Row {
                anchors.centerIn: parent
                spacing: 8
                ToolButton {
                    anchors.verticalCenter: parent.verticalCenter
                    implicitWidth: 76; implicitHeight: 76
                    icon.source: Look.icon("skip-back")
                    icon.width: 34; icon.height: 34
                    icon.color: page.ink
                    // Near the start: the track before. Further in: this one
                    // from the top.
                    onClicked: Player.previous()
                }
                // Play and pause are one control in two states, on a disc of
                // the accent with the glyph cut out of it in the page's colour.
                RoundButton {
                    id: play
                    anchors.verticalCenter: parent.verticalCenter
                    implicitWidth: 84; implicitHeight: 84
                    icon.source: Look.icon(Player.playing ? "pause" : "play")
                    icon.width: 38; icon.height: 38
                    icon.color: page.pageColour
                    background: Rectangle {
                        radius: width / 2
                        color: play.down ? Qt.darker(page.accent, 1.2) : page.accent
                    }
                    onClicked: Player.playPause()
                }
                ToolButton {
                    anchors.verticalCenter: parent.verticalCenter
                    implicitWidth: 76; implicitHeight: 76
                    icon.source: Look.icon("skip-forward")
                    icon.width: 34; icon.height: 34
                    icon.color: page.ink
                    onClicked: Player.next()
                }
            }

            MoreButton {
                onClicked: page.openMenu()
                visible: !page.studio
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
            }
            StarButton {
                visible: page.studio
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: 56; implicitHeight: 56
                idle: page.inkDim
            }
        }
    }
}
