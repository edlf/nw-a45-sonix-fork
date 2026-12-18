import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Which of Sony's volume tables the codec follows. Kept by name, so that a
// firmware with the tables in another order still finds the one chosen. The
// names are the driver's, not language keys.
AudioPage {
    title: Look.t("musicsettings_gain_mode")

    Repeater {
        model: Sound.gainModes
        delegate: RadioDelegate {
            required property string modelData
            required property int index
            Layout.fillWidth: true
            font.pixelSize: 17
            text: modelData
            checked: index === Sound.gainMode
            onClicked: Sound.gainMode = index
        }
    }
    AudioNote { text: Look.t("musicsettings_gain_mode_note") }
}
