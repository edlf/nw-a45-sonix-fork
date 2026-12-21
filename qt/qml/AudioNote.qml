import QtQuick
import QtQuick.Layouts
import Sonix.Backend

// A dim paragraph that explains the settings around it. Drawn in C++
// (NoteText, src/settingsrow.cpp).
NoteText {
    Layout.fillWidth: true
    Layout.leftMargin: Look.pad
    Layout.rightMargin: Look.pad
    Layout.topMargin: 6
    Layout.bottomMargin: 6
    visible: text !== ""
}
