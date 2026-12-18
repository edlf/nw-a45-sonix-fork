import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Soundfield: the stock player's stereo width control, 0.00 to 2.00 in steps
// of 0.05 -- the range the original's own plugin declares.
AudioPage {
    title: Look.t("musicsettings_soundfield")

    function widthText(h) { return Math.floor(h / 100) + "." + ("0" + (h % 100)).slice(-2) }

    AudioToggle {
        text: Look.t("musicsettings_soundfield")
        checked: Sound.soundfield
        onToggled: Sound.soundfield = checked
    }
    AudioSlider {
        visible: Sound.soundfield
        valueText: widthText(Sound.soundfieldWidth)
        from: 0; to: 200; stepSize: 5
        value: Sound.soundfieldWidth
        onMoved: (v) => Sound.soundfieldWidth = Math.round(v)
    }
    AudioNote { text: Look.t("musicsettings_soundstage_note") }
}
