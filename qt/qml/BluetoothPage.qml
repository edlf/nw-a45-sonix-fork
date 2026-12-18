import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Bluetooth: the switch, the paired devices and the ones a scan turns up.
// A tap on a paired device connects it (on the connected one it opens the
// menu); every paired device has a menu behind three dots or a long press; a
// tap on a found one pairs it. The corner buttons: scan, receiver mode, and the
// audio settings.
//
// The player is visible to other devices only while this page is open.
Page {
    id: page
    title: Look.t("bluetooth")
    background: null

    readonly property bool radioOn: Bluetooth.enabled && Bluetooth.available

    property string menuMac: ""
    property string menuName: ""
    property bool menuConnected: false

    StackView.onActivated: {
        Bluetooth.watch()
        Bluetooth.refresh()
        // Searching and being searched for are the two halves of this page:
        // without it a phone looking for the player finds nothing.
        Bluetooth.setDiscoverable(true)
    }
    StackView.onDeactivated: {
        Bluetooth.unwatch()
        Bluetooth.setDiscoverable(false)
        Bluetooth.stopScan()
    }

    Connections {
        target: Bluetooth
        function onNotice(key) {
            if (page.StackView.status === StackView.Active)
                window.popup("BtNotice.qml", { text: Look.t(key) })
        }
    }

    function statusText() {
        if (!Bluetooth.available)
            return Look.t("bt_no_hardware")
        if (Bluetooth.busy)
            return Bluetooth.enabled ? Look.t("turning_on") : Look.t("bt_turning_off")
        // With the radio up the lists say the rest.
        if (Bluetooth.enabled)
            return Look.t("bt_visible_as").replace("%s", Bluetooth.localName)
        return Look.t("bt_bluetooth_off")
    }

    // The rows: the paired devices under their heading, then the found ones.
    // The second heading appears only once a scan runs or has found something.
    function rows() {
        var out = []
        if (!radioOn)
            return out
        out.push({ kind: "heading", text: "bt_paired_devices" })
        if (Bluetooth.paired.length === 0)
            out.push({ kind: "placeholder", text: "bt_none" })
        for (var i = 0; i < Bluetooth.paired.length; i++)
            out.push(Object.assign({ kind: "paired" }, Bluetooth.paired[i]))
        if (Bluetooth.found.length === 0) {
            if (Bluetooth.scanning) {
                out.push({ kind: "heading", text: "bt_other_devices" })
                out.push({ kind: "placeholder", text: "searching", spin: true })
            }
            return out
        }
        out.push({ kind: "heading", text: "bt_other_devices" })
        for (var j = 0; j < Bluetooth.found.length; j++)
            out.push(Object.assign({ kind: "found" }, Bluetooth.found[j]))
        return out
    }

    function openMenu(item, d) {
        menuMac = d.mac
        menuName = d.name
        menuConnected = d.connected === true
        var p = item.mapToItem(page, item.width, item.height / 2)
        deviceMenu.popup(page, Math.max(0, p.x - deviceMenu.width), p.y)
    }

    function pair(d) {
        if (Bluetooth.pairing)
            return
        Bluetooth.pair(d.mac)
        window.popup("BtPairing.qml", {})
    }

    function openReceiver() {
        if (!Bluetooth.ready)
            return
        // With headphones on the other end this device is the source: there
        // is nothing for a phone to stream into.
        if (Bluetooth.audioActive) {
            window.popup("BtNotice.qml", { text: Look.t("bt_disconnect_headphones_first") })
            return
        }
        window.open("BtReceiverPage.qml", {})
    }

    Component {
        id: headingRow
        Label {
            property var d: parent ? parent.modelData : ({})
            topPadding: 14
            bottomPadding: 4
            leftPadding: Look.pad
            text: Look.t(d.text || "")
            font.pixelSize: 14
            font.bold: true
            color: Material.accent
        }
    }

    Component {
        id: placeholderRow
        RowLayout {
            property var d: parent ? parent.modelData : ({})
            spacing: 10
            Item { implicitWidth: Look.pad - 10; implicitHeight: 1 }
            BusyIndicator {
                visible: d.spin === true
                running: visible && App.rendering
                implicitWidth: 32
                implicitHeight: 32
            }
            Label {
                Layout.topMargin: 6
                Layout.bottomMargin: 6
                text: Look.t(d.text || "")
                color: Look.dim
                font.pixelSize: 16
            }
        }
    }

    Component {
        id: deviceRow
        ItemDelegate {
            id: row
            property var d: parent ? parent.modelData : ({})
            readonly property bool isPaired: d.kind === "paired"
            height: Look.menuRow + 16
            leftPadding: Look.pad
            rightPadding: isPaired ? 4 : Look.pad
            contentItem: RowLayout {
                spacing: 14
                IconImage {
                    source: Look.icon("bluetooth-status")
                    sourceSize: Qt.size(26, 26)
                    color: row.d.connected ? row.Material.accent : row.Material.foreground
                    opacity: row.isPaired ? 1 : 0.6
                }
                // The name, without the address: what matters is the name and
                // whether it is connected.
                Label {
                    Layout.fillWidth: true
                    text: row.d.name || ""
                    font.pixelSize: 18
                    elide: Text.ElideRight
                }
                Label {
                    visible: row.d.connected === true
                    text: Look.t("connected")
                    font.pixelSize: 14
                    color: row.Material.accent
                }
                ToolButton {
                    visible: row.isPaired
                    icon.source: Look.icon("ellipsis-vertical")
                    opacity: 0.7
                    onClicked: page.openMenu(row, row.d)
                }
            }
            onClicked: {
                if (!isPaired)
                    page.pair(d)
                else if (d.connected)
                    page.openMenu(row, d) // connecting again would do nothing
                else
                    Bluetooth.connectDevice(d.mac)
            }
            onPressAndHold: if (isPaired) page.openMenu(row, d)
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        model: page.rows()
        boundsBehavior: Flickable.StopAtBounds
        ScrollIndicator.vertical: ScrollIndicator {}

        header: ColumnLayout {
            width: list.width
            spacing: 0
            RowLayout {
                Layout.fillWidth: true
                Layout.rightMargin: 4
                spacing: 0
                SwitchDelegate {
                    Layout.fillWidth: true
                    text: Look.t("bluetooth")
                    font.pixelSize: Look.menuFont
                    implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
                    checked: Bluetooth.enabled
                    onToggled: {
                        Bluetooth.enabled = checked
                        checked = Qt.binding(() => Bluetooth.enabled)
                    }
                }
                // Dead while the stack is still loading: a scan started then
                // finds nothing. Faded while a sweep runs; a tap then stops it.
                ToolButton {
                    icon.source: Look.icon("bluetooth-search")
                    enabled: Bluetooth.ready
                    opacity: Bluetooth.scanning ? 0.5 : 1
                    onClicked: Bluetooth.toggleScan()
                }
                ToolButton {
                    icon.source: Look.icon("bluetooth-receiver")
                    enabled: Bluetooth.ready
                    onClicked: page.openReceiver()
                }
                ToolButton {
                    icon.source: Look.icon("music-settings")
                    onClicked: window.open("BtAudioPage.qml", {})
                }
            }
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                Layout.bottomMargin: 4
                text: page.statusText()
                wrapMode: Text.Wrap
                font.pixelSize: 15
                color: Look.dim
            }
        }

        delegate: Loader {
            required property var modelData
            width: ListView.view.width
            sourceComponent: modelData.kind === "heading" ? headingRow
                           : modelData.kind === "placeholder" ? placeholderRow : deviceRow
        }
    }

    Menu {
        id: deviceMenu
        Material.elevation: 0
        MenuItem {
            text: page.menuConnected ? Look.t("disconnect") : Look.t("connect")
            onTriggered: {
                if (page.menuConnected)
                    Bluetooth.disconnectDevice(page.menuMac)
                else
                    Bluetooth.connectDevice(page.menuMac)
            }
        }
        MenuItem {
            text: Look.t("rename")
            onTriggered: {
                // Emptied, the field gives the device back its own name.
                var mac = page.menuMac
                window.askText({ title: Look.t("rename"), text: page.menuName, placeholder: Look.t("name"), maxLength: 63 },
                               function(name) { Bluetooth.rename(mac, name) })
            }
        }
        MenuItem {
            text: Look.t("bt_forget")
            onTriggered: Bluetooth.forget(page.menuMac)
        }
    }
}
