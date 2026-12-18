#include "playlistmanager.h"

#include "library.h"
#include "registry.h"
#include "translator.h"

#include <QQmlEngine>
#include <QThread>

#include <memory>

#include <algorithm>

extern "C" {
#include "src/system/library/library.h"
#include "src/system/library/playlists.h"
}

SONIX_QML_REGISTER(playlists, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Playlists", PlaylistManager::instance());
})

// The most playlists one import offers.
static const int IMPORT_MAX_CANDIDATES = 64;

PlaylistManager *PlaylistManager::instance()
{
	static PlaylistManager *p = new PlaylistManager;
	return p;
}

void PlaylistManager::bump()
{
	m_revision++;
	emit changed();
	emit Library::instance()->changed();
}

QVariantList PlaylistManager::list() const
{
	QVariantList out;
	playlists_for_each(
		[](const char *name, void *user) -> bool {
			// A COUNT over the playlist's own table: nothing read off the card.
			static_cast<QVariantList *>(user)->append(
				QVariantMap{ { QStringLiteral("name"), QString::fromUtf8(name) },
					     { QStringLiteral("count"), playlists_count_tracks(name) } });
			return true;
		},
		&out);
	return out;
}

int PlaylistManager::count(const QString &name) const { return playlists_count_tracks(name.toUtf8().constData()); }

bool PlaylistManager::exists(const QString &name) const { return playlists_exists(name.toUtf8().constData()); }

// Trailing spaces make a file name that looks the same and is not.
static QString cleaned(const QString &name)
{
	QString n = name;
	while (n.endsWith(QLatin1Char(' ')))
		n.chop(1);
	return n;
}

QString PlaylistManager::create(const QString &typed)
{
	const QString name = cleaned(typed);
	if (name.isEmpty())
		return QStringLiteral("name_required");
	if (playlists_exists(name.toUtf8().constData()))
		return QStringLiteral("playlist_name_taken");
	if (!playlists_create(name.toUtf8().constData()))
		return QStringLiteral("playlist_cannot_create_the_playlist");
	bump();
	return QString();
}

QString PlaylistManager::rename(const QString &old, const QString &typed)
{
	const QString name = cleaned(typed);
	if (name.isEmpty())
		return QStringLiteral("name_required");
	// A change of capitalisation is let through: on the card "prova" and
	// "Prova" are the same file, and playlists_rename() knows whether the
	// name really belongs to another playlist.
	if (old.compare(name, Qt::CaseInsensitive) != 0 && playlists_exists(name.toUtf8().constData()))
		return QStringLiteral("playlist_name_taken");
	if (!playlists_rename(old.toUtf8().constData(), name.toUtf8().constData()))
		return QStringLiteral("playlist_cannot_rename_the_playlist");
	bump();
	return QString();
}

bool PlaylistManager::remove(const QString &name)
{
	const bool ok = playlists_delete(name.toUtf8().constData());
	bump();
	return ok;
}

bool PlaylistManager::backup(const QString &name) { return playlists_backup(name.toUtf8().constData(), nullptr, 0); }

bool PlaylistManager::addTrack(const QString &name, const QString &path)
{
	const bool ok = playlists_add_track(name.toUtf8().constData(), path.toUtf8().constData());
	bump();
	return ok;
}

bool PlaylistManager::removeTrack(const QString &name, const QString &path)
{
	const bool ok = playlists_remove_track(name.toUtf8().constData(), path.toUtf8().constData());
	bump();
	return ok;
}

void PlaylistManager::addTracks(const QString &name, const QStringList &paths)
{
	if (paths.isEmpty() || m_busy) {
		Library::instance()->toast(QStringLiteral("playlist_cannot_add_the_tracks"));
		return;
	}
	m_busy = true;
	emit busyChanged();
	Library::instance()->toast(QStringLiteral("playlist_adding_tracks"));
	QThread *t = QThread::create([name, paths] {
		const QByteArray n = name.toUtf8();
		int added = 0;
		for (const QString &p : paths)
			added += playlists_add_track(n.constData(), p.toUtf8().constData()) ? 1 : 0;
		const int wanted = (int)paths.size();
		QMetaObject::invokeMethod(
			PlaylistManager::instance(),
			[added, wanted] {
				PlaylistManager *m = PlaylistManager::instance();
				m->m_busy = false;
				emit m->busyChanged();
				Library *l = Library::instance();
				if (added == wanted)
					l->toast(QStringLiteral("playlist_tracks_added"));
				else if (added > 0)
					l->toast(QStringLiteral("playlist_some_tracks_not_added"));
				else
					l->toast(QStringLiteral("playlist_cannot_add_the_tracks"));
				m->bump();
			},
			Qt::QueuedConnection);
	});
	connect(t, &QThread::finished, t, &QObject::deleteLater);
	t->start(QThread::LowPriority);
}

QVariantList PlaylistManager::importable() const
{
	std::vector<playlists_candidate_t> c(IMPORT_MAX_CANDIDATES);
	const int n = playlists_importable(c.data(), IMPORT_MAX_CANDIDATES);
	QVariantList out;
	for (int i = 0; i < n; i++) {
		const char *where = c[i].playlist_location == PLAYLIST_LOCATION_PLAYLIST ? "playlist_in_the_playlist_folder"
				    : c[i].playlist_location == PLAYLIST_LOCATION_PLAYLIST_DATA
					    ? "playlist_in_the_playlist_data_folder"
					    : "playlist_in_the_root_of_the_card";
		out << QVariantMap{ { QStringLiteral("name"), QString::fromUtf8(c[i].name) },
				    { QStringLiteral("path"), QString::fromUtf8(c[i].path) },
				    { QStringLiteral("where"), QString::fromLatin1(where) },
				    { QStringLiteral("exists"), c[i].exists } };
	}
	return out;
}

// A playlist the player did not write costs a card lookup per entry: read
// once, every entry resolved, and written into the index in the player's own
// form. On a worker, always replacing a playlist of the same name.
void PlaylistManager::import(const QStringList &paths)
{
	if (paths.isEmpty() || m_busy)
		return;
	m_busy = true;
	emit busyChanged();
	QThread *t = QThread::create([paths] {
		struct Entry {
			bool imported;
			playlists_import_result_t got;
		};
		auto entries = std::make_shared<std::vector<Entry>>();
		for (const QString &p : paths) {
			Entry e{};
			e.imported = playlists_import(p.toUtf8().constData(), true, &e.got);
			if (!e.imported && !e.got.name[0]) {
				const QByteArray base = p.section(QLatin1Char('/'), -1).toUtf8();
				snprintf(e.got.name, sizeof(e.got.name), "%s", base.constData());
			}
			entries->push_back(e);
		}
		QMetaObject::invokeMethod(
			PlaylistManager::instance(),
			[entries] {
				Translator *tr = Translator::instance();
				QVariantList report;
				for (const Entry &e : *entries) {
					QStringList lines;
					QStringList dim;
					const playlists_import_result_t &g = e.got;
					if (!e.imported) {
						dim << tr->t(QStringLiteral("playlist_import_nothing_usable"));
					} else {
						lines << fillNumbers(tr->t(QStringLiteral("playlist_found_d_missing_d")),
								     { g.found, g.missing });
						if (g.by_name > 0)
							dim << fillNumbers(tr->t(QStringLiteral("playlist_d_found_again_by_file_name")),
									   { g.by_name });
						if (g.missing > 0) {
							dim << tr->t(QStringLiteral("playlist_not_found_2"));
							for (int m = 0; m < g.missing_listed; m++)
								dim << QString::fromUtf8(g.missing_names[m]);
							if (g.missing > g.missing_listed)
								dim << fillNumbers(tr->t(QStringLiteral("playlist_not_listed_d")),
										   { g.missing - g.missing_listed });
						}
					}
					report << QVariantMap{ { QStringLiteral("name"), QString::fromUtf8(g.name) },
							       { QStringLiteral("lines"), lines },
							       { QStringLiteral("notes"), dim } };
				}
				PlaylistManager *m = PlaylistManager::instance();
				m->m_busy = false;
				emit m->busyChanged();
				m->bump();
				emit m->importFinished(report);
			},
			Qt::QueuedConnection);
	});
	connect(t, &QThread::finished, t, &QObject::deleteLater);
	t->start(QThread::LowPriority);
}
