import QtQuick
import QtQuick.Controls
import Sonix.Backend

// Settings > Control centre: the round buttons in the panel, in order, and the
// ones left out. Each row carries the button's glyph and its name, so what a
// glyph is for can be read here rather than guessed.
Page {
    title: Look.t("control_centre")
    background: null

    SettingsTwoLists {
        anchors.fill: parent
        inUseTitle: Look.t("in_use")
        othersTitle: Look.t("controlcentre_not_in_use")
        countText: QuickPanel.inUse.length + "/" + QuickPanel.slotCount
        inUse: QuickPanel.inUse.map(b => ({ id: b.button, label: Look.t(b.key), icon: b.icon }))
        others: QuickPanel.hidden.map(b => ({ id: b.button, label: Look.t(b.key), icon: b.icon }))
        onMoveToInUse: (id, at) => QuickPanel.moveInUse(id, at)
        onMoveToOthers: (id, at) => QuickPanel.moveHidden(id, at)
    }
}
