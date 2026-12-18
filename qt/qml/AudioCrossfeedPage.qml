import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Crossfeed: a switch and three numbers. Turning it on without touching
// anything else already gives a sensible tuning; the cutoff and the delay are
// further down for whoever wants them, and hidden while it is off -- numbers
// that affect nothing are worse left to be dragged.
AudioPage {
    title: Look.t("musicsettings_crossfeed")

    actions: ToolButton {
        icon.source: Look.icon("reset")
        onClicked: Sound.crossfeedDefaults()
    }

    AudioToggle {
        text: Look.t("musicsettings_crossfeed")
        checked: Sound.crossfeed
        onToggled: Sound.crossfeed = checked
    }
    AudioSlider {
        visible: Sound.crossfeed
        text: Look.t("musicsettings_amount")
        valueText: Sound.crossfeedLevel + "%"
        from: 10; to: 100; stepSize: 5
        value: Sound.crossfeedLevel
        onMoved: (v) => Sound.crossfeedLevel = Math.round(v)
    }
    AudioSlider {
        visible: Sound.crossfeed
        text: Look.t("musicsettings_cutoff_frequency")
        valueText: Sound.crossfeedCutoff + " Hz"
        from: 300; to: 2000; stepSize: 50
        value: Sound.crossfeedCutoff
        onMoved: (v) => Sound.crossfeedCutoff = Math.round(v)
    }
    AudioSlider {
        visible: Sound.crossfeed
        text: Look.t("musicsettings_delay")
        valueText: Sound.crossfeedDelay + " µs"
        from: 0; to: 600; stepSize: 20
        value: Sound.crossfeedDelay
        onMoved: (v) => Sound.crossfeedDelay = Math.round(v)
    }
}
