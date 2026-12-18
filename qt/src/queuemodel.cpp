#include "queuemodel.h"

#include "app.h"
#include "library.h"
#include "player.h"
#include "registry.h"
#include "translator.h"

#include <QFileInfo>
#include <QQmlEngine>

#include <cstdlib>
#include <ctime>
#include <sys/stat.h>

extern "C" {
#include "src/system/library/library.h"
#include "src/system/library/metadata.h"
#include "src/system/playback/device_state.h"
#include "src/system/playback/playlist.h"
}

SONIX_QML_REGISTER(queuemodel, [] { qmlRegisterType<QueueModel>("Sonix.Backend", 1, 0, "QueueModel"); })

QueueModel::QueueModel(QObject *parent) : QAbstractListModel(parent)
{
	// The queue changes under the page (a track ending, an addition from
	// elsewhere): looked at once a second while the screen is lit.
	m_watch.setInterval(1000);
	connect(&m_watch, &QTimer::timeout, this, [this] {
		if (!App::instance()->rendering())
			return;
		if (playlist_revision() != m_revision || playlist_current_index() != m_current || playlist_count() != m_total)
			refresh();
	});
	connect(Player::instance(), &Player::trackChanged, this, &QueueModel::refresh);
	m_watch.start();
	refresh();
}

QueueModel::~QueueModel() = default;

void QueueModel::setShowHistory(bool on)
{
	if (on == m_showHistory)
		return;
	m_showHistory = on;
	refresh();
}

QString QueueModel::dayOf(long long when) const
{
	static const char *const MONTHS[12] = { "podcast_january", "podcast_february", "podcast_march",
						"podcast_april",   "podcast_may",      "podcast_june",
						"podcast_july",	   "podcast_august",   "podcast_september",
						"podcast_october", "podcast_november", "podcast_december" };
	Translator *tr = Translator::instance();
	const time_t then = (time_t)when, now = time(nullptr), before = now - 24 * 60 * 60;
	struct tm a, n, b;
	if (!localtime_r(&then, &a) || !localtime_r(&now, &n) || !localtime_r(&before, &b))
		return QString();
	if (a.tm_year == n.tm_year && a.tm_yday == n.tm_yday)
		return tr->t(QStringLiteral("history_today"));
	if (a.tm_year == b.tm_year && a.tm_yday == b.tm_yday)
		return tr->t(QStringLiteral("history_yesterday"));
	const QString month = tr->t(QString::fromLatin1(MONTHS[a.tm_mon % 12]));
	if (a.tm_year == n.tm_year)
		return QStringLiteral("%1 %2").arg(a.tm_mday).arg(month);
	return QStringLiteral("%1 %2 %3").arg(a.tm_mday).arg(month).arg(a.tm_year + 1900);
}

void QueueModel::refresh()
{
	beginResetModel();
	m_hist.clear();
	m_titles.clear();
	if (m_showHistory) {
		library_history_item_t *items = nullptr;
		const int n = library_history_items(&items);
		for (int i = 0; i < n; i++)
			m_hist.append({ items[i].id, items[i].played_at });
		free(items);
	}
	m_total = playlist_count();
	m_current = playlist_current_index();
	m_revision = playlist_revision();
	endResetModel();
	emit layoutReset();
}

int QueueModel::rowCount(const QModelIndex &parent) const
{
	return parent.isValid() ? 0 : m_hist.size() + queueCount();
}

QString QueueModel::pathOfRow(int row) const
{
	char path[512] = "";
	if (row < m_hist.size()) {
		if (!library_history_entry(m_hist[row].id, path, sizeof(path), nullptr, 0))
			return QString();
	} else if (!playlist_path_at(m_current + row - m_hist.size(), path, sizeof(path))) {
		return QString();
	}
	return QString::fromUtf8(path);
}

QVariant QueueModel::data(const QModelIndex &index, int role) const
{
	const int row = index.row();
	if (row < 0 || row >= rowCount())
		return {};
	const bool hist = row < m_hist.size();
	switch (role) {
	case TitleRole:
	case PathRole: {
		auto it = m_titles.find(row);
		if (it == m_titles.end()) {
			if (m_titles.size() > 200)
				m_titles.clear();
			char path[512] = "", title[256] = "";
			if (hist) {
				// The title was written down with the entry.
				library_history_entry(m_hist[row].id, path, sizeof(path), title, sizeof(title));
			} else if (playlist_path_at(m_current + row - m_hist.size(), path, sizeof(path))) {
				if (!library_track_title(path, title, sizeof(title)) || !title[0]) {
					// Not in the library: the file's own tags, or its name.
					song_metadata_t tags;
					metadata_read(path, &tags);
					snprintf(title, sizeof(title), "%s", tags.title);
				}
			}
			QString t = QString::fromUtf8(title);
			if (t.isEmpty())
				t = QFileInfo(QString::fromUtf8(path)).completeBaseName();
			it = m_titles.insert(row, { QString::fromUtf8(path), t });
		}
		return role == TitleRole ? it->second : it->first;
	}
	case IndexRole:
		return hist ? -1 : m_current + row - (int)m_hist.size();
	case HistoryRole:
		return hist;
	case SectionRole: {
		if (!hist)
			return Translator::instance()->t(QStringLiteral("queue_now_playing"));
		// An entry from before the clock was set has no day, and goes under
		// whatever heading is above it.
		int r = row;
		while (r > 0 && m_hist[r].playedAt <= 0)
			r--;
		return Translator::instance()->t(QStringLiteral("queue_history")) + QStringLiteral(" · ") +
		       (m_hist[r].playedAt > 0 ? dayOf(m_hist[r].playedAt) : QString());
	}
	case PlayingRole:
		return !hist && row == m_hist.size();
	}
	return {};
}

QHash<int, QByteArray> QueueModel::roleNames() const
{
	return { { TitleRole, "title" },     { PathRole, "path" },	 { IndexRole, "queueIndex" },
		 { HistoryRole, "history" }, { SectionRole, "section" }, { PlayingRole, "playing" } };
}

// The file of an entry of the history, if it is still there. Says so when it
// is not: a file deleted since, or a stream's copy cleared out.
static bool historyPathOk(const QString &path)
{
	struct stat st;
	if (path.isEmpty() || stat(path.toUtf8().constData(), &st) != 0) {
		Library::instance()->toast(QStringLiteral("history_track_gone"));
		return false;
	}
	return true;
}

bool QueueModel::play(int row)
{
	if (row < 0 || row >= rowCount())
		return false;
	int index = m_current + row - (int)m_hist.size();
	if (row < m_hist.size()) {
		const QString path = pathOfRow(row);
		if (!historyPathOk(path))
			return false;
		index = m_total > 0 ? m_current + 1 : 0;
		if (!playlist_insert_at(path.toUtf8().constData(), index))
			return false;
	}
	const bool ok = device_state_play_queue_index(index);
	refresh();
	return ok;
}

bool QueueModel::remove(const QVariantList &rows)
{
	std::vector<int> indices;
	for (const QVariant &v : rows) {
		const int r = v.toInt();
		const int index = m_current + r - (int)m_hist.size();
		// The track playing cannot be chosen.
		if (r >= m_hist.size() && index != m_current && index >= 0 && index < m_total)
			indices.push_back(index);
	}
	const bool removed = !indices.empty() && playlist_remove(indices.data(), (int)indices.size());
	// Written down now: the mirror on disk is otherwise refreshed only when
	// a track is loaded.
	device_state_queue_changed();
	refresh();
	return removed;
}

bool QueueModel::drop(int from, int before)
{
	const int target = m_current + before - (int)m_hist.size();
	// Nowhere to put it over the history, or in front of the track playing.
	if (from < 0 || from >= rowCount() || target <= m_current || target > m_total)
		return false;
	const unsigned revision = playlist_revision();
	if (from >= m_hist.size()) {
		const int index = m_current + from - (int)m_hist.size();
		if (index == m_current || index == target || index + 1 == target)
			return false; // where it already is is not a move
		playlist_move(index, index < target ? target - 1 : target);
	} else {
		const QString path = pathOfRow(from);
		if (!historyPathOk(path))
			return false;
		playlist_insert_at(path.toUtf8().constData(), target);
	}
	const bool changed = playlist_revision() != revision;
	if (changed)
		device_state_queue_changed();
	refresh();
	return changed;
}
