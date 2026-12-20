import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonix.Backend

// The parametric equaliser: the response curve and the list of its bands, so
// the whole filter reads at a glance. A band opens a page of its own.
// Everything but the switch goes dead and half-lit while it is off.
AudioPage {
    id: page
    title: Look.t("peq")
    // Back from a page or the control centre: what is on now.
    StackView.onActivated: Sound.refresh()

    readonly property bool on: Sound.peqEnabled

    // Filter shapes are named here, not by the engine.
    readonly property var typeKeys: ["peq_peak", "peq_low_shelf", "peq_high_shelf", "peq_low_pass", "peq_high_pass"]
    function typeLabel(t) { return Look.t(typeKeys[t] || "") }
    function hasGain(t) { return t <= 2 }
    // "105 Hz", "12,0 kHz"; "+4,5 dB" -- the sign explicit, boost or cut
    // being the first thing read on a curve.
    function freqText(hz) {
        return hz < 1000 ? hz + " Hz" : Math.floor(hz / 1000) + "," + Math.floor(hz % 1000 / 100) + " kHz"
    }
    function gainText(t) {
        var a = Math.abs(t)
        return (t < 0 ? "-" : t > 0 ? "+" : "") + Math.floor(a / 10) + "," + a % 10 + " dB"
    }
    function qText(c) { return Math.floor(c / 100) + "," + ("0" + c % 100).slice(-2) }
    // A pass filter has no gain: its shape takes the place of "0,0 dB".
    function summary(b) {
        if (!b.on)
            return Look.t("peq_off")
        if (!hasGain(b.type))
            return typeLabel(b.type) + "  " + freqText(b.freq)
        return freqText(b.freq) + "  " + gainText(b.gain)
    }
    function bandName(i) { return Look.t("peq_band").replace("%d", i + 1) }

    // Wi-Fi comes and goes while the page is open.
    Timer {
        interval: 1000
        repeat: true
        running: App.rendering && page.StackView.status === StackView.Active
        onTriggered: AutoEq.checkNetwork()
    }

    actions: [
        ToolButton {
            icon.source: Look.icon("audio-waveform")
            opacity: AutoEq.networkReady ? 1 : 0.4
            onClicked: if (!AutoEq.networkNeeded()) window.open("AutoEqPage.qml")
        },
        ToolButton {
            icon.source: Look.icon("music-settings")
            onClicked: window.open("PeqPresetsPage.qml")
        },
        ToolButton {
            icon.source: Look.icon("reset")
            enabled: page.on
            onClicked: {
                var d = window.popup("AudioConfirm.qml", {
                    title: Look.t("peq_reset_the_parametric_equaliser"),
                    text: Look.t("peq_reset_all_confirm_note").replace("%d", Peq.count),
                    action: "reset" })
                if (d)
                    d.confirmed.connect(() => Peq.reset())
            }
        }
    ]

    AudioToggle {
        text: Look.t("on")
        checked: Sound.peqEnabled
        onToggled: Sound.peqEnabled = checked
    }

    PeqGraph {}

    AudioSlider {
        id: preamp
        enabled: page.on
        opacity: page.on ? 1 : 0.4
        text: Look.t("peq_preamp")
        valueText: page.gainText(Peq.preamp)
        valueTappable: true
        from: 0; to: Peq.preampSteps - 1
        value: Peq.indexFromPreamp(Peq.preamp)
        onMoved: (v) => Peq.preamp = Peq.preampFromIndex(Math.round(v))
        onValueClicked: {
            var p = Peq.preamp, a = Math.abs(p)
            var k = window.popup("PeqKeypad.qml", {
                heading: Look.t("peq_preamp"),
                text: (p < 0 ? "-" : "") + Math.floor(a / 10) + "," + a % 10 })
            if (k)
                k.entered.connect((t) => Peq.enter(2, 0, t))
        }
    }
    // The automatic anti-clipping cut, under the preamp because it is the
    // same quantity: one chosen by the listener, one by the engine.
    AudioNote {
        visible: Peq.headroom !== 0
        text: Look.t("peq_headroom_auto").replace("%s", page.gainText(Peq.headroom))
    }

    // A row a band, ~8 ms each to make: the four in sight with the page,
    // the rest in the background below them.
    component BandRow: AudioLinkRow {
        required property var modelData
        property int band
        enabled: page.on
        text: page.bandName(band)
        value: page.summary(modelData)
        active: modelData.on
        onClicked: window.open("PeqBandPage.qml", { band: band })
    }
    Repeater {
        model: Peq.bands.slice(0, 4)
        delegate: BandRow {
            required property int index
            band: index
        }
    }
    Loader {
        Layout.fillWidth: true
        asynchronous: true
        sourceComponent: Column {
            Repeater {
                model: Peq.bands.slice(4)
                delegate: BandRow {
                    required property int index
                    band: index + 4
                    width: parent ? parent.width : 0
                }
            }
        }
    }
}
