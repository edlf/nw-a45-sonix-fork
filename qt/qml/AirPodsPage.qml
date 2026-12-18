import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// A pair of AirPods: the battery of each earbud and of the case, the noise
// control, and the row into the press-and-hold settings.
Page {
    id: page
    title: AirPods.name !== "" ? AirPods.name : Look.t("airpods")
    background: null

    // Where a level turns from green to red: the status bar's colours.
    readonly property int lowPercent: 25
    readonly property color good: Qt.rgba(60 / 255, 190 / 255, 90 / 255, 1)
    readonly property color low: Qt.rgba(220 / 255, 60 / 255, 50 / 255, 1)

    // The three modes that do something. No "off" tab: the headphones answer
    // the off command with nothing at all unless their owner enabled it.
    readonly property var modes: [AirPods.Cancellation, AirPods.Transparency, AirPods.Adaptive]

    StackView.onActivated: AirPods.watch()
    StackView.onDeactivated: AirPods.unwatch()

    function budIcon(left) {
        var side = left ? "left" : "right"
        switch (AirPods.model) {
        case AirPods.Gen3: return "airpod-gen3-" + side
        case AirPods.Gen4: return "airpods-gen4-" + side
        case AirPods.Pro: return "airpods-pro-" + side
        default: return "airpod-" + side
        }
    }

    // The first two generations came with two cases and nothing tells them
    // apart: the plain one for the first, the wireless one for the second.
    function caseIcon() {
        switch (AirPods.model) {
        case AirPods.Gen3: return "airpods-gen3-chargingcase-wireless-fill"
        case AirPods.Gen4: return "airpods-gen4-chargingcase-wireless-fill"
        case AirPods.Pro: return "airpods-pro-chargingcase-wireless-fill"
        case AirPods.Gen2: return "airpods-chargingcase-wireless-fill"
        default: return "airpods-chargingcase-fill"
        }
    }

    function syncTabs() {
        tabs.currentIndex = AirPods.noise === AirPods.Cancellation ? 0
                          : AirPods.noise === AirPods.Transparency ? 1
                          : AirPods.noise === AirPods.Adaptive && AirPods.hasAdaptive ? 2 : -1
    }

    Connections {
        target: AirPods
        function onChanged() { page.syncTabs() }
    }
    Component.onCompleted: syncTabs()

    // A picture, a ring and a number. A part that is not reporting is drawn
    // faint with a dash rather than left out: the space it takes is what says
    // there are three parts and this one has nothing to say.
    component Part: ColumnLayout {
        id: part
        property string art
        property var level: ({})
        readonly property bool reporting: level.reporting === true
        readonly property color colour: level.percent <= page.lowPercent ? page.low : page.good
        spacing: 10

        Item {
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: 96
            implicitHeight: 72
            IconImage {
                anchors.centerIn: parent
                source: Look.icon(part.art)
                sourceSize.height: 72
                color: part.Material.foreground
                opacity: part.reporting ? 1 : 0.3
            }
        }
        // A reading, not a control: a whole circle with the level over it
        // from the top.
        Canvas {
            id: ring
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: 46
            implicitHeight: 46
            property real fraction: part.reporting ? part.level.percent / 100 : 0
            property color colour: part.colour
            onFractionChanged: requestPaint()
            onColourChanged: requestPaint()
            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                var r = width / 2 - 2
                ctx.lineWidth = 4
                ctx.strokeStyle = "#34343e"
                ctx.beginPath()
                ctx.arc(width / 2, height / 2, r, 0, 2 * Math.PI)
                ctx.stroke()
                if (fraction > 0) {
                    ctx.strokeStyle = colour
                    ctx.beginPath()
                    ctx.arc(width / 2, height / 2, r, -Math.PI / 2, -Math.PI / 2 + 2 * Math.PI * fraction)
                    ctx.stroke()
                }
            }
            IconImage {
                anchors.centerIn: parent
                source: Look.icon("zap")
                sourceSize: Qt.size(18, 18)
                color: part.reporting ? part.colour : Look.dim
                opacity: part.reporting ? 1 : 0.3
            }
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: part.reporting ? part.level.percent + "%" : "--"
            font.pixelSize: 16
            // On the charger the number goes to the accent: the ring says how
            // full, this says which way it is going.
            color: !part.reporting ? Look.dim : part.level.charging ? part.Material.accent : part.Material.foreground
        }
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 20
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 12

            Rectangle {
                Layout.fillWidth: true
                Layout.margins: Look.pad
                Layout.bottomMargin: 0
                implicitHeight: 200
                radius: 12
                color: "#24242c"

                // Between the session opening and the first report there is
                // a second with nothing to show.
                Label {
                    anchors.centerIn: parent
                    visible: !AirPods.haveBattery
                    text: Look.t("airpods_battery_reading")
                    color: Look.dim
                    font.pixelSize: 17
                }

                RowLayout {
                    anchors.centerIn: parent
                    visible: AirPods.haveBattery
                    spacing: 24
                    // The Max are one headset with one battery and no case.
                    Part {
                        visible: !AirPods.single.known
                        art: page.budIcon(true)
                        level: AirPods.left
                    }
                    Part {
                        visible: !AirPods.single.known
                        art: page.budIcon(false)
                        level: AirPods.right
                    }
                    Part {
                        visible: !AirPods.single.known
                        art: page.caseIcon()
                        level: AirPods.chargingCase
                    }
                    Part {
                        visible: AirPods.single.known === true
                        art: "airpods-max"
                        level: AirPods.single
                    }
                }
            }

            TabBar {
                id: tabs
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                visible: AirPods.hasNoiseControl
                Repeater {
                    // The adaptive mode is the one not every model has.
                    model: AirPods.hasAdaptive ? 3 : 2
                    TabButton {
                        required property int index
                        icon.source: Look.icon(["noise-cancellation", "transparency", "adaptive"][index])
                        icon.width: 30
                        icon.height: 30
                        onClicked: {
                            AirPods.setNoise(page.modes[index])
                            // What is shown is what the headphones say, not
                            // the tap: they answer with the mode they took.
                            Qt.callLater(page.syncTabs)
                        }
                    }
                }
            }

            // On the models with three modes to arrange.
            ItemDelegate {
                Layout.fillWidth: true
                visible: AirPods.hasPressHold
                text: Look.t("airpods_press_and_hold")
                font.pixelSize: Look.menuFont
                implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
                onClicked: window.open("AirPodsHoldPage.qml", {})
            }
        }
    }
}
