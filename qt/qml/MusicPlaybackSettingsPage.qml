import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Queue and playback (musicsettings.c, build_playback_page): what playback
// does around a track rather than to it -- where "Add to queue" puts a track,
// which shuffle "Play in random order" starts, the sleep timer, which track
// comes next when the queue runs out, and what survives the power switch.
Page {
    id: page
    title: Look.t("musicsettings_playback_queue")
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

    // The control centre switches the same timer from outside this page.
    StackView.onActivated: sleepRow.load()

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 40
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 2

            // "Add to queue" in the library, the search and the browser.
            Label {
                Layout.fillWidth: true
                Layout.topMargin: 12
                Layout.leftMargin: Look.pad
                text: Look.t("add_to_queue")
                font.pixelSize: 17
            }
            MusicSettingsPills {
                Layout.topMargin: 6
                choices: [{ label: Look.t("queue_add_next"), on: !Library.enqueueAtEnd },
                          { label: Look.t("queue_add_end"), on: Library.enqueueAtEnd }]
                onPicked: (i) => Library.enqueueAtEnd = i === 1
            }

            Toggle {
                text: Look.t("musicsettings_continuous_shuffle")
                checked: Library.endlessShuffle
                onToggled: Library.endlessShuffle = checked
            }
            Note { text: Look.t("musicsettings_shuffle_note") }

            // The sleep timer: its switch, and the hours and minutes it shows
            // while on. A new length is a new stretch, from now.
            Toggle {
                id: sleepRow
                text: Look.t("sleep_timer")
                function load() {
                    checked = Library.sleepTimer
                    hours.value = Math.floor(Library.sleepMinutes / 60)
                    minutes.value = Library.sleepMinutes % 60
                }
                Component.onCompleted: load()
                onToggled: Library.sleepTimer = checked
            }
            RowLayout {
                visible: sleepRow.checked
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                spacing: 8
                SpinBox {
                    id: hours
                    from: 0; to: 23
                    textFromValue: (v) => v + " h"
                    onValueModified: Library.sleepMinutes = hours.value * 60 + minutes.value
                }
                SpinBox {
                    id: minutes
                    from: 0; to: 59
                    stepSize: 5
                    textFromValue: (v) => v + " min"
                    onValueModified: Library.sleepMinutes = hours.value * 60 + minutes.value
                }
            }

            // One record into the next, instead of the queue running out.
            Toggle {
                text: Look.t("musicsettings_play_albums_back_to_back")
                checked: Library.albumChaining
                onToggled: Library.albumChaining = checked
            }
            Note { text: Look.t("musicsettings_album_chaining_note") }
            Toggle {
                text: Look.t("musicsettings_play_by_folder")
                checked: Library.folderChaining
                onToggled: Library.folderChaining = checked
            }
            Note { text: Look.t("musicsettings_folder_chaining_note") }

            Toggle {
                text: Look.t("musicsettings_remember_track")
                checked: Library.rememberTrack
                onToggled: Library.rememberTrack = checked
            }
            Toggle {
                text: Look.t("musicsettings_remember_volume")
                checked: Library.rememberVolume
                onToggled: Library.rememberVolume = checked
            }
        }
    }
}
