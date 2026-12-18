#include "trackactions.h"

#include "library.h"
#include "registry.h"
#include "translator.h"

#include <QFileInfo>
#include <QRegularExpression>

#include <array>
#include <QQmlEngine>
#include <QThread>
#include <QVariantMap>

#include <cerrno>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

extern "C" {
#include "src/system/audio/audio.h"
#include "src/system/audio/replaygain.h"
#include "src/system/decode/decode.h"
#include "src/system/device/system.h"
#include "src/system/library/library.h"
#include "src/system/library/metadata.h"
#include "src/system/library/playlists.h"
#include "src/system/playback/device_state.h"
#include "src/system/playback/playlist.h"
}

SONIX_QML_REGISTER(tracks, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Tracks", TrackActions::instance());
})

TrackActions *TrackActions::instance()
{
	static TrackActions *t = new TrackActions;
	return t;
}

bool TrackActions::isFavourite(const QString &path) const
{
	return !path.isEmpty() && library_fav_contains(path.toUtf8().constData());
}

bool TrackActions::toggleFavourite(const QString &path, const QString &name, const QString &artist)
{
	if (path.isEmpty())
		return false;
	const bool now = library_fav_toggle(path.toUtf8().constData(), name.toUtf8().constData(),
					    artist.toUtf8().constData());
	emit Library::instance()->changed();
	return now;
}

// Every track costs a read of its tags, which for a few albums at once is
// seconds of card access: a thread of its own, in chunks of one transaction.
void TrackActions::addFavourites(const QStringList &paths)
{
	if (paths.isEmpty() || m_busy) {
		Library::instance()->toast(QStringLiteral("favourites_cannot_add_the_tracks"));
		return;
	}
	m_busy = true;
	emit busyChanged();
	Library::instance()->toast(QStringLiteral("favourites_adding_tracks"));
	QThread *t = QThread::create([paths] {
		int starred = 0;
		const int CHUNK = 64;
		for (int first = 0; first < paths.size(); first += CHUNK) {
			const int n = std::min(CHUNK, (int)paths.size() - first);
			QList<QByteArray> p;
			std::vector<std::array<char, 256>> titles(n), artists(n);
			std::vector<library_fav_row_t> rows(n);
			for (int i = 0; i < n; i++)
				p << paths[first + i].toUtf8();
			for (int i = 0; i < n; i++) {
				playlists_track_names(p[i].constData(), titles[i].data(), 256, artists[i].data(), 256);
				rows[i] = { p[i].constData(), titles[i].data(), artists[i].data() };
			}
			starred += library_fav_add_many(rows.data(), n);
		}
		const int wanted = (int)paths.size();
		QMetaObject::invokeMethod(
			TrackActions::instance(),
			[starred, wanted] {
				TrackActions *t = TrackActions::instance();
				t->m_busy = false;
				emit t->busyChanged();
				Library *l = Library::instance();
				if (starred >= wanted)
					l->toast(QStringLiteral("favourites_tracks_added"));
				else if (starred > 0)
					l->toast(QStringLiteral("favourites_some_tracks_not_added"));
				else
					l->toast(QStringLiteral("favourites_cannot_add_the_tracks"));
				emit l->changed();
			},
			Qt::QueuedConnection);
	});
	connect(t, &QThread::finished, t, &QObject::deleteLater);
	t->start(QThread::LowPriority);
}

int TrackActions::enqueue(const QStringList &paths)
{
	int queued = 0;
	for (const QString &p : paths)
		queued += playlist_enqueue(p.toUtf8().constData()) ? 1 : 0;
	if (queued > 0)
		device_state_queue_changed();
	return queued;
}

QString TrackActions::albumOf(const QString &path) const
{
	char album[300] = "";
	if (path.isEmpty() || !library_track_album_value(path.toUtf8().constData(), album, sizeof(album)))
		return QString();
	return QString::fromUtf8(album);
}

QString TrackActions::titleOf(const QString &path) const
{
	char title[256] = "";
	if (library_track_title(path.toUtf8().constData(), title, sizeof(title)) && title[0])
		return QString::fromUtf8(title);
	song_metadata_t tags;
	metadata_read(path.toUtf8().constData(), &tags);
	if (tags.title[0])
		return QString::fromUtf8(tags.title);
	return QFileInfo(path).completeBaseName();
}

QString TrackActions::playingPath() const
{
	device_state_t st;
	device_state_get(&st);
	return QString::fromUtf8(st.current_file);
}

// The path as it is on the card: the mount point in front of it says nothing.
static QString cardPath(const QString &file)
{
	static const char *const ROOTS[] = { "/mnt/sd_0", "/data/mnt/sd_0", "/usr/data/mnt/sd_0" };
	QStringList roots;
	if (const char *m = storage_sd_root())
		roots << QString::fromUtf8(m);
	for (const char *r : ROOTS)
		roots << QString::fromUtf8(r);
	for (const QString &r : roots)
		if (!r.isEmpty() && file.startsWith(r + QLatin1Char('/')))
			return file.mid(r.size() + 1);
	return file;
}

static QString kbpsOf(const char *file, double seconds)
{
	struct stat st;
	if (seconds > 0.5 && stat(file, &st) == 0 && st.st_size > 0)
		return QString::number((int)((double)st.st_size * 8.0 / seconds / 1000.0 + 0.5));
	return QString();
}

QVariantList TrackActions::details(const QString &path) const
{
	QVariantList out;
	auto add = [&out](const char *name, const QString &value) {
		if (!value.isEmpty()) // an empty field is noise, not information
			out << QVariantMap{ { QStringLiteral("name"), QString::fromLatin1(name) },
					    { QStringLiteral("value"), value } };
	};
	Translator *tr = Translator::instance();

	song_metadata_t tags;
	QByteArray file;
	int bits = 0, channels = 0, kbps = 0;
	double rate = 0, seconds = 0;
	QString codec;
	bool lossy = false;
	const bool playing = path.isEmpty();

	if (!playing) {
		// A library track: tags from the file, format from the decoder's
		// header, opened and closed without decoding.
		file = path.toUtf8();
		metadata_read(file.constData(), &tags);
		const decode_format_t format = decode_detect_format(file.constData());
		if (decoder_t *dec = format != DECODE_FORMAT_UNKNOWN ? decoder_open_info(file.constData(), format) : nullptr) {
			bits = decoder_source_bits(dec);
			channels = decoder_channels(dec);
			rate = decoder_sample_rate(dec);
			codec = QString::fromUtf8(decoder_codec_name(dec));
			kbps = decoder_bitrate_kbps(dec);
			lossy = decoder_is_lossy(dec);
			const uint64_t frames = decoder_total_pcm_frames(dec);
			if (rate > 0 && frames > 0)
				seconds = (double)frames / rate;
			decoder_close(dec);
		}
	} else {
		device_state_t st;
		device_state_get(&st);
		if (!st.current_file[0]) {
			add("trackmenu_state", tr->t(QStringLiteral("trackmenu_nothing_is_playing")));
			return out;
		}
		file = st.current_file;
		tags = st.metadata;
		char c[16] = "";
		audio_get_stream_codec(c, sizeof(c));
		codec = QString::fromUtf8(c);
		lossy = audio_stream_is_lossy();
		kbps = audio_get_stream_bitrate_kbps();
		bits = audio_get_stream_bits();
		rate = st.stream_sample_rate;
		channels = st.stream_channels;
		seconds = st.progress_total_secs;
	}
	// A lossy file that declares no bitrate: the real average.
	if (lossy && kbps <= 0)
		kbps = kbpsOf(file.constData(), seconds).toInt();

	const QString name = QString::fromUtf8(file);
	add("trackmenu_title", tags.title[0] ? QString::fromUtf8(tags.title) : QFileInfo(name).fileName());
	add("trackmenu_artist", QString::fromUtf8(tags.artist));
	add("trackmenu_album_artist", QString::fromUtf8(tags.album_artist));
	add("trackmenu_album", QString::fromUtf8(tags.album));
	add("genre", QString::fromUtf8(tags.genre));
	if (tags.year > 0)
		add("trackmenu_year", QString::number(tags.year));
	if (tags.track_number > 0)
		add("track", QString::number(tags.track_number));
	if (tags.disc_number > 0)
		add("trackmenu_disc_number", QString::number(tags.disc_number));
	if (seconds > 0) {
		const long s = (long)seconds;
		add("trackmenu_duration", s >= 3600 ? QStringLiteral("%1:%2:%3")
							      .arg(s / 3600)
							      .arg((s % 3600) / 60, 2, 10, QLatin1Char('0'))
							      .arg(s % 60, 2, 10, QLatin1Char('0'))
						    : QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0')));
	}
	// A lossy file is described by its bitrate: its bits and kHz belong to
	// the PCM leaving the decoder, identical for 96 and 320 kbps.
	if (lossy) {
		QString f = kbps > 0 ? QStringLiteral("%1 kbps").arg(kbps) : QString();
		if (!codec.isEmpty())
			f = f.isEmpty() ? codec : f + QLatin1Char(' ') + codec;
		add("trackmenu_format", f);
	} else if (rate > 0) {
		// The translation is a printf format, as it was for the LVGL page.
		const QByteArray fmt = tr->t(QStringLiteral("trackmenu_bit_khz_channels")).toUtf8();
		const QString f = QString::asprintf(fmt.constData(), bits > 0 ? bits : 16, rate / 1000.0, channels);
		add("trackmenu_format", f);
	}
	// How dense a lossless file is: size over duration.
	if (!lossy)
		add("trackmenu_bitrate", kbpsOf(file.constData(), seconds).isEmpty()
						  ? QString()
						  : kbpsOf(file.constData(), seconds) + QStringLiteral(" kbps"));

	auto gain = [&](const char *key, float db, float peak) {
		QString v;
		if (peak > 0) {
			const QByteArray fmt = tr->t(QStringLiteral("trackmenu_rg_gain_peak")).toUtf8();
			v = QString::asprintf(fmt.constData(), (double)db, (double)peak);
		} else {
			v = QString::asprintf("%+.2f dB", (double)db);
		}
		add(key, v);
	};
	if (tags.has_track_gain)
		gain("trackmenu_rg_track", tags.track_gain_db, tags.track_peak);
	if (tags.has_album_gain)
		gain("trackmenu_rg_album", tags.album_gain_db, tags.album_peak);
	// The figure applied can differ from both: the one the mode picks,
	// lowered when the peak would clip, capped at +12 dB.
	if (playing && (tags.has_track_gain || tags.has_album_gain)) {
		if (replaygain_mode() == REPLAYGAIN_OFF)
			add("trackmenu_rg_applied", tr->t(QStringLiteral("trackmenu_rg_off")));
		else
			add("trackmenu_rg_applied", QString::asprintf("%+.2f dB", replaygain_current_db()));
	}

	struct stat st;
	if (stat(file.constData(), &st) == 0)
		add("trackmenu_size", QString::asprintf("%.1f MB", st.st_size / (1024.0 * 1024.0)));
	add("trackmenu_file", cardPath(name));
	return out;
}

int TrackActions::deleteFiles(const QStringList &paths)
{
	QList<QByteArray> gone;
	for (const QString &p : paths) {
		// A track of a cue sheet is a stretch of a file that holds the others
		// too: there is nothing of its own to delete.
		if (p.contains(QLatin1String("?track=")))
			continue;
		const QByteArray b = p.toUtf8();
		if (unlink(b.constData()) == 0 || errno == ENOENT)
			gone << b;
		else
			qWarning("tracks: cannot delete %s: %s", b.constData(), strerror(errno));
	}
	if (!gone.isEmpty()) {
		std::vector<const char *> ptrs;
		for (const QByteArray &b : gone)
			ptrs.push_back(b.constData());
		library_forget_deleted(ptrs.data(), (int)ptrs.size());
		emit Library::instance()->changed();
	}
	return (int)gone.size();
}

QStringList TrackActions::playlistsHolding(const QString &path) const
{
	struct Ctx {
		QByteArray path;
		QStringList names;
	} ctx{ path.toUtf8(), {} };
	playlists_for_each(
		[](const char *name, void *user) -> bool {
			auto *c = static_cast<Ctx *>(user);
			if (playlists_has_track(name, c->path.constData()))
				c->names << QString::fromUtf8(name);
			return c->names.size() < 6;
		},
		&ctx);
	return ctx.names;
}

void TrackActions::playPaths(const QStringList &paths, int start)
{
	QList<QByteArray> bytes;
	for (const QString &p : paths)
		bytes << p.toUtf8();
	std::vector<const char *> ptrs;
	for (const QByteArray &b : bytes)
		ptrs.push_back(b.constData());
	if (!ptrs.empty())
		device_state_play_list(ptrs.data(), (int)ptrs.size(), std::max(0, std::min(start, (int)ptrs.size() - 1)));
}
