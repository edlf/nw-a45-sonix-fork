import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Library (musicsettings.c, build_library_page): everything about finding the
// music -- the Music page's tiles and Cover Flow, what an artist opens on, how
// an album's page and a list's rows are drawn, where a list opens, and
// whether tracks can be deleted from it.
Page {
    id: page
    title: Look.t("musicsettings_library")
    background: null

    component Toggle: SwitchDelegate {
        Layout.fillWidth: true
        font.pixelSize: Look.menuFont
        implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
    }
    component Note: Label {
        Layout.fillWidth: true
        Layout.leftMargin: Look.pad
        Layout.rightMargin: Look.pad
        Layout.bottomMargin: 8
        wrapMode: Text.Wrap
        color: Look.dim
        font.pixelSize: 14
    }

    // The lists "Show artist" can be on, each on or off; at least one stays.
    readonly property var artistPills: [["music_all_tracks", 1], ["albums", 2], ["music_genres", 4],
                                        ["favourites", 8], ["playlists", 16]]

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            ItemDelegate {
                Layout.fillWidth: true
                font.pixelSize: Look.menuFont
                implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
                text: Look.t("musicsettings_rearrange_main_page")
                onClicked: window.open("MusicTilesPage.qml", {})
            }

            // A second way into the records, not a replacement for the list.
            Toggle {
                text: Look.t("cover_flow")
                checked: Library.coverFlow
                onToggled: Library.coverFlow = checked
            }
            Note { text: Look.t("cover_flow_note") }

            Toggle {
                text: Look.t("musicsettings_album_view")
                checked: Library.albumView
                onToggled: Library.albumView = checked
            }
            Note { text: Look.t("musicsettings_artist_opens_albums_note") }

            Toggle {
                text: Look.t("musicsettings_album_head")
                checked: Library.albumHead
                onToggled: Library.albumHead = checked
            }
            Note { text: Look.t("musicsettings_album_head_note") }

            Toggle {
                text: Look.t("musicsettings_show_artist")
                checked: Library.showArtist
                onToggled: Library.showArtist = checked
            }
            MusicSettingsPills {
                visible: Library.showArtist
                choices: page.artistPills.map(p => ({ label: Look.t(p[0]), on: (Library.artistLists & p[1]) !== 0 }))
                onPicked: (i) => Library.artistLists = Library.artistLists ^ page.artistPills[i][1]
            }
            Note { text: Look.t("musicsettings_show_artist_note") }

            // It comes from what the scan wrote down: a library indexed by an
            // older build wears no badges until it is scanned again.
            Toggle {
                text: Look.t("audio_quality")
                checked: Library.qualityBadges
                onToggled: Library.qualityBadges = checked
            }
            Note { text: Look.t("musicsettings_shows_the_tracks_audio_quality_wi") }

            Toggle {
                text: Look.t("musicsettings_go_to_current")
                checked: Library.goToCurrent
                onToggled: Library.goToCurrent = checked
            }
            Note { text: Look.t("musicsettings_go_to_current_note") }

            // The one button on these lists that cannot be undone.
            Toggle {
                text: Look.t("musicsettings_allow_delete")
                checked: Library.allowDelete
                onToggled: Library.allowDelete = checked
            }
            Note { text: Look.t("musicsettings_allow_delete_note") }
        }
    }
}
