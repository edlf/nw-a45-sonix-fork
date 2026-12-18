import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Music settings > Now Playing: how the page of the track that is playing is
// arranged, the colour it wears, whose name it shows, and whether the player
// starts on it. Linked from MusicSettingsPage.
Page {
    id: page
    title: Look.t("musicsettings_now_playing")
    background: null

    component Toggle: SwitchDelegate {
        Layout.fillWidth: true
        font.pixelSize: Look.menuFont
        implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
    }

    // What a switch does, under it.
    component Note: Label {
        Layout.fillWidth: true
        Layout.leftMargin: Look.pad
        Layout.rightMargin: Look.pad
        Layout.bottomMargin: 10
        wrapMode: Text.Wrap
        color: Look.dim
        font.pixelSize: 14
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            // The arrangement. The page owns the setting: Player.layout stores
            // it, and Now Playing decides again what the playing source gets.
            ChoiceRow {
                text: Look.t("musicsettings_player_layout")
                choices: [
                    { label: Look.t("musicsettings_layout_standard") },
                    { label: Look.t("musicsettings_layout_alternative") },
                    { label: Look.t("musicsettings_layout_studio") }
                ]
                current: Player.layout
                onPicked: (i) => Player.layout = i
            }
            // Said rather than left to be discovered: Waveform is built out of
            // a file on the card, so anything else gets Standard whatever this
            // says. Studio takes everything.
            Note { text: Look.t("musicsettings_local_only_note") }

            Toggle {
                text: Look.t("musicsettings_cover_accent")
                checked: Player.coverAccent
                onToggled: Player.coverAccent = checked
            }
            Note { text: Look.t("musicsettings_cover_accent_note") }

            // Whose name goes under the title on Now Playing, in the control
            // centre and on the screensaver: the album's artist, or the
            // track's own.
            Toggle {
                text: Look.t("musicsettings_track_artist")
                checked: Player.trackArtist
                onToggled: Player.trackArtist = checked
            }
            Note { text: Look.t("musicsettings_track_artist_note") }

            // Read once, at startup.
            Toggle {
                text: Look.t("musicsettings_nowplaying_at_boot")
                checked: Config.getBool("music", "nowplaying_at_boot", false)
                onToggled: Config.setBool("music", "nowplaying_at_boot", checked)
            }
            Note { text: Look.t("musicsettings_nowplaying_at_boot_note") }
        }
    }
}
