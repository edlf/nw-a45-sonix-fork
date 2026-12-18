import QtQuick

// "All tracks" as the player shows it: 72 px rows, album art, title,
// artist, duration. Sizes are panel pixels (480x854).
Window {
    id: root
    width: 480
    height: 854
    visible: true
    visibility: Window.FullScreen
    color: "#101014"

    property bool flicking: autoFlick
    property int flickDir: -1

    function stopFlicking() {
        flicking = false
        list.cancelFlick()
    }

    ListView {
        id: list
        anchors.fill: parent
        anchors.topMargin: 48
        model: trackModel
        clip: true
        cacheBuffer: 216 // three rows ahead
        maximumFlickVelocity: 6000
        flickDeceleration: 1500

        delegate: Item {
            id: row
            required property int index
            required property string title
            required property string artist
            required property int album
            required property string duration
            width: ListView.view.width
            height: 72

            Image {
                id: art
                x: 12
                anchors.verticalCenter: parent.verticalCenter
                width: 56
                height: 56
                sourceSize: Qt.size(56, 56)
                source: "image://art/" + row.album
                asynchronous: true
                cache: true
            }
            Text {
                anchors.left: art.right
                anchors.leftMargin: 12
                anchors.right: dur.left
                anchors.rightMargin: 8
                y: 14
                text: row.title
                color: "#f0f0f0"
                font.pixelSize: 20
                elide: Text.ElideRight
            }
            Text {
                anchors.left: art.right
                anchors.leftMargin: 12
                anchors.right: dur.left
                anchors.rightMargin: 8
                y: 40
                text: row.artist
                color: "#9a9aa4"
                font.pixelSize: 16
                elide: Text.ElideRight
            }
            Text {
                id: dur
                anchors.right: parent.right
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                text: row.duration
                color: "#9a9aa4"
                font.pixelSize: 15
            }
            Rectangle {
                x: 80
                width: parent.width - 80
                anchors.bottom: parent.bottom
                height: 1
                color: "#26262e"
            }
        }
    }

    // Top bar with the frame counter.
    Rectangle {
        width: parent.width
        height: 48
        color: "#1c1c22"
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            text: "All tracks"
            color: "white"
            font.pixelSize: 22
            font.bold: true
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            text: stats.fps + " fps"
            color: "#7fd07f"
            font.pixelSize: 16
        }
    }

    // --auto: a flick every 1.5 s, down then up, far enough to keep
    // new rows (and new album art) coming in.
    Timer {
        interval: 1500
        repeat: true
        running: root.flicking
        triggeredOnStart: true
        onTriggered: {
            if (list.atYEnd)
                root.flickDir = 1
            else if (list.atYBeginning)
                root.flickDir = -1
            list.flick(0, root.flickDir * 5000)
        }
    }
}
