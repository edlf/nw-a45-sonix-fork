import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// A short notice near the foot of the screen.
Popup {
    id: toast
    property alias text: label.text
    parent: Overlay.overlay
    x: (parent.width - width) / 2
    y: parent.height - height - 90
    width: Math.min(parent.width - 40, label.implicitWidth + 40)
    modal: false
    closePolicy: Popup.NoAutoClose
    padding: 14
    background: Rectangle { color: "#2c2c34"; radius: 20 }
    contentItem: Label {
        id: label
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
    }

    function show(text) {
        label.text = text
        open()
        timer.restart()
    }

    Timer { id: timer; interval: 3000; onTriggered: toast.close() }
}
