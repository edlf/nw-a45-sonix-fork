import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Volume limit: a switch, and while it is on one ceiling per output -- the
// jack and USB are two different things to listen through. Written as the
// slider moves, saved when it is let go.
AudioPage {
    title: Look.t("musicsettings_volume_limit")

    AudioToggle {
        text: Look.t("on")
        checked: Sound.volumeLimit
        onToggled: Sound.volumeLimit = checked
    }
    AudioSlider {
        visible: Sound.volumeLimit
        text: Look.t("musicsettings_volume_limit_phones")
        valueText: Sound.limitPhones
        from: Sound.limitMin; to: 100
        value: Sound.limitPhones
        onMoved: (v) => Sound.setLimit(0, Math.round(v))
        onReleased: Sound.saveLimits()
    }
    AudioSlider {
        visible: Sound.volumeLimit
        text: Look.t("musicsettings_volume_limit_usb")
        valueText: Sound.limitUsb
        from: Sound.limitMin; to: 100
        value: Sound.limitUsb
        onMoved: (v) => Sound.setLimit(1, Math.round(v))
        onReleased: Sound.saveLimits()
    }
    AudioNote { text: Look.t("musicsettings_volume_limit_note") }
}
