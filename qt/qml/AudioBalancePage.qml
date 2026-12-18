import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Channel balance, the stock player's own module and numbers: -20 to +20 dB
// in half-decibel steps, only ever attenuating. And mono, for a single
// earbud or one ear.
AudioPage {
    title: Look.t("musicsettings_balance_mono")

    function balanceText(t) {
        if (t === 0)
            return Look.t("centre")
        var m = Math.abs(t)
        return Look.t(t < 0 ? "left" : "right") + " " + Math.floor(m / 10) + "." + (m % 10) + " dB"
    }

    AudioToggle {
        text: Look.t("musicsettings_balance")
        checked: Sound.balance
        onToggled: Sound.balance = checked
    }
    AudioSlider {
        visible: Sound.balance
        valueText: balanceText(Sound.balanceValue)
        from: -200; to: 200; stepSize: 5
        value: Sound.balanceValue
        onMoved: (v) => Sound.balanceValue = Math.round(v)
    }
    AudioNote { text: Look.t("musicsettings_balance_note") }
    AudioToggle {
        text: Look.t("musicsettings_mono_audio")
        enabled: !Sound.bitPerfect
        checked: Sound.mono
        onToggled: Sound.mono = checked
    }
}
