import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import Sonix.Backend

// Repair a card left dirty? Or, on a low battery, why it will not be.
Dialog {
    id: dlg
    property int question: 0
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent.width - 40
    modal: true
    // No shadow: Material draws it through a layer, an extra render pass.
    Material.elevation: 0
    Overlay.modal: Rectangle { color: "#b0000000" }
    closePolicy: Popup.NoAutoClose
    title: Look.t(question === 0 ? "sd_card_repair_ask" : "sd_card_repair_low_battery")

    Label {
        width: parent.width
        wrapMode: Text.Wrap
        text: Look.t(dlg.question === 0 ? "sd_card_repair_ask_note" : "sd_card_repair_low_battery_note")
    }

    footer: DialogButtonBox {
        Button {
            visible: dlg.question === 0
            text: Look.t("sd_card_repair_no")
            flat: true
            onClicked: App.answerRepair(false)
        }
        Button {
            text: dlg.question === 0 ? Look.t("sd_card_repair_yes") : Look.t("ok")
            flat: true
            highlighted: true
            onClicked: App.answerRepair(dlg.question === 0)
        }
    }

    function ask(q) {
        question = q
        open()
    }
}
