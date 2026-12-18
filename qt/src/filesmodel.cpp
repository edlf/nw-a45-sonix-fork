#include "filesmodel.h"

#include "app.h"
#include "artprovider.h"
#include "library.h"
#include "player.h"
#include "registry.h"

#include <QPointer>
#include <QQmlEngine>
#include <QRandomGenerator>
#include <QThread>

#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>

#include <algorithm>
#include <memory>

extern "C" {
#include "src/system/core/config.h"
#include "src/system/library/cue.h"
#include "src/system/library/folderorder.h"
#include "src/system/playback/device_state.h"
#include "src/system/playback/playlist.h"
}

SONIX_QML_REGISTER(filesmodel, [] { qmlRegisterType<FilesModel>("Sonix.Backend", 1, 0, "FilesModel"); })

// Limits against a pathological card rather than any real one.
static const int MAX_ENTRIES = 2000;
// How many big audio files a folder's cue sheets may claim between them.
static const int CUE_CLAIM_MAX = 8;
// How deep the gathering of chosen folders goes.
static const int GATHER_DEPTH = 16;
static const int GATHER_MAX = 20000;

FilesModel::FilesModel(QObject *parent) : QAbstractListModel(parent)
{
	connect(Player::instance(), &Player::trackChanged, this, &FilesModel::refreshPlaying);
	refreshPlaying();
}

FilesModel::~FilesModel() = default;

QString FilesModel::root() const { return App::instance()->cardRoot(); }

bool FilesModel::atRoot() const { return m_path.isEmpty() || m_path == root(); }

void FilesModel::setMusic(bool on)
{
	if (on == m_music)
		return;
	m_music = on;
	emit musicChanged();
	if (!m_path.isEmpty())
		read();
}

void FilesModel::setFoldersOnly(bool on)
{
	if (on == m_foldersOnly)
		return;
	m_foldersOnly = on;
	emit musicChanged();
	if (!m_path.isEmpty())
		read();
}

void FilesModel::setPath(const QString &p)
{
	QString path = p.isEmpty() ? root() : p;
	while (path.size() > 1 && path.endsWith(QLatin1Char('/')))
		path.chop(1);
	// Never above the card.
	if (!root().isEmpty() && path != root() && !path.startsWith(root() + QLatin1Char('/')))
		path = root();
	if (path == m_path)
		return;
	m_path = path;
	emit pathChanged();
	read();
}

bool FilesModel::up()
{
	if (atRoot())
		return false;
	setPath(m_path.section(QLatin1Char('/'), 0, -2));
	return true;
}

void FilesModel::refresh() { read(); }

static const char *const EXT_AUDIO[] = { "iso", "dff", "dsf", "dts", "ape", "flac", "aif", "aiff", "wav",
					 "m4a", "aac", "mp2", "mp3", "ogg", "oga", "wma", "opus", "dsd",
					 "wv",	"mpc", "tak", "tta", nullptr };
static const char *const EXT_AUDIOBOOK[] = { "m4b", "aa", "aax", nullptr };
static const char *const EXT_PLAYLIST[] = { "m3u", "m3u8", "cue", nullptr };
static const char *const EXT_IMAGE[] = { "bmp", "png", "jpg", "jpeg", "gif", "webp", nullptr };
static const char *const EXT_TEXT[] = { "lrc", "txt", "t", "ini", "nfo", nullptr };
static const char *const EXT_FIRMWARE[] = { "upt", nullptr };

static bool extIn(const QString &ext, const char *const *list)
{
	for (; *list; list++)
		if (ext.compare(QLatin1String(*list), Qt::CaseInsensitive) == 0)
			return true;
	return false;
}

QString FilesModel::kindOf(const QString &name, bool dir)
{
	if (dir)
		return QStringLiteral("folder");
	const int dot = name.lastIndexOf(QLatin1Char('.'));
	const QString ext = dot >= 0 ? name.mid(dot + 1) : QString();
	if (extIn(ext, EXT_AUDIO))
		return QStringLiteral("music");
	if (extIn(ext, EXT_AUDIOBOOK))
		return QStringLiteral("audiobook");
	if (extIn(ext, EXT_PLAYLIST))
		return QStringLiteral("playlist");
	if (extIn(ext, EXT_IMAGE))
		return QStringLiteral("image");
	if (extIn(ext, EXT_TEXT))
		return QStringLiteral("text");
	if (extIn(ext, EXT_FIRMWARE))
		return QStringLiteral("firmware");
	return QStringLiteral("file");
}

// What the browser plays, from the name alone. .mp4 is deliberately absent:
// it is almost always a film.
static bool isPlayable(const char *name)
{
	static const char *const exts[] = { ".wav", ".mp3", ".flac", ".ogg", ".m4b", ".m4a", ".alac", ".aac", ".dsf",
					    ".dff", ".aif", ".aiff", ".aifc", ".caf", ".opus", ".wv",	".ape" };
	if (playlist_is_junk_name(name))
		return false; // a macOS resource fork with a .flac on the end is not a track
	const size_t len = strlen(name);
	for (const char *e : exts) {
		const size_t el = strlen(e);
		if (len > el && strcasecmp(name + len - el, e) == 0)
			return true;
	}
	return false;
}

bool FilesModel::listDirectory(const QString &path, bool music, bool foldersOnly, QVector<Entry> *out)
{
	out->clear();
	const QByteArray p = path.toUtf8();
	DIR *dir = opendir(p.constData());
	if (!dir)
		return false;

	// The cue sheets first: what they hold decides what the second pass may
	// list. A sheet's tracks are listed one row each, the way the library
	// indexes them, and the big file is claimed and not listed.
	QStringList claims;
	if (music && !foldersOnly) {
		auto sheet = std::make_unique<cue_sheet_t>();
		while (struct dirent *de = readdir(dir)) {
			if (de->d_name[0] == '.' || !cue_is_sheet(de->d_name))
				continue;
			const QByteArray sheetPath = p + '/' + de->d_name;
			if (!cue_parse(sheetPath.constData(), sheet.get()) || sheet->split)
				continue; // not a sheet this player can follow
			for (int t = 0; t < sheet->track_count && out->size() < MAX_ENTRIES; t++) {
				char file[300];
				cue_virtual_path(de->d_name, sheet->tracks[t].number, file, sizeof(file));
				const QString title = QString::fromUtf8(sheet->tracks[t].title);
				out->append({ title.isEmpty() ? QString::number(sheet->tracks[t].number)
							      : QStringLiteral("%1. %2").arg(sheet->tracks[t].number).arg(title),
					      QString::fromUtf8(file), false });
			}
			if (claims.size() < CUE_CLAIM_MAX)
				claims << QString::fromUtf8(sheet->audio_path).section(QLatin1Char('/'), -1);
		}
		rewinddir(dir);
	}

	int skipped = 0;
	while (struct dirent *de = readdir(dir)) {
		if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
			continue;
		// The browser hides dot files; a file manager that hides files is not
		// one. Neither lists what a desktop leaves behind.
		if ((music && de->d_name[0] == '.') || playlist_is_junk_name(de->d_name))
			continue;
		const QString name = QString::fromUtf8(de->d_name);
		bool isDir;
		// d_type when the filesystem fills it in; exFAT does not, and only a
		// name that could go either way is worth a stat.
		if (de->d_type == DT_DIR)
			isDir = true;
		else if (de->d_type == DT_REG || de->d_type == DT_LNK)
			isDir = false;
		else if (music ? isPlayable(de->d_name) : kindOf(name, false) != QLatin1String("file"))
			isDir = false;
		else {
			struct stat st;
			const QByteArray full = p + '/' + de->d_name;
			if (stat(full.constData(), &st) != 0)
				continue;
			isDir = S_ISDIR(st.st_mode);
		}
		if (foldersOnly && !isDir)
			continue;
		if (music && !isDir) {
			if (!isPlayable(de->d_name) || claims.contains(name))
				continue; // a sheet above already listed it, track by track
		}
		if (out->size() >= MAX_ENTRIES) {
			skipped++;
			continue;
		}
		out->append({ name, name, isDir });
	}
	closedir(dir);
	if (skipped > 0)
		qWarning("files: '%s' holds more than %d entries, %d not shown", p.constData(), MAX_ENTRIES, skipped);

	// Tracks in the order of their record (folderorder.h), the same order the
	// folder queue plays them in.
	if (music) {
		std::vector<QByteArray> names;
		std::vector<int> index;
		for (int i = 0; i < out->size(); i++)
			if (!out->at(i).dir) {
				names.push_back(out->at(i).file.toUtf8());
				index.push_back(i);
			}
		if (!names.empty()) {
			std::vector<const char *> ptrs;
			for (const QByteArray &n : names)
				ptrs.push_back(n.constData());
			std::vector<folder_place_t> places(names.size());
			folderorder_places(p.constData(), ptrs.data(), ptrs.size(), true, places.data());
			for (size_t i = 0; i < names.size(); i++) {
				Entry &e = (*out)[index[i]];
				e.album = places[i].album;
				e.disc = places[i].disc;
				e.track = places[i].track;
			}
		}
	}
	std::sort(out->begin(), out->end(), [music](const Entry &a, const Entry &b) {
		if (a.dir != b.dir)
			return a.dir;
		if (music) {
			const folder_place_t pa = { a.album, a.disc, a.track }, pb = { b.album, b.disc, b.track };
			if (const int c = folderorder_cmp(&pa, &pb))
				return c < 0;
			int byTrack = 0;
			const QByteArray fa = a.file.toUtf8(), fb = b.file.toUtf8();
			if (cue_order_tracks(fa.constData(), fb.constData(), &byTrack))
				return byTrack < 0;
		}
		return a.file.compare(b.file, Qt::CaseInsensitive) < 0;
	});
	return true;
}

void FilesModel::read()
{
	const unsigned seq = ++m_seq;
	m_loading = true;
	beginResetModel();
	m_entries.clear();
	m_sizes.clear();
	endResetModel();
	emit loadingChanged();

	QPointer<FilesModel> self(this);
	const QString path = m_path;
	const bool music = m_music, folders = m_foldersOnly;
	QThread *t = QThread::create([self, seq, path, music, folders] {
		auto entries = std::make_shared<QVector<Entry>>();
		const bool ok = listDirectory(path, music, folders, entries.get());
		QMetaObject::invokeMethod(
			qApp,
			[self, seq, ok, entries] {
				// Only the listing the user is still waiting for.
				if (!self || seq != self->m_seq)
					return;
				self->beginResetModel();
				self->m_entries = *entries;
				self->m_failed = !ok;
				self->m_loading = false;
				self->endResetModel();
				emit self->loadingChanged();
			},
			Qt::QueuedConnection);
	});
	connect(t, &QThread::finished, t, &QObject::deleteLater);
	t->start(QThread::LowPriority);
}

bool FilesModel::hasTracks() const
{
	for (const Entry &e : m_entries)
		if (!e.dir && (!m_music ? kindOf(e.name, false) == QLatin1String("music") : true))
			return true;
	return false;
}

void FilesModel::refreshPlaying()
{
	device_state_t st;
	device_state_get(&st);
	m_playing = QString::fromUtf8(st.current_file);
	if (!m_entries.isEmpty())
		emit dataChanged(index(0), index(m_entries.size() - 1), { PlayingRole });
}

int FilesModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : m_entries.size(); }

QString FilesModel::fileAt(int row) const
{
	if (row < 0 || row >= m_entries.size())
		return QString();
	return m_path + QLatin1Char('/') + m_entries[row].file;
}

bool FilesModel::isDirAt(int row) const { return row >= 0 && row < m_entries.size() && m_entries[row].dir; }

static QString humanSize(long long bytes)
{
	if (bytes >= 1073741824LL)
		return QString::asprintf("%.2f GB", (double)bytes / 1073741824.0);
	if (bytes >= 1048576LL)
		return QString::asprintf("%.1f MB", (double)bytes / 1048576.0);
	if (bytes >= 1024LL)
		return QStringLiteral("%1 KB").arg(bytes / 1024);
	return QStringLiteral("%1 B").arg(bytes);
}

QVariant FilesModel::data(const QModelIndex &index, int role) const
{
	const int row = index.row();
	if (row < 0 || row >= m_entries.size())
		return {};
	const Entry &e = m_entries[row];
	switch (role) {
	case NameRole:
		return e.name;
	case FileRole:
		return fileAt(row);
	case DirRole:
		return e.dir;
	case KindRole:
		return m_music && !e.dir ? QStringLiteral("music") : kindOf(e.name, e.dir);
	case SizeRole: {
		// Asked of the card only for the rows really shown.
		if (e.dir || m_music)
			return QString();
		auto it = m_sizes.find(row);
		if (it == m_sizes.end()) {
			struct stat st;
			const QByteArray f = fileAt(row).toUtf8();
			it = m_sizes.insert(row, stat(f.constData(), &st) == 0 ? humanSize(st.st_size) : QString());
		}
		return *it;
	}
	case ArtRole:
		// Folders keep their glyph: reading artwork for every album just to
		// scroll past it is memory spent on a row that already says "folder".
		return m_music && !e.dir ? ArtProvider::trackUrl(fileAt(row), 0) : QString();
	case PlayingRole: {
		if (m_playing.isEmpty())
			return false;
		const QString f = fileAt(row);
		// A folder carries the mark when the track is anywhere under it; the
		// separator keeps "Rock" from claiming "Rockabilly".
		return e.dir ? m_playing.startsWith(f + QLatin1Char('/')) : m_playing == f;
	}
	}
	return {};
}

QHash<int, QByteArray> FilesModel::roleNames() const
{
	return { { NameRole, "name" }, { FileRole, "file" }, { DirRole, "isDir" },	    { KindRole, "kind" },
		 { SizeRole, "size" }, { ArtRole, "art" },   { PlayingRole, "playing" } };
}

void FilesModel::play(int row)
{
	if (row < 0 || row >= m_entries.size() || m_entries[row].dir)
		return;
	device_state_play_file(fileAt(row).toUtf8().constData());
}

// Not device_state_play_list() with the folder's files: a custom queue is
// exactly what turns "Play by folder" off. The tapped-file route, with the
// mode set to shuffle first so the queue is dealt shuffled as it loads, and
// the track to start from drawn at random.
bool FilesModel::shuffle()
{
	QList<int> tracks;
	for (int i = 0; i < m_entries.size(); i++)
		if (!m_entries[i].dir)
			tracks << i;
	if (tracks.isEmpty())
		return false;
	playlist_set_mode(config_get_bool("player", "endless_shuffle", false) ? PLAYBACK_MODE_SHUFFLE_REPEAT
									       : PLAYBACK_MODE_SHUFFLE);
	play(tracks[(int)QRandomGenerator::global()->bounded(tracks.size())]);
	return true;
}

// Everything playable under `dir`, in the order the browser lists it: its
// folders first, each walked in turn, then its own tracks.
static bool gatherWalk(const QString &dir, int depth, QStringList *out)
{
	QVector<FilesModel::Entry> entries;
	if (depth > GATHER_DEPTH || !FilesModel::listDirectory(dir, true, false, &entries))
		return true;
	for (const auto &e : entries)
		if (e.dir && !gatherWalk(dir + QLatin1Char('/') + e.file, depth + 1, out))
			return false;
	for (const auto &e : entries) {
		if (e.dir)
			continue;
		if (out->size() >= GATHER_MAX)
			return false;
		*out << dir + QLatin1Char('/') + e.file;
	}
	return true;
}

void FilesModel::gather(const QVariantList &rows, const QString &purpose)
{
	if (m_gathering)
		return;
	QList<int> sorted;
	for (const QVariant &v : rows)
		sorted << v.toInt();
	std::sort(sorted.begin(), sorted.end());
	QList<QPair<QString, bool>> roots;
	for (int r : sorted)
		if (r >= 0 && r < m_entries.size())
			roots << qMakePair(fileAt(r), m_entries[r].dir);
	m_gathering = true;
	emit gatheringChanged();
	QPointer<FilesModel> self(this);
	QThread *t = QThread::create([self, roots, purpose] {
		QStringList paths;
		for (const auto &r : roots) {
			if (r.second) {
				if (!gatherWalk(r.first, 0, &paths))
					break;
			} else if (paths.size() < GATHER_MAX) {
				paths << r.first;
			}
		}
		paths.removeDuplicates();
		QMetaObject::invokeMethod(
			qApp,
			[self, paths, purpose] {
				if (!self)
					return;
				self->m_gathering = false;
				emit self->gatheringChanged();
				emit self->gathered(purpose, paths);
			},
			Qt::QueuedConnection);
	});
	connect(t, &QThread::finished, t, &QObject::deleteLater);
	t->start(QThread::LowPriority);
}
