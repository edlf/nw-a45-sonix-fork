#include "librarymodel.h"

#include "artprovider.h"
#include "library.h"
#include "player.h"
#include "translator.h"

#include <QRandomGenerator>
#include <QSet>
#include <QTimer>
#include <QVariantMap>

#include <algorithm>

extern "C" {
#include "src/system/core/config.h"
#include "src/system/library/library.h"
#include "src/system/library/playlists.h"
#include "src/system/playback/device_state.h"
#include "src/system/playback/playlist.h"
}

// Windows kept: about a screenful above and below what is on show, and the
// last few jumped to with the index bar.
static const int MAX_WINDOWS = 8;
// More changes of disc than this is not a box set but tags in disarray.
static const int DISC_HEAD_MAX = 64;
// An album with more tracks than this is somebody's "Unknown album" holding
// half the card: it gets neither headings nor track numbers.
static const int ALBUM_PLACES_MAX = 3000;
// The most tracks one gathering of chosen rows hands on.
static const int SELECTION_MAX_TRACKS = 20000;

LibraryModel::LibraryModel(QObject *parent) : QAbstractListModel(parent)
{
	connect(Library::instance(), &Library::changed, this, [this] {
		if (!m_ix || library_revision((library_list_t)m_kind) != m_revision || library_index_stale(m_ix))
			scheduleReload();
	});
	// The playing mark follows the player.
	connect(Player::instance(), &Player::trackChanged, this, [this] {
		refreshNowPlaying();
		if (m_count > 0)
			emit dataChanged(index(0), index(m_count - 1), { PlayingRole });
	});
	refreshNowPlaying();
	scheduleReload();
}

LibraryModel::~LibraryModel()
{
	library_index_close(m_ix);
}

void LibraryModel::setKind(int k)
{
	if (k == m_kind)
		return;
	m_kind = k;
	emit queryChanged();
	scheduleReload();
}

void LibraryModel::setFilter(int f)
{
	if (f == m_filter)
		return;
	m_filter = f;
	emit queryChanged();
	scheduleReload();
}

void LibraryModel::setValue(const QString &v)
{
	if (v == m_value)
		return;
	m_value = v;
	emit queryChanged();
	scheduleReload();
}

void LibraryModel::setOrder(int o)
{
	if (o == m_order)
		return;
	m_order = o;
	emit queryChanged();
	scheduleReload();
}

void LibraryModel::setDesc(bool d)
{
	if (d == m_desc)
		return;
	m_desc = d;
	emit queryChanged();
	scheduleReload();
}

// The properties arrive one by one as the page is built: query once, after.
void LibraryModel::scheduleReload()
{
	if (m_reloadPending)
		return;
	m_reloadPending = true;
	// Not if reload() was called meanwhile, as a refilled page does.
	QTimer::singleShot(0, this, [this] {
		if (m_reloadPending)
			reload();
	});
}

void LibraryModel::reload()
{
	m_reloadPending = false;
	beginResetModel();
	const int n = openIndex();
	const bool changed = n != m_count || !m_loaded;
	m_count = n;
	m_loaded = true;
	loadAlbumPlaces();
	endResetModel();
	if (changed)
		emit countChanged();
}

// The same, told as the old rows going and the new ones coming rather than
// a reset: the list then hands the old rows' items to the new ones instead
// of making them all again (~10 ms a row on the device), as when the kept
// album page is filled with another album.
// In two steps: the list has to lay itself out between them (forceLayout)
// to have let go of the old items before it makes the new rows.
void LibraryModel::emptyRows()
{
	m_reloadPending = false;
	if (m_count <= 0)
		return;
	beginRemoveRows({}, 0, m_count - 1);
	m_count = 0;
	m_windows.clear();
	m_windowAge.clear();
	endRemoveRows();
	emit countChanged();
}

void LibraryModel::fillRows()
{
	m_reloadPending = false;
	if (m_count > 0)
		emptyRows();
	const int n = openIndex();
	m_loaded = true;
	if (n > 0) {
		beginInsertRows({}, 0, n - 1);
		m_count = n;
		loadAlbumPlaces();
		endInsertRows();
		emit countChanged();
	} else {
		loadAlbumPlaces();
	}
}

// Opens the index for the query as it stands; returns its row count.
int LibraryModel::openIndex()
{
	library_index_close(m_ix);
	m_windows.clear();
	m_windowAge.clear();
	const QByteArray v = m_value.toUtf8();
	m_revision = library_revision((library_list_t)m_kind);
	const bool valued = m_filter || m_kind == LIBRARY_LIST_PLAYLIST;
	// A search for nothing is no list at all, not the whole library.
	const bool nothing = m_filter == LIBRARY_FILTER_SEARCH && m_value.trimmed().isEmpty();
	m_ix = nothing ? nullptr
		       : library_index_open((library_list_t)m_kind, (library_filter_t)m_filter,
					    valued ? v.constData() : nullptr, (library_order_t)m_order, m_desc);
	return m_ix ? library_index_count(m_ix) : 0;
}

// Inside one album: where each track sits on its record. On a record of more
// than one disc the rows get a heading for each; the track numbers are for
// the album head layout. When the index and the list disagree about how many
// tracks the album has -- a scan between the two reads -- the list stays
// plain rather than putting a heading over the wrong row.
void LibraryModel::loadAlbumPlaces()
{
	m_disc.clear();
	m_track.clear();
	m_multiDisc = false;
	if (m_kind != LIBRARY_LIST_TRACKS || m_filter != LIBRARY_FILTER_ALBUM || m_count <= 0 ||
	    m_count > ALBUM_PLACES_MAX)
		return;
	QVector<quint16> disc(m_count), track(m_count);
	if (library_album_places(m_value.toUtf8().constData(), disc.data(), track.data(), m_count) != m_count)
		return;
	int runs = 1;
	for (int i = 1; i < m_count; i++)
		runs += disc[i] != disc[i - 1] ? 1 : 0;
	m_multiDisc = runs >= 2 && runs <= DISC_HEAD_MAX;
	m_disc = disc;
	m_track = track;
}

int LibraryModel::rowCount(const QModelIndex &parent) const
{
	return parent.isValid() ? 0 : m_count;
}

const LibraryModel::Row *LibraryModel::row(int i) const
{
	if (!m_ix || i < 0 || i >= m_count)
		return nullptr;
	const int w = i / WINDOW;
	auto it = m_windows.find(w);
	if (it == m_windows.end()) {
		QVector<Row> rows;
		rows.reserve(WINDOW);
		library_index_window(
			m_ix, w * WINDOW, WINDOW,
			[](const char *name, const char *path, const char *artist, void *user) -> bool {
				static_cast<QVector<Row> *>(user)->append(
					{ QString::fromUtf8(name ? name : ""), QString::fromUtf8(path ? path : ""),
					  QString::fromUtf8(artist ? artist : ""), path != nullptr });
				return true;
			},
			&rows);
		// A rescan rewrote the table under the handle: the same list is asked
		// for again rather than shown empty.
		if (rows.isEmpty() && library_index_stale(m_ix)) {
			const_cast<LibraryModel *>(this)->scheduleReload();
			return nullptr;
		}
		if (m_windowAge.size() >= MAX_WINDOWS) {
			m_windows.remove(m_windowAge.takeFirst());
		}
		it = m_windows.insert(w, rows);
		m_windowAge.append(w);
	}
	const int k = i % WINDOW;
	return k < it->size() ? &it->at(k) : nullptr;
}

QString LibraryModel::titleOf(const QString &name) const
{
	if (m_kind == LIBRARY_LIST_ALBUMS) {
		char out[512];
		library_album_title(name.toUtf8().constData(), out, sizeof(out));
		return QString::fromUtf8(out);
	}
	return name;
}

static bool isTrackList(int kind)
{
	return kind == LIBRARY_LIST_TRACKS || kind == LIBRARY_LIST_FAVOURITES || kind == LIBRARY_LIST_PLAYLIST;
}

void LibraryModel::refreshNowPlaying()
{
	device_state_t st;
	device_state_get(&st);
	m_npPath = QString::fromUtf8(st.current_file);
	m_npAlbum = QString::fromUtf8(st.metadata.album);
	m_npArtist = QString::fromUtf8(st.metadata.artist);
	m_npAlbumArtist = QString::fromUtf8(st.metadata.album_artist);
	m_npGenre = QString::fromUtf8(st.metadata.genre);
	m_npYear = st.metadata.year > 0 ? QString::number(st.metadata.year) : QString();
	char value[300] = "";
	if (!st.current_file[0] || !library_track_album_value(st.current_file, value, sizeof(value)))
		value[0] = '\0';
	m_npAlbumValue = QString::fromUtf8(value);
	// An album with no album-artist tag still belongs to its artist.
	if (m_npAlbumArtist.isEmpty())
		m_npAlbumArtist = m_npArtist;
}

bool LibraryModel::isPlaying(const Row &r) const
{
	if (m_npPath.isEmpty())
		return false;
	if (isTrackList(m_kind))
		return r.hasPath && r.path == m_npPath;
	if (r.name.isEmpty())
		return false;
	switch (m_kind) {
	case LIBRARY_LIST_ALBUMS:
		// The key decides when the index knows the file; a track it does not
		// know has only its tag, which matches every album of that name.
		if (!m_npAlbumValue.isEmpty())
			return r.name == m_npAlbumValue;
		return !m_npAlbum.isEmpty() &&
		       library_album_same(r.name.toUtf8().constData(), m_npAlbum.toUtf8().constData());
	case LIBRARY_LIST_ARTISTS:
		return r.name == m_npArtist;
	case LIBRARY_LIST_ALBUM_ARTISTS:
		return r.name == m_npAlbumArtist;
	case LIBRARY_LIST_GENRES:
		return r.name == m_npGenre;
	case LIBRARY_LIST_YEARS:
		return r.name == m_npYear;
	}
	return false;
}

QVariant LibraryModel::data(const QModelIndex &index, int role) const
{
	const int i = index.row();
	const Row *r = row(i);
	if (!r)
		return {};
	switch (role) {
	case NameRole:
		return r->name.isEmpty() ? Translator::instance()->t(QStringLiteral("medialist_no_name")) : titleOf(r->name);
	case PathRole:
		// What the row stands for: a track's file on the track lists, the
		// name (an album's value) on the others.
		return isTrackList(m_kind) || r->name.isEmpty() ? r->path : r->name;
	case FileRole:
		return r->path;
	case ArtistRole:
	case SubtitleRole:
		return r->artist;
	case ArtRole:
		return r->path.isEmpty() ? QString() : ArtProvider::trackUrl(r->path, 0);
	case LetterRole:
		return QString(QChar(library_index_letter(r->name.toUtf8().constData())));
	case TrackNoRole:
		return i < m_track.size() ? (int)m_track[i] : 0;
	case DiscRole:
		return m_multiDisc && i < m_disc.size() ? QString::number(m_disc[i]) : QString();
	case DurationRole: {
		if (!isTrackList(m_kind) || !r->hasPath)
			return QString();
		const long s = library_track_duration(r->path.toUtf8().constData());
		if (s <= 0)
			return QString();
		const long h = s / 3600, m = (s % 3600) / 60, sec = s % 60;
		return h > 0 ? QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QLatin1Char('0')).arg(sec, 2, 10, QLatin1Char('0'))
			     : QStringLiteral("%1:%2").arg(m).arg(sec, 2, 10, QLatin1Char('0'));
	}
	case QualityRole:
		// library_quality_t: 0 unknown, 1 lossy, 2 CD, 3 hi-res, 4 DSD.
		if (!isTrackList(m_kind) || !r->hasPath || !Library::instance()->qualityBadges())
			return 0;
		return (int)library_track_quality(r->path.toUtf8().constData(), nullptr, nullptr);
	case PlayingRole:
		return isPlaying(*r);
	}
	return {};
}

QHash<int, QByteArray> LibraryModel::roleNames() const
{
	return { { NameRole, "name" },	       { PathRole, "key" },	      { ArtistRole, "artist" },
		 { ArtRole, "art" },	       { SubtitleRole, "subtitle" }, { LetterRole, "letter" },
		 { FileRole, "file" },	       { TrackNoRole, "trackNo" },   { DiscRole, "disc" },
		 { DurationRole, "duration" }, { QualityRole, "quality" },   { PlayingRole, "playing" } };
}

QVariantMap LibraryModel::rowAt(int i) const
{
	QVariantMap m;
	const Row *r = row(i);
	if (!r)
		return m;
	m[QStringLiteral("name")] = titleOf(r->name);
	m[QStringLiteral("value")] = r->name;
	m[QStringLiteral("key")] = isTrackList(m_kind) || r->name.isEmpty() ? r->path : r->name;
	m[QStringLiteral("file")] = r->path;
	m[QStringLiteral("artist")] = r->artist;
	m[QStringLiteral("art")] = r->path.isEmpty() ? QString() : ArtProvider::trackUrl(r->path, 0);
	return m;
}

library_index *LibraryModel::cloneIndex() const
{
	return m_ix ? library_index_clone(m_ix) : nullptr;
}

int LibraryModel::rowForLetter(const QString &letter) const
{
	if (!m_ix || letter.isEmpty())
		return -1;
	int counts[LIBRARY_INDEX_BUCKETS];
	if (!library_index_buckets(m_ix, counts))
		return -1;
	const int slot = library_index_slot(letter.at(0).toLatin1());
	if (slot < 0)
		return -1;
	// A Z-A list has its letters the other way round.
	int row = 0;
	if (m_desc) {
		for (int i = LIBRARY_INDEX_BUCKETS - 1; i > slot; i--)
			row += counts[i];
	} else {
		for (int i = 0; i < slot; i++)
			row += counts[i];
	}
	return counts[slot] > 0 ? row : -1;
}

int LibraryModel::rowForPath(const QString &path) const
{
	return m_ix ? library_index_find_path(m_ix, path.toUtf8().constData()) : -1;
}

int LibraryModel::currentRow() const
{
	if (!m_ix || m_npPath.isEmpty())
		return -1;
	auto byName = [this](const QString &name) {
		return name.isEmpty() ? -1 : library_index_find_name(m_ix, name.toUtf8().constData());
	};
	switch (m_kind) {
	case LIBRARY_LIST_TRACKS:
		return m_filter == LIBRARY_FILTER_NONE ? rowForPath(m_npPath) : -1;
	case LIBRARY_LIST_ALBUMS:
		return m_filter == LIBRARY_FILTER_NONE ? byName(m_npAlbumValue.isEmpty() ? m_npAlbum : m_npAlbumValue) : -1;
	case LIBRARY_LIST_ARTISTS:
		return byName(m_npArtist);
	case LIBRARY_LIST_ALBUM_ARTISTS:
		return byName(m_npAlbumArtist);
	case LIBRARY_LIST_GENRES:
		return byName(m_npGenre);
	}
	return -1;
}

// --- Playing ---------------------------------------------------------------------

static library_filter_t filterFor(int kind)
{
	switch (kind) {
	case LIBRARY_LIST_ALBUMS:
		return LIBRARY_FILTER_ALBUM;
	case LIBRARY_LIST_ARTISTS:
		return LIBRARY_FILTER_ARTIST;
	case LIBRARY_LIST_ALBUM_ARTISTS:
		return LIBRARY_FILTER_ALBUM_ARTIST;
	case LIBRARY_LIST_GENRES:
		return LIBRARY_FILTER_GENRE;
	case LIBRARY_LIST_YEARS:
		return LIBRARY_FILTER_YEAR;
	}
	return LIBRARY_FILTER_NONE;
}

bool LibraryModel::playRow(int r)
{
	if (!isTrackList(m_kind) || !m_ix)
		return false;
	// A stale handle hands out a stale clone, which cannot read the row it
	// was told to start on: the list is read again first.
	if (library_index_stale(m_ix))
		reload();
	if (r < 0 || r >= m_count)
		return false;
	if (!device_state_play_index(library_index_clone(m_ix), r))
		return false;
	// "Play consecutive albums" needs to know which record is ending.
	if (m_filter == LIBRARY_FILTER_ALBUM)
		playlist_set_album(m_value.toUtf8().constData());
	else
		playlist_set_album("");
	return true;
}

// The tracks the list stands for, as a handle: a track list's own rows, or
// the tracks of the records listed, gathered by record.
library_index *LibraryModel::tracksIndex() const
{
	if (!m_ix)
		return nullptr;
	library_index *ix = nullptr;
	if (isTrackList(m_kind)) {
		ix = library_index_clone(m_ix);
	} else if (m_kind == LIBRARY_LIST_ALBUMS) {
		const QByteArray v = m_value.toUtf8();
		ix = library_index_open(LIBRARY_LIST_TRACKS, (library_filter_t)m_filter, m_filter ? v.constData() : nullptr,
					LIBRARY_ORDER_ALBUM, false);
	}
	if (ix && library_index_count(ix) > 0)
		return ix;
	library_index_close(ix);
	return nullptr;
}

// The record the queue ends on, for album chaining to carry on from: one
// album's own, or the last row of a list of records. Cleared otherwise, so a
// leftover name does not send the chaining after the wrong record.
void LibraryModel::stampLastAlbum()
{
	if (m_kind == LIBRARY_LIST_TRACKS && m_filter == LIBRARY_FILTER_ALBUM) {
		playlist_set_album(m_value.toUtf8().constData());
		return;
	}
	if (m_kind == LIBRARY_LIST_ALBUMS && m_count > 0) {
		if (const Row *r = row(m_count - 1); r && !r->name.isEmpty()) {
			playlist_set_album(r->name.toUtf8().constData());
			return;
		}
	}
	playlist_set_album("");
}

bool LibraryModel::playAll(bool shuffled)
{
	if (m_ix && library_index_stale(m_ix))
		reload();
	library_index *ix = tracksIndex();
	if (!ix)
		return false;
	// Mode first: with shuffle on, the queue deals its random order as it is
	// loaded. Which shuffle is the "Continuous shuffle" option.
	const playback_mode_t shuffle =
		config_get_bool("player", "endless_shuffle", false) ? PLAYBACK_MODE_SHUFFLE_REPEAT : PLAYBACK_MODE_SHUFFLE;
	playlist_set_mode(shuffled ? shuffle : PLAYBACK_MODE_NORMAL);
	const int n = library_index_count(ix);
	const int start = shuffled && n > 1 ? (int)QRandomGenerator::global()->bounded(n) : 0;
	if (!device_state_play_index(ix, start))
		return false; // the handle was taken either way
	stampLastAlbum();
	return true;
}

bool LibraryModel::queueRandomTrack()
{
	library_index *ix = tracksIndex();
	if (!ix)
		return false;
	const int n = library_index_count(ix);
	const int pick = n > 1 ? (int)QRandomGenerator::global()->bounded(n) : 0;
	QByteArray path;
	library_index_window(
		ix, pick, 1,
		[](const char *, const char *p, const char *, void *user) -> bool {
			*static_cast<QByteArray *>(user) = p ? p : "";
			return false;
		},
		&path);
	library_index_close(ix);
	if (path.isEmpty() || !playlist_enqueue(path.constData()))
		return false;
	device_state_queue_changed();
	return true;
}

bool LibraryModel::playRandomAlbums()
{
	if (m_kind != LIBRARY_LIST_ALBUMS)
		return false;
	playlist_set_mode(PLAYBACK_MODE_NORMAL);
	const QByteArray v = m_value.toUtf8();
	return device_state_play_random_album((library_filter_t)m_filter, m_filter ? v.constData() : nullptr);
}

// --- Chosen rows -------------------------------------------------------------------

QStringList LibraryModel::gather(const QVariantList &rows) const
{
	QList<int> sorted;
	for (const QVariant &v : rows)
		sorted << v.toInt();
	std::sort(sorted.begin(), sorted.end());

	QStringList out;
	QSet<QString> seen;
	auto add = [&out, &seen](const QString &path) {
		if (path.isEmpty() || seen.contains(path) || out.size() >= SELECTION_MAX_TRACKS)
			return out.size() < SELECTION_MAX_TRACKS;
		seen.insert(path);
		out << path;
		return true;
	};
	for (int i : sorted) {
		const Row *r = row(i);
		if (!r)
			continue;
		if (isTrackList(m_kind)) {
			if (!add(r->path))
				break;
			continue;
		}
		// A record's tracks in its running order; an artist's, a genre's or
		// a year's gathered by record.
		const library_order_t order = m_kind == LIBRARY_LIST_ALBUMS ? LIBRARY_ORDER_DEFAULT : LIBRARY_ORDER_ALBUM;
		library_index *ix = library_index_open(LIBRARY_LIST_TRACKS, filterFor(m_kind), r->name.toUtf8().constData(),
						       order, false);
		const int total = library_index_count(ix);
		QStringList paths;
		for (int first = 0; first < total; first += 256) {
			library_index_window(
				ix, first, std::min(256, total - first),
				[](const char *, const char *p, const char *, void *user) -> bool {
					if (p)
						static_cast<QStringList *>(user)->append(QString::fromUtf8(p));
					return true;
				},
				&paths);
		}
		library_index_close(ix);
		bool more = true;
		for (const QString &p : paths)
			if (!(more = add(p)))
				break;
		if (!more)
			break;
	}
	return out;
}

int LibraryModel::removeRows(const QVariantList &rows)
{
	QList<int> sorted;
	for (const QVariant &v : rows)
		sorted << v.toInt();
	std::sort(sorted.begin(), sorted.end());
	int removed = 0;
	if (m_kind == LIBRARY_LIST_PLAYLIST) {
		// By position: a playlist can hold the same track twice.
		std::vector<int> positions(sorted.begin(), sorted.end());
		removed = playlists_remove_positions(m_value.toUtf8().constData(), positions.data(), (int)positions.size());
	} else if (m_kind == LIBRARY_LIST_FAVOURITES) {
		QList<QByteArray> paths;
		for (int i : sorted)
			if (const Row *r = row(i))
				paths << r->path.toUtf8();
		std::vector<const char *> ptrs;
		for (const QByteArray &p : paths)
			ptrs.push_back(p.constData());
		removed = library_fav_remove_many(ptrs.data(), (int)ptrs.size());
	}
	reload();
	emit Library::instance()->changed();
	return removed;
}

bool LibraryModel::moveRow(int from, int to)
{
	if (m_kind != LIBRARY_LIST_PLAYLIST || from == to)
		return false;
	if (!library_playlist_move(m_value.toUtf8().constData(), from, to))
		return false;
	// The move bumped the playlist's generation: every row id has moved.
	reload();
	return true;
}
