import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Crossfade and gapless: what happens between two tracks.
AudioPage {
    title: Look.t("musicsettings_crossfade_gapless")
    // Back from a page or the control centre: what is on now.
    StackView.onActivated: Sound.refresh()

    // No gaps between tracks: a PCM that stays open, for music on the card
    // and between tracks of the same format only. The engine's state, not the
    // file's.
    AudioToggle {
        text: Look.t("musicsettings_gapless_playback")
        checked: Config.gapless
        onToggled: Config.gapless = checked
    }
    // The volume ramp at each end of a track; held off by bit-perfect.
    AudioToggle {
        text: Look.t("fade")
        enabled: !Sound.bitPerfect
        checked: Sound.fade
        onToggled: Sound.fade = checked
    }
    AudioSlider {
        visible: Sound.fade
        enabled: !Sound.bitPerfect
        valueText: Sound.fadeSeconds + " s"
        from: 1; to: 10
        value: Sound.fadeSeconds
        onMoved: (v) => Sound.fadeSeconds = Math.round(v)
    }
    AudioNote { text: Look.t("musicsettings_fade_note") }
}
