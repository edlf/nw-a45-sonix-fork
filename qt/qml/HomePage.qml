import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The main menu: the places, as tiles, two by three like the LVGL player's.
Page {
    id: home

    // The room the mini player would take, while it is hidden: the tiles are
    // laid out as if it were there, so they do not move when it appears.
    property real reserve: 0

    signal openPage(string url, var props)
    signal openNowPlaying()

    background: null

    GridLayout {
        anchors.fill: parent
        anchors.margins: Look.pad
        anchors.bottomMargin: Look.pad + home.reserve
        columns: 2
        uniformCellWidths: true
        uniformCellHeights: true
        rowSpacing: 12
        columnSpacing: 12

        Repeater {
            model: [
                { key: "music", icon: "music-2", page: "MusicPage.qml" },
                { key: "audio_settings", icon: "equalizer", page: "AudioSettingsPage.qml" },
                { key: "fm_radio", icon: "radio", page: "RadioPage.qml" },
                { key: "wireless", icon: "wifi", page: "WirelessPage.qml" },
                { key: "settings", icon: "music-settings", page: "SettingsPage.qml" },
                { key: "more", icon: "more", page: "MorePage.qml" },
            ].filter(e => e.key !== "fm_radio" || App.fmAvailable)
            delegate: SolidButton {
                required property var modelData
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.maximumHeight: 160
                display: AbstractButton.TextUnderIcon
                icon.source: Look.icon(modelData.icon)
                icon.width: 40
                icon.height: 40
                text: Look.t(modelData.key)
                font.pixelSize: 18
                font.capitalization: Font.MixedCase
                onClicked: home.openPage(modelData.page, {})
            }
        }
    }
}
