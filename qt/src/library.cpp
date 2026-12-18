#include "library.h"

#include "app.h"
#include "translator.h"

#include <QDir>
#include <QRegularExpression>
#include <QVariantMap>

#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>

#include <algorithm>

extern "C" {
#include "src/system/audio/alsa-controls.h"
#include "src/system/core/config.h"
#include "src/system/core/ui.h"
#include "src/system/device/power.h"
#include "src/system/device/system.h"
#include "src/system/library/library.h"
#include "src/system/playback/device_state.h"
#include "src/system/playback/playlist.h"
#include "src/system/playback/sleeptimer.h"
}

Library *Library::instance()
{
	static Library *l = new Library;
	return l;
}

Library::Library()
{
	m_scanPoll.setInterval(200);
	connect(&m_scanPoll, &QTimer::timeout, this, [this] {
		emit scanChanged();
		if (!library_scan_running()) {
			m_scanPoll.stop();
			holdScreen(false);
			emit changed();
		}
	});
	// The card is looked for once a second, as the LVGL pages did while they
	// said it was missing; a pulled card closes the index under every list.
	m_cardPoll.setInterval(1000);
	connect(&m_cardPoll, &QTimer::timeout, this, [this] {
		const bool card = storage_card_attached() || !qEnvironmentVariableIsEmpty("SONIX_SD_ROOT");
		if (card != m_card) {
			m_card = card;
			emit cardChanged();
			emit changed();
		}
	});
	connect(App::instance(), &App::renderingChanged, this,
		[this] { m_cardPoll.setInterval(App::instance()->rendering() ? 1000 : 5000); });
	loadView();
}

void Library::loadView()
{
	m_albumView = config_get_int("library", "album_view", 1) != 0;
	m_qualityBadges = config_get_int("library", "quality_badges", 0) != 0;
	m_showArtist = config_get_int("library", "show_artist", 0) != 0;
	m_goToCurrent = config_get_int("library", "go_to_current", 0) != 0;
	m_albumHead = config_get_int("library", "album_head", 0) != 0;
	m_allowDelete = config_get_int("library", "allow_delete", 0) != 0;
	m_artistLists = (int)config_get_int("library", "artist_lists", 31);
	m_sortDesc = (unsigned)config_get_int("library", "sort_desc", 0);
	m_sortAdded = (unsigned)config_get_int("library", "sort_added", 0);
	m_sortYear = (unsigned)config_get_int("library", "sort_year", 0);
	m_artistRecords = config_get_int("library", "artist_records", 0) != 0;
	m_favReversed = config_get_int("library", "fav_reversed", 0) != 0;
}

// A printf-style translation ("%d added, %d removed") with its numbers in.
QString fillNumbers(QString text, std::initializer_list<long long> numbers)
{
	for (long long n : numbers) {
		const int at = text.indexOf(QRegularExpression(QStringLiteral("%l?l?[du]")));
		if (at < 0)
			break;
		const int len = text.mid(at).indexOf(QRegularExpression(QStringLiteral("[du]"))) + 1;
		text.replace(at, len, QString::number(n));
	}
	return text;
}

struct ScanEvent {
	int event, added, removed, updated;
};

void Library::start()
{
	m_card = storage_card_attached() || !qEnvironmentVariableIsEmpty("SONIX_SD_ROOT");
	m_cardPoll.start();
	// From the scanner's thread: over to this one.
	library_set_update_listener([](library_update_event_t ev, int added, int removed, int updated) {
		auto *e = new ScanEvent{ ev, added, removed, updated };
		if (!ui_post([](void *p) {
			    auto *e = static_cast<ScanEvent *>(p);
			    Library *l = Library::instance();
			    l->onUpdate(e->event, e->added, e->removed, e->updated);
			    emit l->scanEvent(e->event, e->added, e->removed, e->updated);
			    emit l->changed();
			    emit l->scanChanged();
			    if (library_scan_running() && !l->m_scanPoll.isActive())
				    l->m_scanPoll.start();
			    delete e;
		    }, e))
			delete e;
	});
}

// What the user is told about the runs on the scan thread (libraryscan.c):
// Detect changes on its own says nothing; a check asked for by hand says how
// it went, and filing the index again after the scan options changed keeps
// its notice and its outcome.
void Library::onUpdate(int event, int added, int removed, int updated)
{
	switch (event) {
	case LIBRARY_UPDATE_LOOKING:
		m_checking = true;
		break;
	case LIBRARY_UPDATE_FINISHED:
		m_checking = false;
		if (m_manualCheck) {
			m_manualCheck = false;
			if (added == 0 && removed == 0 && updated == 0)
				toast(QStringLiteral("libraryscan_check_up_to_date"));
			else
				toastText(fillNumbers(Translator::instance()->t(QStringLiteral("libraryscan_check_result")),
						      { added, removed, updated }));
		}
		break;
	case LIBRARY_UPDATE_STOPPED:
		if (m_reorganizing) {
			m_reorganizing = false;
		} else if (m_checking) {
			m_checking = false;
			if (m_manualCheck) {
				m_manualCheck = false;
				toast(QStringLiteral("libraryscan_check_stopped"));
			}
		}
		break;
	case LIBRARY_UPDATE_REORGANIZING:
		m_reorganizing = true;
		toast(QStringLiteral("libraryscan_reorganizing"));
		break;
	case LIBRARY_UPDATE_REORGANIZED:
		if (m_reorganizing) {
			m_reorganizing = false;
			toast(QStringLiteral("libraryscan_reorganized"));
		}
		break;
	case LIBRARY_UPDATE_SCANNED:
		// The first scan there has ever been turns Detect changes on, unless
		// it was already set either way.
		if (!library_detect_changes_chosen())
			library_set_detect_changes(true);
		emit optionsChanged();
		break;
	default:
		break;
	}
}

bool Library::isOpen() const { return library_is_open(); }
int Library::trackCount() const { return library_track_count(); }
bool Library::scanning() const { return library_scan_running(); }
int Library::scanFound() const { return library_scan_found(); }

QString Library::scanFolder() const
{
	char out[512] = "";
	library_scan_current_folder(out, sizeof(out));
	return QString::fromUtf8(out);
}

void Library::toast(const QString &key) const { App::instance()->showToast(Translator::instance()->t(key)); }

void Library::toastText(const QString &text) const { App::instance()->showToast(text); }

void Library::holdScreen(bool hold)
{
	if (hold == m_screenHeld)
		return;
	m_screenHeld = hold;
	power_hold_screen_on(hold);
}

// --- How the lists look -----------------------------------------------------

void Library::setLibraryInt(const char *key, int value)
{
	config_set_int("library", key, value);
	config_save();
	emit viewChanged();
}

void Library::setAlbumView(bool on)
{
	m_albumView = on;
	setLibraryInt("album_view", on);
}

void Library::setAlbumHead(bool on)
{
	m_albumHead = on;
	setLibraryInt("album_head", on);
}

void Library::setQualityBadges(bool on)
{
	m_qualityBadges = on;
	setLibraryInt("quality_badges", on);
}

void Library::setShowArtist(bool on)
{
	m_showArtist = on;
	setLibraryInt("show_artist", on);
}

// At least one list stays picked: a switch that is on and shows nothing
// anywhere is one nobody can read.
void Library::setArtistLists(int lists)
{
	if ((lists & 31) == 0)
		return;
	m_artistLists = lists;
	setLibraryInt("artist_lists", lists);
}

void Library::setGoToCurrent(bool on)
{
	m_goToCurrent = on;
	setLibraryInt("go_to_current", on);
}

void Library::setAllowDelete(bool on)
{
	m_allowDelete = on;
	setLibraryInt("allow_delete", on);
}

void Library::setArtistRecords(bool on)
{
	m_artistRecords = on;
	setLibraryInt("artist_records", on);
}

void Library::setFavReversed(bool on)
{
	m_favReversed = on;
	setLibraryInt("fav_reversed", on);
}

bool Library::pullToCheck() const { return config_get_bool("music", "pull_to_check", true); }

void Library::setPullToCheck(bool on)
{
	config_set_bool("music", "pull_to_check", on);
	config_save();
	emit viewChanged();
}

bool Library::coverFlow() const { return config_get_int("library", "coverflow", 0) != 0; }

void Library::setCoverFlow(bool on) { setLibraryInt("coverflow", on); }

// --- Sorting (medialist.c, "Ordering, remembered") ---------------------------
//
// Per list kind, kept as three bitmasks: Z-A, by date, by year. A list is by
// year or by date or by name, never two of them; the direction bit says which
// way.

bool Library::sortCanDate(int kind, int filter) const
{
	return (kind == LIBRARY_LIST_TRACKS || kind == LIBRARY_LIST_ALBUMS || kind == LIBRARY_LIST_ARTISTS ||
		kind == LIBRARY_LIST_ALBUM_ARTISTS) &&
	       filter == LIBRARY_FILTER_NONE;
}

bool Library::sortCanYear(int kind, int filter) const
{
	return (kind == LIBRARY_LIST_TRACKS || kind == LIBRARY_LIST_ALBUMS) && filter == LIBRARY_FILTER_NONE;
}

int Library::sortOrder(int kind, int filter) const
{
	const unsigned bit = 1u << (unsigned)kind;
	if (sortCanYear(kind, filter) && (m_sortYear & bit))
		return (m_sortDesc & bit) ? LIBRARY_ORDER_YEAR_DESC : LIBRARY_ORDER_YEAR;
	if (sortCanDate(kind, filter) && (m_sortAdded & bit))
		return LIBRARY_ORDER_ADDED;
	return LIBRARY_ORDER_DEFAULT;
}

// Z-A is the same list read backwards; by year the database runs it either
// way itself, so the rows without a year stay at the end in both.
bool Library::sortReversed(int kind, int filter) const
{
	const unsigned bit = 1u << (unsigned)kind;
	if (sortCanYear(kind, filter) && (m_sortYear & bit))
		return false;
	return (m_sortDesc & bit) != 0;
}

int Library::sortChoice(int kind, int filter) const
{
	const unsigned bit = 1u << (unsigned)kind;
	const bool desc = (m_sortDesc & bit) != 0;
	if (sortCanYear(kind, filter) && (m_sortYear & bit))
		return desc ? 5 : 4;
	if (sortCanDate(kind, filter) && (m_sortAdded & bit))
		return desc ? 2 : 3;
	return desc ? 1 : 0;
}

void Library::setSortChoice(int kind, int choice)
{
	const unsigned bit = 1u << (unsigned)kind;
	auto put = [bit](unsigned &mask, bool on) { mask = on ? (mask | bit) : (mask & ~bit); };
	put(m_sortAdded, choice == 2 || choice == 3);
	put(m_sortYear, choice == 4 || choice == 5);
	put(m_sortDesc, choice == 1 || choice == 2 || choice == 5);
	config_set_int("library", "sort_desc", (long)m_sortDesc);
	config_set_int("library", "sort_added", (long)m_sortAdded);
	config_set_int("library", "sort_year", (long)m_sortYear);
	config_save();
	emit viewChanged();
}

// --- Scan options --------------------------------------------------------------

bool Library::detectChanges() const { return library_detect_changes(); }
void Library::setDetectChanges(bool on)
{
	library_set_detect_changes(on);
	emit optionsChanged();
}
bool Library::detectRetagged() const { return library_detect_retagged(); }
void Library::setDetectRetagged(bool on)
{
	library_set_detect_retagged(on);
	emit optionsChanged();
}
bool Library::keepArticles() const { return !library_skip_articles(); }

// Straight away, so a scan started next uses the answer the switch shows.
void Library::setKeepArticles(bool keep)
{
	config_set_int("player", "skip_articles", keep ? 0 : 1);
	config_save();
	library_set_skip_articles(!keep);
	emit optionsChanged();
}
bool Library::splitArtists() const { return library_split_artists(); }
void Library::setSplitArtists(bool on)
{
	library_set_split_artists(on);
	m_organizeChanged = true;
	emit optionsChanged();
}
int Library::artistSeparators() const { return (int)library_artist_separators(); }
void Library::setArtistSeparators(int bits)
{
	library_set_artist_separators((unsigned)bits);
	m_organizeChanged = true;
	emit optionsChanged();
}
bool Library::splitAlbumArtists() const { return library_split_album_artists(); }
void Library::setSplitAlbumArtists(bool on)
{
	library_set_split_album_artists(on);
	m_organizeChanged = true;
	emit optionsChanged();
}
bool Library::splitGenres() const { return library_split_genres(); }
void Library::setSplitGenres(bool on)
{
	library_set_split_genres(on);
	m_organizeChanged = true;
	emit optionsChanged();
}
int Library::genreSeparators() const { return (int)library_genre_separators(); }
void Library::setGenreSeparators(int bits)
{
	library_set_genre_separators((unsigned)bits);
	m_organizeChanged = true;
	emit optionsChanged();
}
bool Library::joinAlbums() const { return library_join_albums(); }
void Library::setJoinAlbums(bool on)
{
	library_set_join_albums(on);
	m_organizeChanged = true;
	emit optionsChanged();
}

QStringList Library::artistExceptions() const
{
	int n = 0;
	char **names = library_artist_exceptions(&n);
	QStringList out;
	for (int i = 0; i < n; i++)
		out << QString::fromUtf8(names[i]);
	library_artist_exceptions_free(names, n);
	return out;
}

void Library::setArtistExceptions(const QStringList &names)
{
	QList<QByteArray> bytes;
	for (const QString &n : names)
		bytes << n.trimmed().toUtf8();
	std::vector<const char *> ptrs;
	for (const QByteArray &b : bytes)
		ptrs.push_back(b.constData());
	library_set_artist_exceptions(ptrs.data(), (int)ptrs.size());
	m_organizeChanged = true;
	emit optionsChanged();
}

void Library::reorganizeIfChanged()
{
	if (!m_organizeChanged)
		return;
	m_organizeChanged = false;
	library_reorganize();
}

// --- Playback around a track ---------------------------------------------------

bool Library::enqueueAtEnd() const { return playlist_enqueue_at_end(); }
void Library::setEnqueueAtEnd(bool on)
{
	playlist_set_enqueue_at_end(on);
	emit optionsChanged();
}
bool Library::albumChaining() const { return device_state_album_chaining(); }
void Library::setAlbumChaining(bool on)
{
	device_state_set_album_chaining(on);
	emit optionsChanged();
}
bool Library::folderChaining() const { return device_state_folder_chaining(); }
void Library::setFolderChaining(bool on)
{
	device_state_set_folder_chaining(on);
	emit optionsChanged();
}
bool Library::sleepTimer() const { return sleeptimer_enabled(SLEEPTIMER_MUSIC); }
void Library::setSleepTimer(bool on)
{
	sleeptimer_set_enabled(SLEEPTIMER_MUSIC, on);
	emit optionsChanged();
}
int Library::sleepMinutes() const { return sleeptimer_minutes(SLEEPTIMER_MUSIC); }
void Library::setSleepMinutes(int minutes)
{
	sleeptimer_set_minutes(SLEEPTIMER_MUSIC, minutes);
	emit optionsChanged();
}

bool Library::rememberTrack() const { return config_get_int("player", "remember_track", 0) != 0; }
void Library::setRememberTrack(bool on)
{
	config_set_int("player", "remember_track", on ? 1 : 0);
	config_save();
	emit optionsChanged();
}
bool Library::rememberVolume() const { return config_get_int("player", "remember_volume", 0) != 0; }

// Every output's own level, each into its own slot: what is remembered is
// where each socket was left, not the one number the player is at.
void Library::setRememberVolume(bool on)
{
	config_set_int("player", "remember_volume", on ? 1 : 0);
	if (on)
		volume_profile_persist_now();
	config_save();
	emit optionsChanged();
}
bool Library::endlessShuffle() const { return config_get_bool("player", "endless_shuffle", false); }
void Library::setEndlessShuffle(bool on)
{
	config_set_bool("player", "endless_shuffle", on);
	config_save();
	emit optionsChanged();
}

// --- Scanning --------------------------------------------------------------------

// The folders at the root of the card, alphabetically: not the hidden ones,
// not the ones a desktop leaves behind. Ticked: the folders saved last time,
// or every folder when nothing was saved.
QVariantList Library::rootFolders() const
{
	const QByteArray root = App::instance()->cardRoot().toUtf8();
	QStringList names;
	if (DIR *dir = root.isEmpty() ? nullptr : opendir(root.constData())) {
		while (struct dirent *de = readdir(dir)) {
			if (de->d_name[0] == '.' || playlist_is_junk_name(de->d_name))
				continue;
			const QByteArray path = root + '/' + de->d_name;
			struct stat st;
			if (stat(path.constData(), &st) != 0 || !S_ISDIR(st.st_mode))
				continue;
			names << QString::fromUtf8(de->d_name);
		}
		closedir(dir);
	}
	std::sort(names.begin(), names.end(),
		  [](const QString &a, const QString &b) { return a.compare(b, Qt::CaseInsensitive) < 0; });

	int savedCount = 0;
	char **saved = library_scan_folders(&savedCount);
	QVariantList out;
	for (const QString &n : names) {
		bool on = savedCount == 0;
		const QByteArray nb = n.toUtf8();
		for (int j = 0; j < savedCount && !on; j++)
			on = strcasecmp(nb.constData(), saved[j]) == 0;
		out << QVariantMap{ { QStringLiteral("name"), n }, { QStringLiteral("on"), on } };
	}
	library_scan_folders_free(saved, savedCount);
	return out;
}

// Every folder ticked is the whole card, the files at its root included.
void Library::setScanFolders(const QStringList &names, bool all)
{
	QList<QByteArray> bytes;
	for (const QString &n : names)
		bytes << n.toUtf8();
	std::vector<const char *> ptrs;
	for (const QByteArray &b : bytes)
		ptrs.push_back(b.constData());
	library_scan_folders_set(ptrs.data(), all ? 0 : (int)ptrs.size());
}

bool Library::scan()
{
	const QByteArray root = App::instance()->cardRoot().toUtf8();
	const bool ok = library_scan_start(root.constData());
	if (ok) {
		// Reading a card takes minutes and nobody touches the screen while it
		// happens: the idle timer must not blank the panel halfway through.
		holdScreen(true);
		m_scanPoll.start();
	}
	emit scanChanged();
	return ok;
}

// Stopping is not throwing away: the scan winds up at the next file and
// commits everything it has already read.
void Library::stopScan()
{
	library_scan_stop();
	holdScreen(false);
	emit scanChanged();
}

QString Library::checkBlocked() const
{
	if (!m_card || !library_is_open())
		return QStringLiteral("no_card_to_scan");
	if (m_checking || library_scan_running())
		return QStringLiteral("libraryscan_check_running");
	if (library_track_count() == 0)
		return QStringLiteral("scan");
	return QString();
}

void Library::checkNow()
{
	m_manualCheck = true;
	const QByteArray root = App::instance()->cardRoot().toUtf8();
	if (!library_check_now(root.constData())) {
		m_manualCheck = false;
		toast(QStringLiteral("libraryscan_check_stopped"));
		return;
	}
	toast(QStringLiteral("libraryscan_checking"));
}

// --- Lookups --------------------------------------------------------------------

QStringList Library::playlists() const
{
	char **names = nullptr;
	const int n = library_playlist_names(&names);
	QStringList out;
	for (int i = 0; i < n; i++)
		out << QString::fromUtf8(names[i]);
	library_playlist_names_free(names, n);
	return out;
}

QVariantList Library::search(const QString &query, int per) const
{
	QVariantList out;
	library_search(
		query.toUtf8().constData(), per,
		[](library_search_type_t type, const char *name, const char *path, void *user) {
			QVariantMap m;
			m[QStringLiteral("type")] = (int)type;
			m[QStringLiteral("name")] = QString::fromUtf8(name ? name : "");
			m[QStringLiteral("key")] = QString::fromUtf8(path ? path : "");
			static_cast<QVariantList *>(user)->append(m);
		},
		&out);
	return out;
}

QString Library::albumTitle(const QString &value) const
{
	char out[512];
	library_album_title(value.toUtf8().constData(), out, sizeof(out));
	return QString::fromUtf8(out);
}

QVariantMap Library::albumInfo(const QString &value) const
{
	library_album_info_t info = {};
	QVariantMap m;
	if (!library_album_info(value.toUtf8().constData(), &info))
		return m;
	m[QStringLiteral("artist")] = QString::fromUtf8(info.artist);
	m[QStringLiteral("genre")] = QString::fromUtf8(info.genre);
	m[QStringLiteral("year")] = info.year;
	return m;
}
