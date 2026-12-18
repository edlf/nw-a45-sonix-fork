import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// One library list. A list of tracks plays from the row tapped; anything else
// (albums, artists, genres, years) opens that entry's tracks.
Page {
    id: page

    property int kind: 0
    property int filter: 0
    property string value: ""
    background: null

    readonly property bool isTracks: kind === 0 || kind === 5 || kind === 6
    // What an entry of this list filters the tracks by (library_filter_t).
    readonly property int childFilter: ({ 1: 1, 2: 2, 3: 3, 4: 4, 7: 6 })[kind] || 0

    LibraryModel {
        id: libModel
        kind: page.kind
        filter: page.filter
        value: page.value
        // An album's tracks in disc order; everything else by name.
        order: page.filter === 1 ? 1 : 0
    }

    ListView {
        id: list
        anchors.fill: parent
        anchors.rightMargin: letterBar.visible ? letterBar.width : 0
        model: libModel
        clip: true
        reuseItems: true
        cacheBuffer: Look.rowHeight * 4
        ScrollIndicator.vertical: ScrollIndicator {}

        delegate: ItemDelegate {
            id: row
            required property int index
            required property string name
            required property string key
            required property string subtitle
            required property string art
            width: ListView.view.width
            height: Look.rowHeight
            highlighted: page.isTracks && key === Player.path

            contentItem: RowLayout {
                spacing: 12
                Image {
                    Layout.preferredWidth: Look.artSize
                    Layout.preferredHeight: Look.artSize
                    source: row.art
                    sourceSize: Qt.size(Look.artSize * 2, Look.artSize * 2)
                    asynchronous: true
                    fillMode: Image.PreserveAspectCrop
                    visible: page.kind !== 4 && page.kind !== 7
                    Rectangle {
                        anchors.fill: parent
                        visible: parent.status !== Image.Ready
                        color: "#26262e"
                        radius: 4
                        Image {
                            anchors.centerIn: parent
                            source: Look.icon(page.isTracks ? "music-note" : "album")
                            sourceSize: Qt.size(22, 22)
                            opacity: 0.5
                        }
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label {
                        Layout.fillWidth: true
                        text: row.name
                        font.pixelSize: 17
                        elide: Text.ElideRight
                        color: row.highlighted ? Material.accent : Material.foreground
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: text !== "" && page.kind !== 2 && page.kind !== 3 && page.kind !== 4 && page.kind !== 7
                        text: row.subtitle
                        font.pixelSize: 14
                        color: Look.dim
                        elide: Text.ElideRight
                    }
                }
            }

            onClicked: {
                if (page.isTracks) {
                    Player.playFrom(libModel, index)
                } else {
                    window.open("ListPage.qml", {
                        title: row.name, kind: 0, filter: page.childFilter, value: row.key
                    })
                }
            }
        }

        Label {
            anchors.centerIn: parent
            visible: list.count === 0
            text: Library.scanning ? Look.t("searching") : ""
            color: Look.dim
        }
    }

    // The index bar: a letter jumps to where its run starts.
    Column {
        id: letterBar
        visible: libModel.count > 40 && page.filter !== 1
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: 22
        Repeater {
            model: ["#", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z"]
            delegate: Label {
                required property string modelData
                width: letterBar.width
                height: Math.min(22, (page.height - 20) / 27)
                text: modelData
                font.pixelSize: 11
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                color: Look.dim
            }
        }
        MouseArea {
            anchors.fill: parent
            function jump(y) {
                var i = Math.max(0, Math.min(26, Math.floor(y / (height / 27))))
                var letter = i === 0 ? "#" : String.fromCharCode(64 + i)
                var r = libModel.rowForLetter(letter)
                if (r >= 0)
                    list.positionViewAtIndex(r, ListView.Beginning)
            }
            onPressed: (m) => jump(m.y)
            onPositionChanged: (m) => jump(m.y)
        }
    }
}
