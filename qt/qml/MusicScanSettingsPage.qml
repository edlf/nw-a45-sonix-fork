import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Scan options (musicsettings.c, build_scan_page): the scan and the check for
// new music, and how names are filed -- articles, artists and genres split,
// albums joined. The filing is applied once, when the page is left, however
// many of these were touched (library_reorganize); the exceptions page is
// part of this one and does not count as leaving it.
Page {
    id: page
    title: Look.t("musicsettings_scan_options")
    background: null

    LibraryNav { id: nav }

    StackView.onRemoved: Library.reorganizeIfChanged()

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
    component Action: ItemDelegate {
        Layout.fillWidth: true
        font.pixelSize: Look.menuFont
        implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
    }

    // The separators, as pills: any number at once.
    readonly property var artistPills: [[";", 1], ["/", 2], ["&", 4], [",", 8], ["feat.", 16], ["vs.", 32],
                                        ["x", 64], ["+", 128], ["with", 256], ["and", 512]]
    readonly property var genrePills: [[";", 1], ["/", 2], [",", 8]]

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            Action { text: Look.t("musicsettings_scan_music_library"); onClicked: nav.chooseFolders() }
            Note { text: Look.t("musicsettings_scan_music_library_note") }
            Action { text: Look.t("musicsettings_check_now"); onClicked: nav.checkNow() }
            Note { text: Look.t("libraryscan_check_note") }
            Toggle {
                text: Look.t("musicsettings_pull_to_check")
                checked: Library.pullToCheck
                onToggled: Library.pullToCheck = checked
            }
            Note { text: Look.t("musicsettings_pull_to_check_note") }

            Toggle {
                text: Look.t("musicsettings_do_not_ignore_articles")
                checked: Library.keepArticles
                onToggled: Library.keepArticles = checked
            }

            // What happens when the card comes back from somewhere else.
            Toggle {
                text: Look.t("musicsettings_detect_changes")
                checked: Library.detectChanges
                onToggled: Library.detectChanges = checked
            }
            Note { text: Look.t("musicsettings_detect_changes_note") }
            Toggle {
                visible: Library.detectChanges
                text: Look.t("musicsettings_detect_retagged")
                checked: Library.detectRetagged
                onToggled: Library.detectRetagged = checked
            }
            Note { visible: Library.detectChanges; text: Look.t("musicsettings_detect_retagged_note") }

            Toggle {
                text: Look.t("musicsettings_split_artists")
                checked: Library.splitArtists
                onToggled: Library.splitArtists = checked
            }
            MusicSettingsPills {
                visible: Library.splitArtists
                choices: page.artistPills.map(p => ({ label: p[0], on: (Library.artistSeparators & p[1]) !== 0 }))
                onPicked: (i) => Library.artistSeparators = Library.artistSeparators ^ page.artistPills[i][1]
            }
            Toggle {
                visible: Library.splitArtists
                text: Look.t("musicsettings_split_album_artists")
                checked: Library.splitAlbumArtists
                onToggled: Library.splitAlbumArtists = checked
            }
            ItemDelegate {
                visible: Library.splitArtists
                Layout.fillWidth: true
                font.pixelSize: Look.menuFont
                implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
                text: Look.t("musicsettings_unsplit_artists")
                onClicked: window.open("MusicArtistExceptionsPage.qml", {})
            }

            Toggle {
                text: Look.t("musicsettings_split_genres")
                checked: Library.splitGenres
                onToggled: Library.splitGenres = checked
            }
            MusicSettingsPills {
                visible: Library.splitGenres
                choices: page.genrePills.map(p => ({ label: p[0], on: (Library.genreSeparators & p[1]) !== 0 }))
                onPicked: (i) => Library.genreSeparators = Library.genreSeparators ^ page.genrePills[i][1]
            }
            Note { text: Look.t("musicsettings_split_note") }

            Toggle {
                text: Look.t("musicsettings_join_albums")
                checked: Library.joinAlbums
                onToggled: Library.joinAlbums = checked
            }
            Note { text: Look.t("musicsettings_join_albums_note") }
        }
    }
}
