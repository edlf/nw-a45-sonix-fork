import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.impl

// A glyph (or a word) on nothing; a round tint while pressed.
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

    contentItem: IconLabel {
        spacing: control.spacing
        mirrored: control.mirrored
        display: control.display
        icon: control.icon
        text: control.text
        font: control.font
        color: control.ink
        defaultIconColor: control.ink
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
