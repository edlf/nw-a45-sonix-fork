import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// The pull-down control centre: a sheet as tall as the screen with two cards,
// the round quick buttons over the brightness, and what is playing with its
// transport. The status bar pulls it down (TopBar.qml through ShellOverlays),
// following the finger; a drag up anywhere on it, or a tap on its handle at the
// foot, puts it away. A round button: a tap switches it, a hold opens its page.
//
// The first eight buttons are on the card. With more, a handle under the
// slider stretches the card over the now-playing one to show the rest.
Item {
    id: sheet
    // 0 open, -height parked above the screen.
    property real offset: -height
    readonly property bool shown: offset > -height
    readonly property bool isOpen: state === "open"
    property bool expanded: false

    visible: shown
    y: offset

    // While up, the buttons follow what they switch.
    Binding { target: QuickPanel; property: "open"; value: sheet.shown && App.rendering }

    NumberAnimation {
        id: slide
        target: sheet
        property: "offset"
        duration: 180
        easing.type: Easing.OutCubic
    }

    function open() {
        if (QuickPanel.blocked)
            return
        expanded = false
        state = "open"
        slide.to = 0
        slide.restart()
    }
    function close() {
        state = ""
        slide.to = -height
        slide.restart()
    }

    // Following the finger: begin takes the sheet wherever it is, update moves
    // it by the finger's travel, end animates to whichever end is nearer -- or
    // the way it was flicked.
    property real dragFrom: 0
    property real lastDy: 0
    property real velocity: 0
    property double lastTime: 0
    function dragBegin() {
        if (QuickPanel.blocked)
            return false
        slide.stop()
        dragFrom = offset
        lastDy = 0
        velocity = 0
        lastTime = Date.now()
        return true
    }
    function dragUpdate(dy) {
        var now = Date.now()
        if (now > lastTime)
            velocity = (dy - lastDy) * 1000 / (now - lastTime)
        lastDy = dy
        lastTime = now
        offset = Math.max(-height, Math.min(0, dragFrom + dy))
    }
    function dragEnd() {
        // A flick decides by its direction; a slow drag by how far it got
        // (180 px is a quarter of the shorter panel, 120 to put it away).
        var travelled = offset - dragFrom
        if (Math.abs(lastDy) >= 24 && Math.abs(velocity) >= 400)
            velocity > 0 ? open() : close()
        else if (dragFrom < -height / 2)
            travelled >= 180 ? open() : close()
        else
            -travelled >= 120 ? close() : open()
    }

    // A page from a hold: the sheet goes away first.
    function openPage(url) {
        close()
        var c = Qt.createComponent(Qt.resolvedUrl(url))
        if (c.status !== Component.Ready)
            return
        if (stack.currentItem && stack.currentItem.objectName === url)
            return
        window.open(url, { objectName: url })
    }

    readonly property var pages: ["WifiPage.qml", "BluetoothPage.qml", "EqPage.qml", "CrossfadePage.qml",
                                  "PeqPage.qml", "MusicPlaybackSettingsPage.qml", "CrossfadePage.qml"]

    // Under the status bar, which stays in sight over the sheet: the strip
    // above is left clear.
    Rectangle {
        y: Look.barHeight
        width: parent.width
        height: parent.height - Look.barHeight
        color: Appearance.background
    }

    // The upward half of the gesture, from anywhere on the sheet; a drag down
    // on it stretches the card when there is more to show. A handler on the
    // sheet itself and not a MouseArea under the cards: it sees the presses
    // that start on a button, the slider or the transport too, and takes them
    // over once the finger moves up or down, so the sheet closes wherever it
    // is pushed. A tap still goes to what is under the finger.
    // In the window's coordinates: the sheet moves under the finger.
    DragHandler {
        id: closeDrag
        target: null
        xAxis.enabled: false
        property bool moving: false
        property real startY: 0
        readonly property real dy: centroid.scenePosition.y - startY
        onActiveChanged: {
            if (active) {
                var down = centroid.scenePosition.y > centroid.scenePressPosition.y
                // From where the drag took hold, so the sheet does not jump
                // by the threshold.
                startY = centroid.scenePosition.y
                moving = false
                if (down && controls.extra > 0 && !sheet.expanded) {
                    sheet.expanded = true
                    return
                }
                if (!down && sheet.expanded) {
                    sheet.expanded = false
                    return
                }
                moving = sheet.dragBegin()
                return
            }
            if (moving && sheet.offset < 0)
                sheet.dragEnd()
            else if (moving)
                sheet.open()
            moving = false
        }
        onDyChanged: if (active && moving) sheet.dragUpdate(Math.min(0, dy))
    }
    // The sheet's own presses stop here, short of the page under it; the
    // handler above still sees them.
    MouseArea {
        y: Look.barHeight
        width: parent.width
        height: parent.height - Look.barHeight
    }

    readonly property int cardW: width - 2 * Look.pad
    readonly property int cardTop: Look.barHeight + 12
    readonly property int cardH: Math.max(160, (height - cardTop - 52 - 16) / 2)

    // --- The quick controls ---
    Rectangle {
        id: controls
        z: 1
        x: Look.pad
        y: sheet.cardTop
        width: sheet.cardW
        readonly property int inUse: QuickPanel.inUse.length
        readonly property int extra: Math.max(0, inUse - 8)
        readonly property int extraH: Math.ceil(extra / 4) * (88 + 14)
        height: sheet.cardH + (extra > 0 ? 24 : 0) + (sheet.expanded ? extraH : 0)
        Behavior on height { NumberAnimation { duration: 160 } }
        radius: 0
        color: Appearance.surface
        clip: true

        Grid {
            id: grid
            anchors.horizontalCenter: parent.horizontalCenter
            y: Math.max(16, (sheet.cardH - 44 - 12 - (Math.min(controls.inUse, 8) > 4 ? 2 * 88 + 14 : 88)) / 2)
            columns: 4
            spacing: 14
            Repeater {
                model: QuickPanel.inUse
                delegate: Rectangle {
                    id: circle
                    required property var modelData
                    readonly property int button: modelData.button
                    readonly property bool on: button === 0 ? Wifi.enabled
                                             : button === 1 ? Bluetooth.enabled
                                             : QuickPanel.rev >= 0 && QuickPanel.isOn(button)
                    readonly property bool held: QuickPanel.rev >= 0 && QuickPanel.isHeld(button)
                    width: 88
                    height: 88
                    radius: 0
                    color: on ? Material.accent : area.pressed ? Appearance.surfacePressed : Qt.darker(Appearance.surfacePressed, Appearance.dark ? 0.85 : 1.05)
                    opacity: held ? 0.4 : 1
                    IconImage {
                        anchors.centerIn: parent
                        source: Look.icon(QuickPanel.rev >= 0 ? QuickPanel.icon(circle.button) : "")
                        sourceSize: Qt.size(32, 32)
                        color: circle.on ? "white" : circle.Material.foreground
                    }
                    MouseArea {
                        id: area
                        anchors.fill: parent
                        onClicked: {
                            // The radios through their own objects, so every
                            // page showing them hears of it.
                            if (circle.button === 0) {
                                if (Wifi.available)
                                    Wifi.enabled = !Wifi.enabled
                                return
                            }
                            if (circle.button === 1) {
                                if (Bluetooth.available)
                                    Bluetooth.enabled = !Bluetooth.enabled
                                return
                            }
                            var why = QuickPanel.toggle(circle.button)
                            if (why !== "")
                                App.toast(Look.t(why))
                        }
                        onPressAndHold: if (!circle.held) sheet.openPage(sheet.pages[circle.button])
                    }
                }
            }
        }

        // The brightness, under the buttons: live while the finger moves,
        // kept when it lifts.
        RowLayout {
            id: brightRow
            x: 20
            width: parent.width - 40
            y: sheet.cardH - 20 - height + (sheet.expanded ? controls.extraH : 0)
            Behavior on y { NumberAnimation { duration: 160 } }
            height: 44
            visible: Config.maxBrightness > 0
            IconImage {
                source: Look.icon("sun")
                sourceSize: Qt.size(24, 24)
                color: Material.foreground
            }
            Slider {
                id: brightness
                Layout.fillWidth: true
                from: 1
                to: Math.max(1, Config.maxBrightness)
                stepSize: 1
                value: Config.brightness
                onMoved: Config.brightness = value
                onPressedChanged: if (!pressed) Config.setInt("screen", "brightness", value)
            }
        }

        // The stretch's handle.
        Item {
            visible: controls.extra > 0
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            width: 160
            height: 40
            Rectangle {
                anchors.centerIn: parent
                width: 36
                height: 5
                radius: 2.5
                color: Look.dim
            }
            MouseArea {
                anchors.fill: parent
                onClicked: sheet.expanded = !sheet.expanded
            }
        }
    }

    // --- What is playing ---
    Rectangle {
        id: np
        x: Look.pad
        y: sheet.cardTop + sheet.cardH + (controls.extra > 0 ? 24 : 0) + 16
        width: sheet.cardW
        height: sheet.cardH - (controls.extra > 0 ? 24 : 0)
        radius: 0
        color: Appearance.surface
        // Covered by the stretched card: out of reach, so a tap under it
        // cannot reach the transport.
        visible: !sheet.expanded

        // The title and the artist are the way to the player.
        MouseArea {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: transport.top
            onClicked: {
                if (!Player.hasTrack)
                    return
                sheet.close()
                window.openNowPlaying()
            }
        }

        ColumnLayout {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: 20
            anchors.bottom: transport.top
            anchors.bottomMargin: 8
            spacing: 2
            Label {
                Layout.fillWidth: true
                text: Player.hasTrack ? Player.title : Look.t("quickpanel_no_track")
                font.pixelSize: 22
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                text: Player.hasTrack ? Player.artist : ""
                color: Look.dim
                font.pixelSize: 18
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }
        }

        // Repeat pinned left, the star pinned right, the transport between:
        // the player's arrangement.
        Item {
            id: transport
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 12
            height: 96

            ToolButton {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                icon.source: Look.icon(["repeat-off", "repeat", "repeat-1", "shuffle", "shuffle-repeat"][Player.mode] || "repeat-off")
                icon.color: Player.mode === 0 ? Look.dim : Material.accent
                icon.width: 28
                icon.height: 28
                onClicked: Player.cycleMode()
            }
            Row {
                anchors.centerIn: parent
                spacing: 4
                ToolButton {
                    anchors.verticalCenter: parent.verticalCenter
                    icon.source: Look.icon("skip-back")
                    icon.width: 36
                    icon.height: 36
                    onClicked: Player.previous()
                }
                RoundButton {
                    width: 84
                    height: 84
                    flat: true
                    Material.elevation: 0
                    icon.source: Look.icon(Player.playing ? "pause" : "play")
                    icon.width: 36
                    icon.height: 36
                    icon.color: Material.accent
                    background: Rectangle { radius: 42; color: Appearance.dark ? "white" : Appearance.surfacePressed }
                    onClicked: Player.playPause()
                }
                ToolButton {
                    anchors.verticalCenter: parent.verticalCenter
                    icon.source: Look.icon("skip-forward")
                    icon.width: 36
                    icon.height: 36
                    onClicked: Player.next()
                }
            }
            ToolButton {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                enabled: Player.hasTrack
                icon.source: Look.icon(Player.favourite ? "star-filled" : "star")
                icon.color: Player.favourite ? "#f6d32d" : "#969696"
                icon.width: 28
                icon.height: 28
                onClicked: Player.toggleFavourite()
            }
        }
    }

    // The way out: a short bar at the foot, a home indicator rather than a
    // chevron, because dragging is what closes the sheet.
    Item {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        width: 160
        height: 52
        IconImage {
            anchors.centerIn: parent
            source: Look.icon("control-center-line")
            sourceSize: Qt.size(48, 24)
            color: Material.foreground
        }
        MouseArea {
            anchors.fill: parent
            onClicked: sheet.close()
        }
    }
}
