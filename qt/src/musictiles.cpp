#include "musictiles.h"

#include "registry.h"

#include <QQmlEngine>

extern "C" {
#include "src/system/core/config.h"
}

SONIX_QML_REGISTER(musictiles, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "MusicTiles", MusicTiles::instance());
})

static const char *const TILES[] = { "all",	   "albums",	 "artists",   "album_artists", "genres",
				     "years",	   "favourites", "playlists", "browse" };

MusicTiles *MusicTiles::instance()
{
	static MusicTiles *t = new MusicTiles;
	return t;
}

MusicTiles::MusicTiles()
{
	QStringList known;
	for (const char *t : TILES)
		known << QString::fromLatin1(t);
	// Names this build does not know, and repeats, are skipped.
	auto parse = [&known, this](const char *key) {
		QStringList out;
		for (const QString &id : QString::fromUtf8(config_get("music", key, "")).split(QLatin1Char(','), Qt::SkipEmptyParts))
			if (known.contains(id) && !out.contains(id) && !m_inUse.contains(id) && !m_hidden.contains(id))
				out << id;
		return out;
	};
	m_inUse = parse("tiles");
	m_hidden = parse("tiles_hidden");
	// Whatever neither list names is in use, at the end, in the usual order.
	for (const QString &id : known)
		if (!m_inUse.contains(id) && !m_hidden.contains(id))
			m_inUse << id;
	if (m_inUse.isEmpty() && !m_hidden.isEmpty())
		m_inUse << m_hidden.takeLast(); // never an empty page
}

void MusicTiles::save()
{
	config_set("music", "tiles", m_inUse.join(QLatin1Char(',')).toUtf8().constData());
	config_set("music", "tiles_hidden", m_hidden.join(QLatin1Char(',')).toUtf8().constData());
	config_save();
	emit changed();
}

void MusicTiles::moveInUse(const QString &tile, int position)
{
	if (!m_inUse.contains(tile) && !m_hidden.contains(tile))
		return;
	m_inUse.removeAll(tile);
	m_hidden.removeAll(tile);
	m_inUse.insert(qBound(0, position, (int)m_inUse.size()), tile);
	save();
}

bool MusicTiles::moveHidden(const QString &tile, int position)
{
	if (!m_inUse.contains(tile) && !m_hidden.contains(tile))
		return false;
	if (m_inUse.contains(tile) && m_inUse.size() <= 1)
		return false;
	m_inUse.removeAll(tile);
	m_hidden.removeAll(tile);
	m_hidden.insert(qBound(0, position, (int)m_hidden.size()), tile);
	save();
	return true;
}
