#pragma once

// Which tiles the Music page shows, in which order (`MusicTiles` in QML;
// music.c). Every tile is in use to begin with, in the usual order; the user
// can reorder them and leave some out, and at least one always stays. Both
// lists are kept in the config by the tiles' names ([music] tiles and
// tiles_hidden), so a tile added by a later build is one the saved lists do
// not mention, and joins the end of the tiles in use.

#include <QObject>
#include <QStringList>

class MusicTiles : public QObject {
	Q_OBJECT
	// The tiles' names: all, albums, artists, album_artists, genres, years,
	// favourites, playlists, browse.
	Q_PROPERTY(QStringList inUse READ inUse NOTIFY changed)
	Q_PROPERTY(QStringList hidden READ hidden NOTIFY changed)

public:
	static MusicTiles *instance();

	QStringList inUse() const { return m_inUse; }
	QStringList hidden() const { return m_hidden; }

	// Puts a tile among those in use, at `position`.
	Q_INVOKABLE void moveInUse(const QString &tile, int position);
	// Leaves a tile out, at `position` among those left out. False for the
	// last tile in use: a Music page with nothing on it has no way in.
	Q_INVOKABLE bool moveHidden(const QString &tile, int position);

signals:
	void changed();

private:
	MusicTiles();
	void save();
	QStringList m_inUse, m_hidden;
};
