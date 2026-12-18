import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// A move or a copy under way: up until it is done, with a bar once there is
// a total to measure it by (a move within the card is a rename, and never
// gets one).
Dialog {
    id: dlg
    property bool move: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent.width - 60
    modal: true
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#b0000000" }
    closePolicy: Popup.NoAutoClose
    title: Look.t(move ? "moving" : "copying")

    ProgressBar {
        width: parent.width
        indeterminate: Files.progress < 0
        value: Math.max(0, Files.progress)
    }

    Connections {
        target: Files
        function onWorkingChanged() { if (!Files.working) dlg.close() }
    }
    Component.onCompleted: if (!Files.working) Qt.callLater(close)
}
