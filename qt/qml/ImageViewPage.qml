import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import Sonix.Backend

// A picture to look at (imageview.c), fitted to the screen. Leaving the page
// lets it go: a photo the size of the screen is the better part of a
// megabyte.
Page {
    id: page
    property string path
    title: path.substring(path.lastIndexOf("/") + 1)
    background: Rectangle { color: "black" }

    Image {
        id: picture
        anchors.fill: parent
        source: page.path !== "" ? "file://" + page.path.split("/").map(encodeURIComponent).join("/") : ""
        sourceSize: Qt.size(page.width, page.height)
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        cache: false
    }
    BusyIndicator {
        anchors.centerIn: parent
        running: picture.status === Image.Loading
    }
    Label {
        anchors.centerIn: parent
        visible: picture.status === Image.Error
        text: Look.t("files_image_unreadable")
        color: Look.dim
    }
}
