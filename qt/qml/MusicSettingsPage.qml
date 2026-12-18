import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// Music settings (musicsettings_init), the Music page's gear: the library --
// how it is scanned, how its lists look, the Now Playing page -- and what
// playback does around a track: the queue, and crossfade and gapless.
Page {
    id: page
    title: Look.t("music")
    background: null

    component Section: Label {
        Layout.fillWidth: true
        Layout.topMargin: 18
        Layout.leftMargin: Look.pad
        font.pixelSize: 14
        font.bold: true
        color: Material.accent
    }

    component Link: ItemDelegate {
        property string page
        Layout.fillWidth: true
        font.pixelSize: Look.menuFont
        implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
        contentItem: RowLayout {
            Label { Layout.fillWidth: true; text: parent.parent.text; font: parent.parent.font }
            IconImage { color: Material.foreground; source: Look.icon("chevron-right"); sourceSize: Qt.size(20, 20); opacity: 0.5 }
        }
        onClicked: window.open(page, {})
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            Section { text: Look.t("musicsettings_section_library") }
            Link { text: Look.t("musicsettings_scan_options"); page: "MusicScanSettingsPage.qml" }
            Link { text: Look.t("musicsettings_library"); page: "MusicLibrarySettingsPage.qml" }
            Link { text: Look.t("musicsettings_now_playing"); page: "NowPlayingSettingsPage.qml" }

            Section { text: Look.t("musicsettings_section_playback") }
            Link { text: Look.t("musicsettings_playback_queue"); page: "MusicPlaybackSettingsPage.qml" }
            Link { text: Look.t("musicsettings_crossfade_gapless"); page: "CrossfadePage.qml" }
        }
    }
}
