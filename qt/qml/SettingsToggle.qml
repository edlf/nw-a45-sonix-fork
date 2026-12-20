import QtQuick
import QtQuick.Layouts
import Sonix.Backend

// A setting that is on or off, with an optional line under its name.
// `toggled()` once a tap has flipped `checked`.
//
// Plain items, not a SwitchDelegate: see SettingsLink.qml.
Item {
    id: row
    property string text: ""
    property string subtitle: ""
    property bool checked: false
    // The line under it: off where it heads a page of other things.
    property bool hairline: true
    readonly property bool down: tap.pressed
    signal toggled()

    Layout.fillWidth: true
    implicitWidth: 200
    implicitHeight: Math.max(Look.menuRow, words.implicitHeight + 16)
    opacity: enabled ? 1 : 0.4

    Rectangle {
        anchors.fill: parent
        visible: row.down
        color: Appearance.surfacePressed
    }
    Rectangle {
        visible: row.hairline
        x: Look.pad
        width: parent.width - 2 * Look.pad
        height: 1
        anchors.bottom: parent.bottom
        color: Qt.alpha(Appearance.foreground, 0.08)
    }
    MouseArea {
        id: tap
        anchors.fill: parent
        onClicked: {
            row.checked = !row.checked
            row.toggled()
        }
    }

    Column {
        id: words
        x: Look.pad
        width: parent.width - 2 * Look.pad - track.width - 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2
        Text {
            width: parent.width
            text: row.text
            font.pixelSize: Look.menuFont
            color: Appearance.foreground
            wrapMode: Text.Wrap
        }
        Loader {
            active: row.subtitle !== ""
            visible: active
            width: parent.width
            sourceComponent: Text {
                text: row.subtitle
                color: Look.dim
                font.pixelSize: Look.menuSub
                wrapMode: Text.WrapAnywhere
            }
        }
    }
    SwitchTrack {
        id: track
        checked: row.checked
        anchors.right: parent.right
        anchors.rightMargin: Look.pad
        anchors.verticalCenter: parent.verticalCenter
    }
}
