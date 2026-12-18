import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import Sonix.Backend

// The pull down from the top of a library list that looks for new music
// (pulldown.c): the list follows the finger past its top, a disc with an
// arrow and a line say what letting go will do, and letting go past the line
// asks "Check for new music?". Only while "Pull down to check" is on.
//
// Put it in the page and point `list` at the ListView; the list's
// boundsBehavior is set from here.
Item {
    id: pull
    property Flickable list
    property bool allowed: true
    // Finger travel past which letting go asks.
    readonly property int commit: 90
    readonly property bool active: allowed && Library.pullToCheck
    readonly property real travel: list ? Math.max(0, list.originY - list.contentY) : 0
    readonly property bool armed: travel > commit

    LibraryNav { id: nav }

    anchors.left: list ? list.left : undefined
    anchors.right: list ? list.right : undefined
    y: list ? list.y : 0
    height: Math.min(travel, 140)
    visible: active && travel > 8
    z: 2

    Binding {
        target: pull.list
        property: "boundsBehavior"
        value: pull.active ? Flickable.DragOverBounds : Flickable.StopAtBounds
    }
    Connections {
        target: pull.list
        function onDragEnded() { if (pull.active && pull.armed) nav.checkNow() }
    }

    Column {
        anchors.centerIn: parent
        spacing: 6
        opacity: Math.min(1, pull.travel / (pull.commit / 2))
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 44
            height: 44
            radius: 22
            color: pull.armed ? Material.accentColor : Appearance.surface
            IconImage {
                anchors.centerIn: parent
                source: Look.icon("chevron-down")
                sourceSize: Qt.size(24, 24)
                color: Material.foreground
                rotation: pull.armed ? 180 : 0
            }
        }
        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: Look.t(pull.armed ? "music_release_to_check" : "music_pull_to_check")
            color: Look.dim
        }
    }
}
