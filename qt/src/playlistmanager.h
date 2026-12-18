#pragma once

// The playlists (`Playlists` in QML): the player's own, kept in the index
// (playlists.h), and the files on the card that can be imported into it. What
// the LVGL playlistpage.c did, without its widgets.

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class PlaylistManager : public QObject {
	Q_OBJECT
	// Bumped whenever a playlist is made, renamed, dropped or changed.
	Q_PROPERTY(int revision READ revision NOTIFY changed)
	// Tracks are being added, or playlists imported, on a thread.
	Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
	static PlaylistManager *instance();

	int revision() const { return m_revision; }
	bool busy() const { return m_busy; }

	// [{name, count}], by name.
	Q_INVOKABLE QVariantList list() const;
	Q_INVOKABLE int count(const QString &name) const;
	Q_INVOKABLE bool exists(const QString &name) const;
	// Each returns "" on success, or the translation key of what went wrong.
	Q_INVOKABLE QString create(const QString &name);
	Q_INVOKABLE QString rename(const QString &name, const QString &newName);
	Q_INVOKABLE bool remove(const QString &name);
	Q_INVOKABLE bool backup(const QString &name);
	Q_INVOKABLE bool addTrack(const QString &name, const QString &path);
	Q_INVOKABLE bool removeTrack(const QString &name, const QString &path);
	// A set of tracks, on a thread, under a notice: each costs a read of
	// its tags.
	Q_INVOKABLE void addTracks(const QString &name, const QStringList &paths);

	// The files on the card that can be imported: [{name, path, where,
	// exists}], `where` the translation key of where it lies.
	Q_INVOKABLE QVariantList importable() const;
	// Imports them on a thread; importFinished brings the report:
	// [{name, imported, lines: [text...]}].
	Q_INVOKABLE void import(const QStringList &paths);

signals:
	void changed();
	void busyChanged();
	void importFinished(const QVariantList &report);

private:
	PlaylistManager() = default;
	void bump();
	int m_revision = 0;
	bool m_busy = false;
};
