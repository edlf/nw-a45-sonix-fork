import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonix.Backend

ApplicationWindow {
    id: window
    width: App.panelWidth
    height: App.panelHeight
    visible: true
    title: "Sonix"

    // The user's choices (Settings > Appearance), as the palette the
    // controls' style (style/) draws with. A control or a part of a page
    // sets one of these to differ (palette.accent: Look.warn).
    palette {
        window: Appearance.background
        windowText: Appearance.foreground
        base: Appearance.surface
        alternateBase: Qt.alpha(Appearance.foreground, 0.08) // the rows' hairlines
        text: Appearance.foreground
        button: Appearance.surface
        buttonText: Appearance.foreground
        mid: Appearance.surfacePressed
        accent: Appearance.accent
        highlight: Appearance.accent
        highlightedText: "white"
        placeholderText: Appearance.dim
    }
    font.pixelSize: 16

    header: TopBar {
        canGoBack: stack.depth > 1
        title: stack.currentItem && stack.currentItem.title !== undefined ? stack.currentItem.title : ""
        onBack: window.back()
    }

    footer: MiniPlayer {
        id: miniPlayer
        visible: Player.hasTrack && !Player.receiverActive
                 && !(stack.currentItem && stack.currentItem.isNowPlaying === true)
        onOpen: window.openNowPlaying()
    }

    // Back, from the top bar or the edge swipe: a page with backGuard() may
    // hold it (to ask first, as the USB DAC and Bluetooth receiver pages do);
    // it returns true when it has taken care of leaving.
    function back() {
        var p = stack.currentItem
        if (p && typeof p.backGuard === "function" && p.backGuard())
            return
        if (stack.depth > 1)
            stack.pop()
    }

    function openNowPlaying() {
        // The Bluetooth receiver owns the sound: there is no player to show.
        if (Player.receiverActive)
            return
        if (stack.currentItem && stack.currentItem.isNowPlaying === true)
            return
        if (!pushKept(keptNowPlaying))
            stack.push(Qt.resolvedUrl("NowPlayingPage.qml"))
    }

    // Now Playing and Music, made once and kept: putting one up is then a
    // push of what is there, not 100-300 ms of making it, every visit. They
    // are made in the background a moment after start-up (incubated, a
    // little each frame); until then, or if making one fails, the page is
    // made as any other.
    property Item keptNowPlaying: null
    property Item keptMusic: null
    Item {
        id: keptPages
        anchors.fill: stack
        visible: false
    }
    function keepPage(url, done) {
        var c = Qt.createComponent(Qt.resolvedUrl(url), Component.Asynchronous)
        var make = () => {
            // At the size it will be shown at, so its layout and its list's
            // rows are made now too, not in the first frame it is shown.
            var inc = c.incubateObject(keptPages, { width: keptPages.width, height: keptPages.height })
            if (inc.status === Component.Ready)
                done(inc.object)
            else
                inc.onStatusChanged = (st) => { if (st === Component.Ready) done(inc.object) }
        }
        if (c.status === Component.Ready)
            make()
        else
            c.statusChanged.connect((st) => { if (st === Component.Ready) make() })
    }
    Timer {
        interval: 1500
        running: true
        onTriggered: {
            window.keepPage("NowPlayingPage.qml", (o) => window.keptNowPlaying = o)
            window.keepPage("MusicPage.qml", (o) => window.keptMusic = o)
            window.keepEntry()
        }
    }
    // The keyboard (TextEntry.qml), made once in the same way: askText()
    // puts it up again.
    property var keptEntry: null
    function keepEntry() {
        var c = Qt.createComponent(Qt.resolvedUrl("TextEntry.qml"), Component.Asynchronous)
        var make = () => {
            var inc = c.incubateObject(window, {})
            if (inc.status === Component.Ready)
                keptEntry = inc.object
            else
                inc.onStatusChanged = (st) => { if (st === Component.Ready) keptEntry = inc.object }
        }
        if (c.status === Component.Ready)
            make()
        else
            c.statusChanged.connect((st) => { if (st === Component.Ready) make() })
    }
    // Puts a kept page up: pushed, or, when it is already in the stack
    // below, the pages over it taken off. False when there is none yet.
    function pushKept(page) {
        if (!page)
            return false
        if (page.StackView.index >= 0) {
            stack.pop(page)
            return true
        }
        page.opened()
        stack.push(page)
        return true
    }

    // The host build's SONIX_SHOT_PAGE.
    function openShot(page) {
        if (page === "scan")
            Library.scan()
        else if (page === "nowplaying")
            openNowPlaying()
        else if (page === "power")
            powerMenu.open()
        else if (page.startsWith("repair:"))
            repair.ask(parseInt(page.substring(7)))
        else if (page.startsWith("popup:")) {
            // popup:Name or popup:Name|{"json":"props"}
            var bar = page.indexOf("|")
            popup(page.substring(6, bar < 0 ? page.length : bar) + ".qml",
                  bar < 0 ? {} : JSON.parse(page.substring(bar + 1)))
        }
        else if (page.startsWith("list:"))
            open("ListPage.qml", { title: page, kind: parseInt(page.substring(5)) })
        else if (page.startsWith("play:")) {
            Player.shuffleAll()
            if (page !== "play:mini")
                openNowPlaying()
            else
                open("MusicPage.qml", {})
        }
        else
            open(page + ".qml", {})
    }

    function open(url, props) {
        if (url === "MusicPage.qml" && pushKept(keptMusic))
            return
        if (url === "ListPage.qml" && openKeptList(props || {}))
            return
        stack.push(Qt.resolvedUrl(url), props || {})
    }

    // The library's own lists, as the Music page's tiles open them (all
    // tracks, albums, artists, album artists, genres, years, favourites):
    // made the first time and kept, then put up again (opened() puts it
    // where a new one would open) -- making one is ~200 ms, most of it its
    // first screen of rows. A list
    // narrowed to an album, an artist or the like is made each time.
    property var keptLists: ({})
    // And one album's tracks, filled again with the next album opened
    // while it is not in the stack already.
    property var keptAlbum: null
    function openKeptList(props) {
        if (props.kind === 0 && props.filter === 1 && (props.value || "") !== "")
            return openKeptAlbum(props)
        if ((props.filter || 0) !== 0 || (props.value || "") !== "" || [0, 1, 2, 3, 4, 5, 7].indexOf(props.kind) < 0)
            return false
        var page = keptLists[props.kind]
        if (page) {
            if (props.title)
                page.title = props.title
            return pushKept(page)
        }
        var c = Qt.createComponent(Qt.resolvedUrl("ListPage.qml"))
        if (c.status !== Component.Ready)
            return false
        page = c.createObject(keptPages, Object.assign({ width: keptPages.width, height: keptPages.height }, props))
        if (!page)
            return false
        keptLists[props.kind] = page
        stack.push(page)
        return true
    }
    function openKeptAlbum(props) {
        var page = keptAlbum
        if (page) {
            if (page.StackView.index >= 0)
                return false
            page.refill(props.title || "", props.value)
            stack.push(page)
            return true
        }
        var c = Qt.createComponent(Qt.resolvedUrl("ListPage.qml"))
        if (c.status !== Component.Ready)
            return false
        page = c.createObject(keptPages, Object.assign({ width: keptPages.width, height: keptPages.height }, props))
        if (!page)
            return false
        keptAlbum = page
        stack.push(page)
        return true
    }

    // A pop-up of its own file (a Popup, Dialog, Menu or Drawer): made with
    // props, opened, and destroyed once it has closed. Returns it, to connect
    // to its signals.
    function popup(url, props) {
        var c = Qt.createComponent(Qt.resolvedUrl(url))
        if (c.status !== Component.Ready) {
            console.warn(url, c.errorString())
            return null
        }
        var o = c.createObject(window, props || {})
        o.closed.connect(() => o.destroy())
        o.open()
        return o
    }

    // The menu of a track (or an album, artist, folder, playlist entry):
    // props as TrackMenu.qml takes them.
    function openTrackMenu(props) {
        return popup("TrackMenu.qml", props)
    }

    // Text from the on-screen keyboard: TextEntry.qml. props: title, text,
    // placeholder, password (bool), maxLength; done(text) is called with
    // what was typed, not at all when cancelled.
    function askText(props, done) {
        var e = keptEntry
        if (e && !e.visible) {
            e.answer = done || null
            e.ask(props)
            return e
        }
        var o = popup("TextEntry.qml", props)
        if (o && done)
            o.entered.connect(done)
        return o
    }

    StackView {
        id: stack
        anchors.fill: parent
        initialItem: HomePage {
            // The tiles keep their place when the mini player comes and goes.
            reserve: miniPlayer.visible ? 0 : miniPlayer.height
            onOpenPage: (url, props) => window.open(url, props)
            onOpenNowPlaying: window.openNowPlaying()
        }
    }

    Connections {
        target: App
        function onToast(text) { toast.show(text) }
        function onPowerMenuRequested() { powerMenu.open() }
        function onOpenNowPlaying() { window.openNowPlaying() }
        function onRepairAsked(question) { repair.ask(question) }
        function onRepairClosed() { repair.close() }
        function onScreenshotTaken() { flash.restart() }
    }

    Connections {
        target: Status
        function onVolumeKeyed() { volumePopup.show() }
    }

    // What the shell keeps over every page: the pull-down control centre,
    // the low battery warning, the first-start welcome (ShellOverlays.qml).
    ShellOverlays { id: shellOverlays; anchors.fill: parent }

    Toast { id: toast }
    VolumePopup { id: volumePopup }
    PowerMenu { id: powerMenu }
    RepairDialog { id: repair }

    // The card being checked: over everything, until it is done.
    Rectangle {
        anchors.fill: parent
        parent: Overlay.overlay
        visible: App.cardChecking
        color: "black"
        z: 100
        ColumnLayout {
            anchors.centerIn: parent
            width: parent.width - 60
            spacing: 16
            BusyIndicator { Layout.alignment: Qt.AlignHCenter; running: App.cardChecking }
            Label {
                Layout.fillWidth: true
                text: Look.t("sd_card_repairing")
                font.pixelSize: 24; font.bold: true
                horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                text: Look.t("sd_card_repairing_note")
                color: Look.dim
                horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
            }
        }
    }

    // The screenshot's flash.
    Rectangle {
        id: flashRect
        parent: Overlay.overlay
        anchors.fill: parent
        color: "white"
        opacity: 0
        z: 200
        NumberAnimation on opacity {
            id: flash
            running: false
            from: 1; to: 0; duration: 250; easing.type: Easing.OutQuad
        }
    }
}
