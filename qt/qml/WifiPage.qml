import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Wi-Fi: the switch, "keep Wi-Fi on", the network in use under a heading of
// its own, and the others. A tap joins a network (asking for a passphrase
// when it is secured and not saved yet); the network in use and the saved ones
// have a menu (three dots on the one in use, a long press on any of them).
Page {
    id: page
    title: Look.t("wi_fi")
    background: null

    readonly property bool radioOn: Wifi.enabled && Wifi.available

    // The menu's network, copied: the list can be rebuilt under the menu.
    property string menuSsid: ""
    property bool menuCurrent: false

    StackView.onActivated: Wifi.watch()
    StackView.onDeactivated: Wifi.unwatch()

    function askPassword(ssid) {
        // Every network starts hidden: the field's eye is for this entry only.
        window.askText({ title: ssid, placeholder: Look.t("password"), password: true },
                       function(psk) { Wifi.join(ssid, psk) })
    }

    function openMenu(item, ssid, current) {
        menuSsid = ssid
        menuCurrent = current
        var p = item.mapToItem(page, item.width, item.height / 2)
        rowMenu.popup(page, Math.max(0, p.x - rowMenu.width), p.y)
    }

    function statusText() {
        if (!Wifi.available)
            return Look.t("wifi_no_hardware")
        if (Wifi.busy)
            return Wifi.enabled ? Look.t("turning_on") : Look.t("wifi_turning_off_2")
        // With the radio up the two headings already say which network is in
        // use and what else is around.
        if (Wifi.state === Wifi.Connected || Wifi.state === Wifi.On)
            return ""
        if (Wifi.state === Wifi.Connecting)
            return Look.t("connecting")
        return Look.t("wifi_wi_fi_off")
    }

    Connections {
        target: Wifi
        function onPasswordNeeded(ssid) {
            if (page.StackView.status === StackView.Active)
                page.askPassword(ssid)
        }
    }

    component Heading: Label {
        Layout.fillWidth: true
        Layout.topMargin: 14
        Layout.leftMargin: Look.pad
        font.pixelSize: 14
        font.bold: true
        color: Material.accent
    }

    component NetworkRow: ItemDelegate {
        font.pixelSize: Look.menuFont
        implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
        id: row
        property var net: ({})
        property bool withMenu: false
        readonly property string stateText: net.current ? Look.t("wifi_network_connected")
                                      : net.saved ? (net.signal ? Look.t("wifi_saved") : Look.t("wifi_saved_out_of_range"))
                                      : net.secured ? Look.t("wifi_secured") : ""
        height: 72
        leftPadding: Look.pad
        rightPadding: withMenu ? 4 : Look.pad

        contentItem: RowLayout {
            spacing: 14
            IconImage {
                source: Look.icon(["wifi-zero", "wifi-low", "wifi-high", "wifi-max"][Math.max(0, Math.min(3, row.net.bars || 0))])
                sourceSize: Qt.size(28, 28)
                color: row.net.current ? row.Material.accent : row.Material.foreground
                // Saved, but not on the air right now.
                opacity: !row.net.current && !row.net.signal ? 0.4 : 1
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    Layout.fillWidth: true
                    text: row.net.ssid || ""
                    font.pixelSize: 18
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    visible: row.stateText !== ""
                    text: row.stateText
                    font.pixelSize: 14
                    color: row.net.current ? row.Material.accent : Look.dim
                    elide: Text.ElideRight
                }
            }
            ToolButton {
                visible: row.withMenu
                icon.source: Look.icon("ellipsis-vertical")
                opacity: 0.7
                onClicked: page.openMenu(row, row.net.ssid, row.net.current === true)
            }
        }

        // A tap does the obvious thing; on the network in use that is the menu.
        onClicked: {
            if (net.current)
                page.openMenu(row, net.ssid, true)
            else
                Wifi.tap(net.ssid)
        }
        // The way to forget a saved network that is not the one in use.
        onPressAndHold: {
            if (net.current || net.saved)
                page.openMenu(row, net.ssid, net.current === true)
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        // A sweep replaces the list rather than sitting under it: the rows are
        // the previous sweep's, and a tap could land on a network that has gone.
        model: page.radioOn && !Wifi.searching ? Wifi.networks : []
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
                    text: Look.t("wi_fi")
                    font.pixelSize: Look.menuFont
                    implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
                    checked: Wifi.enabled
                    onToggled: {
                        Wifi.enabled = checked
                        checked = Qt.binding(() => Wifi.enabled)
                    }
                }
                // Dead until the radio answers: a sweep started before that
                // finds nothing and reads as a broken button.
                ToolButton {
                    icon.source: Look.icon("wifi-search")
                    enabled: Wifi.ready
                    opacity: Wifi.scanning ? 0.5 : 1
                    onClicked: Wifi.scan()
                }
            }
            // Wi-Fi is otherwise switched off a minute after the screen goes
            // dark on battery, and the device goes into standby.
            SwitchDelegate {
                Layout.fillWidth: true
                text: Look.t("wifi_keep_on")
                font.pixelSize: Look.menuFont
                implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
                enabled: Wifi.enabled
                checked: Wifi.keepOn
                onToggled: {
                    Wifi.keepOn = checked
                    checked = Qt.binding(() => Wifi.keepOn)
                }
            }
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                text: Look.t("wifi_keep_on_note")
                wrapMode: Text.Wrap
                font.pixelSize: 14
                color: Look.dim
            }
            Label {
                Layout.fillWidth: true
                Layout.topMargin: 12
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                visible: text !== ""
                text: page.statusText()
                wrapMode: Text.Wrap
                font.pixelSize: 16
                color: Look.dim
            }

            Heading {
                visible: page.radioOn && Wifi.current.ssid !== undefined
                text: Look.t("wifi_current_network")
            }
            NetworkRow {
                Layout.fillWidth: true
                visible: page.radioOn && Wifi.current.ssid !== undefined
                net: Wifi.current
                withMenu: true
            }

            Heading {
                visible: page.radioOn
                text: Look.t("wifi_available_networks")
            }
            RowLayout {
                visible: page.radioOn && Wifi.searching
                Layout.leftMargin: Look.pad
                Layout.topMargin: 6
                spacing: 10
                BusyIndicator { running: parent.visible && App.rendering; implicitWidth: 32; implicitHeight: 32 }
                Label { text: Look.t("wifi_searching_again"); color: Look.dim; font.pixelSize: 16 }
            }
        }

        delegate: NetworkRow {
            required property var modelData
            width: ListView.view.width
            net: modelData
        }

        footer: Label {
            width: list.width
            leftPadding: Look.pad
            topPadding: 10
            bottomPadding: 20
            visible: page.radioOn && !Wifi.searching && list.count === 0
            text: Look.t("wifi_no_networks_found")
            color: Look.dim
            font.pixelSize: 16
        }
    }

    Menu {
        id: rowMenu
        Material.elevation: 0
        MenuItem {
            visible: page.menuCurrent
            height: visible ? implicitHeight : 0
            text: Look.t("details")
            onTriggered: window.open("WifiDetailsPage.qml", { ssid: page.menuSsid })
        }
        MenuItem {
            visible: page.menuCurrent
            height: visible ? implicitHeight : 0
            text: Look.t("disconnect")
            onTriggered: Wifi.disconnectNetwork()
        }
        MenuItem {
            visible: !page.menuCurrent
            height: visible ? implicitHeight : 0
            text: Look.t("connect")
            onTriggered: Wifi.join(page.menuSsid, "")
        }
        MenuItem {
            text: Look.t("wifi_forget_network")
            onTriggered: Wifi.forget(page.menuSsid)
        }
    }
}
