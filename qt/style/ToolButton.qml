import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.impl

// A glyph on nothing; a round tint while pressed. (No words: no page
// gives one text.)
T.ToolButton {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    padding: 12
    spacing: 8
    icon.width: 24
    icon.height: 24

    readonly property color ink: control.checked ? palette.accent : palette.buttonText

    // The icon alone, already in its colour (src/iconprovider.h): an
    // IconLabel tints through an IconImage, some 1 ms more in every button.
    contentItem: Image {
        readonly property string name: String(control.icon.source).replace(/^qrc:\/icons\/(.+)\.svg$/, "$1")
        readonly property color colour: control.icon.color.a > 0 ? control.icon.color : control.ink
        source: name !== String(control.icon.source)
                ? "image://icon/" + name + "/" + String(colour).substring(1) : control.icon.source
        sourceSize: Qt.size(control.icon.width, control.icon.height)
        fillMode: Image.Pad
        opacity: control.enabled ? 1 : 0.35
    }

    background: Rectangle {
        implicitWidth: 48
        implicitHeight: 48
        radius: Math.min(width, height) / 2
        visible: control.down
        color: control.palette.mid
    }
}
