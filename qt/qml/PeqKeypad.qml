import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The keypad behind a tapped gain, Q or preamp: what is typed goes in as it
// is, clamped to the limits (Peq.enter), where the sliders move in steps.
// The old value shows first, dimmed: the first digit starts a new number,
// keeping only its sign; the sign key flips the old value, so a +4,5 that
// should have been -4,5 is one tap.
Dialog {
    id: pad
    property string heading
    property string unit: " dB"
    property bool signed: true
    property string text: ""
    property bool fresh: true
    signal entered(string text)

    readonly property int maxChars: 7

    parent: Overlay.overlay
    x: 0; y: 0
    width: parent.width
    height: parent.height
    modal: true
    padding: Look.pad
    Material.elevation: 0
    background: Rectangle { color: "#101014" }

    function flipSign() {
        text = text.charAt(0) === "-" ? text.substring(1) : "-" + text
    }

    function key(k) {
        if (fresh) {
            if (k === "-") {
                flipSign()
                return
            }
            var negative = text.charAt(0) === "-"
            text = negative && signed ? "-" : ""
            fresh = false
        }
        if (k === "-") {
            flipSign()
        } else if (k === ",") {
            if (text.indexOf(",") < 0 && text.length < maxChars) {
                if (text === "" || text === "-")
                    text += "0"
                text += ","
            }
        } else if (text.length < maxChars) {
            // No run of leading zeros: "0" then a digit is the digit.
            var digits = text.charAt(0) === "-" ? text.substring(1) : text
            text = digits === "0" ? text.substring(0, text.length - 1) + k : text + k
        }
    }

    function backspace() {
        if (fresh) {
            text = ""
            fresh = false
        } else {
            text = text.substring(0, text.length - 1)
        }
    }

    contentItem: ColumnLayout {
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            Label { text: pad.heading; font.pixelSize: 22; Layout.fillWidth: true }
            ToolButton { icon.source: Look.icon("close"); onClicked: pad.close() }
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 84
            color: "#1c1c22"
            radius: 12
            Label {
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                text: (pad.text === "" ? "0" : pad.text) + pad.unit
                font.pixelSize: 36
                font.bold: true
                color: pad.fresh ? Look.dim : "white"
            }
        }
        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: 3
            rowSpacing: 10
            columnSpacing: 10
            Repeater {
                model: ["1", "2", "3", "4", "5", "6", "7", "8", "9", ",", "0", "del"]
                delegate: SolidButton {
                    required property string modelData
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    text: modelData === "del" ? "" : modelData
                    icon.source: modelData === "del" ? Look.icon("delete") : ""
                    font.pixelSize: 28
                    autoRepeat: modelData === "del"
                    onClicked: modelData === "del" ? pad.backspace() : pad.key(modelData)
                }
            }
            SolidButton {
                visible: pad.signed
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                text: "+/−"
                font.pixelSize: 26
                onClicked: pad.key("-")
            }
            SolidButton {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                Layout.columnSpan: pad.signed ? 2 : 3
                highlighted: true
                text: Look.t("ok")
                font.pixelSize: 24
                onClicked: {
                    pad.entered(pad.text)
                    pad.close()
                }
            }
        }
    }
}
