import QtQuick
import QtQuick.Layouts
import Sonix.Backend

// A row that opens a page (or does something) of its own: the name, an
// optional value, and the chevron. `info`: a line of information that is not a
// door (no chevron).
//
// Drawn in C++ (src/settingsrow.cpp), as one item: a settings page is a column
// of these. A control costs 9 ms to make on the device, a row of plain items
// 2.5 to 6, this 1.
SettingsRow {
    Layout.fillWidth: true
    opacity: enabled ? 1 : 0.4
}
