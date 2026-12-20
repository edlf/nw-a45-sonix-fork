import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.impl

// − value +: two round keys either side of the number.
T.SpinBox {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentItem.implicitWidth + 2 * padding
                            + up.implicitIndicatorWidth + down.implicitIndicatorWidth)
    implicitHeight: Math.max(implicitContentHeight + topPadding + bottomPadding,
                             implicitBackgroundHeight,
                             up.implicitIndicatorHeight,
                             down.implicitIndicatorHeight)

    padding: 6
    leftPadding: padding + (control.mirrored ? (up.indicator ? up.indicator.width : 0) : (down.indicator ? down.indicator.width : 0))
    rightPadding: padding + (control.mirrored ? (down.indicator ? down.indicator.width : 0) : (up.indicator ? up.indicator.width : 0))

    validator: IntValidator {
        locale: control.locale.name
        bottom: Math.min(control.from, control.to)
        top: Math.max(control.from, control.to)
    }

    contentItem: TextInput {
        text: control.displayText
        font: control.font
        color: control.palette.text
        selectionColor: control.palette.accent
        selectedTextColor: control.palette.highlightedText
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
        readOnly: !control.editable
        validator: control.validator
        inputMethodHints: control.inputMethodHints
    }

    component Key: Rectangle {
        property bool pressed: false
        property bool plus: false
        implicitWidth: 44
        implicitHeight: 44
        radius: 22
        color: pressed ? control.palette.mid : control.palette.button
        Rectangle { anchors.centerIn: parent; width: 14; height: 2; color: control.palette.buttonText }
        Rectangle { anchors.centerIn: parent; width: 2; height: 14; visible: parent.plus; color: control.palette.buttonText }
    }

    up.indicator: Key {
        plus: true
        pressed: control.up.pressed
        x: control.mirrored ? 0 : control.width - width
        y: (control.height - height) / 2
        opacity: control.value < control.to ? 1 : 0.35
    }

    down.indicator: Key {
        pressed: control.down.pressed
        x: control.mirrored ? control.width - width : 0
        y: (control.height - height) / 2
        opacity: control.value > control.from ? 1 : 0.35
    }

    background: Item {
        implicitWidth: 160
        implicitHeight: 48
    }
}
