import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonix.Backend

// AutoEq: a headphone's name, the matches in AutoEq's index, and the one
// tapped brought in as a PEQ preset and applied. The index is downloaded
// the first time, and again from the corner button.
AudioPage {
    id: page
    title: Look.t("peq_autoeq_search")

    property string query: ""

    // Straight to the name, as the search page did with its keyboard up.
    Component.onCompleted: {
        AutoEq.clear()
        Qt.callLater(ask)
    }

    Connections {
        target: AutoEq
        function onApplied() {
            if (page.StackView.status === StackView.Active)
                page.StackView.view.pop()
        }
    }

    function ask() {
        window.askText({ title: Look.t("peq_autoeq_search"), placeholder: Look.t("peq_autoeq_headphones"),
                         text: page.query, maxLength: 120 },
            function(text) {
                page.query = text.trim()
                AutoEq.search(text)
            })
    }

    actions: ToolButton {
        icon.source: Look.icon("autoeq-update")
        enabled: !AutoEq.busy
        onClicked: AutoEq.updateDatabase()
    }

    ItemDelegate {
        Layout.fillWidth: true
        Layout.leftMargin: 8
        Layout.rightMargin: 8
        enabled: !AutoEq.busy
        font.pixelSize: Look.menuFont
        implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
        icon.source: Look.icon("search")
        palette.buttonText: page.query !== "" ? Appearance.foreground : Look.dim
        text: page.query !== "" ? page.query : Look.t("peq_autoeq_headphones")
        background: Rectangle { color: parent.down ? Appearance.surfacePressed : Appearance.surface; radius: 12 }
        onClicked: page.ask()
    }

    RowLayout {
        visible: AutoEq.busy
        Layout.fillWidth: true
        Layout.margins: Look.pad
        spacing: 12
        BusyIndicator { running: AutoEq.busy; implicitWidth: 40; implicitHeight: 40 }
        Label { Layout.fillWidth: true; text: AutoEq.busyText; wrapMode: Text.Wrap; color: Look.dim }
    }

    AudioSection {
        visible: AutoEq.searched
        text: Look.t("peq_autoeq_results")
    }
    Label {
        visible: AutoEq.searched && AutoEq.results.length === 0
        Layout.fillWidth: true
        Layout.topMargin: 40
        horizontalAlignment: Text.AlignHCenter
        color: Look.dim
        font.pixelSize: 18
        text: Look.t("peq_autoeq_no_results")
    }
    Repeater {
        model: AutoEq.results
        delegate: ItemDelegate {
            required property var modelData
            required property int index
            Layout.fillWidth: true
            enabled: !AutoEq.busy
            font.pixelSize: 17
            contentItem: Label {
                text: modelData.display
                font.pixelSize: 17
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
            onClicked: AutoEq.pick(index)
        }
    }
}
