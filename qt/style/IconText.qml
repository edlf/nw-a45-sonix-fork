import QtQuick
import QtQuick.Templates as T

// A row's icon and text, from the start (ItemDelegate): what IconLabel does
// there, as a Text and, only when there is an icon, a plain Image. IconLabel's
// icon is an IconImage, which tints through a shader of its own: some 1 ms
// more in every row. An icon from qrc:/icons/ is drawn in its colour by
// image://icon instead (src/iconprovider.h); any other source is shown as it
// is. Text beside the icon only: no TextUnderIcon, no mirroring.
Item {
    id: box
    required property T.AbstractButton control
    property color color

    readonly property bool hasIcon: control.display !== T.AbstractButton.TextOnly && String(control.icon.source) !== ""
    readonly property real textX: hasIcon ? control.icon.width + control.spacing : 0

    implicitWidth: textX + label.implicitWidth
    implicitHeight: Math.max(hasIcon ? control.icon.height : 0, label.implicitHeight)

    Loader {
        active: box.hasIcon
        anchors.verticalCenter: parent.verticalCenter
        sourceComponent: Image {
            readonly property string name: String(box.control.icon.source).replace(/^qrc:\/icons\/(.+)\.svg$/, "$1")
            readonly property color colour: box.control.icon.color.a > 0 ? box.control.icon.color : box.color
            source: name !== String(box.control.icon.source)
                    ? "image://icon/" + name + "/" + String(colour).substring(1) : box.control.icon.source
            sourceSize: Qt.size(box.control.icon.width, box.control.icon.height)
        }
    }
    Text {
        id: label
        x: box.textX
        width: Math.max(0, box.width - box.textX)
        anchors.verticalCenter: parent.verticalCenter
        visible: box.control.display !== T.AbstractButton.IconOnly
        text: box.control.text
        font: box.control.font
        color: box.color
        elide: Text.ElideRight
    }
}
