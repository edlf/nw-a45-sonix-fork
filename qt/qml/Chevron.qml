import QtQuick
import Sonix.Backend

// The ">" at the end of a row that opens a page: two bars, the stroke of the
// icon's chevron, for a tenth of an icon's making.
Item {
    id: chev
    property color color: Look.dim
    implicitWidth: 24
    implicitHeight: 24
    Rectangle {
        x: 8; y: 7.5; width: 9; height: 2; radius: 1
        rotation: 45; transformOrigin: Item.Right
        antialiasing: true
        color: chev.color
    }
    Rectangle {
        x: 8; y: 14.5; width: 9; height: 2; radius: 1
        rotation: -45; transformOrigin: Item.Right
        antialiasing: true
        color: chev.color
    }
}
