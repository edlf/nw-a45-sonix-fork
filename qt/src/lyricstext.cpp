#include "lyricstext.h"

#include "player.h"
#include "registry.h"

#include <QQmlEngine>
#include <QThreadPool>

extern "C" {
#include "src/system/library/lyrics.h"
#include "src/system/playback/device_state.h"
}

LyricsText *LyricsText::instance()
{
	static LyricsText *l = new LyricsText;
	return l;
}

LyricsText::LyricsText()
{
	connect(Player::instance(), &Player::trackChanged, this, &LyricsText::trackChanged);
	trackChanged();
}

void LyricsText::trackChanged()
{
	device_state_t st;
	device_state_get(&st);
	// Only a file on the card has words to show.
	const QString path = QString::fromUtf8(st.current_file);
	if (path.isEmpty() || path == m_path)
		return;
	m_path = path;
	m_loaded = false;
	m_synced = false;
	m_lines.clear();
	m_times.clear();
	const unsigned generation = ++m_generation;
	emit changed();

	const QByteArray file = path.toUtf8();
	const QByteArray title = QByteArray(st.metadata.title);
	QThreadPool::globalInstance()->start([this, file, title, generation] {
		lyrics_t ly{};
		lyrics_load(file.constData(), title.constData(), &ly);
		QStringList lines;
		QList<int> times;
		for (int i = 0; i < ly.count; i++) {
			lines.append(QString::fromUtf8(ly.lines[i].text ? ly.lines[i].text : ""));
			times.append(ly.lines[i].ms);
		}
		const bool synced = ly.synced;
		lyrics_free(&ly);
		QMetaObject::invokeMethod(
			this,
			[this, lines, times, synced, generation] {
				if (generation != m_generation)
					return; // stale: the track has changed since
				m_lines = lines;
				m_times = times;
				m_synced = synced && !lines.isEmpty();
				m_loaded = true;
				emit changed();
			},
			Qt::QueuedConnection);
	});
}

int LyricsText::lineAt(double seconds) const
{
	if (!m_synced)
		return -1;
	const int ms = (int)(seconds * 1000.0);
	int line = -1;
	for (int i = 0; i < m_times.size(); i++) {
		if (m_times[i] >= 0 && m_times[i] <= ms)
			line = i;
		else if (m_times[i] > ms)
			break;
	}
	return line;
}

SONIX_QML_REGISTER(lyricstext, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Lyrics", LyricsText::instance());
})
