import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Bluetooth audio: the player's own name, the AirPods on the other end (only
// while a pair is connected), the codec the link is on, and three switches.
// There is no "audio via Bluetooth" switch and no output row: connected
// headphones are the output.
Page {
    id: page
    title: Look.t("btaudio_title")
    background: null

    StackView.onActivated: {
        Bluetooth.watch()
        AirPods.watch()
        Bluetooth.refreshCodecs()
    }
    StackView.onDeactivated: {
        Bluetooth.unwatch()
        AirPods.unwatch()
    }

    function heroIcon(model) {
        switch (model) {
        case AirPods.Gen3: return "airpods-gen3"
        case AirPods.Gen4: return "airpods-gen4"
        case AirPods.Pro: return "airpods-pro"
        case AirPods.Max: return "airpods-max"
        // The first two generations look the same, and an unknown model
        // gets the plain pair rather than nothing.
        default: return "airpods"
        }
    }

    function askName() {
        window.askText({ title: Look.t("bt_rename"), text: Bluetooth.localName, placeholder: Look.t("name"), maxLength: 63 },
                       function(name) {
                           if (!Bluetooth.setLocalName(name))
                               window.popup("BtNotice.qml", { text: Look.t("name_required") })
                       })
    }

    component ValueRow: ItemDelegate {
        id: vrow
        property string value
        property bool chevron: true
        Layout.fillWidth: true
        font.pixelSize: Look.menuFont
        implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
        contentItem: RowLayout {
            spacing: 10
            Label {
                Layout.fillWidth: true
                text: vrow.text
                font: vrow.font
                elide: Text.ElideRight
            }
            Label {
                Layout.maximumWidth: vrow.width * 0.5
                text: vrow.value
                color: Look.dim
                font.pixelSize: 16
                elide: Text.ElideRight
            }
            IconImage {
                visible: vrow.chevron
                source: Look.icon("chevron-right")
                sourceSize: Qt.size(18, 18)
                color: vrow.Material.foreground
                opacity: vrow.enabled ? 0.6 : 0.25
            }
        }
    }

    component Toggle: SwitchDelegate {
        Layout.fillWidth: true
        font.pixelSize: Look.menuFont
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 20
        boundsBehavior: Flickable.StopAtBounds
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            // About this device rather than what is connected to it: first.
            ValueRow {
                text: Look.t("bt_rename")
                value: Bluetooth.localName
                onClicked: page.askName()
            }

            // The pair on the other end, named and drawn as the model it is.
            ItemDelegate {
                id: airpodsRow
                Layout.fillWidth: true
                visible: AirPods.present
                font.pixelSize: Look.menuFont
                implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
                contentItem: RowLayout {
                    spacing: 10
                    Label {
                        Layout.fillWidth: true
                        text: AirPods.name !== "" ? AirPods.name : Look.t("airpods")
                        font: airpodsRow.font
                        elide: Text.ElideRight
                    }
                    IconImage {
                        source: Look.icon(page.heroIcon(AirPods.model))
                        sourceSize: Qt.size(40, 30)
                        color: airpodsRow.Material.foreground
                    }
                    IconImage {
                        source: Look.icon("chevron-right")
                        sourceSize: Qt.size(18, 18)
                        color: airpodsRow.Material.foreground
                        opacity: 0.6
                    }
                }
                onClicked: window.open("AirPodsPage.qml", {})
            }

            // The codec in use. The list behind it is what the other end
            // offers, so with nothing connected there is nothing to open.
            ValueRow {
                text: Look.t("btaudio_codecs")
                value: Bluetooth.codec !== "" ? Bluetooth.codec : "--"
                enabled: Bluetooth.codec !== "" && Bluetooth.codecRows.length > 0
                onClicked: window.open("BtCodecPage.qml", {})
            }

            // One level or two. On, the keys move the headphones over AVRCP
            // and their buttons move the number here; off, the two are
            // independent.
            Toggle {
                text: Look.t("btaudio_synchronised_volume")
                checked: Bluetooth.volumeSync
                onToggled: {
                    Bluetooth.volumeSync = checked
                    checked = Qt.binding(() => Bluetooth.volumeSync)
                }
            }
            // Every track reaches the headphones at their own rate; off, a
            // change of rate reopens the link, with a gap.
            Toggle {
                text: Look.t("btaudio_resample")
                checked: Bluetooth.resample
                onToggled: {
                    Bluetooth.resample = checked
                    checked = Qt.binding(() => Bluetooth.resample)
                }
            }
            // 48 kHz at most when off. On, LDAC and AAC may run at 88.2 or
            // 96 kHz: twice the core, for hi-res files only.
            Toggle {
                text: Look.t("btaudio_hires")
                checked: Bluetooth.hires
                onToggled: {
                    Bluetooth.hires = checked
                    checked = Qt.binding(() => Bluetooth.hires)
                }
            }
        }
    }
}
