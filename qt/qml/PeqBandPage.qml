import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// One band of the parametric equaliser: on, its shape, frequency, gain and Q.
AudioPage {
    id: page
    property int band: 0
    readonly property var b: Peq.bands[band]
    readonly property var typeKeys: ["peq_peak", "peq_low_shelf", "peq_high_shelf", "peq_low_pass", "peq_high_pass"]

    title: Look.t("peq_band").replace("%d", band + 1)

    function freqText(hz) {
        return hz < 1000 ? hz + " Hz" : Math.floor(hz / 1000) + "," + Math.floor(hz % 1000 / 100) + " kHz"
    }
    function gainText(t) {
        var a = Math.abs(t)
        return (t < 0 ? "-" : t > 0 ? "+" : "") + Math.floor(a / 10) + "," + a % 10 + " dB"
    }
    function qText(c) { return Math.floor(c / 100) + "," + ("0" + c % 100).slice(-2) }

    // One botched band is redone far more often than the whole curve.
    actions: ToolButton {
        icon.source: Look.icon("reset")
        onClicked: {
            var d = window.popup("AudioConfirm.qml", {
                title: Look.t("peq_band_reset_confirm").replace("%d", page.band + 1),
                text: Look.t("peq_band_reset_confirm_note"),
                action: "reset" })
            if (d)
                d.confirmed.connect(() => Peq.resetBand(page.band))
        }
    }

    AudioToggle {
        text: Look.t("peq_on_2")
        checked: page.b.on
        onToggled: Peq.setBand(page.band, "on", checked ? 1 : 0)
    }

    // Shapes as buttons rather than a menu: only five, and seeing the others
    // is half of choosing.
    AudioSection { text: Look.t("peq_shape") }
    AudioPills {
        choices: page.typeKeys.map(k => Look.t(k))
        current: page.b.type
        onPicked: (i) => Peq.setBand(page.band, "type", i)
    }

    AudioSlider {
        text: Look.t("peq_frequency")
        valueText: page.freqText(page.b.freq)
        from: 0; to: Peq.freqSteps - 1
        value: Peq.indexFromFreq(page.b.freq)
        onMoved: (v) => Peq.setBand(page.band, "freq", Peq.freqFromIndex(Math.round(v)))
    }
    // No gain on a low-pass or a high-pass: hidden rather than left to take
    // changes that do nothing.
    AudioSlider {
        visible: page.b.type <= 2
        text: Look.t("gain")
        valueText: page.gainText(page.b.gain)
        valueTappable: true
        from: 0; to: Peq.gainSteps - 1
        value: Peq.indexFromGain(page.b.gain)
        onMoved: (v) => Peq.setBand(page.band, "gain", Peq.gainFromIndex(Math.round(v)))
        onValueClicked: {
            var g = page.b.gain, a = Math.abs(g)
            var k = window.popup("PeqKeypad.qml", {
                heading: Look.t("gain"),
                text: (g < 0 ? "-" : "") + Math.floor(a / 10) + "," + a % 10 })
            if (k)
                k.entered.connect((t) => Peq.enter(0, page.band, t))
        }
    }
    AudioSlider {
        text: "Q"
        valueText: page.qText(page.b.q)
        valueTappable: true
        from: 0; to: Peq.qSteps - 1
        value: Peq.indexFromQ(page.b.q)
        onMoved: (v) => Peq.setBand(page.band, "q", Peq.qFromIndex(Math.round(v)))
        onValueClicked: {
            var k = window.popup("PeqKeypad.qml", {
                heading: "Q", unit: "", signed: false, text: page.qText(page.b.q) })
            if (k)
                k.entered.connect((t) => Peq.enter(1, page.band, t))
        }
    }
}
