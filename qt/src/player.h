#pragma once

// Playback, as QML sees it (`Player`): what is playing, where it is, and the
// transport. The engine is the backend's (device_state, audio, playlist); this
// polls it like the LVGL player page did, and runs the queue on when a track
// ends on its own.

#include <QObject>
#include <QString>
#include <QTimer>

class LibraryModel;

class Player : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool playing READ playing NOTIFY statusChanged)
	Q_PROPERTY(bool paused READ paused NOTIFY statusChanged)
	Q_PROPERTY(bool hasTrack READ hasTrack NOTIFY trackChanged)
	Q_PROPERTY(QString path READ path NOTIFY trackChanged)
	Q_PROPERTY(QString title READ title NOTIFY trackChanged)
	Q_PROPERTY(QString artist READ artist NOTIFY trackChanged)
	Q_PROPERTY(QString album READ album NOTIFY trackChanged)
	Q_PROPERTY(QString artSource READ artSource NOTIFY trackChanged)
	Q_PROPERTY(double position READ position NOTIFY positionChanged)
	Q_PROPERTY(double duration READ duration NOTIFY positionChanged)
	Q_PROPERTY(QString format READ format NOTIFY formatChanged)
	// playback_mode_t: 0 normal, 1 repeat all, 2 repeat one, 3 shuffle,
	// 4 shuffle and repeat.
	Q_PROPERTY(int mode READ mode NOTIFY modeChanged)
	Q_PROPERTY(bool favourite READ favourite NOTIFY favouriteChanged)
	Q_PROPERTY(int queueIndex READ queueIndex NOTIFY trackChanged)
	Q_PROPERTY(int queueCount READ queueCount NOTIFY trackChanged)

public:
	static Player *instance();

	bool playing() const { return m_status == 1; }
	bool paused() const { return m_status == 2; }
	bool hasTrack() const { return !m_path.isEmpty(); }
	QString path() const { return m_path; }
	QString title() const { return m_title; }
	QString artist() const { return m_artist; }
	QString album() const { return m_album; }
	QString artSource() const;
	double position() const { return m_position; }
	double duration() const { return m_duration; }
	QString format() const { return m_format; }
	int mode() const { return m_mode; }
	bool favourite() const { return m_favourite; }
	int queueIndex() const { return m_queueIndex; }
	int queueCount() const { return m_queueCount; }

	Q_INVOKABLE void playPause();
	Q_INVOKABLE void next();
	Q_INVOKABLE void previous();
	Q_INVOKABLE void seek(double seconds);
	Q_INVOKABLE void cycleMode();
	Q_INVOKABLE void toggleFavourite();
	Q_INVOKABLE bool shuffleAll();
	// Plays row `row` of a library list, with the rest of the list as the queue.
	Q_INVOKABLE void playFrom(LibraryModel *model, int row);
	Q_INVOKABLE void playFile(const QString &path);

	// A side key or a remote (ui_notify_key).
	void key(int key);
	// The output went away while playing.
	void outputUnplugged(const QString &what);
	// "Remember track": put back what was playing at the last power-off. True
	// when there was something to put back.
	bool restoreSaved();
	void start();

signals:
	void statusChanged();
	void trackChanged();
	void positionChanged();
	void formatChanged();
	void modeChanged();
	void favouriteChanged();

private:
	Player();
	void poll();
	void trackFinished();
	void refreshTrack();
	void applyStatus(int status);
	void updateFormat();
	static void trackEndHook();

	QTimer m_poll;
	QTimer m_sleepTimer;
	int m_status = 0;
	QString m_path;
	QString m_title, m_artist, m_album;
	double m_position = 0, m_duration = 0;
	QString m_format;
	int m_mode = 0;
	bool m_favourite = false;
	int m_queueIndex = -1, m_queueCount = 0;
	unsigned m_artRev = 0;
};
