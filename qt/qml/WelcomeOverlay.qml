import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The first start, over everything: a greeting in the shipped languages, the
// language, the Wi-Fi (WifiSetup.qml, so the network can tell the time), and
// the clock. A player that has never run asks the language first so that the
// clock is asked in a language the user reads. With the language answered
// before and the clock still unset, only the clock is asked.
Item {
    id: first
    // "welcome", "language", "time", or "" when there is nothing to ask.
    property string step: ""
    readonly property bool active: step !== ""
    visible: active

    Component.onCompleted: go(Shell.firstStep())

    function go(next) {
        // The panels hold the screen on: blanking under them would take the
        // touch screen with them. The clock holds it itself.
        var holding = step === "welcome" || step === "language"
        var holds = next === "welcome" || next === "language"
        if (holds !== holding)
            Shell.holdScreen(holds)
        step = next
        if (next === "welcome")
            words.restart()
    }

    function languageConfirmed() {
        // Whatever is ticked is already applied: this only writes down that the
        // question has been answered.
        Shell.confirmLanguage()
        if (!ClockSettings.needed()) {
            go("")
            return
        }
        go("")
        var wifi = window.popup("WifiSetup.qml", {})
        if (wifi)
            wifi.finished.connect(() => first.go("time"))
        else
            go("time")
    }

    Rectangle {
        anchors.fill: parent
        color: Appearance.background
        MouseArea { anchors.fill: parent }
    }

    // --- The greeting ---
    // Literal rather than translated: the shipped languages greeting at once,
    // before one has been chosen. English first, then at random, never the
    // same word twice running.
    readonly property var welcomeWords: ["Welcome", "Benvenuto", "Willkommen", "Bienvenue", "Bienvenido",
        "Welkom", "Witamy", "Vítejte", "Bem-vindo", "Добро пожаловать", "欢迎", "ようこそ"]
    property int word: 0

    ColumnLayout {
        anchors.centerIn: parent
        width: parent.width - 4 * Look.pad
        visible: first.step === "welcome"
        spacing: 64

        Label {
            id: wordLabel
            Layout.fillWidth: true
            text: first.welcomeWords[first.word]
            font.pixelSize: 34
            horizontalAlignment: Text.AlignHCenter
            transform: Translate { id: slideX }
        }
        SolidButton {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 228
            implicitHeight: 64
            highlighted: true
            text: Look.t("welcome_start")
            font.pixelSize: 22
            onClicked: {
                words.stop()
                first.go("language")
            }
        }
    }
    // The word rests, slides out to the left fading, and the next slides in
    // from the right.
    SequentialAnimation {
        id: words
        loops: Animation.Infinite
        running: false
        PauseAnimation { duration: 1500 }
        ParallelAnimation {
            NumberAnimation { target: slideX; property: "x"; from: 0; to: -46; duration: 380; easing.type: Easing.InQuad }
            NumberAnimation { target: wordLabel; property: "opacity"; from: 1; to: 0; duration: 380 }
        }
        ScriptAction {
            script: {
                var pick = first.word
                while (pick === first.word)
                    pick = Math.floor(Math.random() * first.welcomeWords.length)
                first.word = pick
            }
        }
        ParallelAnimation {
            NumberAnimation { target: slideX; property: "x"; from: 46; to: 0; duration: 380; easing.type: Easing.OutQuad }
            NumberAnimation { target: wordLabel; property: "opacity"; from: 0; to: 1; duration: 380 }
        }
    }
    // Nothing moves with the screen dark.
    Connections {
        target: App
        function onRenderingChanged() {
            if (first.step !== "welcome")
                return
            if (App.rendering)
                words.restart()
            else
                words.stop()
        }
    }

    // --- The language ---
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Look.pad
        anchors.topMargin: Look.barHeight + 10
        visible: first.step === "language"
        spacing: 18

        Label {
            Layout.fillWidth: true
            text: Look.t("language") === "Language" ? "Language" : Look.t("language") + "/Language"
            font.pixelSize: 30
        }
        LanguageList {
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
        SolidButton {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 228
            implicitHeight: 64
            highlighted: true
            text: Look.t("confirm")
            font.pixelSize: 22
            onClicked: first.languageConfirmed()
        }
    }

    // --- The clock: no way back, it has to be set ---
    Loader {
        anchors.fill: parent
        active: first.step === "time"
        sourceComponent: TimeSettings {
            setup: true
            onDone: first.go("")
        }
    }
}
