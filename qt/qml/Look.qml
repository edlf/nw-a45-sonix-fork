pragma Singleton
import QtQuick
import Sonix.Backend

// Sizes and colours shared by the pages, and t(), the translated text of a
// key that follows a change of language (it reads Tr.rev, so a binding that
// calls it is evaluated again when the language changes).
QtObject {
    // The list rows (tracks, albums, files) and the menu rows (settings and
    // the like): the sizes a finger finds on the 480x800 panel.
    readonly property int rowHeight: 96
    readonly property int menuRow: 72
    readonly property int menuFont: 21
    readonly property int menuValue: 19
    readonly property int menuSub: 16
    // The accent headings over groups of rows.
    readonly property int headingFont: 20
    readonly property int menuGlyph: 30
    readonly property int artSize: 72
    readonly property int pad: 16
    readonly property int barHeight: 44
    readonly property color dim: Appearance.dim
    // A panel that holds a page's main thing (a curve, the radio's dial), and
    // a notice over the page. Text goes on them in the theme's colours, so
    // neither can be one fixed colour.
    readonly property color card: Appearance.dark ? "#1a1a20" : Appearance.surface
    readonly property color raised: Appearance.dark ? "#2c2c34" : Appearance.surfacePressed
    readonly property color warn: "#e03c32"
    // Above this the volume reads red: the DAC is loud there.
    readonly property int volumeWarn: 55

    function t(key) {
        return Tr.rev >= 0 ? Tr.t(key) : key
    }

    function icon(name) {
        return "qrc:/icons/" + name + ".svg"
    }
    // An icon already in its colour, for a plain Image (iconprovider.h): in
    // a list, where an IconImage is too dear.
    function tinted(name, colour) {
        if (!name)
            return ""
        return "image://icon/" + name + "/" + String(colour).substring(1)
    }

    function time(seconds) {
        if (!(seconds > 0))
            return "0:00"
        var s = Math.floor(seconds)
        var h = Math.floor(s / 3600)
        var m = Math.floor((s % 3600) / 60)
        var r = s % 60
        var mm = h > 0 && m < 10 ? "0" + m : "" + m
        return (h > 0 ? h + ":" : "") + mm + ":" + (r < 10 ? "0" + r : r)
    }
}
