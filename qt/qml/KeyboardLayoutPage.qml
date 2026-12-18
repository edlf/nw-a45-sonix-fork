import QtQuick
import QtQuick.Controls
import Sonix.Backend

// Settings > Keyboard > Keyboard layout: the alphabets in use, in order (the
// first is the one every keyboard opens in; the others are a long press on
// "123" away), and the rest. At least one stays in use.
Page {
    title: Look.t("keyboard_layout")
    background: null

    SettingsTwoLists {
        anchors.fill: parent
        inUseTitle: Look.t("in_use")
        othersTitle: Look.t("kblayout_others")
        markFirst: true
        inUse: KeyboardLayouts.inUse.map(l => ({ id: l.layout, label: l.name }))
        others: KeyboardLayouts.others.map(l => ({ id: l.layout, label: l.name }))
        onMoveToInUse: (id, at) => KeyboardLayouts.moveInUse(id, at)
        onMoveToOthers: (id, at) => KeyboardLayouts.moveOthers(id, at)
    }
}
