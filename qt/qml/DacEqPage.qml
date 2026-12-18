import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The codec's own five-band equaliser. The sliders show their value as they
// move but write the codec only when let go: every write dips the output for
// a moment, which dragging would turn into a stutter.
AudioPage {
    title: Look.t("musicsettings_dac_eq")

    function dbText(db) { return (db > 0 ? "+" : "") + db + " dB" }

    AudioToggle {
        text: Look.t("musicsettings_dac_eq")
        checked: Sound.dacEq
        onToggled: Sound.dacEq = checked
    }
    Repeater {
        model: Sound.dacEqBands
        delegate: AudioSlider {
            id: band
            required property var modelData
            required property int index
            property int shown: modelData.db
            text: modelData.name
            valueText: dbText(pressed ? shown : modelData.db)
            from: Sound.dacEqMin
            to: Sound.dacEqMax
            value: modelData.db
            onMoved: (v) => shown = Math.round(v)
            onReleased: Sound.setDacEqBand(index, shown)
        }
    }
    AudioNote {
        visible: Sound.dacEqPulled > 0
        text: Look.t("musicsettings_dac_eq_headroom").replace("%s",
              Math.floor(Sound.dacEqPulled / 10) + "," + (Sound.dacEqPulled % 10))
    }
    ItemDelegate {
        Layout.fillWidth: true
        font.pixelSize: Look.menuFont
        implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
        text: Look.t("reset")
        icon.source: Look.icon("reset")
        onClicked: Sound.resetDacEq()
    }
    AudioNote { text: Look.t("musicsettings_dac_eq_note") }
}
