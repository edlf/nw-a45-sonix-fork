import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The parametric presets on the card, read again whenever one goes.
AudioPage {
    id: page
    title: Look.t("load_preset")

    property var names: Peq.presets()

    Label {
        visible: page.names.length === 0
        Layout.fillWidth: true
        Layout.topMargin: 100
        Layout.leftMargin: 2 * Look.pad
        Layout.rightMargin: 2 * Look.pad
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: Look.dim
        font.pixelSize: 18
        text: Look.t("peq_presets_empty_note")
    }

    Repeater {
        model: page.names
        delegate: AudioPresetRow {
            required property string modelData
            name: modelData
            onClicked: {
                var ignored = Peq.loadPreset(modelData)
                if (ignored < 0) {
                    Sound.toast("cannot_load_the_preset")
                    return
                }
                // Said plainly rather than left for the ear to find: what
                // plays is not the whole of the file.
                if (ignored > 0)
                    Sound.toast(Look.t("peq_preset_loaded_partly").replace("%d", ignored))
                else
                    Sound.toast("preset_loaded")
                // Back to the PEQ itself, past its settings.
                var view = page.StackView.view
                view.pop(view.get(Math.max(0, page.StackView.index - 2)))
            }
            onDeleteAsked: {
                var name = modelData
                var d = window.popup("AudioConfirm.qml", {
                    title: Look.t("delete_the_preset"),
                    text: Look.t("remove_from_card_confirm_note").replace("%s", name),
                    action: "delete" })
                if (d)
                    d.confirmed.connect(() => { if (Peq.deletePreset(name)) page.names = Peq.presets() })
            }
        }
    }
}
