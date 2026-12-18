import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Audio settings: the sound, from the engine's gains to the effects, the
// volume and the DAC's own controls at the end.
AudioPage {
    id: page
    title: Look.t("audio_settings")
    // Back from a page or the control centre: what is on now.
    StackView.onActivated: Sound.refresh()

    // While bit-perfect is on, nothing under it acts on the sound: the rows
    // that would are greyed out and deaf to touch.
    readonly property bool held: Sound.bitPerfect

    AudioSection { text: Look.t("musicsettings_section_sound") }
    AudioToggle {
        text: Look.t("musicsettings_bit_perfect")
        checked: Sound.bitPerfect
        onToggled: Sound.bitPerfect = checked
    }

    // ReplayGain: off, or corrected per track, per album, or per track when
    // shuffled.
    AudioToggle {
        text: Look.t("musicsettings_replay_gain")
        enabled: !page.held
        checked: Sound.replayGain !== 0
        onToggled: Sound.setReplayGainOn(checked)
    }
    AudioPills {
        visible: Sound.replayGain !== 0
        enabled: !page.held
        choices: [Look.t("track"), Look.t("albums"), Look.t("track_when_shuffled")]
        current: Sound.replayGain - 1
        onPicked: (i) => Sound.replayGain = i + 1
    }

    AudioLinkRow {
        text: Look.t("equaliser")
        enabled: !page.held
        active: Sound.eqEnabled
        onClicked: window.open("EqPage.qml")
    }
    // The PEQ right below: the same thing said more precisely.
    AudioLinkRow {
        text: Look.t("peq")
        enabled: !page.held
        active: Sound.peqEnabled
        onClicked: window.open("PeqPage.qml")
    }

    AudioSection { text: Look.t("musicsettings_section_effects") }
    AudioLinkRow {
        text: Look.t("musicsettings_soundfield")
        enabled: !page.held
        active: Sound.soundfield
        onClicked: window.open("AudioSoundfieldPage.qml")
    }
    // Next to soundfield: one widens the stereo image, the other pulls it back
    // inside the head.
    AudioLinkRow {
        text: Look.t("musicsettings_crossfeed")
        enabled: !page.held
        active: Sound.crossfeed
        onClicked: window.open("AudioCrossfeedPage.qml")
    }
    AudioLinkRow {
        text: Look.t("musicsettings_balance_mono")
        enabled: !page.held
        active: Sound.balance
        onClicked: window.open("AudioBalancePage.qml")
    }

    AudioSection { text: Look.t("musicsettings_section_volume") }
    AudioLinkRow {
        text: Look.t("musicsettings_volume_limit")
        active: Sound.volumeLimit
        onClicked: window.open("AudioVolumeLimitPage.qml")
    }

    // The codec's own: the choice of volume table, when the driver offers
    // more than one, and its equaliser.
    AudioSection {
        visible: Sound.gainModes.length > 1 || Sound.dacEqAvailable
        text: Look.t("musicsettings_section_dac")
    }
    AudioLinkRow {
        visible: Sound.gainModes.length > 1
        text: Look.t("musicsettings_gain_mode")
        value: Sound.gainModes[Sound.gainMode] || ""
        onClicked: window.open("AudioGainModePage.qml")
    }
    AudioLinkRow {
        visible: Sound.dacEqAvailable
        enabled: !page.held
        text: Look.t("musicsettings_dac_eq")
        value: Look.t(Sound.dacEq ? "musicsettings_dac_eq_on" : "musicsettings_dac_eq_off")
        onClicked: window.open("DacEqPage.qml")
    }
}
