import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Behind the PEQ's gear: save the chain under a name, or load one back. No
// ready-made curves: ten gains mean nothing for a chain where a band also has
// a frequency, a Q and a shape. A parametric preset is a curve someone built,
// or the one AutoEq built for a pair of headphones -- an Equalizer APO file
// in the card's PEQ folder.
AudioPage {
    title: Look.t("peq_settings")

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
                else if (!Peq.savePreset(name))
                    Sound.toast("cannot_save_the_preset")
                else
                    Sound.toast("preset_saved")
            })
    }
    AudioLinkRow {
        text: Look.t("load_preset")
        onClicked: window.open("PeqLoadPage.qml")
    }
}
