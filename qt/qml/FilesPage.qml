import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// The file manager (filespage.c): every file on the card but the junk a
// desktop leaves behind, folders first. A text file opens to be read and a
// picture to be looked at; any other file has nothing to open into, and the
// menu is what the dots are for: rename, move, copy, delete. New folders
// from the bar. Each folder is a page of its own, so the way back is the way
// up.
Page {
    id: page
    property string path: ""
    title: files.atRoot ? Look.t("file_explorer") : files.path.substring(files.path.lastIndexOf("/") + 1)
    background: null

    FilesModel {
        id: files
        path: page.path
    }

    Connections {
        target: Files
        function onFinished() { files.refresh() }
    }

    // Moving or copying: the same walk as the page, folders only, and the
    // button that says "here".
    function pick(file, move) {
        var p = window.popup("FilesFolderPicker.qml", { move: move })
        if (p)
            p.chosen.connect(folder => {
                var error = Files.transfer(file, folder, move)
                if (error !== "")
                    Library.toast(error)
                else
                    window.popup("FilesProgress.qml", { move: move })
            })
    }

    function rename(name) {
        window.askText({ title: Look.t("rename"), text: name, maxLength: 255 }, function (text) {
            var error = Files.rename(files.path, name, text)
            if (error !== "")
                Library.toast(error)
            files.refresh()
        })
    }

    // The name goes in the question: on a list of forty rows the one the
    // menu belongs to is not obvious by the time the dialog is up.
    function remove(name, file) {
        var q = window.popup("LibraryConfirm.qml", {
            title: Look.t("files_delete_x_question").replace("%s", name), action: "delete"
        })
        if (q)
            q.confirmed.connect(() => {
                var error = Files.remove(file)
                Library.toast(error !== "" ? error : "files_deleted")
                files.refresh()
            })
    }

    function openFile(kind, file) {
        if (kind === "text") {
            var t = Files.readText(file)
            if (t.failed)
                Library.toast("files_text_unreadable")
            else
                window.open("TextViewPage.qml", { path: file, text: t.text, truncated: t.truncated })
        } else if (kind === "image") {
            window.open("ImageViewPage.qml", { path: file })
        }
    }

    header: Item {
        implicitHeight: 48
        ToolButton {
            anchors.right: parent.right
            anchors.rightMargin: 4
            icon.source: Look.icon("folder-new")
            onClicked: window.askText({ title: Look.t("files_new_folder"), maxLength: 255 }, function (text) {
                var error = Files.makeFolder(files.path, text)
                if (error !== "")
                    Library.toast(error)
                files.refresh()
            })
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        model: files
        clip: true
        reuseItems: true
        ScrollIndicator.vertical: ScrollIndicator {}

        delegate: ItemDelegate {
            id: row
            required property string name
            required property string file
            required property bool isDir
            required property string kind
            required property string size
            width: ListView.view.width
            height: 72
            contentItem: RowLayout {
                spacing: 14
                // A folder in the accent: the one thing worth telling apart
                // at a glance is what can be entered.
                IconImage {
                    color: Material.foreground
                    source: Look.icon(({ folder: "folder", music: "files-music", audiobook: "files-audiobook",
                                         playlist: "files-playlist", image: "files-image", text: "files-text",
                                         firmware: "files-update" })[row.kind] || "file")
                    sourceSize: Qt.size(28, 28)
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label {
                        Layout.fillWidth: true
                        text: row.name
                        font.pixelSize: 17
                        elide: Text.ElideMiddle
                        color: row.isDir ? Material.accent : Material.foreground
                    }
                    Label {
                        visible: text !== ""
                        text: row.size
                        font.pixelSize: 13
                        color: Look.dim
                    }
                }
                ToolButton {
                    icon.source: Look.icon("ellipsis-vertical")
                    onClicked: rowMenu.popup()
                    Menu {
                        id: rowMenu
                        Material.elevation: 0
                        MenuItem { text: Look.t("rename"); onTriggered: page.rename(row.name) }
                        MenuItem { text: Look.t("files_move_to"); onTriggered: page.pick(row.file, true) }
                        MenuItem { text: Look.t("files_copy_to"); onTriggered: page.pick(row.file, false) }
                        MenuItem { text: Look.t("delete"); onTriggered: page.remove(row.name, row.file) }
                    }
                }
            }
            onClicked: isDir ? window.open("FilesPage.qml", { path: file }) : page.openFile(kind, file)
        }

        Label {
            anchors.centerIn: parent
            visible: list.count === 0
            text: Look.t(files.loading ? "reading" : "files_this_folder_is_empty")
            color: Look.dim
        }
    }
}
