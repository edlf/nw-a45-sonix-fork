#include "player.h"

#include "app.h"
#include "artprovider.h"
#include "librarymodel.h"

#include <QFileInfo>
#include <QRandomGenerator>
#include <QUrl>

#include <sys/stat.h>

extern "C" {
#include "src/system/audio/audio.h"
#include "src/system/audio/usbdac.h"
#include "src/system/bluetooth/btreceiver.h"
#include "src/system/core/config.h"
#include "src/system/core/ui.h"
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
		if (expired && audio_get_status() == AUDIO_STATUS_PLAYING) {
			audio_pause();
			applyStatus(AUDIO_STATUS_PAUSED);
		}
	});
	connect(App::instance(), &App::renderingChanged, this, [this] {
		m_sleepTimer.setInterval(App::instance()->rendering() ? 1000 : 5000);
		poll();
	});
}

void Player::start()
{
	m_mode = playlist_get_mode();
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
	emit positionChanged();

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
	m_queueIndex = playlist_current_index();
	m_queueCount = playlist_count();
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
	if (f != m_format) {
		m_format = f;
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
