import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Artists not to split (artistexceptions.c): names that stay whole even when
// they hold a symbol that splits artists -- "Simon & Garfunkel". Added from
// the keyboard, taken out with their bin; filed again when the scan options
// page is left.
Page {
    id: page
    title: Look.t("musicsettings_unsplit_artists")
    background: null

    property var names: Library.artistExceptions

    function add() {
        window.askText({ title: Look.t("artistexceptions_add"), placeholder: Look.t("name"), maxLength: 120 }, function (text) {
            var name = text.trim()
            if (name === "")
                return
            for (var i = 0; i < page.names.length; i++)
                if (page.names[i].toLowerCase() === name.toLowerCase())
                    return
            Library.artistExceptions = page.names.concat([name])
        })
    }

    header: Item {
        implicitHeight: 48
        ToolButton {
            anchors.right: parent.right
            anchors.rightMargin: 4
            icon.source: Look.icon("plus")
            onClicked: page.add()
        }
    }

    ListView {
        anchors.fill: parent
        model: page.names
        ScrollIndicator.vertical: ScrollIndicator {}
        header: Label {
            width: ListView.view.width
            padding: Look.pad
            wrapMode: Text.Wrap
            color: Look.dim
            text: Look.t("artistexceptions_note")
        }
        delegate: ItemDelegate {
            required property string modelData
            required property int index
            width: ListView.view.width
            height: 60
            text: modelData
            font.pixelSize: 17
            ToolButton {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                icon.source: Look.icon("trash")
                onClicked: {
                    var n = page.names.slice()
                    n.splice(index, 1)
                    Library.artistExceptions = n
                }
            }
        }
        footer: Label {
            width: ListView.view.width
            visible: page.names.length === 0
            padding: 2 * Look.pad
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: Look.dim
            text: Look.t("artistexceptions_empty")
        }
    }
}
