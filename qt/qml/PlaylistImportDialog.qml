import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Importing the playlist files on the card (playlistpage.c, "Import"): each
// entry resolved once and written into the player's own form, which opens
// without touching the card. Everything found is ticked, except what would
// replace a playlist already there, which waits to be asked for; replacing
// is said out loud before it happens. Then a report per playlist.
Dialog {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent.width - 24
    height: parent.height - 60
    modal: true
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#b0000000" }
    // A worker holding the card: leaving mid-write helps nobody.
    closePolicy: Playlists.busy ? Popup.NoAutoClose : Popup.CloseOnEscape | Popup.CloseOnPressOutside
    title: Look.t(report.length > 0 ? "playlist_import_finished"
                  : Playlists.busy ? "playlist_importing_please_wait" : "playlist_import_playlists")

    ListModel { id: candidates }
    property var report: []

    Component.onCompleted: {
        var list = Playlists.importable()
        if (list.length === 0) {
            Library.toast("playlist_no_playlists_to_import")
            Qt.callLater(dlg.close)
            return
        }
        for (var i = 0; i < list.length; i++) {
            var c = list[i]
            c.on = !c.exists
            candidates.append(c)
        }
    }

    Connections {
        target: Playlists
        function onImportFinished(r) { dlg.report = r }
    }

    function start() {
        var paths = [], replacing = []
        for (var i = 0; i < candidates.count; i++) {
            var c = candidates.get(i)
            if (c.on) {
                paths.push(c.path)
                if (c.exists)
                    replacing.push(c.name)
            }
        }
        if (paths.length === 0) {
            Library.toast("playlist_choose_at_least_one_playlist")
            return
        }
        if (replacing.length === 0) {
            Playlists.import(paths)
            return
        }
        var named = replacing.slice(0, 5).join("\n") + (replacing.length > 5 ? "\n…" : "")
        var q = window.popup("LibraryConfirm.qml", {
            title: Look.t("playlist_overwrite_title"),
            text: Look.t("playlist_overwrite_note") + named,
            action: "playlist_overwrite"
        })
        if (q)
            q.confirmed.connect(() => Playlists.import(paths))
    }

    contentItem: Item {
        ListView {
            anchors.fill: parent
            visible: dlg.report.length === 0 && !Playlists.busy
            clip: true
            model: candidates
            ScrollIndicator.vertical: ScrollIndicator {}
            delegate: CheckDelegate {
                id: cand
                required property int index
                required property string name
                required property string where
                required property bool exists
                required property bool on
                width: ListView.view.width
                checked: on
                onToggled: candidates.setProperty(index, "on", checked)
                contentItem: RowLayout {
                    spacing: 8
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Label { Layout.fillWidth: true; text: cand.name; elide: Text.ElideRight; font.pixelSize: 17 }
                        Label { Layout.fillWidth: true; text: Look.t(cand.where); color: Look.dim; font.pixelSize: 13; elide: Text.ElideRight }
                    }
                    // A playlist by this name is there, and importing replaces it.
                    Image {
                        visible: cand.exists
                        source: Look.icon("playlist-overwrite-alert")
                        sourceSize: Qt.size(22, 22)
                    }
                    Item { Layout.preferredWidth: cand.indicator.width }
                }
            }
        }
        BusyIndicator {
            anchors.centerIn: parent
            running: Playlists.busy
            visible: running
        }
        ListView {
            anchors.fill: parent
            visible: dlg.report.length > 0
            clip: true
            spacing: 14
            model: dlg.report
            ScrollIndicator.vertical: ScrollIndicator {}
            delegate: Column {
                required property var modelData
                width: ListView.view.width
                spacing: 2
                Label { width: parent.width; text: modelData.name; font.pixelSize: 20; elide: Text.ElideRight }
                Repeater {
                    model: modelData.lines
                    delegate: Label { required property string modelData; text: modelData; font.pixelSize: 16 }
                }
                Repeater {
                    model: modelData.notes
                    delegate: Label {
                        required property string modelData
                        width: parent.width
                        text: modelData
                        font.pixelSize: 14
                        color: Look.dim
                        elide: Text.ElideMiddle
                    }
                }
            }
        }
    }

    footer: DialogButtonBox {
        Button {
            visible: dlg.report.length === 0
            enabled: !Playlists.busy
            text: Look.t("cancel")
            flat: true
            onClicked: dlg.close()
        }
        Button {
            enabled: !Playlists.busy
            text: Look.t(dlg.report.length > 0 ? "ok" : "playlist_import")
            flat: true
            highlighted: true
            onClicked: dlg.report.length > 0 ? dlg.close() : dlg.start()
        }
    }
}
