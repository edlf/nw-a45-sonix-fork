#include "librarymodel.h"

#include "artprovider.h"
#include "library.h"

#include <QTimer>

extern "C" {
#include "src/system/library/library.h"
}

// Windows kept: about a screenful above and below what is on show, and the
// last few jumped to with the index bar.
static const int MAX_WINDOWS = 8;

LibraryModel::LibraryModel(QObject *parent) : QAbstractListModel(parent)
{
	connect(Library::instance(), &Library::changed, this, [this] {
		if (!m_ix || library_revision((library_list_t)m_kind) != m_revision)
			scheduleReload();
	});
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

// The properties arrive one by one as the page is built: query once, after.
void LibraryModel::scheduleReload()
{
	if (m_reloadPending)
		return;
	m_reloadPending = true;
	QTimer::singleShot(0, this, &LibraryModel::reload);
}

void LibraryModel::reload()
{
	m_reloadPending = false;
	beginResetModel();
	library_index_close(m_ix);
	m_windows.clear();
	m_windowAge.clear();
	const QByteArray v = m_value.toUtf8();
	m_revision = library_revision((library_list_t)m_kind);
	m_ix = library_index_open((library_list_t)m_kind, (library_filter_t)m_filter,
				  m_filter ? v.constData() : nullptr, (library_order_t)m_order, false);
	const int n = m_ix ? library_index_count(m_ix) : 0;
	const bool changed = n != m_count;
	m_count = n;
	endResetModel();
	if (changed)
		emit countChanged();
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
					  QString::fromUtf8(artist ? artist : "") });
				return true;
			},
			&rows);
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

QVariant LibraryModel::data(const QModelIndex &index, int role) const
{
	const Row *r = row(index.row());
	if (!r)
		return {};
	switch (role) {
	case NameRole:
		return titleOf(r->name);
	case PathRole:
		return r->name.isEmpty() ? r->path : (m_kind == LIBRARY_LIST_TRACKS || m_kind == LIBRARY_LIST_FAVOURITES ||
							       m_kind == LIBRARY_LIST_PLAYLIST
						       ? r->path
						       : r->name);
	case ArtistRole:
		return r->artist;
	case SubtitleRole:
		return r->artist;
	case ArtRole:
		return r->path.isEmpty() ? QString() : ArtProvider::trackUrl(r->path, 0);
	case LetterRole:
		return QString(QChar(library_index_letter(r->name.toUtf8().constData())));
	}
	return {};
}

QHash<int, QByteArray> LibraryModel::roleNames() const
{
	return { { NameRole, "name" },	   { PathRole, "key" },	      { ArtistRole, "artist" },
		 { ArtRole, "art" },	   { SubtitleRole, "subtitle" }, { LetterRole, "letter" } };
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
	int row = 0;
	for (int i = 0; i < slot; i++)
		row += counts[i];
	return counts[slot] > 0 ? row : -1;
}

int LibraryModel::rowForPath(const QString &path) const
{
	return m_ix ? library_index_find_path(m_ix, path.toUtf8().constData()) : -1;
}
