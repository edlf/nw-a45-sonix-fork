import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Which folders to scan (libraryscan.c): the card's top-level folders, ticked
// as they were last time -- every one when nothing was saved. Every folder
// ticked is the whole card, the files at its root included. Then the scan
// page.
Dialog {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent.width - 32
    height: Math.min(implicitHeight, parent.height - 60)
    modal: true
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#b0000000" }
    title: Look.t("musicsettings_scan_the_music_library")

    ListModel { id: folders }
    property int ticked: 0

    Component.onCompleted: {
        var list = Library.rootFolders()
        for (var i = 0; i < list.length; i++)
            folders.append(list[i])
        recount()
    }

    function recount() {
        var n = 0
        for (var i = 0; i < folders.count; i++)
            n += folders.get(i).on ? 1 : 0
        ticked = n
    }

    contentItem: ColumnLayout {
        spacing: 8
        Label {
            Layout.fillWidth: true
            text: Look.t("libraryscan_choose_folders_note")
            wrapMode: Text.Wrap
            color: Look.dim
        }
        ListView {
            id: view
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: Math.min(contentHeight, 6 * 56)
            clip: true
            model: folders
            ScrollIndicator.vertical: ScrollIndicator {}
            delegate: CheckDelegate {
                required property int index
                required property string name
                required property bool on
                width: ListView.view.width
                height: 56
                icon.source: Look.icon("folder")
                text: name
                checked: on
                onToggled: {
                    folders.setProperty(index, "on", checked)
                    dlg.recount()
                }
            }
        }
    }

    footer: DialogButtonBox {
        Button {
            text: Look.t("cancel")
            flat: true
            onClicked: dlg.close()
        }
        Button {
            text: Look.t("scan")
            flat: true
            highlighted: true
            onClicked: {
                if (folders.count > 0 && dlg.ticked === 0) {
                    Library.toast("libraryscan_choose_a_folder")
                    return
                }
                var names = []
                for (var i = 0; i < folders.count; i++)
                    if (folders.get(i).on)
                        names.push(folders.get(i).name)
                Library.setScanFolders(names, dlg.ticked === folders.count)
                dlg.close()
                window.open("ScanPage.qml", { start: true })
            }
        }
    }
}
