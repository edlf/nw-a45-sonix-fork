import QtQuick
import QtQuick.Layouts
import Sonix.Backend

// The parametric chain's response, 20 Hz to 20 kHz spaced by decade: four
// vertical lines fall on 20, 200, 2k and 20k, and the middle of five
// horizontal ones on 0 dB. +/-18 dB, the same arithmetic the audio runs on.
Rectangle {
    id: card
    Layout.fillWidth: true
    Layout.leftMargin: 8
    Layout.rightMargin: 8
    implicitHeight: 236
    color: Look.card
    radius: 12

    Canvas {
        id: graph
        anchors.fill: parent
        renderStrategy: Canvas.Immediate
        onWidthChanged: requestPaint()

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.translate(14, 14)
            var w = width - 28, h = 168
            ctx.fillStyle = Appearance.dark ? Appearance.surface : Appearance.background
            ctx.fillRect(0, 0, w, h)
            ctx.strokeStyle = Qt.rgba(0.6, 0.6, 0.64, 0.25)
            ctx.lineWidth = 1
            for (var i = 0; i < 5; i++) {
                var y = Math.round(6 + (h - 12) * i / 4) + 0.5
                ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y); ctx.stroke()
            }
            for (i = 0; i < 4; i++) {
                var x = Math.round(6 + (w - 12) * i / 3) + 0.5
                ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, h); ctx.stroke()
            }
            // Under the vertical lines. Drawn, not four Texts, which take
            // longer to make; the generic font, as in EqPage.qml.
            ctx.font = "14px sans-serif"
            ctx.textAlign = "center"
            ctx.textBaseline = "middle"
            ctx.fillStyle = Look.dim
            var names = ["20", "200", "2k", "20k"]
            for (i = 0; i < 4; i++)
                ctx.fillText(names[i], 6 + (w - 12) * i / 3, h + 24)
            var c = Peq.curve
            var n = c.length - 1
            if (n < 1)
                return
            ctx.beginPath()
            for (i = 0; i <= n; i++) {
                var px = 6 + (w - 12) * i / n
                var py = 6 + (h - 12) * (180 - c[i]) / 360
                if (i === 0)
                    ctx.moveTo(px, py)
                else
                    ctx.lineTo(px, py)
            }
            ctx.strokeStyle = Appearance.accent
            ctx.lineWidth = 3
            ctx.stroke()
        }

        Connections {
            target: Peq
            function onChanged() { graph.requestPaint() }
        }
    }
}
