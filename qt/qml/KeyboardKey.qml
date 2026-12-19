import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import Sonix.Backend

// One key of the on-screen keyboard: a cap (text or glyph) on a plain
// rectangle. `lit`: wears the accent (shift armed, the accept key). `repeats`:
// held, it goes on (delete). The press itself is reported to the panel, which
// owns the bubble, the accents strip and the flicks.
Rectangle {
    id: key
    property string text: ""
    property string glyph: ""
    property bool lit: false
    property bool repeats: false
    property int fontSize: 20
    readonly property alias pressed: area.pressed
    signal clicked()
    signal held()
    signal pressedAt(real x, real y)
    signal movedTo(real x, real y)
    signal releasedAt(real x, real y)
    signal canceled()

    radius: 6
    color: lit ? Material.accent : area.pressed ? Appearance.surfacePressed : Appearance.surface

    // Plain Text and a glyph made only for a key that has one: a keyboard is
    // some 35 keys, made each time it comes up.
    Text {
        anchors.centerIn: parent
        visible: key.glyph === ""
        text: key.text
        font.pixelSize: key.fontSize
        color: key.lit ? "white" : key.Material.foreground
        horizontalAlignment: Text.AlignHCenter
        lineHeight: 0.9
    }
    Loader {
        anchors.centerIn: parent
        active: key.glyph !== ""
        sourceComponent: IconImage {
            source: Look.icon(key.glyph)
            sourceSize: Qt.size(24, 24)
            color: key.lit ? "white" : key.Material.foreground
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        preventStealing: true
        pressAndHoldInterval: 450
        onPressed: (mouse) => key.pressedAt(mouse.x, mouse.y)
        onPositionChanged: (mouse) => key.movedTo(mouse.x, mouse.y)
        onReleased: (mouse) => key.releasedAt(mouse.x, mouse.y)
        onClicked: key.clicked()
        onPressAndHold: {
            key.held()
            if (key.repeats)
                repeat.start()
        }
        onCanceled: { repeat.stop(); key.canceled() }
        onPressedChanged: if (!pressed) repeat.stop()
    }
    Timer {
        id: repeat
        interval: 80
        repeat: true
        onTriggered: key.held()
    }
}
