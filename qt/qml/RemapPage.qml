import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Settings > Buttons > Remap buttons: a photo of the device's flank standing on
// the bottom edge, and beside each button a row saying what it does. A tap on
// the button in the photo or on its row opens the choice. Power is absent: it
// does one thing and that is not negotiable.
Page {
    id: page
    title: Look.t("remap_buttons")
    background: null

    // The photo's size, and the buttons in it (keymap.h numbers them).
    readonly property int photoW: 229
    readonly property int photoH: 663
    readonly property int hitW: 86     // the touch zone over the flank
    readonly property int leaderW: 18
    readonly property int rowH: 56
    readonly property var hits: [
        { button: 3, y: 190, h: 64 },  // volume up
        { button: 4, y: 254, h: 64 },  // volume down
        { button: 1, y: 360, h: 66 },  // play/pause
        { button: 2, y: 426, h: 67 },  // next
    ]
    readonly property int photoY: height - photoH
    readonly property int colX: photoW + leaderW
    readonly property int colW: width - colX - Look.pad

    function choose(button, anchor) {
        var current = Remap.rev >= 0 ? Remap.action(button) : 0
        var items = Remap.actionNames.map((name, i) => ({ label: Look.t(name), checked: i === current }))
        var menu = window.popup("PopoverMenu.qml", { anchorItem: anchor, items: items })
        if (menu)
            menu.picked.connect((i) => Remap.setAction(button, i))
    }

    // The silver device in the dark theme, the black one in the light: a dark
    // photo on a dark background has no outline.
    Image {
        x: 0
        y: page.photoY
        width: page.photoW
        height: page.photoH
        source: Appearance.dark ? Remap.photoDark : Remap.photoLight
        sourceSize: Qt.size(page.photoW, page.photoH)
        asynchronous: true
    }

    Repeater {
        model: page.hits
        delegate: Item {
            id: hit
            required property var modelData
            readonly property int centre: page.photoY + modelData.y + modelData.h / 2
            anchors.fill: parent

            // Over the button in the photo, invisible: what is seen is the
            // photographed button itself.
            MouseArea {
                x: page.photoW - page.hitW
                y: page.photoY + hit.modelData.y
                width: page.hitW
                height: hit.modelData.h
                onClicked: page.choose(hit.modelData.button, row)
            }
            // The leader tying the button to its row.
            Rectangle {
                x: page.photoW
                y: hit.centre - 1
                width: page.leaderW
                height: 2
                color: Look.dim
            }
            ItemDelegate {
                id: row
                x: page.colX
                y: hit.centre - height / 2
                width: page.colW
                height: page.rowH
                background: Rectangle {
                    color: row.down ? Appearance.surfacePressed : Appearance.surface
                    radius: 10
                }
                contentItem: Label {
                    text: Remap.rev >= 0 ? Look.t(Remap.actionNames[Remap.action(hit.modelData.button)]) : ""
                    // One line: the rows sit a few pixels apart.
                    font.pixelSize: 18
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 14
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: page.choose(hit.modelData.button, row)
            }
        }
    }

    // The double click, under the last button's row.
    ItemDelegate {
        id: doubleRow
        x: page.colX
        y: page.photoY + 426 + 67 / 2 + page.rowH / 2 + 40
        width: page.colW
        background: Rectangle {
            color: doubleRow.down ? Appearance.surfacePressed : Appearance.surface
            radius: 10
        }
        contentItem: ColumnLayout {
            spacing: 2
            Label {
                Layout.fillWidth: true
                text: Look.t("remap_double_click")
                font.pixelSize: 18
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                text: Remap.doubleEnabled
                      ? Look.t(Remap.buttonNames[Remap.doubleButton]) + " → " + Look.t(Remap.actionNames[Remap.doubleAction])
                      : Look.t("keymap_nothing")
                color: Look.dim
                font.pixelSize: 15
                wrapMode: Text.Wrap
            }
        }
        onClicked: doubleDialog.openFor()
    }

    // Every tap is saved at once.
    Dialog {
        id: doubleDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: parent.width - 2 * Look.pad
        height: Math.min(implicitHeight, parent.height - 40)
        modal: true
        Material.elevation: 0
        Overlay.modal: Rectangle { color: "#b0000000" }
        title: Look.t("remap_double_click")

        // With nothing set yet the first button is chosen, so picking an
        // action is all it takes.
        property int pickButton: 3
        function openFor() {
            var b = Remap.doubleButton
            pickButton = page.hits.some(h => h.button === b) ? b : page.hits[0].button
            open()
        }

        Flickable {
            anchors.fill: parent
            implicitHeight: dlgColumn.implicitHeight
            contentHeight: dlgColumn.implicitHeight
            clip: true
            ColumnLayout {
                id: dlgColumn
                width: parent.width
                spacing: 8
                Label {
                    Layout.fillWidth: true
                    text: Look.t("remap_double_click_note")
                    wrapMode: Text.Wrap
                    color: Look.dim
                    font.pixelSize: 15
                }
                Label { text: Look.t("remap_double_click_button"); color: Look.dim; font.pixelSize: 14 }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: page.hits
                        delegate: SolidButton {
                            required property var modelData
                            text: Look.t(Remap.buttonNames[modelData.button])
                            highlighted: modelData.button === doubleDialog.pickButton
                            implicitHeight: 44
                            font.pixelSize: 15
                            onClicked: {
                                doubleDialog.pickButton = modelData.button
                                Remap.setDouble(modelData.button, Remap.doubleAction)
                            }
                        }
                    }
                }
                Label { text: Look.t("remap_double_click_action"); color: Look.dim; font.pixelSize: 14 }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: Remap.actionNames
                        delegate: SolidButton {
                            required property string modelData
                            required property int index
                            text: Look.t(modelData)
                            highlighted: index === Remap.doubleAction
                            implicitHeight: 44
                            font.pixelSize: 15
                            onClicked: Remap.setDouble(doubleDialog.pickButton, index)
                        }
                    }
                }
            }
        }
        footer: DialogButtonBox {
            Button {
                text: Look.t("done")
                flat: true
                onClicked: doubleDialog.close()
            }
        }
    }
}
