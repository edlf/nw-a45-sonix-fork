#include "sound.h"

#include "app.h"
#include "registry.h"
#include "status.h"
#include "translator.h"

#include <QQmlEngine>

#include <cstdio>

extern "C" {
#include "src/system/audio/alsa-controls.h"
#include "src/system/audio/audio.h"
#include "src/system/audio/daceq.h"
#include "src/system/audio/eq.h"
#include "src/system/audio/replaygain.h"
#include "src/system/core/config.h"
#include "src/system/playback/device_state.h"
}

namespace {

// One second per step, one to ten.
const int FADE_MIN_SECONDS = 1;
const int FADE_MAX_SECONDS = 10;

// What bit-perfect switched off, written down the moment it came on; `held`
// while the settings are switched off.
const char *const BP_SECTION = "bit_perfect_hold";

bool bpSaved(const char *key) { return config_get_int(BP_SECTION, key, 0) != 0; }
void bpNote(const char *key, long value) { config_set_int(BP_SECTION, key, value); }

int fadeSecondsSetting()
{
	int v = (int)config_get_int("audio", "fade_seconds", 3);
	return v < FADE_MIN_SECONDS ? FADE_MIN_SECONDS : v > FADE_MAX_SECONDS ? FADE_MAX_SECONDS : v;
}

void fadeApply() { audio_set_fade(config_get_bool("audio", "fade", false), fadeSecondsSetting()); }

// Whatever ReplayGain becomes, the track already loaded is measured against
// it again: otherwise switching it on does nothing until the next song.
void replayGainToLoadedTrack()
{
	device_state_t state;
	device_state_get(&state);
	replaygain_load(&state.metadata);
}

const volume_output_t LIMIT_OUTPUTS[2] = { VOLUME_OUTPUT_PHONES, VOLUME_OUTPUT_USB };

} // namespace

SONIX_QML_REGISTER(sound, [] { qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Sound", Sound::instance()); })

Sound *Sound::instance()
{
	static Sound *s = new Sound;
	return s;
}

void Sound::applyAtBoot()
{
	const bool bitPerfect = config_get_int("audio", "bit_perfect", 0) != 0;
	audio_set_bit_perfect(bitPerfect);
	fadeApply();
	// The volume table as it was left: the louder one chosen is the loudness
	// listened at, so the volume is not lowered. With nothing chosen yet, the
	// A40's own table rather than the driver's first, quieter EU one.
	const int gain = alsa_gain_mode_find(config_get("audio", "gain_mode", "A40"));
	if (gain >= 0)
		alsa_set_gain_mode(gain, false);
	// The codec's equaliser as it was left (flat while bit-perfect holds).
	daceq_init();
	daceq_apply();
	// The hold made to match the switch where the two disagree: a run cut
	// short between switching and writing it down.
	instance()->hold(bitPerfect);
}

// ---------------------------------------------------------------------------
// Bit-perfect
// ---------------------------------------------------------------------------

bool Sound::bitPerfect() const { return audio_get_bit_perfect(); }

void Sound::setBitPerfect(bool on)
{
	config_set_int("audio", "bit_perfect", on ? 1 : 0);
	config_save();
	audio_set_bit_perfect(on);
	hold(on);
	daceq_apply(); // flat while bit-perfect holds
	emit changed();
}

// Holds the settings off (`on`) or puts them back, when they are not already
// that way.
void Sound::hold(bool on)
{
	if (on == bpSaved("held"))
		return;
	if (on) {
		// Written down before anything is switched off.
		bpNote("replaygain", (long)replaygain_mode());
		bpNote("eq", eq_get_enabled());
		bpNote("peq", peq_get_enabled());
		bpNote("soundfield", soundfield_get_enabled());
		bpNote("crossfeed", crossfeed_get_enabled());
		bpNote("balance", balance_get_enabled());
		bpNote("mono", mono_get_enabled());
		bpNote("fade", config_get_bool("audio", "fade", false));
		bpNote("held", 1);
		config_save();
	}

	replaygain_set_mode(on ? REPLAYGAIN_OFF : (replaygain_mode_t)config_get_int(BP_SECTION, "replaygain", REPLAYGAIN_OFF));
	replayGainToLoadedTrack();
	eq_set_enabled(!on && bpSaved("eq"));
	peq_set_enabled(!on && bpSaved("peq"));
	soundfield_set_enabled(!on && bpSaved("soundfield"));
	crossfeed_set_enabled(!on && bpSaved("crossfeed"));
	balance_set_enabled(!on && bpSaved("balance"));
	mono_set_enabled(!on && bpSaved("mono"));
	config_set_bool("audio", "fade", !on && bpSaved("fade"));
	fadeApply();

	bpNote("held", on ? 1 : 0);
	config_save();
	emit changed();
}

// ---------------------------------------------------------------------------
// ReplayGain, the equalisers' switches
// ---------------------------------------------------------------------------

int Sound::replayGain() const { return (int)replaygain_mode(); }

void Sound::setReplayGain(int mode)
{
	if (mode < REPLAYGAIN_OFF || mode > REPLAYGAIN_TRACK_WHEN_SHUFFLED)
		return;
	replaygain_set_mode((replaygain_mode_t)mode);
	if (mode != REPLAYGAIN_OFF) {
		config_set_int("audio", "replaygain_last", mode);
		config_save();
	}
	replayGainToLoadedTrack();
	emit changed();
}

void Sound::setReplayGainOn(bool on)
{
	replaygain_set_mode(on ? (replaygain_mode_t)config_get_int("audio", "replaygain_last", REPLAYGAIN_TRACK)
			       : REPLAYGAIN_OFF);
	replayGainToLoadedTrack();
	emit changed();
}

bool Sound::eqEnabled() const { return eq_get_enabled(); }
void Sound::setEqEnabled(bool on)
{
	eq_set_enabled(on);
	emit changed();
}

bool Sound::peqEnabled() const { return peq_get_enabled(); }
void Sound::setPeqEnabled(bool on)
{
	peq_set_enabled(on);
	emit changed();
}

// ---------------------------------------------------------------------------
// Effects
// ---------------------------------------------------------------------------

bool Sound::soundfield() const { return soundfield_get_enabled(); }
void Sound::setSoundfield(bool on)
{
	soundfield_set_enabled(on);
	emit changed();
}
int Sound::soundfieldWidth() const { return soundfield_get_width(); }
void Sound::setSoundfieldWidth(int hundredths)
{
	if (hundredths == soundfield_get_width())
		return;
	soundfield_set_width(hundredths);
	emit changed();
}

bool Sound::crossfeed() const { return crossfeed_get_enabled(); }
void Sound::setCrossfeed(bool on)
{
	crossfeed_set_enabled(on);
	emit changed();
}
int Sound::crossfeedLevel() const { return crossfeed_get_level(); }
void Sound::setCrossfeedLevel(int v)
{
	if (v == crossfeed_get_level())
		return;
	crossfeed_set_level(v);
	emit changed();
}
int Sound::crossfeedCutoff() const { return crossfeed_get_cutoff(); }
void Sound::setCrossfeedCutoff(int v)
{
	if (v == crossfeed_get_cutoff())
		return;
	crossfeed_set_cutoff(v);
	emit changed();
}
int Sound::crossfeedDelay() const { return crossfeed_get_delay(); }
void Sound::setCrossfeedDelay(int v)
{
	if (v == crossfeed_get_delay())
		return;
	crossfeed_set_delay(v);
	emit changed();
}
void Sound::crossfeedDefaults()
{
	crossfeed_set_level(CROSSFEED_LEVEL_DEFAULT);
	crossfeed_set_cutoff(CROSSFEED_CUTOFF_DEFAULT);
	crossfeed_set_delay(CROSSFEED_DELAY_DEFAULT);
	emit changed();
}

bool Sound::balance() const { return balance_get_enabled(); }
void Sound::setBalance(bool on)
{
	balance_set_enabled(on);
	emit changed();
}
int Sound::balanceValue() const { return balance_get_value(); }
void Sound::setBalanceValue(int tenths)
{
	if (tenths == balance_get_value())
		return;
	balance_set_value(tenths);
	emit changed();
}
bool Sound::mono() const { return mono_get_enabled(); }
void Sound::setMono(bool on)
{
	mono_set_enabled(on);
	emit changed();
}

// ---------------------------------------------------------------------------
// Fade
// ---------------------------------------------------------------------------

bool Sound::fade() const { return config_get_bool("audio", "fade", false); }
void Sound::setFade(bool on)
{
	config_set_bool("audio", "fade", on);
	config_save();
	fadeApply();
	emit changed();
}
int Sound::fadeSeconds() const { return fadeSecondsSetting(); }
void Sound::setFadeSeconds(int seconds)
{
	seconds = seconds < FADE_MIN_SECONDS ? FADE_MIN_SECONDS : seconds > FADE_MAX_SECONDS ? FADE_MAX_SECONDS : seconds;
	if (seconds == fadeSecondsSetting())
		return;
	config_set_int("audio", "fade_seconds", seconds);
	config_save();
	fadeApply();
	emit changed();
}

// ---------------------------------------------------------------------------
// Volume limit
// ---------------------------------------------------------------------------

// The level may just have come down under a new ceiling or a quieter table,
// and the number in the status bar is the one place that says what it is.
void Sound::volumeMoved()
{
	const int now = get_volume_percent();
	if (now != Status::instance()->volume())
		Status::instance()->volumeFromBackend(now);
}

bool Sound::volumeLimit() const { return volume_limit_enabled(); }
void Sound::setVolumeLimit(bool on)
{
	volume_limit_set_enabled(on);
	config_save();
	volumeMoved();
	emit changed();
}
int Sound::limitPhones() const { return volume_limit(VOLUME_OUTPUT_PHONES); }
int Sound::limitUsb() const { return volume_limit(VOLUME_OUTPUT_USB); }
int Sound::limitMin() const { return VOLUME_LIMIT_MIN; }

void Sound::setLimit(int output, int percent)
{
	if (output < 0 || output > 1 || volume_limit(LIMIT_OUTPUTS[output]) == percent)
		return;
	volume_limit_set(LIMIT_OUTPUTS[output], percent);
	volumeMoved();
	emit changed();
}

void Sound::saveLimits() { config_save(); }

// ---------------------------------------------------------------------------
// The codec: gain mode, DAC EQ
// ---------------------------------------------------------------------------

QStringList Sound::gainModes() const
{
	QStringList names;
	// One table is no choice: the row shows only with two or more.
	const int count = alsa_gain_mode_count();
	for (int i = 0; count > 1 && i < count; i++)
		names << QString::fromUtf8(alsa_gain_mode_name(i));
	return names;
}

int Sound::gainMode() const { return alsa_gain_mode(); }

void Sound::setGainMode(int index)
{
	if (alsa_set_gain_mode(index, true)) {
		config_set("audio", "gain_mode", alsa_gain_mode_name(index));
		config_save();
		// The volume may just have come down: the status bar says so now.
		volumeMoved();
	}
	emit changed();
}

bool Sound::dacEqAvailable() const { return daceq_available(); }
bool Sound::dacEq() const { return daceq_get_enabled(); }
void Sound::setDacEq(bool on)
{
	daceq_set_enabled(on);
	emit changed();
}

QVariantList Sound::dacEqBands() const
{
	QVariantList bands;
	for (int i = 0; i < DACEQ_BANDS; i++) {
		const int hz = daceq_band_freq[i];
		char name[16];
		if (hz >= 1000) {
			if (hz % 1000)
				snprintf(name, sizeof(name), "%d.%d kHz", hz / 1000, hz % 1000 / 100);
			else
				snprintf(name, sizeof(name), "%d kHz", hz / 1000);
		} else {
			snprintf(name, sizeof(name), "%d Hz", hz);
		}
		bands << QVariantMap{ { "name", QString::fromUtf8(name) }, { "db", daceq_get_band(i) } };
	}
	return bands;
}

int Sound::dacEqMin() const { return DACEQ_GAIN_MIN_DB; }
int Sound::dacEqMax() const { return DACEQ_GAIN_MAX_DB; }
int Sound::dacEqPulled() const { return -daceq_headroom_tenths(); }

void Sound::setDacEqBand(int band, int db)
{
	if (band < 0 || band >= DACEQ_BANDS)
		return;
	if (db != daceq_get_band(band))
		daceq_set_band(band, db);
	emit changed();
}

void Sound::resetDacEq()
{
	daceq_reset();
	emit changed();
}

void Sound::toast(const QString &key) { App::instance()->showToast(Translator::instance()->t(key)); }
