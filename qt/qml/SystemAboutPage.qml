import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// System > About: the device, the radios' addresses, the storage and the
// versions. The system version carries the thank-you (five taps), the build
// number the developer options (five taps too).
Page {
    id: page
    title: Look.t("system_about")
    background: null

    property int heartTaps: 0

    Component.onCompleted: SystemInfo.refresh()

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            SettingsLink { info: true; text: Look.t("system_device"); value: SystemInfo.device }
            SettingsLink { info: true; text: Look.t("dac"); value: SystemInfo.dac }
            SettingsLink { info: true; text: Look.t("system_wifi_mac_address"); value: SystemInfo.wifiMac }
            SettingsLink { info: true; text: Look.t("system_bluetooth_mac_address"); value: SystemInfo.bluetoothMac }

            // The storage: the usage on the right, a bar under it, red once
            // free space is short.
            Repeater {
                model: SystemInfo.storage
                delegate: ColumnLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.leftMargin: Look.pad
                    Layout.rightMargin: Look.pad
                    Layout.topMargin: 10
                    Layout.bottomMargin: 10
                    spacing: 8
                    RowLayout {
                        Label {
                            Layout.fillWidth: true
                            text: Look.t(modelData.name)
                            font.pixelSize: 17
                        }
                        Label {
                            text: modelData.text
                            color: Look.dim
                            font.pixelSize: 16
                        }
                    }
                    ProgressBar {
                        Layout.fillWidth: true
                        visible: modelData.present
                        from: 0; to: 100
                        value: modelData.percent
                        Material.accent: modelData.low ? Look.warn : page.Material.accent
                    }
                }
            }

            SettingsLink {
                info: true
                text: Look.t("system_operating_system_version")
                value: SystemInfo.osVersion
                onClicked: {
                    if (++page.heartTaps >= 5) {
                        page.heartTaps = 0
                        heart.pop()
                    }
                }
            }
            SettingsLink { info: true; text: Look.t("system_kernel_version"); value: SystemInfo.kernelVersion }
            SettingsLink {
                info: true
                text: Look.t("system_build_number")
                value: SystemInfo.buildNumber
                onClicked: {
                    var said = SystemInfo.tapBuild()
                    if (said !== "")
                        App.toast(said)
                }
            }
        }
    }

    // The thank-you: a heart grown from nothing with a bounce, held, faded.
    IconImage {
        id: heart
        parent: Overlay.overlay
        anchors.centerIn: parent
        source: Look.icon("heart")
        sourceSize: Qt.size(160, 160)
        color: "#e43746"
        visible: false
        scale: 0
        function pop() {
            anim.restart()
        }
        SequentialAnimation {
            id: anim
            PropertyAction { target: heart; property: "visible"; value: true }
            PropertyAction { target: heart; property: "opacity"; value: 1 }
            NumberAnimation { target: heart; property: "scale"; from: 0.01; to: 1; duration: 700; easing.type: Easing.OutBounce }
            PauseAnimation { duration: 250 }
            NumberAnimation { target: heart; property: "opacity"; to: 0; duration: 500 }
            PropertyAction { target: heart; property: "visible"; value: false }
        }
    }
}
