import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import Sonix.Backend

// Two lists on one canvas, the ones in use on top and the rest under them, a
// heading each: the control centre's buttons, the keyboard's alphabets. A row
// is carried by its grip and nowhere else; an accent rule shows where it would
// land, and the page scrolls by itself while a row is held near its top or
// bottom edge. Both lists are drop targets even when empty.
//
// inUse, others: [ { id, label, icon (optional) } ]. A drop asks for
// moveToInUse(id, position) or moveToOthers(id, position), the position
// counted as the list will be once the row is lifted out of it.
Flickable {
    id: flick
    property var inUse: []
    property var others: []
    property string inUseTitle: ""
    property string othersTitle: ""
    property string countText: ""
    // The first of the ones in use is a decision (the default), not a
    // preference: it wears the accent.
    property bool markFirst: false
    signal moveToInUse(int id, int position)
    signal moveToOthers(int id, int position)

    readonly property int rowH: 64
    readonly property int pitch: rowH + 8
    readonly property int headingH: 40
    readonly property int inUseTop: headingH
    readonly property int othersHeadingY: inUseTop + Math.max(1, inUse.length) * pitch + 8
    readonly property int othersTop: othersHeadingY + headingH

    // The row being carried: its index over both lists, and where the finger
    // holds it.
    property int dragIndex: -1
    property bool dragMoved: false
    property real dragY: 0
    property real grabDy: 0
    property real pressY: 0

    contentHeight: othersTop + Math.max(1, others.length) * pitch + 16
    interactive: dragIndex < 0
    ScrollIndicator.vertical: ScrollIndicator {}

    function entry(i) { return i < inUse.length ? inUse[i] : others[i - inUse.length] }
    function slotY(i) {
        return i < inUse.length ? inUseTop + i * pitch : othersTop + (i - inUse.length) * pitch
    }
    // Which list a point on the canvas is over, and the gap it would go into,
    // counted with the carried row still in its place.
    function target(y) {
        var top = y < othersHeadingY
        var start = top ? inUseTop : othersTop
        var count = top ? inUse.length : others.length
        var at = Math.floor((y - start + pitch / 2) / pitch)
        return { inUse: top, at: Math.max(0, Math.min(count, at)) }
    }
    function drop(index, y) {
        var t = target(y)
        var fromTop = index < inUse.length
        var from = fromTop ? index : index - inUse.length
        var at = t.at
        // Once lifted out, every gap below it in its own list is one earlier.
        if (t.inUse === fromTop && from < at)
            at--
        if (t.inUse === fromTop && at === from)
            return
        var id = entry(index).id
        if (t.inUse)
            moveToInUse(id, at)
        else
            moveToOthers(id, at)
    }

    Item {
        id: body
        width: flick.width
        height: flick.contentHeight

        Text {
            x: Look.pad
            y: 10
            text: flick.inUseTitle
            color: Look.dim
            font.pixelSize: 14
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: Look.pad
            y: 10
            text: flick.countText
            color: Look.dim
            font.pixelSize: 14
        }
        Text {
            x: Look.pad
            y: flick.othersHeadingY + 10
            text: flick.othersTitle
            color: Look.dim
            font.pixelSize: 14
        }

        Repeater {
            model: flick.inUse.length + flick.others.length
            delegate: Rectangle {
                id: row
                required property int index
                readonly property var item: flick.entry(index) || ({})
                readonly property bool carried: index === flick.dragIndex
                x: Look.pad
                y: carried ? flick.dragY : flick.slotY(index)
                z: carried ? 2 : 0
                width: body.width - 2 * Look.pad
                height: flick.rowH
                radius: 10
                color: Appearance.surface
                border.width: carried ? 2 : 0
                border.color: Appearance.accent

                // Anchors, not a RowLayout: there is a row per button.
                Item {
                    anchors.fill: parent
                    Image {
                        id: glyph
                        x: 16
                        anchors.verticalCenter: parent.verticalCenter
                        visible: !!row.item.icon
                        source: row.item.icon ? Look.tinted(row.item.icon, Appearance.foreground) : ""
                        sourceSize: Qt.size(26, 26)
                    }
                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: row.item.icon ? 16 + 26 + 14 : 16
                        anchors.right: handle.left
                        anchors.rightMargin: 14
                        anchors.verticalCenter: parent.verticalCenter
                        text: row.item.label || ""
                        font.pixelSize: 17
                        color: flick.markFirst && row.index === 0 ? Appearance.accent : Appearance.foreground
                        elide: Text.ElideRight
                    }
                    // The handle, and the only part of the row that can be
                    // taken hold of. A tap on it does nothing.
                    Item {
                        id: handle
                        anchors.right: parent.right
                        width: 64
                        height: parent.height
                        Image {
                            anchors.centerIn: parent
                            source: Look.tinted("grip-horizontal", Look.dim)
                            sourceSize: Qt.size(24, 24)
                        }
                        MouseArea {
                            id: grip
                            anchors.fill: parent
                            preventStealing: true
                            onPressed: (mouse) => {
                                var p = mapToItem(body, mouse.x, mouse.y)
                                flick.pressY = p.y
                                flick.grabDy = p.y - row.y
                                flick.dragY = row.y
                                flick.dragMoved = false
                                flick.dragIndex = row.index
                            }
                            onPositionChanged: (mouse) => {
                                var p = mapToItem(body, mouse.x, mouse.y)
                                if (Math.abs(p.y - flick.pressY) > 8)
                                    flick.dragMoved = true
                                flick.dragY = p.y - flick.grabDy
                                edge.pointY = p.y
                            }
                            onReleased: {
                                var index = flick.dragIndex
                                var moved = flick.dragMoved
                                var y = flick.dragY + flick.grabDy
                                flick.dragIndex = -1
                                if (moved)
                                    flick.drop(index, y)
                            }
                            onCanceled: flick.dragIndex = -1
                        }
                    }
                }
            }
        }

        // Where a drop would land.
        Rectangle {
            visible: flick.dragIndex >= 0 && flick.dragMoved
            readonly property var t: flick.target(flick.dragY + flick.grabDy)
            x: Look.pad
            y: (t.inUse ? flick.inUseTop : flick.othersTop) + t.at * flick.pitch - 6
            z: 3
            width: body.width - 2 * Look.pad
            height: 4
            radius: 2
            color: Appearance.accent
        }
    }

    // The page follows the finger when a held row reaches either end of it.
    Timer {
        id: edge
        property real pointY: 0
        interval: 30
        repeat: true
        running: flick.dragIndex >= 0 && flick.dragMoved
        onTriggered: {
            var inView = pointY - flick.contentY
            var step = inView < 70 ? -18 : inView > flick.height - 70 ? 18 : 0
            if (step === 0)
                return
            var limit = Math.max(0, flick.contentHeight - flick.height)
            var wanted = Math.max(0, Math.min(limit, flick.contentY + step))
            var moved = wanted - flick.contentY
            flick.contentY = wanted
            pointY += moved
            flick.dragY += moved
        }
    }
}
