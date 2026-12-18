import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// What the shell keeps above every page: the pull-down control centre, the
// swipe back from the left edge, the low battery warning and shutdown, and the
// first start (welcome, language, Wi-Fi, the clock).
Item {
    id: shell

    // --- The control centre, pulled from the status bar (TopBar.qml) ---
    function pullBegin() {
        if (sheet.isOpen)
            return false
        return sheet.dragBegin()
    }
    function pullUpdate(dy) { sheet.dragUpdate(dy) }
    function pullEnd() { sheet.dragEnd() }
    function openControlCentre() { sheet.open() }

    QuickPanelSheet {
        id: sheet
        parent: Overlay.overlay
        width: parent ? parent.width : 480
        height: parent ? parent.height : 800
        z: 50
    }

    // --- Back: a swipe right from the left edge. The page follows the finger;
    // past a third of the width it goes, short of that it snaps back. ---
    // A handler and not a MouseArea: a tap on the strip still reaches the
    // page under it; only a drag sideways is taken.
    Item {
        x: 0
        y: 0
        width: 24
        height: parent.height
        enabled: stack.depth > 1 && !sheet.shown && !first.active
        DragHandler {
            id: backDrag
            target: null
            yAxis.enabled: false
            property Item page: null
            onActiveChanged: {
                if (active) {
                    page = stack.currentItem
                    return
                }
                if (!page)
                    return
                // A page with something to say before it lets go (a stack of
                // its own, a question) answers through backGuard().
                backAnim.commit = page.x > shell.width / 3
                        && !(typeof page.backGuard === "function" && page.backGuard())
                backAnim.to = backAnim.commit ? shell.width : 0
                backAnim.target = page
                backAnim.restart()
                page = null
            }
            onTranslationChanged: if (page) page.x = Math.max(0, translation.x)
        }
    }
    NumberAnimation {
        id: backAnim
        property bool commit: false
        property: "x"
        duration: 140
        easing.type: Easing.InQuad
        onFinished: {
            if (commit && target === stack.currentItem) {
                stack.pop(StackView.Immediate)
            } else if (target) {
                target.x = 0
            }
        }
    }

    // --- The battery ---
    Connections {
        target: Shell
        function onLowBattery(percent) {
            window.popup("ConfirmDialog.qml", {
                title: Look.t("battery_low_title"),
                message: Look.t("battery_low_message").replace("%d%%", percent + "%").replace("%d", percent),
                notice: true
            })
        }
    }
    // The countdown to the shutdown: over everything, until the charger goes
    // in or the time is up.
    Rectangle {
        parent: Overlay.overlay
        anchors.fill: parent
        visible: Shell.countdown > 0
        z: 150
        color: "#e0000000"
        MouseArea { anchors.fill: parent }
        ColumnLayout {
            anchors.centerIn: parent
            width: parent.width - 60
            spacing: 16
            IconImage {
                Layout.alignment: Qt.AlignHCenter
                source: Look.icon("battery-warning")
                sourceSize: Qt.size(64, 64)
                color: "#e01b24"
            }
            Label {
                Layout.fillWidth: true
                text: Look.t("battery_empty_title")
                font.pixelSize: 24
                font.bold: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
            }
            Label {
                Layout.fillWidth: true
                text: Look.t("battery_empty_countdown").replace("%d", Shell.countdown)
                color: Look.dim
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
            }
        }
    }

    // --- The first start ---
    WelcomeOverlay {
        id: first
        parent: Overlay.overlay
        anchors.fill: parent
        z: 120
    }
}
