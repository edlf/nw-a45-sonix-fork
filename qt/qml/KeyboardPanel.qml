import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The keys of the on-screen keyboard, over a KeyboardEngine that does the
// typing: the QWERTY rows (with the symbol pages behind "123"), the T9 pad
// ([other] keyboard_t9) and, for Japanese, the kana pad with its flicks; the
// kanji candidates on a strip above. A held letter offers its accented forms;
// a held "123" the other alphabets in use. `accept()`: the accent key.
Rectangle {
    id: panel
    property KeyboardEngine engine
    property string acceptText: Look.t("ok")
    signal accept()

    readonly property int gap: 6
    readonly property int rowH: 64
    readonly property int keyW: Math.floor((width - 16 - 9 * gap) / 10)

    implicitHeight: 4 * rowH + 5 * gap + 8
    color: Appearance.dark ? "#000000" : "#d4d6db"

    function acceptKey() {
        engine.flush()
        accept()
    }

    // The bubble over the key under the finger: the key itself is covered.
    function showBubble(item, text) {
        if (text === "") {
            bubble.visible = false
            return
        }
        var p = item.mapToItem(panel.parent, item.width / 2, 0)
        bubbleLabel.text = text
        bubble.x = Math.max(2, Math.min(panel.parent.width - bubble.width - 2, p.x - bubble.width / 2))
        bubble.y = p.y - bubble.height - 6
        bubble.visible = true
    }

    // The accents a held letter offers, over the key; the finger slides along
    // them and letting go writes the one lit.
    property var variants: []
    property int variantSel: -1
    function openVariants(item, list) {
        bubble.visible = false
        variants = list
        var p = item.mapToItem(panel.parent, item.width / 2, 0)
        var w = list.length * (keyW + gap) + gap
        var left = p.x < panel.parent.width / 2 ? p.x - keyW / 2 - gap : p.x + keyW / 2 + gap - w
        strip.x = Math.max(2, Math.min(panel.parent.width - w - 2, left))
        strip.y = p.y - strip.height - 6
        strip.visible = true
        variantAt(item, item.width / 2)
    }
    function variantAt(item, x) {
        var p = item.mapToItem(strip, x, 0)
        variantSel = Math.max(0, Math.min(variants.length - 1, Math.floor((p.x - gap / 2) / (keyW + gap))))
    }
    function closeVariants() {
        strip.visible = false
        variantSel = -1
    }

    // "123" held: the other alphabets in use, when there is a choice.
    function chooseLayout(item) {
        var choices = engine.layoutChoices()
        if (choices.length < 2)
            return
        var menu = window.popup("PopoverMenu.qml", {
            anchorItem: item,
            items: choices.map(c => ({ label: c.name, checked: c.current }))
        })
        if (menu)
            menu.picked.connect((i) => engine.pickLayout(i))
    }

    function hideBubble() { bubble.visible = false }
    readonly property bool variantsOpen: strip.visible

    // A letter: the bubble while it is down, the accents when it is held.
    // (Inline components see none of this file's ids: `kb` is the panel.)
    component LetterKey: KeyboardKey {
        id: lk
        required property var kb
        required property int row
        required property int index
        required property string modelData
        Layout.fillHeight: true
        Layout.preferredWidth: kb.keyW
        Layout.fillWidth: true
        Layout.maximumWidth: kb.keyW + 4
        text: modelData
        onPressedAt: kb.showBubble(lk, modelData)
        onClicked: kb.engine.letter(row, index)
        onHeld: {
            var list = kb.engine.variants(row, index)
            if (list.length > 0)
                kb.openVariants(lk, list)
        }
        onMovedTo: (x, y) => { if (kb.variantsOpen) kb.variantAt(lk, x) }
        onReleasedAt: {
            kb.hideBubble()
            if (kb.variantsOpen) {
                if (kb.variantSel >= 0)
                    kb.engine.typeText(kb.variants[kb.variantSel])
                kb.closeVariants()
            }
        }
        onCanceled: { kb.hideBubble(); kb.closeVariants() }
    }

    // --- QWERTY ---
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: panel.gap
        visible: panel.engine && panel.engine.panel === 0

        Repeater {
            model: 3
            delegate: RowLayout {
                id: letterRow
                required property int index
                readonly property var caps: panel.engine ? panel.engine.rows[index] || [] : []
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: panel.gap
                KeyboardKey {
                    visible: letterRow.index === 2
                    Layout.fillHeight: true
                    Layout.preferredWidth: panel.keyW + 14
                    glyph: panel.engine && panel.engine.caps ? "caps-lock" : "shift"
                    lit: panel.engine && panel.engine.shiftLit
                    onClicked: panel.engine.shiftKey()
                }
                Item { Layout.fillWidth: true; visible: letterRow.index !== 2 }
                Repeater {
                    model: letterRow.caps
                    delegate: LetterKey { kb: panel; row: letterRow.index }
                }
                Item { Layout.fillWidth: true; visible: letterRow.index !== 2 }
                KeyboardKey {
                    visible: letterRow.index === 2
                    Layout.fillHeight: true
                    Layout.preferredWidth: panel.keyW + 14
                    glyph: "delete"
                    repeats: true
                    onClicked: panel.engine.deleteKey()
                    onHeld: panel.engine.deleteKey()
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: panel.gap
            KeyboardKey {
                id: modeKey
                Layout.fillHeight: true
                Layout.preferredWidth: 84
                text: panel.engine ? panel.engine.modeLabel : ""
                fontSize: 18
                onClicked: panel.engine.modeKey()
                onHeld: panel.chooseLayout(modeKey)
            }
            KeyboardKey {
                visible: panel.engine && panel.engine.jpVisible
                Layout.fillHeight: true
                Layout.preferredWidth: panel.keyW + 14
                text: panel.engine ? panel.engine.jpCap : ""
                onClicked: panel.engine.jpModeKey()
            }
            KeyboardKey {
                Layout.fillHeight: true
                Layout.fillWidth: true
                glyph: "space"
                onClicked: panel.engine.spaceKey()
            }
            KeyboardKey {
                Layout.fillHeight: true
                Layout.preferredWidth: 84
                lit: true
                text: panel.acceptText
                fontSize: 18
                onClicked: panel.acceptKey()
            }
        }
    }

    // --- T9: the phone keypad, multitap ---
    // This pad and the kana pad are made only when chosen: most never are.
    Loader {
        anchors.fill: parent
        anchors.margins: 8
        active: panel.engine && panel.engine.panel === 1
        sourceComponent: t9Pad
    }
    Component {
        id: t9Pad
        ColumnLayout {
            spacing: panel.gap

            Repeater {
                model: 3
                delegate: RowLayout {
                    id: t9Row
                    required property int index
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: panel.gap
                    Repeater {
                        model: 3
                        delegate: KeyboardKey {
                            required property int index
                            readonly property int key: t9Row.index * 3 + index
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            text: panel.engine ? panel.engine.t9Caps[key] || "" : ""
                            fontSize: 18
                            onClicked: panel.engine.t9Key(key)
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: panel.gap
                KeyboardKey {
                    id: t9ModeKey
                    Layout.fillHeight: true
                    Layout.preferredWidth: 84
                    text: panel.engine ? panel.engine.t9ModeLabel : ""
                    fontSize: 18
                    onClicked: panel.engine.t9Mode()
                    onHeld: panel.chooseLayout(t9ModeKey)
                }
                KeyboardKey {
                    Layout.fillHeight: true
                    Layout.preferredWidth: panel.keyW + 14
                    glyph: panel.engine && panel.engine.caps ? "caps-lock" : "shift"
                    lit: panel.engine && panel.engine.t9ShiftLit
                    onClicked: panel.engine.t9Shift()
                }
                KeyboardKey {
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    glyph: "space"
                    onClicked: panel.engine.t9Space()
                }
                KeyboardKey {
                    Layout.fillHeight: true
                    Layout.preferredWidth: panel.keyW + 14
                    glyph: "delete"
                    repeats: true
                    onClicked: panel.engine.deleteKey()
                    onHeld: panel.engine.deleteKey()
                }
                KeyboardKey {
                    Layout.fillHeight: true
                    Layout.preferredWidth: 84
                    lit: true
                    text: panel.acceptText
                    fontSize: 18
                    onClicked: panel.acceptKey()
                }
            }
        }
    }

    // --- The kana pad: the ten-key layout of a Japanese phone ---
    //     a     ka    sa    delete
    //     ta    na    ha    123
    //     ma    ya    ra    space
    //   marks   wa   [mode][punct]  accept
    component KanaKey: KeyboardKey {
        id: kk
        required property var kb
        required property int key
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 100
        text: kb.engine ? kb.engine.kanaCaps[key] || "" : ""
        property real px: 0
        property real py: 0
        onPressedAt: (x, y) => { px = x; py = y }
        onMovedTo: (x, y) => kb.showBubble(kk, kb.engine.flickText(key, x - px, y - py))
        onReleasedAt: (x, y) => {
            kb.hideBubble()
            // A flick writes the kana of its direction; a tap steps the row.
            if (!kb.engine.flick(key, x - px, y - py))
                kb.engine.t9Key(key)
        }
        onCanceled: kb.hideBubble()
    }
    Loader {
        anchors.fill: parent
        anchors.margins: 8
        active: panel.engine && panel.engine.panel === 2
        sourceComponent: kanaPad
    }
    Component {
        id: kanaPad
        GridLayout {
            columns: 4
            rowSpacing: panel.gap
            columnSpacing: panel.gap

            KanaKey { kb: panel; key: 0 }
            KanaKey { kb: panel; key: 1 }
            KanaKey { kb: panel; key: 2 }
            KeyboardKey {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 100
                glyph: "delete"
                repeats: true
                onClicked: panel.engine.deleteKey()
                onHeld: panel.engine.deleteKey()
            }
            KanaKey { kb: panel; key: 3 }
            KanaKey { kb: panel; key: 4 }
            KanaKey { kb: panel; key: 5 }
            KeyboardKey {
                id: kpMode
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 100
                text: "123"
                fontSize: 18
                onClicked: panel.engine.t9Mode()
                onHeld: panel.chooseLayout(kpMode)
            }
            KanaKey { kb: panel; key: 6 }
            KanaKey { kb: panel; key: 7 }
            KanaKey { kb: panel; key: 8 }
            KeyboardKey {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 100
                text: "空白" // the word for "space", as on a Japanese phone
                fontSize: 18
                onClicked: panel.engine.t9Space()
            }
            // The voiced / half-voiced / small form of the kana before the caret.
            KeyboardKey {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 100
                text: "゛小゜"
                fontSize: 18
                onClicked: panel.engine.markKey()
            }
            KanaKey { kb: panel; key: 11 }
            RowLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 100
                spacing: panel.gap
                KeyboardKey {
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 100
                    text: panel.engine ? panel.engine.jpCap : ""
                    onClicked: panel.engine.jpModeKey()
                }
                KanaKey { kb: panel; key: 9 }
            }
            KeyboardKey {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 100
                lit: true
                text: panel.acceptText
                fontSize: 18
                onClicked: panel.acceptKey()
            }
        }
    }

    // The kanji for the hiragana before the caret, above the keys.
    Rectangle {
        id: candBar
        visible: panel.engine && panel.engine.candidates.length > 0
        anchors.bottom: panel.top
        width: panel.width
        height: 52
        color: panel.color
        RowLayout {
            anchors.fill: parent
            anchors.margins: 6
            spacing: panel.gap
            Repeater {
                model: panel.engine ? panel.engine.candidates : []
                delegate: KeyboardKey {
                    required property string modelData
                    required property int index
                    Layout.fillHeight: true
                    Layout.preferredWidth: Math.max(panel.keyW, implicitLabel.implicitWidth + 20)
                    text: modelData
                    Label { id: implicitLabel; visible: false; text: modelData; font.pixelSize: 20 }
                    onClicked: panel.engine.pickCandidate(index)
                }
            }
            Item { Layout.fillWidth: true }
            KeyboardKey {
                visible: panel.engine && panel.engine.moreCandidates
                Layout.fillHeight: true
                Layout.preferredWidth: panel.keyW + 14
                text: ">"
                onClicked: panel.engine.nextCandidates()
            }
        }
    }

    Rectangle {
        id: bubble
        parent: panel.parent
        visible: false
        z: 10
        width: panel.keyW + 22
        height: panel.rowH + 12
        radius: 8
        color: Appearance.surfacePressed
        Label {
            id: bubbleLabel
            anchors.centerIn: parent
            font.pixelSize: 28
        }
    }

    Rectangle {
        id: strip
        parent: panel.parent
        visible: false
        z: 10
        width: panel.variants.length * (panel.keyW + panel.gap) + panel.gap
        height: panel.rowH
        radius: 8
        color: Appearance.surfacePressed
        Row {
            x: panel.gap
            anchors.verticalCenter: parent.verticalCenter
            spacing: panel.gap
            Repeater {
                model: panel.variants
                delegate: Rectangle {
                    required property string modelData
                    required property int index
                    width: panel.keyW
                    height: panel.rowH - 10
                    radius: 6
                    color: index === panel.variantSel ? Material.accent : "transparent"
                    Label {
                        anchors.centerIn: parent
                        text: modelData
                        font.pixelSize: 22
                        color: index === panel.variantSel ? "white" : Material.foreground
                    }
                }
            }
        }
    }
}
