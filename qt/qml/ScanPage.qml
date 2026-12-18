import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// The scan (libraryscan.c): how many tracks it has found, in the largest
// type on the page, and the way out -- Cancel while it runs, which keeps what
// it has read, OK once it is done.
Page {
    id: page
    title: Look.t("scan_2")
    background: null

    // Opened to start one (from the folder choice), or to watch one going.
    property bool start: false
    property bool started: false
    property bool failed: false

    Component.onCompleted: {
        if (start && !Library.scanning)
            failed = !Library.scan()
        started = true
    }

    readonly property bool running: Library.scanning
    readonly property int found: running ? Library.scanFound : (failed ? 0 : Library.trackCount)

    // Back to the Music page, which now shows the library.
    function done() {
        page.StackView.view.pop()
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: parent.width - 4 * Look.pad
        spacing: 14
        IconImage {
            color: Material.foreground
            Layout.alignment: Qt.AlignHCenter
            source: Look.icon("music-note")
            sourceSize: Qt.size(64, 64)
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: page.found
            font.pixelSize: 64
            font.bold: true
            color: Material.accent
        }
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: Look.t(page.failed ? "no_card_to_scan"
                        : page.found === 1 && !page.running ? "libraryscan_track_found" : "libraryscan_tracks_found")
            font.pixelSize: 20
        }
        Label {
            Layout.fillWidth: true
            visible: page.running
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideMiddle
            text: Library.scanFolder
            color: Look.dim
            font.pixelSize: 14
        }
        ProgressBar {
            Layout.fillWidth: true
            visible: page.running
            indeterminate: true
        }
    }

    SolidButton {
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: 30
        width: parent.width - 4 * Look.pad
        height: 60
        text: Look.t(page.running ? "cancel" : "ok")
        highlighted: !page.running
        palette.buttonText: "white"
        background: Rectangle {
            radius: 12
            color: page.running ? "#d2423a" : Material.accentColor
        }
        onClicked: {
            if (page.running)
                Library.stopScan()
            page.done()
        }
    }
}
