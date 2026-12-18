import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import Sonix.Backend

// Settings > Language: the languages in the folder, the one in use ticked.
// Picking one applies it at once, on every page.
Page {
    id: page
    title: Look.t("language") === "Language" ? "Language" : Look.t("language") + "/Language"
    background: null

    LanguageList {
        anchors.fill: parent
    }
}
