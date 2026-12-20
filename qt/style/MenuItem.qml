import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.impl

// Text alone (and a tick when checkable): the menus here carry no icons.
T.MenuItem {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    padding: 16
    verticalPadding: 12

    contentItem: Text {
        rightPadding: control.checkable ? 24 + 16 : 0
        text: control.text
        font: control.font
        color: control.palette.buttonText
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
        opacity: control.enabled ? 1 : 0.4
    }

    indicator: Loader {
        active: control.checkable
        x: control.width - width - control.rightPadding
        y: control.topPadding + (control.availableHeight - height) / 2
        sourceComponent: ColorImage {
            visible: control.checked
            source: "qrc:/icons/check.svg"
            sourceSize: Qt.size(24, 24)
            color: control.palette.accent
        }
    }

    background: Rectangle {
        implicitWidth: 200
        implicitHeight: 48
        color: control.down || control.highlighted ? control.palette.mid : "transparent"
    }
}
