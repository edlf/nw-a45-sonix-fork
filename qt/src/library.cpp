#include "library.h"

#include "app.h"

#include <QVariantMap>

extern "C" {
#include "src/system/core/ui.h"
#include "src/system/library/library.h"
}

Library *Library::instance()
{
	static Library *l = new Library;
	return l;
}

Library::Library()
{
	m_scanPoll.setInterval(500);
	connect(&m_scanPoll, &QTimer::timeout, this, [this] {
		emit scanChanged();
		if (!library_scan_running())
			m_scanPoll.stop();
	});
}

struct ScanEvent {
	int event, added, removed, updated;
};

void Library::start()
{
	// From the scanner's thread: over to this one.
	library_set_update_listener([](library_update_event_t ev, int added, int removed, int updated) {
		auto *e = new ScanEvent{ ev, added, removed, updated };
		if (!ui_post([](void *p) {
			    auto *e = static_cast<ScanEvent *>(p);
			    Library *l = Library::instance();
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

bool Library::scan()
{
	const QByteArray root = App::instance()->cardRoot().toUtf8();
	const bool ok = library_scan_start(root.constData());
	m_scanPoll.start();
	emit scanChanged();
	return ok;
}

void Library::stopScan()
{
	library_scan_stop();
	emit scanChanged();
}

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
