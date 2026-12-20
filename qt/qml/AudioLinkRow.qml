import QtQuick
import Sonix.Backend

// A row that opens a page of its own. Its chevron is lit while what lies
// behind it is on; `value` is shown before it.
SettingsLink {
    property bool active: false
    chevronColor: active ? Appearance.accent : Look.dim
}
