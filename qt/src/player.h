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
	// playlist_current_entry(): where the track sits in the order it plays in
	// (a shuffled queue's position, not the list's row).
	Q_PROPERTY(int queueEntry READ queueEntry NOTIFY trackChanged)
	// When `position` was read (ms since the epoch, Date.now()'s clock), so
	// a page can carry the bar forward between polls (see NowPlayingPage).
	Q_PROPERTY(double positionTime READ positionTime NOTIFY positionChanged)
	// Which of the four quality marks belongs to the stream: "dsd-quality",
	// "lossy-quality", "hifi-quality", "cd-quality", or "" while unknown.
	Q_PROPERTY(QString qualityIcon READ qualityIcon NOTIFY formatChanged)
	// The Bluetooth receiver owns the sound: there is no track of ours.
	Q_PROPERTY(bool receiverActive READ receiverActive NOTIFY statusChanged)

	// Now Playing's arrangement ("screen"/"player_layout_alt"): 0 Standard,
	// 1 Waveform (a file on the card only), 2 Studio ("Alternative").
	Q_PROPERTY(int layout READ layout WRITE setLayout NOTIFY layoutChanged)
	// Standard and Studio wear the sleeve's colour as their accent too.
	Q_PROPERTY(bool coverAccent READ coverAccent WRITE setCoverAccent NOTIFY layoutChanged)
	// "Use track artist": whose name goes under the title.
	Q_PROPERTY(bool trackArtist READ trackArtist WRITE setTrackArtist NOTIFY trackArtistChanged)

	// The shape of the track (waveform.h), polled only while `waveActive`.
	// `wave` is WAVEFORM_BARS values 0..255; `waveReady` how many of them,
	// from the left, are known.
	Q_PROPERTY(bool waveActive READ waveActive WRITE setWaveActive NOTIFY waveChanged)
	Q_PROPERTY(QList<int> wave READ wave NOTIFY waveChanged)
	Q_PROPERTY(int waveReady READ waveReady NOTIFY waveChanged)

	// The music sleep timer (sleeptimer.h, SLEEPTIMER_MUSIC).
	Q_PROPERTY(bool sleepEnabled READ sleepEnabled WRITE setSleepEnabled NOTIFY sleepChanged)
	Q_PROPERTY(int sleepMinutes READ sleepMinutes WRITE setSleepMinutes NOTIFY sleepChanged)
	Q_PROPERTY(bool sleepRunning READ sleepRunning NOTIFY sleepChanged)
	// Seconds left of the stretch, 0 when it is not counting.
	Q_PROPERTY(int sleepRemaining READ sleepRemaining NOTIFY sleepChanged)

	// The words were pulled in on Now Playing: they stay up from one track
	// to the next, and from one opening of the page to the next.
	Q_PROPERTY(bool lyricsWanted MEMBER m_lyricsWanted NOTIFY lyricsWantedChanged)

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
	int queueEntry() const { return m_queueEntry; }
	double positionTime() const { return m_positionTime; }
	QString qualityIcon() const { return m_qualityIcon; }
	bool receiverActive() const;
	int layout() const { return m_layout; }
	void setLayout(int layout);
	bool coverAccent() const { return m_coverAccent; }
	void setCoverAccent(bool on);
	bool trackArtist() const;
	void setTrackArtist(bool on);
	bool waveActive() const { return m_waveActive; }
	void setWaveActive(bool on);
	QList<int> wave() const { return m_wave; }
	int waveReady() const { return m_waveReady; }
	bool sleepEnabled() const;
	void setSleepEnabled(bool on);
	int sleepMinutes() const;
	void setSleepMinutes(int minutes);
	bool sleepRunning() const;
	int sleepRemaining() const;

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
	// The row of a name list (albums, artists, ...) whose name is `name`, as
	// the library spells it; -1 when it is not there. Cover Flow's remembered
	// record.
	Q_INVOKABLE int rowForName(LibraryModel *model, const QString &name) const;
	// The words on an open Now Playing are not an idle screen
	// (power_hold_screen_for_view).
	Q_INVOKABLE void holdScreenForView(bool hold);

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
	void layoutChanged();
	void trackArtistChanged();
	void waveChanged();
	void sleepChanged();
	void lyricsWantedChanged();

private:
	Player();
	void poll();
	void trackFinished();
	void refreshTrack();
	void applyStatus(int status);
	void updateFormat();
	void updateWave();
	void updateSleep();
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
	int m_queueIndex = -1, m_queueCount = 0, m_queueEntry = -1;
	double m_positionTime = 0;
	QString m_qualityIcon;
	int m_layout = 0;
	bool m_coverAccent = false;
	bool m_waveActive = false;
	QList<int> m_wave;
	int m_waveReady = 0;
	QString m_wavePath;
	bool m_lyricsWanted = false;
	bool m_sleepRunning = false;
	bool m_sleepEnabledSeen = false;
	int m_sleepMinutesSeen = -1;
	int m_sleepRemaining = 0;
	unsigned m_artRev = 0;
};
