import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

ApplicationWindow {
    id: window
    width: App.panelWidth
    height: App.panelHeight
    visible: true
    title: "Sonix"

    Material.theme: Material.Dark
    Material.accent: Material.Teal
    Material.primary: "#1c1c22"
    Material.background: "#101014"

    header: TopBar {
        canGoBack: stack.depth > 1
        title: stack.currentItem && stack.currentItem.title !== undefined ? stack.currentItem.title : ""
        onBack: stack.pop()
    }

    footer: MiniPlayer {
        visible: Player.hasTrack && !(stack.currentItem && stack.currentItem.isNowPlaying === true)
        onOpen: window.openNowPlaying()
    }

    function openNowPlaying() {
        if (stack.currentItem && stack.currentItem.isNowPlaying === true)
            return
        stack.push(Qt.resolvedUrl("NowPlayingPage.qml"))
    }

    // The host build's SONIX_SHOT_PAGE.
    function openShot(page) {
        if (page === "scan")
            Library.scan()
        else if (page === "nowplaying")
            openNowPlaying()
        else if (page === "power")
            powerMenu.open()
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
        stack.push(Qt.resolvedUrl(url), props || {})
    }

    StackView {
        id: stack
        anchors.fill: parent
        initialItem: HomePage {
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
