import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// A small menu that opens beside the control that asked for it: a few
// actions, or a choice between alternatives with the current one ticked.
//
//   var m = window.popup("PopoverMenu.qml", { anchorItem: row, items: [
//           { label: "...", checked: false }, ... ] })
//   m.picked.connect(function(index) { ... })
//
// `picked` comes after the menu has closed.
Menu {
    id: menu
    property Item anchorItem: null
    property var items: []
    signal picked(int index)

    property int chosen: -1
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#60000000" }
    modal: true
    parent: Overlay.overlay

    // Beside the anchor: under it, or over it where there is no room below,
    // and kept on screen.
    function place() {
        if (!anchorItem || !parent)
            return
        var p = anchorItem.mapToItem(parent, 0, 0)
        var w = Math.max(width, 200)
        x = Math.max(8, Math.min(p.x + anchorItem.width - w, parent.width - w - 8))
        var below = p.y + anchorItem.height
        y = below + implicitHeight < parent.height - 8 ? below : Math.max(8, p.y - implicitHeight)
    }
    onAboutToShow: place()
    onClosed: if (chosen >= 0) picked(chosen)

    Repeater {
        model: menu.items
        delegate: MenuItem {
            required property var modelData
            required property int index
            text: modelData.label
            checkable: modelData.checked !== undefined
            checked: modelData.checked === true
            onTriggered: menu.chosen = index
        }
    }
}
