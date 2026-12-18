import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The graphic equaliser: the board -- the curve the engine builds, a knob per
// band to drag, the dB scale on the left, each band's value above it and its
// frequency below -- then the chosen band with its steps, and the width.
AudioPage {
    id: page
    title: Look.t("equaliser")
    // Back from a page or the control centre: what is on now.
    StackView.onActivated: Sound.refresh()

    readonly property bool on: Sound.eqEnabled
    property int selected: 5
    readonly property color ink: on ? Material.accent : Look.dim

    // "+3,5", "-12", "0" above a band; "+3,5 dB" in the band card. The decimal
    // comma follows the base interface, as on the parametric's page.
    function shortDb(t) {
        var a = Math.abs(t), s = t < 0 ? "-" : t > 0 ? "+" : ""
        return s + Math.floor(a / 10) + (a % 10 ? "," + a % 10 : "")
    }
    function longDb(t) {
        var a = Math.abs(t), s = t < 0 ? "-" : t > 0 ? "+" : ""
        return s + Math.floor(a / 10) + "," + a % 10 + " dB"
    }
    function freqShort(hz) { return hz >= 1000 ? Math.floor(hz / 1000) + "k" : "" + hz }
    function freqLong(hz) { return hz >= 1000 ? Math.floor(hz / 1000) + " kHz" : hz + " Hz" }

    function step(delta) {
        var before = Eq.bands[selected]
        Eq.setBand(selected, delta === 0 ? 0 : before + delta)
        if (Eq.bands[selected] !== before)
            Eq.save()
    }

    actions: [
        ToolButton {
            icon.source: Look.icon("reset")
            enabled: page.on
            onClicked: {
                var d = window.popup("AudioConfirm.qml", {
                    title: Look.t("musicsettings_reset_the_equaliser"),
                    text: Look.t("musicsettings_eq_reset_confirm_note"),
                    action: "reset" })
                if (d)
                    d.confirmed.connect(() => Eq.reset())
            }
        },
        ToolButton {
            icon.source: Look.icon("music-settings")
            onClicked: window.open("EqPresetsPage.qml")
        }
    ]

    AudioToggle {
        text: Look.t("on")
        checked: Sound.eqEnabled
        onToggled: Sound.eqEnabled = checked
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.leftMargin: 8
        Layout.rightMargin: 8
        implicitHeight: board.height + 24
        color: "#1a1a20"
        radius: 12

        Item {
            id: board
            x: 12; y: 12
            width: parent.width - 24
            height: 330

            readonly property int axis: 40
            readonly property int topRow: 30
            readonly property int bottomRow: 30
            readonly property real plotW: width - axis - 6
            readonly property real plotH: height - topRow - bottomRow
            readonly property real colW: plotW / 10
            // From the 0 dB line to the top of the range.
            readonly property real halfRange: plotH / 2 - 15 - 2

            function columnX(i) { return axis + colW * (i + 0.5) }
            function valueY(t) { return topRow + plotH / 2 - t * halfRange / (Eq.maxDb * 10) }

            Canvas {
                id: plot
                x: board.axis; y: board.topRow
                width: board.plotW; height: board.plotH
                renderStrategy: Canvas.Immediate

                // One band is one octave, so the frequency doubles every column.
                // The lowest band's centre as the octave scale has it.
                property var freqs: []
                function makeFreqs() {
                    var points = 160, col = board.colW, first = col / 2
                    var lo = Math.log2(31.25) - first / col
                    var hi = Math.log2(31.25) + (width - first) / col
                    var f = []
                    for (var i = 0; i <= points; i++)
                        f.push(Math.round(Math.pow(2, lo + (hi - lo) * i / points)))
                    freqs = f
                }
                onWidthChanged: { makeFreqs(); requestPaint() }

                onPaint: {
                    var ctx = getContext("2d")
                    ctx.reset()
                    var w = width, h = height, mid = h / 2
                    var per = board.halfRange / (Eq.maxDb * 10)
                    // The scale every 6 dB, the 0 dB line stronger; a faint
                    // line down each band.
                    for (var db = -Eq.maxDb; db <= Eq.maxDb; db += 6) {
                        ctx.strokeStyle = Qt.rgba(0.6, 0.6, 0.64, db === 0 ? 0.45 : 0.16)
                        ctx.lineWidth = db === 0 ? 2 : 1
                        var y = Math.round(mid - db * 10 * per) + 0.5
                        ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y); ctx.stroke()
                    }
                    ctx.strokeStyle = Qt.rgba(0.6, 0.6, 0.64, 0.08)
                    ctx.lineWidth = 1
                    for (var b = 0; b < 10; b++) {
                        var x = Math.round(board.colW * (b + 0.5)) + 0.5
                        ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, h); ctx.stroke()
                    }
                    if (freqs.length < 2)
                        return
                    var t = Eq.response(freqs)
                    var n = t.length - 1
                    ctx.beginPath()
                    ctx.moveTo(0, mid)
                    for (var i = 0; i <= n; i++)
                        ctx.lineTo(w * i / n, mid - t[i] * per)
                    ctx.lineTo(w, mid)
                    ctx.closePath()
                    ctx.fillStyle = Qt.rgba(page.ink.r, page.ink.g, page.ink.b, 0.22)
                    ctx.fill()
                    ctx.beginPath()
                    for (i = 0; i <= n; i++) {
                        if (i === 0)
                            ctx.moveTo(0, mid - t[0] * per)
                        else
                            ctx.lineTo(w * i / n, mid - t[i] * per)
                    }
                    ctx.strokeStyle = page.ink
                    ctx.lineWidth = 3
                    ctx.stroke()
                }

                Connections {
                    target: Eq
                    function onChanged() { plot.requestPaint() }
                }
            }

            // The scale, right-aligned against the plot.
            Repeater {
                model: [12, 6, 0, -6, -12]
                delegate: Label {
                    required property int modelData
                    width: board.axis - 8
                    y: board.valueY(modelData * 10) - height / 2
                    horizontalAlignment: Text.AlignRight
                    text: (modelData > 0 ? "+" : "") + modelData
                    font.pixelSize: 13
                    color: Look.dim
                }
            }

            Repeater {
                model: 10
                delegate: Item {
                    id: band
                    required property int index
                    readonly property int tenths: Eq.bands[index]
                    readonly property bool chosen: index === page.selected
                    anchors.fill: parent

                    Label {
                        width: board.colW + 6
                        x: board.columnX(band.index) - width / 2
                        y: 2
                        horizontalAlignment: Text.AlignHCenter
                        text: page.shortDb(band.tenths)
                        font.pixelSize: 13
                        color: band.chosen && page.on ? Material.accent : Look.dim
                    }
                    Label {
                        width: board.colW + 6
                        x: board.columnX(band.index) - width / 2
                        y: board.height - board.bottomRow + 6
                        horizontalAlignment: Text.AlignHCenter
                        text: page.freqShort(Eq.freqs[band.index])
                        font.pixelSize: 13
                        color: Look.dim
                    }
                    Rectangle {
                        readonly property int size: band.chosen ? 30 : 22
                        width: size; height: size; radius: size / 2
                        x: board.columnX(band.index) - size / 2
                        y: board.valueY(band.tenths) - size / 2
                        color: band.chosen ? page.ink : "white"
                        border.color: band.chosen ? "white" : page.ink
                        border.width: band.chosen ? 3 : 4
                    }
                }
            }

            // A press picks the band under it; a drag moves it, written to the
            // file when the finger lifts.
            MouseArea {
                anchors.fill: parent
                enabled: page.on
                preventStealing: true
                property real pressY
                property int pressValue
                property bool dragging
                onPressed: (mouse) => {
                    var b = Math.floor((mouse.x - board.axis) / board.colW)
                    page.selected = Math.max(0, Math.min(9, b))
                    pressY = mouse.y
                    pressValue = Eq.bands[page.selected]
                    dragging = false
                }
                onPositionChanged: (mouse) => {
                    var dy = mouse.y - pressY
                    if (!dragging && Math.abs(dy) < 4)
                        return
                    dragging = true
                    Eq.setBand(page.selected, pressValue - Math.round(dy * Eq.maxDb * 10 / board.halfRange))
                }
                onReleased: if (dragging) Eq.save()
                onCanceled: if (dragging) Eq.save()
            }
        }
    }

    // The chosen band, and its steps (held, they keep stepping).
    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: Look.pad
        Layout.rightMargin: Look.pad
        Layout.topMargin: 8
        enabled: page.on
        opacity: page.on ? 1 : 0.5
        spacing: 8
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Label { text: page.freqLong(Eq.freqs[page.selected]); font.pixelSize: 18 }
            Label { text: page.longDb(Eq.bands[page.selected]); color: page.ink; font.pixelSize: 16 }
        }
        SolidButton {
            text: "−"; font.pixelSize: 24
            implicitWidth: 56; implicitHeight: 56
            autoRepeat: true
            onClicked: page.step(-Eq.stepTenths)
        }
        SolidButton {
            text: "+"; font.pixelSize: 24
            implicitWidth: 56; implicitHeight: 56
            autoRepeat: true
            onClicked: page.step(Eq.stepTenths)
        }
        SolidButton {
            icon.source: Look.icon("reset")
            implicitWidth: 56; implicitHeight: 56
            onClicked: page.step(0)
        }
    }

    AudioSection { text: Look.t("eq_width") }
    AudioPills {
        choices: [Look.t("eq_width_wide"), Look.t("eq_width_normal"), Look.t("eq_width_narrow")]
        current: Eq.width
        onPicked: (i) => Eq.width = i
    }
    AudioNote { text: Look.t("eq_width_note") }
    AudioNote {
        visible: Eq.headroom < 0
        text: Look.t("eq_headroom_note").replace("%s",
              Math.floor(-Eq.headroom / 10) + "," + (-Eq.headroom % 10) + " dB")
    }
    AudioNote { text: Look.t("eq_page_note") }
}
