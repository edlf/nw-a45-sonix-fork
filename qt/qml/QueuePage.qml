import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// The queue (trackmenu.c, "Queue"): the history of what was played, by day,
// then the track playing and the ones after it. It opens on Now playing; the
// history is above, a pull away. A tap plays a row -- an entry of the history
// is put in right after the track playing first. A long press on an entry of
// the history picks it up, to be put down among what is to play.
//
// The bar: choose rows to take them out of the queue, or reorder it by the
// rows' grips. While either is on the history is put away: only what is to
// play can be acted on.
Page {
    id: page
    title: Look.t("trackmenu_queue")
    background: null

    property bool selecting: false
    property bool reordering: false
    property var chosen: ({})
    property int chosenCount: 0

    // Looked up once for every row.
    readonly property color foreground: Material.foreground
    readonly property color accentColour: Material.accentColor
    readonly property color accent: Material.accent

    QueueModel {
        id: queue
        showHistory: !page.selecting && !page.reordering
    }

    // Opened on Now playing rather than at the top: the top is wherever the
    // history begins, which may be days ago.
    function toNow() {
        if (queue.queueCount > 0)
            list.positionViewAtIndex(queue.historyCount, ListView.Beginning)
    }
    Component.onCompleted: Qt.callLater(toNow)
    Connections {
        target: queue
        function onLayoutReset() { if (page.selecting || page.reordering) Qt.callLater(page.toNow) }
    }

    function setMode(select, order) {
        selecting = select
        reordering = order
        chosen = ({})
        chosenCount = 0
        carry.from = -1
    }

    function toggle(row) {
        // A copy: putting back the same object would not tell the rows.
        var c = Object.assign({}, chosen)
        if (c[row]) { delete c[row]; chosenCount-- } else { c[row] = true; chosenCount++ }
        chosen = c
    }

    function rowClicked(index, playing) {
        if (reordering)
            return // the rows are being arranged, not played
        if (selecting) {
            if (!playing)
                toggle(index)
            return
        }
        if (queue.play(index))
            window.openNowPlaying()
    }

    function removeChosen() {
        var rows = Object.keys(chosen).map(k => parseInt(k))
        if (rows.length === 0)
            return
        if (queue.remove(rows))
            Library.toast("queue_tracks_removed")
        chosen = ({})
        chosenCount = 0
    }

    // A row carried: by its grip while reordering, or out of the history
    // after a long press. Either way it can only be put down after the track
    // playing.
    QtObject {
        id: carry
        property int from: -1
        property int before: -1
    }

    function carryTo(item, x, y) {
        var p = item.mapToItem(list.contentItem, x, y)
        var at = list.indexAt(10, p.y)
        if (at < 0)
            at = p.y < list.contentY + 10 ? 0 : list.count - 1
        var it = list.itemAtIndex(at)
        // In front of a row when over its top half, after it otherwise.
        if (it && p.y > it.y + it.height / 2)
            at++
        carry.before = at
        var v = item.mapToItem(list, x, y)
        edgeScroll.step = v.y < 70 ? -18 : v.y > list.height - 70 ? 18 : 0
    }

    function carryDrop() {
        edgeScroll.step = 0
        var from = carry.from, before = carry.before
        carry.from = -1
        if (from >= 0 && before > queue.historyCount)
            queue.drop(from, before)
    }

    // Made only while shown: a ToolButton is some 5 ms to make, and most of
    // these are for a mode the page opens out of.
    component BarButton: Loader {
        id: slot
        property string glyph
        property bool lit: false
        property bool shown: false
        property bool usable: true
        signal clicked()
        active: shown
        visible: shown
        sourceComponent: Component {
            ToolButton {
                enabled: slot.usable
                icon.source: Look.icon(slot.glyph)
                icon.color: slot.lit ? Material.accentColor : Material.foreground
                onClicked: slot.clicked()
            }
        }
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
            // An empty queue has nothing to choose or move.
            BarButton {
                shown: !page.selecting && !page.reordering && queue.queueCount > 1
                glyph: "circle-dashed-check"
                onClicked: page.setMode(true, false)
            }
            BarButton {
                shown: page.selecting
                glyph: "trash"
                usable: page.chosenCount > 0
                onClicked: page.removeChosen()
            }
            BarButton {
                shown: !page.selecting && queue.queueCount > 2
                glyph: "move-vertical"
                lit: page.reordering
                onClicked: page.setMode(false, !page.reordering)
            }
            BarButton {
                shown: page.selecting
                glyph: "x"
                onClicked: page.setMode(false, false)
            }
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        model: queue
        clip: true
        reuseItems: true
        ScrollIndicator.vertical: ScrollIndicator {}

        section.property: "section"
        section.delegate: Label {
            required property string section
            width: ListView.view.width
            height: 44
            leftPadding: Look.pad
            verticalAlignment: Text.AlignBottom
            bottomPadding: 6
            text: section
            color: Material.accent
            font.pixelSize: 15
            font.bold: true
        }

        // A row of plain items, not an ItemDelegate with a layout: a screen
        // of them is made each time the page opens.
        delegate: Item {
            id: row
            required property int index
            required property string title
            required property bool history
            required property bool playing
            width: ListView.view.width
            height: 64
            opacity: carry.from === index ? 0.4 : 1
            readonly property bool chosen: page.selecting && page.chosen[index] === true
            // A long press on the history picks the row up; a drag that goes
            // on from it carries the row, not the list.
            readonly property bool carries: history && !page.selecting && !page.reordering

            Rectangle {
                anchors.fill: parent
                color: row.chosen ? Qt.alpha(page.accentColour, 0.25)
                     : tap.pressed && !row.carries ? Appearance.surfacePressed : "transparent"
            }

            MouseArea {
                id: tap
                anchors.fill: parent
                preventStealing: carry.from === row.index
                onClicked: page.rowClicked(row.index, row.playing)
                onPressAndHold: (mouse) => {
                    if (row.carries) {
                        carry.from = row.index
                        carry.before = -1
                    } else {
                        mouse.accepted = false // a long press is a tap here
                    }
                }
                onPositionChanged: (m) => { if (carry.from === row.index) page.carryTo(this, m.x, m.y) }
                onReleased: if (carry.from === row.index) page.carryDrop()
                onCanceled: { edgeScroll.step = 0; if (carry.from === row.index) carry.from = -1 }
            }

            // No artwork: a queue is a list of what is coming. The playing
            // track gets the mark in the accent instead.
            IconImage {
                id: mark
                x: 16
                anchors.verticalCenter: parent.verticalCenter
                color: page.foreground
                source: Look.icon(row.playing ? "now-playing" : "music-note")
                sourceSize: Qt.size(22, 22)
                opacity: row.playing ? 1 : 0.5
            }
            Text {
                anchors.left: mark.right
                anchors.leftMargin: 12
                anchors.right: tail.left
                anchors.rightMargin: tail.width > 0 ? 12 : 0
                anchors.verticalCenter: parent.verticalCenter
                text: row.title
                font.pixelSize: Look.menuFont
                elide: Text.ElideRight
                color: row.playing ? page.accent : row.history ? Look.dim : page.foreground
            }
            Row {
                id: tail
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                spacing: 12
                Loader {
                    active: page.selecting && !row.playing
                    visible: active
                    anchors.verticalCenter: parent.verticalCenter
                    sourceComponent: Component {
                        IconImage {
                            color: page.foreground
                            source: Look.icon("check")
                            sourceSize: Qt.size(22, 22)
                            opacity: row.chosen ? 1 : 0.15
                        }
                    }
                }
                // The handle while reordering: a drag on it carries the row.
                Loader {
                    active: page.reordering && !row.playing
                    visible: active
                    anchors.verticalCenter: parent.verticalCenter
                    sourceComponent: Component {
                        IconImage {
                            color: page.foreground
                            source: Look.icon("grip-horizontal")
                            sourceSize: Qt.size(24, 24)
                            MouseArea {
                                anchors.fill: parent
                                anchors.margins: -12
                                preventStealing: true
                                onPressed: { carry.from = row.index; carry.before = row.index }
                                onPositionChanged: (m) => page.carryTo(this, m.x, m.y)
                                onReleased: page.carryDrop()
                                onCanceled: { edgeScroll.step = 0; carry.from = -1 }
                            }
                        }
                    }
                }
            }
        }

        // Where a carried row would land.
        Rectangle {
            visible: carry.from >= 0 && carry.before > queue.historyCount
            parent: list.contentItem
            width: list.width
            height: 3
            color: Material.accentColor
            y: {
                var b = carry.before
                var item = list.itemAtIndex(Math.min(b, list.count - 1))
                return item ? (b >= list.count ? item.y + item.height - 2 : item.y - 1) : -10
            }
        }

        // Tall enough for Now playing to reach the top however little comes
        // after it.
        footer: Item {
            width: ListView.view.width
            height: Math.max(0, list.height - (queue.queueCount * 64 + 44))
        }

        Label {
            anchors.centerIn: parent
            visible: list.count === 0
            text: Look.t("trackmenu_queue_empty")
            color: Look.dim
        }
    }

    Timer {
        id: edgeScroll
        property int step: 0
        interval: 30
        repeat: true
        running: step !== 0 && App.rendering
        onTriggered: list.contentY = Math.max(0, Math.min(list.contentHeight - list.height, list.contentY + step))
    }
}
