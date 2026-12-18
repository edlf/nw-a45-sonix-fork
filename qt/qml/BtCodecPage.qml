import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The codecs both ends have in common on the link that is up, best first, and
// the one it is on. A tap moves the link onto another one for as long as that
// link lasts: the player picks the best by itself at every connection, so
// this is a way to hear the difference, not a setting.
Page {
    id: page
    title: Look.t("btaudio_codecs")
    background: null

    StackView.onActivated: {
        Bluetooth.watch()
        Bluetooth.refreshCodecs()
    }
    StackView.onDeactivated: Bluetooth.unwatch()

    Label {
        anchors.fill: parent
        anchors.margins: Look.pad
        visible: list.count === 0
        // Connected, and bluealsa has not answered yet or named nothing this
        // build understands: nothing to offer.
        text: Bluetooth.audioActive ? Look.t("btaudio_no_codecs") : Look.t("btaudio_no_device")
        wrapMode: Text.Wrap
        color: Look.dim
        font.pixelSize: Look.menuFont
    }

    ListView {
        id: list
        anchors.fill: parent
        model: Bluetooth.codecRows
        boundsBehavior: Flickable.StopAtBounds
        delegate: ItemDelegate {
            id: row
            required property var modelData
            width: ListView.view.width
            height: Look.rowHeight
            font.pixelSize: Look.menuFont
            contentItem: RowLayout {
                Label { Layout.fillWidth: true; text: row.modelData.label; font: row.font }
                Label {
                    visible: row.modelData.inUse
                    text: Look.t("in_use")
                    color: row.Material.accent
                    font.pixelSize: Look.menuSub
                }
            }
            onClicked: {
                Bluetooth.chooseCodec(modelData.codec, modelData.ldac)
                page.StackView.view.pop()
            }
        }
    }
}
