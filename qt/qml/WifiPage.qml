import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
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

    // Made the first time it is wanted: most visits never open it.
    property Menu rowMenu: null
    function openMenu(item, ssid, current) {
        menuSsid = ssid
        menuCurrent = current
        if (!rowMenu)
            rowMenu = menuMaker.createObject(page)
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

    component Heading: Text {
        Layout.fillWidth: true
        Layout.topMargin: 14
        Layout.leftMargin: Look.pad
        font.pixelSize: 14
        font.bold: true
        color: Appearance.accent
    }

    // A network: plain items, not an ItemDelegate (see SettingsLink.qml).
    component NetworkRow: Item {
        id: row
        property var net: ({})
        property bool withMenu: false
        readonly property string stateText: net.current ? Look.t("wifi_network_connected")
                                      : net.saved ? (net.signal ? Look.t("wifi_saved") : Look.t("wifi_saved_out_of_range"))
                                      : net.secured ? Look.t("wifi_secured") : ""
        implicitWidth: 200
        implicitHeight: 72
        height: 72

        Rectangle {
            anchors.fill: parent
            visible: tap.pressed
            color: Appearance.surfacePressed
        }
        Rectangle {
            x: Look.pad
            width: parent.width - 2 * Look.pad
            height: 1
            anchors.bottom: parent.bottom
            color: Qt.alpha(Appearance.foreground, 0.08)
        }
        MouseArea {
            id: tap
            anchors.fill: parent
            // A tap does the obvious thing; on the network in use that is the menu.
            onClicked: {
                if (row.net.current)
                    page.openMenu(row, row.net.ssid, true)
                else
                    Wifi.tap(row.net.ssid)
            }
            // The way to forget a saved network that is not the one in use.
            onPressAndHold: {
                if (row.net.current || row.net.saved)
                    page.openMenu(row, row.net.ssid, row.net.current === true)
            }
        }

        IconImage {
            id: bars
            x: Look.pad
            anchors.verticalCenter: parent.verticalCenter
            source: Look.icon(["wifi-zero", "wifi-low", "wifi-high", "wifi-max"][Math.max(0, Math.min(3, row.net.bars || 0))])
            sourceSize: Qt.size(28, 28)
            color: row.net.current ? Appearance.accent : Appearance.foreground
            // Saved, but not on the air right now.
            opacity: !row.net.current && !row.net.signal ? 0.4 : 1
        }
        Column {
            anchors.left: bars.right
            anchors.leftMargin: 14
            anchors.right: dots.left
            anchors.rightMargin: row.withMenu ? 0 : Look.pad
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            Text {
                width: parent.width
                text: row.net.ssid || ""
                font.pixelSize: 18
                color: Appearance.foreground
                elide: Text.ElideRight
            }
            Loader {
                active: row.stateText !== ""
                visible: active
                width: parent.width
                sourceComponent: Text {
                    text: row.stateText
                    font.pixelSize: 14
                    color: row.net.current ? Appearance.accent : Look.dim
                    elide: Text.ElideRight
                }
            }
        }
        Loader {
            id: dots
            active: row.withMenu
            width: active ? 48 : 0
            anchors.right: parent.right
            anchors.rightMargin: active ? 4 : 0
            anchors.verticalCenter: parent.verticalCenter
            sourceComponent: IconButton {
                glyph: "ellipsis-vertical"
                opacity: 0.7
                onClicked: page.openMenu(row, row.net.ssid, row.net.current === true)
            }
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
                SettingsToggle {
                    text: Look.t("wi_fi")
                    hairline: false
                    checked: Wifi.enabled
                    onToggled: {
                        Wifi.enabled = checked
                        checked = Qt.binding(() => Wifi.enabled)
                    }
                }
                // Dead until the radio answers: a sweep started before that
                // finds nothing and reads as a broken button.
                IconButton {
                    glyph: "wifi-search"
                    enabled: Wifi.ready
                    opacity: !enabled ? 0.4 : Wifi.scanning ? 0.5 : 1
                    onClicked: Wifi.scan()
                }
            }
            // Wi-Fi is otherwise switched off a minute after the screen goes
            // dark on battery, and the device goes into standby.
            SettingsToggle {
                text: Look.t("wifi_keep_on")
                hairline: false
                enabled: Wifi.enabled
                checked: Wifi.keepOn
                onToggled: {
                    Wifi.keepOn = checked
                    checked = Qt.binding(() => Wifi.keepOn)
                }
            }
            Text {
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                text: Look.t("wifi_keep_on_note")
                wrapMode: Text.Wrap
                font.pixelSize: 14
                color: Look.dim
            }
            Text {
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
            Loader {
                active: page.radioOn && Wifi.searching
                visible: active
                Layout.leftMargin: Look.pad
                Layout.topMargin: 6
                sourceComponent: Row {
                    spacing: 10
                    BusyIndicator { running: App.rendering; implicitWidth: 32; implicitHeight: 32 }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: Look.t("wifi_searching_again")
                        color: Look.dim
                        font.pixelSize: 16
                    }
                }
            }
        }

        delegate: NetworkRow {
            required property var modelData
            width: ListView.view.width
            net: modelData
        }

        footer: Text {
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

    Component {
        id: menuMaker
        Menu {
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
}
