import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import Sonix.Backend

// A text file to read (textview.c): UTF-8 or Windows-1252, the first 128 KB
// of a longer one, with a note that it goes on.
Page {
    id: page
    property string path
    property string text
    property bool truncated: false
    title: path.substring(path.lastIndexOf("/") + 1)
    background: null

    // Many pieces rather than one: a text item of a hundred kilobytes is
    // slow to lay out, and only the pieces on screen are made.
    readonly property var pieces: {
        var out = []
        var t = page.text
        while (t.length > 0) {
            var cut = t.length > 1500 ? t.lastIndexOf("\n", 1500) : t.length
            if (cut <= 0)
                cut = Math.min(1500, t.length)
            out.push(t.substring(0, cut))
            t = t.substring(cut + (t.charAt(cut) === "\n" ? 1 : 0))
        }
        return out
    }

    ListView {
        anchors.fill: parent
        anchors.margins: Look.pad
        model: page.pieces
        ScrollIndicator.vertical: ScrollIndicator {}
        delegate: Label {
            required property string modelData
            width: ListView.view.width
            text: modelData
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            font.pixelSize: 16
        }
        footer: Label {
            width: ListView.view.width
            visible: page.truncated || page.text === ""
            topPadding: 16
            wrapMode: Text.Wrap
            text: Look.t(page.text === "" ? "files_text_empty" : "files_text_truncated")
            color: Look.dim
        }
    }
}
