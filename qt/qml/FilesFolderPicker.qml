import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Where to move or copy something (filespage.c, "choosing where"): the
// card's folders only -- nothing else can be a destination -- walked like
// the page itself, with the button that says "here".
Dialog {
    id: dlg
    property bool move: true
    signal chosen(string folder)

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent.width - 24
    height: parent.height - 60
    modal: true
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#b0000000" }
    title: folders.atRoot ? Look.t("file_explorer") : folders.path.substring(folders.path.lastIndexOf("/") + 1)

    FilesModel {
        id: folders
        foldersOnly: true
        path: ""
    }

    contentItem: ListView {
        clip: true
        model: folders
        ScrollIndicator.vertical: ScrollIndicator {}
        header: ItemDelegate {
            width: ListView.view.width
            visible: !folders.atRoot
            height: visible ? 56 : 0
            icon.source: Look.icon("chevron-left")
            text: ".."
            onClicked: folders.up()
        }
        delegate: ItemDelegate {
            required property string name
            required property string file
            width: ListView.view.width
            height: 56
            icon.source: Look.icon("folder")
            text: name
            onClicked: folders.path = file
        }
    }

    footer: DialogButtonBox {
        Button {
            text: Look.t("cancel")
            flat: true
            onClicked: dlg.close()
        }
        Button {
            text: Look.t(dlg.move ? "files_move_here" : "files_copy_here")
            flat: true
            highlighted: true
            onClicked: {
                dlg.chosen(folders.path)
                dlg.close()
            }
        }
    }
}
