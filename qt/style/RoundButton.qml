import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.impl

T.RoundButton {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    padding: 12
    spacing: 8
    icon.width: 24
    icon.height: 24

    readonly property color ink: highlighted ? palette.highlightedText
                               : flat ? palette.accent : palette.buttonText

    contentItem: IconLabel {
        spacing: control.spacing
        mirrored: control.mirrored
        display: control.display
        icon: control.icon
        text: control.text
        font: control.font
        color: control.ink
        defaultIconColor: control.ink
    }

    background: Rectangle {
        implicitWidth: 48
        implicitHeight: 48
        radius: control.radius
        visible: !control.flat || control.down
        color: control.highlighted ? (control.down ? Qt.darker(control.palette.accent, 1.2) : control.palette.accent)
             : control.down ? control.palette.mid : control.palette.button
        opacity: control.enabled ? 1 : 0.4
    }
}
