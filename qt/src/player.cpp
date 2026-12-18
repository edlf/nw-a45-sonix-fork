#include "player.h"

#include "app.h"
#include "artprovider.h"
#include "librarymodel.h"

#include <QDateTime>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QUrl>

#include <sys/stat.h>

extern "C" {
#include "src/system/audio/audio.h"
#include "src/system/audio/waveform.h"
#include "src/system/audio/usbdac.h"
#include "src/system/bluetooth/btreceiver.h"
#include "src/system/core/config.h"
#include "src/system/core/ui.h"
#include "src/system/device/power.h"
#include "src/system/library/library.h"
#include "src/system/library/metadata.h"
#include "src/system/playback/device_state.h"
#include "src/system/playback/playlist.h"
#include "src/system/playback/sleeptimer.h"
}

#include <cstdlib>
#include <unistd.h>

// Fast while playing, for the elapsed time; slow when stopped. The queue also
// advances from this poll (device_state_take_completion), so it is never
// stopped, only slowed while the screen is dark.
static const int POLL_PLAYING_MS = 250;
static const int POLL_IDLE_MS = 1000;
static const int POLL_DARK_MS = 1000;
// A track change reports STOPPED for a moment: stay fast a little longer, or
// the gap between two tracks becomes the slow period.
static const int POLLS_FAST_AFTER_STOP = 8;

Player *Player::instance()
{
	static Player *p = new Player;
	return p;
}

Player::Player()
{
	connect(&m_poll, &QTimer::timeout, this, &Player::poll);
	// The sleep timer counts against the clock, so a late tick only stops the
	// music late by that much.
	m_sleepTimer.setInterval(1000);
	connect(&m_sleepTimer, &QTimer::timeout, this, [this] {
		bool expired = false;
		for (int i = 0; i < SLEEPTIMER_COUNT; i++)
			expired = sleeptimer_expired((sleeptimer_kind_t)i) || expired;
		// A pause and not a stop: the point of falling asleep to something is
		// finding it where it was in the morning.
		if (expired && audio_get_status() == AUDIO_STATUS_PLAYING) {
			audio_pause();
			applyStatus(AUDIO_STATUS_PAUSED);
		}
		updateSleep();
	});
	connect(App::instance(), &App::renderingChanged, this, [this] {
		m_sleepTimer.setInterval(App::instance()->rendering() ? 1000 : 5000);
		// The worker keeps going in the dark (it is the best time for it);
		// this only nudges it on the way back.
		waveform_set_screen_on(App::instance()->rendering());
		poll();
	});
}

void Player::start()
{
	m_mode = playlist_get_mode();
	const int saved = (int)config_get_int("screen", "player_layout_alt", 0);
	m_layout = saved == 1 || saved == 2 ? saved : 0;
	m_coverAccent = config_get_bool("screen", "cover_accent", false);
	audio_set_completion_hook(&Player::trackEndHook);
	m_poll.start(POLL_IDLE_MS);
	refreshTrack();
	poll();
}

// The playback thread: the next track is started now rather than at the next
// poll, while the PCM held for gapless still has its queue to play.
void Player::trackEndHook()
{
	ui_post([](void *) {
		if (device_state_take_completion())
			Player::instance()->trackFinished();
	}, nullptr);
}

void Player::trackFinished()
{
	device_state_advance_auto(nullptr, 0);
	refreshTrack();
	poll();
}

QString Player::artSource() const
{
	if (m_path.isEmpty())
		return QString();
	return ArtProvider::trackUrl(m_path, m_artRev);
}

void Player::poll()
{
	if (device_state_take_completion())
		trackFinished();

	device_state_t st;
	device_state_get(&st);

	if (QString::fromUtf8(st.current_file) != m_path)
		refreshTrack();

	if (st.progress_total_secs > 0)
		m_duration = st.progress_total_secs;
	m_position = st.progress_current_secs;
	m_positionTime = (double)QDateTime::currentMSecsSinceEpoch();
	emit positionChanged();
	updateWave();
	updateSleep();
	// The library's shuffle and play-in-order actions set the mode directly.
	const int mode = playlist_get_mode();
	if (mode != m_mode) {
		m_mode = mode;
		emit modeChanged();
	}

	if (st.status == AUDIO_STATUS_PLAYING)
		device_state_read_ahead(st.progress_current_secs, st.progress_total_secs);
	applyStatus(st.status);
	updateFormat();
	device_state_remember_note();
}

void Player::applyStatus(int status)
{
	static int pollsSinceStop = 0;
	const bool isPlaying = status == AUDIO_STATUS_PLAYING;
	if (status != m_status) {
		m_status = status;
		emit statusChanged();
	}

	if (isPlaying)
		pollsSinceStop = 0;
	else if (pollsSinceStop < POLLS_FAST_AFTER_STOP)
		pollsSinceStop++;
	const bool settling = pollsSinceStop < POLLS_FAST_AFTER_STOP;
	int period = (isPlaying || settling) ? POLL_PLAYING_MS : POLL_IDLE_MS;
	if (!App::instance()->rendering())
		period = POLL_DARK_MS;
	if (m_poll.interval() != period)
		m_poll.start(period);

	sleeptimer_note_playing(isPlaying && !btreceiver_is_active() ? SLEEPTIMER_MUSIC : SLEEPTIMER_COUNT);
	if (sleeptimer_any_running()) {
		if (!m_sleepTimer.isActive())
			m_sleepTimer.start();
	} else {
		m_sleepTimer.stop();
	}
}

void Player::refreshTrack()
{
	device_state_t st;
	device_state_get(&st);
	m_path = QString::fromUtf8(st.current_file);
	m_title = QString::fromUtf8(st.metadata.title);
	if (m_title.isEmpty() && !m_path.isEmpty())
		m_title = QFileInfo(m_path).completeBaseName();
	m_artist = QString::fromUtf8(metadata_shown_artist(&st.metadata));
	m_album = QString::fromUtf8(st.metadata.album);
	m_duration = st.progress_total_secs;
	m_position = st.progress_current_secs;
	m_positionTime = (double)QDateTime::currentMSecsSinceEpoch();
	m_queueIndex = playlist_current_index();
	m_queueCount = playlist_count();
	m_queueEntry = m_queueIndex >= 0 ? (int)playlist_current_entry() : -1;
	m_artRev++;
	const bool fav = !m_path.isEmpty() && library_fav_contains(st.current_file);
	if (fav != m_favourite) {
		m_favourite = fav;
		emit favouriteChanged();
	}
	emit trackChanged();
	emit positionChanged();
	updateFormat();
}

// "24/96 FLAC", "320 kbps MP3", "DSD128".
void Player::updateFormat()
{
	device_state_t st;
	device_state_get(&st);
	QString f;
	// The mark beside the format in Studio: the same question asked of the
	// stream rather than of the library, so a track still arriving is
	// answered too. CD is 16 bit at 44.1 kHz or below, as in the library's
	// lists (library_track_quality); 48 kHz and up, or more bits, is Hi-Res.
	QString mark;
	if (st.current_file[0]) {
		int rate = 0, channels = 0;
		audio_get_stream_info(&rate, &channels);
		if (audio_get_dsd_multiple() > 0)
			mark = QStringLiteral("dsd-quality");
		else if (audio_stream_is_lossy())
			mark = QStringLiteral("lossy-quality");
		else if (rate > 44100 || audio_get_stream_bits() > 16)
			mark = QStringLiteral("hifi-quality");
		else if (rate > 0)
			mark = QStringLiteral("cd-quality");
	}
	if (st.stream_sample_rate > 0 && st.current_file[0]) {
		const QString kind = QFileInfo(QString::fromUtf8(st.current_file)).suffix().toUpper();
		const int dsd = audio_get_dsd_multiple();
		char codec[16] = "";
		audio_get_stream_codec(codec, sizeof(codec));
		const QString name = codec[0] ? QString::fromUtf8(codec) : kind;
		if (dsd > 0) {
			f = QStringLiteral("DSD%1").arg(dsd);
		} else if (audio_stream_is_lossy()) {
			int kbps = audio_get_stream_bitrate_kbps();
			struct stat sb;
			if (kbps <= 0 && st.progress_total_secs > 0.5 && stat(st.current_file, &sb) == 0 && sb.st_size > 0)
				kbps = (int)((double)sb.st_size * 8.0 / st.progress_total_secs / 1000.0 + 0.5);
			f = kbps > 0 ? QStringLiteral("%1 kbps %2").arg(kbps).arg(name) : name;
		} else {
			const int bits = audio_get_stream_bits();
			f = QStringLiteral("%1/%2 %3").arg(bits > 0 ? bits : 16).arg(st.stream_sample_rate / 1000.0).arg(name);
		}
	}
	if (f != m_format || mark != m_qualityIcon) {
		m_format = f;
		m_qualityIcon = mark;
		emit formatChanged();
	}
}

bool Player::shuffleAll()
{
	library_index_t *ix =
		library_index_open(LIBRARY_LIST_TRACKS, LIBRARY_FILTER_NONE, nullptr, LIBRARY_ORDER_DEFAULT, false);
	const int count = ix ? library_index_count(ix) : 0;
	if (count <= 0) {
		library_index_close(ix);
		return false;
	}
	const bool endless = config_get_bool("player", "endless_shuffle", false);
	playlist_set_mode(endless ? PLAYBACK_MODE_SHUFFLE_REPEAT : PLAYBACK_MODE_SHUFFLE);
	m_mode = playlist_get_mode();
	emit modeChanged();
	if (!device_state_play_index(ix, (int)QRandomGenerator::global()->bounded(count)))
		return false; // the handle was taken either way
	refreshTrack();
	poll();
	return true;
}

void Player::playPause()
{
	device_state_t st;
	device_state_get(&st);
	if (!st.current_file[0] && shuffleAll())
		return;
	applyStatus(device_state_toggle_play_pause());
}

void Player::next()
{
	if (device_state_next(nullptr, 0))
		refreshTrack();
	poll();
}

// Near the start: the track before. Further in: this one from the top.
void Player::previous()
{
	device_state_t st;
	device_state_get(&st);
	if (st.progress_current_secs > 3.0)
		device_state_seek(0);
	else if (device_state_prev(nullptr, 0))
		refreshTrack();
	else
		device_state_seek(0);
	poll();
}

void Player::seek(double seconds)
{
	device_state_seek(seconds);
	m_position = seconds;
	m_positionTime = (double)QDateTime::currentMSecsSinceEpoch();
	emit positionChanged();
}

void Player::cycleMode()
{
	m_mode = playlist_cycle_mode();
	config_set_int("player", "playback_mode", m_mode);
	config_save();
	emit modeChanged();
}

void Player::toggleFavourite()
{
	if (m_path.isEmpty())
		return;
	const QByteArray p = m_path.toUtf8();
	m_favourite = library_fav_toggle(p.constData(), m_title.toUtf8().constData(), m_artist.toUtf8().constData());
	emit favouriteChanged();
}

void Player::playFrom(LibraryModel *model, int row)
{
	if (!model)
		return;
	library_index_t *ix = model->cloneIndex();
	if (!ix)
		return;
	if (device_state_play_index(ix, row)) {
		refreshTrack();
		poll();
	}
}

int Player::rowForName(LibraryModel *model, const QString &name) const
{
	if (!model || name.isEmpty())
		return -1;
	library_index_t *ix = model->cloneIndex();
	if (!ix)
		return -1;
	const int row = library_index_find_name(ix, name.toUtf8().constData());
	library_index_close(ix);
	return row;
}

void Player::holdScreenForView(bool hold)
{
	power_hold_screen_for_view(hold);
}

bool Player::receiverActive() const
{
	return btreceiver_is_active();
}

void Player::setLayout(int layout)
{
	if (layout < 0 || layout > 2 || layout == m_layout)
		return;
	m_layout = layout;
	config_set_int("screen", "player_layout_alt", layout);
	config_save();
	emit layoutChanged();
}

void Player::setCoverAccent(bool on)
{
	if (on == m_coverAccent)
		return;
	m_coverAccent = on;
	config_set_bool("screen", "cover_accent", on);
	config_save();
	emit layoutChanged();
}

bool Player::trackArtist() const
{
	return metadata_track_artist();
}

// Only the artist line again: nothing else on the page has changed, and a
// whole refresh would ask for the cover and the lyrics all over again.
void Player::setTrackArtist(bool on)
{
	if (on == metadata_track_artist())
		return;
	metadata_set_track_artist(on);
	device_state_t st;
	device_state_get(&st);
	if (st.current_file[0]) {
		m_artist = QString::fromUtf8(metadata_shown_artist(&st.metadata));
		emit trackChanged();
	}
	emit trackArtistChanged();
}

void Player::setWaveActive(bool on)
{
	if (on == m_waveActive)
		return;
	m_waveActive = on;
	updateWave();
}

// Asked on every poll while the page shows the shape: the worker hands the
// columns out as it finishes them, and the ones already shown are scaled
// again whenever a louder one arrives.
void Player::updateWave()
{
	if (!m_waveActive || m_path.isEmpty()) {
		if (m_waveReady != 0 || !m_wavePath.isEmpty()) {
			m_waveReady = 0;
			m_wavePath.clear();
			emit waveChanged();
		}
		return;
	}
	uint8_t bars[WAVEFORM_BARS];
	const int ready = waveform_get(m_path.toUtf8().constData(), bars);
	QList<int> wave;
	wave.reserve(WAVEFORM_BARS);
	for (int i = 0; i < WAVEFORM_BARS; i++)
		wave.append(i < ready ? bars[i] : 0);
	if (ready == m_waveReady && wave == m_wave && m_wavePath == m_path)
		return;
	m_wave = wave;
	m_waveReady = ready;
	m_wavePath = m_path;
	emit waveChanged();
}

bool Player::sleepEnabled() const
{
	return sleeptimer_enabled(SLEEPTIMER_MUSIC);
}

void Player::setSleepEnabled(bool on)
{
	if (on == sleeptimer_enabled(SLEEPTIMER_MUSIC))
		return;
	sleeptimer_set_enabled(SLEEPTIMER_MUSIC, on);
	// Counts from now if music is playing: the timer is told what plays at
	// every change of state, and this is one.
	applyStatus(m_status);
	emit sleepChanged();
	updateSleep();
}

int Player::sleepMinutes() const
{
	return sleeptimer_minutes(SLEEPTIMER_MUSIC);
}

void Player::setSleepMinutes(int minutes)
{
	if (minutes == sleeptimer_minutes(SLEEPTIMER_MUSIC))
		return;
	sleeptimer_set_minutes(SLEEPTIMER_MUSIC, minutes);
	applyStatus(m_status);
	emit sleepChanged();
	updateSleep();
}

bool Player::sleepRunning() const
{
	return m_sleepRunning;
}

int Player::sleepRemaining() const
{
	return m_sleepRemaining;
}

// Asked on every poll: the same timer is also set from the library's
// Playback settings and the control centre, straight through sleeptimer.h.
void Player::updateSleep()
{
	const bool running = sleeptimer_running(SLEEPTIMER_MUSIC);
	const int left = running ? sleeptimer_remaining(SLEEPTIMER_MUSIC) : 0;
	const bool enabled = sleeptimer_enabled(SLEEPTIMER_MUSIC);
	const int minutes = sleeptimer_minutes(SLEEPTIMER_MUSIC);
	if (running == m_sleepRunning && left == m_sleepRemaining && enabled == m_sleepEnabledSeen &&
	    minutes == m_sleepMinutesSeen)
		return;
	m_sleepRunning = running;
	m_sleepRemaining = left;
	m_sleepEnabledSeen = enabled;
	m_sleepMinutesSeen = minutes;
	emit sleepChanged();
}

void Player::playFile(const QString &path)
{
	device_state_play_file(path.toUtf8().constData());
	refreshTrack();
	poll();
}

void Player::key(int key)
{
	if (usbdac_is_active())
		return;
	switch (key) {
	case UI_KEY_PLAY_PAUSE:
		if (!btreceiver_key(BTRECEIVER_PLAY_PAUSE))
			playPause();
		break;
	case UI_KEY_NEXT:
		if (!btreceiver_key(BTRECEIVER_NEXT))
			next();
		break;
	case UI_KEY_PREV:
		if (!btreceiver_key(BTRECEIVER_PREV))
			previous();
		break;
	}
}

void Player::outputUnplugged(const QString &what)
{
	if (audio_get_status() != AUDIO_STATUS_PLAYING)
		return;
	qInfo("player: %s unplugged; pausing", qPrintable(what.isEmpty() ? QStringLiteral("the output") : what));
	audio_pause();
	applyStatus(AUDIO_STATUS_PAUSED);
}

// The queue is saved next to the track, so a library list or a shuffled order
// comes back as the queue that was left, re-run against what the library holds
// now when it was a library list.
bool Player::restoreSaved()
{
	char saved[512];
	double pos = 0;
	if (!library_playback_state_load(saved, sizeof(saved), &pos) || access(saved, R_OK) != 0)
		return false;

	library_index_spec_t spec;
	int specPos = 0;
	const bool hadQuery = library_queue_load_query(&spec, &specPos);
	if (hadQuery) {
		library_index_t *ix = library_index_open(spec.kind, spec.filter, spec.value, spec.order, spec.desc);
		if (library_index_count(ix) > 0) {
			char **extra = nullptr;
			int *extraSlots = nullptr;
			const int n = library_queue_load_extra(&extra, &extraSlots);
			device_state_restore_index(ix, specPos, (const char *const *)extra, extraSlots, n, saved, pos);
			library_queue_free(extra, n);
			free(extraSlots);
			refreshTrack();
			poll();
			return true;
		}
		library_index_close(ix);
	}

	char **queue = nullptr;
	int queueIndex = 0;
	bool custom = false;
	const int count = hadQuery ? 0 : library_queue_load(&queue, &queueIndex, &custom);
	if (count > 0) {
		device_state_restore_list((const char *const *)queue, count, queueIndex, custom, saved, pos);
		library_queue_free(queue, count);
	} else {
		device_state_restore_file(saved, pos);
	}
	refreshTrack();
	poll();
	return true;
}
