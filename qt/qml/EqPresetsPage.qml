import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// The graphic equaliser's presets: saving, the user's own, then the
// ready-made curves. Read again whenever a preset is saved or deleted.
AudioPage {
    id: page
    title: Look.t("eq_presets")

    property var saved: Eq.savedPresets()
    function reread() { saved = Eq.savedPresets() }

    // Applied: said so, and back to the equaliser.
    function applied(key) {
        Sound.toast(key)
        StackView.view.pop()
    }

    function askDelete(name) {
        var d = window.popup("AudioConfirm.qml", {
            title: Look.t("delete_the_preset"),
            text: Look.t("remove_from_card_confirm_note").replace("%s", name),
            action: "delete" })
        if (d)
            d.confirmed.connect(() => { if (Eq.deletePreset(name)) page.reread() })
    }

    ItemDelegate {
        Layout.fillWidth: true
        font.pixelSize: Look.menuFont
        implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
        text: Look.t("save_preset")
        icon.source: Look.icon("plus")
        onClicked: window.askText({ title: Look.t("preset_name"), placeholder: Look.t("name"), maxLength: 100 },
            function(text) {
                var name = text.replace(/\s+$/, "")
                if (name === "")
                    Sound.toast("name_required")
                else if (!Eq.savePreset(name))
                    Sound.toast("cannot_save_the_preset")
                else {
                    page.reread()
                    Sound.toast("preset_saved")
                }
            })
    }

    AudioSection { text: Look.t("eq_saved_presets") }
    AudioNote { visible: page.saved.length === 0; text: Look.t("no_saved_presets") }
    Repeater {
        model: page.saved
        delegate: AudioPresetRow {
            required property string modelData
            name: modelData
            onClicked: {
                if (Eq.loadPreset(modelData))
                    page.applied("preset_loaded")
                else
                    Sound.toast("cannot_load_the_preset")
            }
            onDeleteAsked: page.askDelete(modelData)
        }
    }

    AudioSection { text: Look.t("eq_default_presets") }
    Repeater {
        model: Eq.defaultPresets
        delegate: ItemDelegate {
            required property string modelData
            required property int index
            Layout.fillWidth: true
            font.pixelSize: 17
            text: Look.t(modelData)
            onClicked: {
                Eq.applyDefault(index)
                page.applied("eq_preset_applied")
            }
        }
    }
}
