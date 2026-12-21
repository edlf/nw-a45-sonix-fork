import QtQuick
import QtQuick.Layouts
import Sonix.Backend

// A setting that is on or off, with an optional line under its name.
// `toggled()` once a tap has flipped `checked`. Drawn in C++: see
// SettingsLink.qml.
SettingsRow {
    toggle: true
    Layout.fillWidth: true
    opacity: enabled ? 1 : 0.4
}
