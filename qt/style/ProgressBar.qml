import QtQuick
import QtQuick.Templates as T

T.ProgressBar {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    contentItem: Item {
        implicitWidth: 200
        implicitHeight: 4
        Rectangle {
            width: control.indeterminate ? parent.width * 0.3 : control.position * parent.width
            height: parent.height
            radius: 2
            color: control.palette.accent
            SequentialAnimation on x {
                running: control.indeterminate && control.visible
                loops: Animation.Infinite
                NumberAnimation { from: 0; to: control.availableWidth * 0.7; duration: 700; easing.type: Easing.InOutQuad }
                NumberAnimation { from: control.availableWidth * 0.7; to: 0; duration: 700; easing.type: Easing.InOutQuad }
            }
        }
    }

    background: Rectangle {
        implicitWidth: 200
        implicitHeight: 4
        y: (control.height - height) / 2
        height: 4
        radius: 2
        color: Qt.alpha(control.palette.windowText, 0.18)
    }
}
