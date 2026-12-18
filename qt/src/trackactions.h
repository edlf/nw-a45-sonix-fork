#pragma once

// What can be done to a track wherever it is listed (`Tracks` in QML): the
// favourites, the queue, its record, its details, deleting it -- the actions
// of the LVGL track menus (medialist.c, search.c, trackmenu.c), on paths.

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class TrackActions : public QObject {
	Q_OBJECT
	// A set of tracks is being starred on a thread of its own.
	Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
	static TrackActions *instance();

	bool busy() const { return m_busy; }

	Q_INVOKABLE bool isFavourite(const QString &path) const;
	// Stars or unstars it; returns whether it is starred now.
	Q_INVOKABLE bool toggleFavourite(const QString &path, const QString &name, const QString &artist);
	// Stars every track, on a thread, under a notice that stays until done.
	Q_INVOKABLE void addFavourites(const QStringList &paths);
	// "Add to queue": next or at the end, as the setting says. The queue on
	// disk is written now, so a power-off does not lose the addition.
	// Returns how many went in.
	Q_INVOKABLE int enqueue(const QStringList &paths);
	// The album value of an indexed track, "" when it has none.
	Q_INVOKABLE QString albumOf(const QString &path) const;
	// What a track's title is, from the index or else from its tags.
	Q_INVOKABLE QString titleOf(const QString &path) const;
	// Everything known about a file: [{name: <translation key>, value}].
	// With `path` empty, the file playing, as it is being played.
	Q_INVOKABLE QVariantList details(const QString &path) const;
	// Deletes the files from the card and forgets them in the library.
	// Returns how many went; a cue sheet's track has nothing of its own.
	Q_INVOKABLE int deleteFiles(const QStringList &paths);
	// The playlists that hold the track.
	Q_INVOKABLE QStringList playlistsHolding(const QString &path) const;
	// A list of files as the queue, from `start`.
	Q_INVOKABLE void playPaths(const QStringList &paths, int start);
	// The playing track, "" when none.
	Q_INVOKABLE QString playingPath() const;

signals:
	void busyChanged();

private:
	TrackActions() = default;
	bool m_busy = false;
};
