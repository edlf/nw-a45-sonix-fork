import QtQuick
import QtQuick.Templates as T

T.Popup {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    padding: 12

    background: Rectangle {
        radius: 10
        color: control.palette.base
    }

    T.Overlay.modal: Rectangle { color: "#80000000" }
    T.Overlay.modeless: Rectangle { color: "#40000000" }
}
