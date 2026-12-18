import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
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
    color: "#1a1a20"
    radius: 12

    Canvas {
        id: graph
        x: 14; y: 14
        width: parent.width - 28
        height: 168
        renderStrategy: Canvas.Immediate
        onWidthChanged: requestPaint()

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var w = width, h = height
            ctx.fillStyle = "#24242c"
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
            ctx.strokeStyle = Material.accent
            ctx.lineWidth = 3
            ctx.stroke()
        }

        Connections {
            target: Peq
            function onChanged() { graph.requestPaint() }
        }
    }

    // Under the vertical lines.
    Repeater {
        model: ["20", "200", "2k", "20k"]
        delegate: Label {
            required property string modelData
            required property int index
            x: graph.x + 6 + (graph.width - 12) * index / 3 - width / 2
            y: graph.y + graph.height + 14
            text: modelData
            color: Look.dim
            font.pixelSize: 14
        }
    }
}
