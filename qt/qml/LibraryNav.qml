import QtQuick
import Sonix.Backend

// The ways into the library's lists, shared by the pages that open them
// (medialist_open and its callers): the lists need the card, an artist opens
// as their records or their tracks, and an album page is titled by the
// album's own name.
QtObject {
    // library_list_t and library_filter_t, by name.
    readonly property int tracks: 0
    readonly property int albums: 1
    readonly property int artists: 2
    readonly property int albumArtists: 3
    readonly property int genres: 4
    readonly property int favourites: 5
    readonly property int playlist: 6
    readonly property int years: 7

    // What an entry of a name list filters the tracks by.
    function filterFor(kind) {
        return ({ 1: 1, 2: 2, 3: 3, 4: 4, 7: 6 })[kind] || 0
    }

    // Nothing to open without the card: every list would come up empty and
    // tell the user to scan, the one thing that cannot work right now.
    function openList(title, kind, filter, value) {
        if (!Library.open) {
            Library.toast("sd_card_missing")
            return false
        }
        window.open("ListPage.qml", { title: title, kind: kind, filter: filter || 0, value: value || "" })
        return true
    }

    function openAlbum(value) {
        return openList(Library.albumTitle(value), tracks, 1, value)
    }

    // An artist from the search or a menu: their records, or their tracks,
    // as the disc button on their page was last left.
    function openArtist(name, albumArtist) {
        return openList(name, Library.artistRecords ? albums : tracks, albumArtist ? 3 : 2, name)
    }

    // A row of a name list tapped: an artist, a genre or a year opens as its
    // records (album view, or an artist's disc button), else as its tracks;
    // an album opens its tracks.
    function openEntry(kind, name, key) {
        if (kind === albums)
            return openAlbum(key)
        var artistRow = kind === artists || kind === albumArtists
        if (Library.albumView || (artistRow && Library.artistRecords))
            return openList(name, albums, filterFor(kind), key)
        return openList(name, tracks, filterFor(kind), key)
    }

    // "Add to playlist": the playlists, choosing where the tracks go.
    function addToPlaylist(paths) {
        if (!paths || paths.length === 0) {
            Library.toast("playlist_cannot_add_the_tracks")
            return
        }
        window.open("PlaylistsPage.qml", { pending: paths })
    }

    function enqueue(paths) {
        var n = Tracks.enqueue(paths)
        Library.toast(n === 1 ? "added_to_the_queue" : n > 1 ? "queue_tracks_added" : "playlist_cannot_add_the_tracks")
    }

    // "%d tracks" with the number in.
    function tracksCount(n) {
        return n === 1 ? Look.t("selection_one_track") : Look.t("selection_tracks_count").replace("%d", n)
    }

    // The scan asks which folders first.
    function chooseFolders() {
        window.popup("ScanFoldersDialog.qml", {})
    }

    // "Check for new music?", or why it cannot be asked now: the index lives
    // on the card, a run may be going already, and with nothing indexed the
    // scan is what is needed.
    function checkNow() {
        var blocked = Library.checkBlocked()
        if (blocked === "scan") {
            chooseFolders()
        } else if (blocked !== "") {
            Library.toast(blocked)
        } else {
            var q = window.popup("LibraryConfirm.qml", {
                title: Look.t("libraryscan_check_title"), text: Look.t("libraryscan_check_note"),
                action: "libraryscan_check", danger: false
            })
            if (q)
                q.confirmed.connect(() => Library.checkNow())
        }
    }
}
