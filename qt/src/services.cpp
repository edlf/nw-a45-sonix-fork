// The work that runs whether or not a page is open: the output routing watch,
// the library check at boot, and the settings applied at startup. In the LVGL
// player these lived inside the pages that show them.

#include "services.h"

#include "app.h"
#include "player.h"

#include <QTimer>

#include <cstdio>
#include <cstring>

extern "C" {
#include "src/system/audio/alsa-controls.h"
#include "src/system/audio/audio.h"
#include "src/system/audio/daceq.h"
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/core/config.h"
#include "src/system/device/power.h"
#include "src/system/device/system.h"
#include "src/system/library/library.h"
}

namespace {

const int ROUTING_WATCH_MS = 1000;
const int ROUTING_WATCH_IDLE_MS = 5000;
const int BOOT_CHECK_DELAY_MS = 5000;

// A track that is playing or paused, started again on whatever output is in
// force now, at the same place.
void restartPlaybackIfRunning()
{
	char file[512];
	audio_get_current_file(file, sizeof(file));
	if (!file[0])
		return;
	const audio_status_t status = audio_get_status();
	if (status == AUDIO_STATUS_STOPPED)
		return;
	double position = 0, total = 0;
	audio_get_progress(&position, &total);
	audio_play(file);
	audio_seek(position);
	if (status == AUDIO_STATUS_PAUSED)
		audio_pause();
}

// Where the sound goes (jack, USB, Bluetooth) can change under the player:
// headphones connect or drop, a DAC is plugged in. The volume follows the
// output, and a track already playing is reopened on the new one.
void routingWatch(QTimer *timer)
{
	const bool matters = power_screen_is_on() || audio_get_status() == AUDIO_STATUS_PLAYING;
	timer->setInterval(matters ? ROUTING_WATCH_MS : ROUTING_WATCH_IDLE_MS);

	char now[160];
	audio_get_output_device(now, sizeof(now));
	const bool nowBt = strncmp(now, "bluealsa", 8) == 0;
	volume_output_t out = nowBt ? VOLUME_OUTPUT_BLUETOOTH
				    : strncmp(now, "plughw:", 7) == 0 ? VOLUME_OUTPUT_USB : VOLUME_OUTPUT_PHONES;
	volume_profile_set_output(out);

	static char known[160];
	static unsigned knownGeneration;
	if (!known[0]) {
		snprintf(known, sizeof(known), "%s", now);
		knownGeneration = bluetooth_output_generation();
		return;
	}

	// The same headphones behind a bluealsa that was restarted: same name,
	// dead PCM.
	const unsigned generation = bluetooth_output_generation();
	if (generation != knownGeneration) {
		knownGeneration = generation;
		if (nowBt && strcmp(known, now) == 0) {
			printf("routing: '%s' is a new bluealsa's now; reloading the track\n", now);
			restartPlaybackIfRunning();
			return;
		}
	}
	if (strcmp(known, now) == 0)
		return;

	const bool wasBt = strncmp(known, "bluealsa", 8) == 0;
	snprintf(known, sizeof(known), "%s", now);
	printf("routing: output moved to '%s'; reloading the track\n", now);
	// Leaving the headphones is a disconnection: nobody is listening any more.
	if (wasBt && !nowBt)
		Player::instance()->outputUnplugged(QStringLiteral("the Bluetooth headphones"));
	restartPlaybackIfRunning();
}

void applyPowerSettings()
{
	static const int AUTO_OFF_MINUTES[] = { 15, 30, 60, 120, 180, 360 };
	static const int STANDBY_SECONDS[] = { 60, 180, 300, 600 };

	if (!config_get("power", "charge_limit", nullptr)) {
		const int saved = power_saved_charge_limit();
		if (saved > 0) {
			config_set_int("power", "charge_limit", saved);
			config_save();
		}
	}
	int charge = (int)config_get_int("power", "charge_limit", 100);
	charge = charge < 80 ? 80 : charge > 100 ? 100 : charge;
	power_set_charge_limit(80 + (charge - 80) / 5 * 5);

	int minutes = (int)config_get_int("power", "auto_off_minutes", 360);
	bool known = false;
	for (int m : AUTO_OFF_MINUTES)
		known = known || m == minutes;
	power_set_auto_off(config_get_bool("power", "auto_off", true), (uint32_t)(known ? minutes : 360));

	power_set_wifi_keep_on(config_get_bool("wireless", "keep_on", false));
	power_set_standby_enabled(config_get_bool("power", "standby_mem", true));
	const int seconds = (int)config_get_int("power", "standby_mem_seconds", 60);
	int standby = STANDBY_SECONDS[3];
	for (int s : STANDBY_SECONDS) {
		if (seconds <= s) {
			standby = s;
			break;
		}
	}
	power_set_standby_after((uint32_t)standby);
	input_set_key_lock(config_get_bool("power", "lock_keys_screen_off", false));
}

} // namespace

void services_apply_audio()
{
	audio_set_bit_perfect(config_get_int("audio", "bit_perfect", 0) != 0);
	int fade = (int)config_get_int("audio", "fade_seconds", 3);
	fade = fade < 1 ? 1 : fade > 10 ? 10 : fade;
	audio_set_fade(config_get_bool("audio", "fade", false), fade);
	const int gain = alsa_gain_mode_find(config_get("audio", "gain_mode", "A40"));
	if (gain >= 0)
		alsa_set_gain_mode(gain, false);
	daceq_init();
	daceq_apply();

	int step = (int)config_get_int("other", "volume_step", VOLUME_STEP_MIN);
	step = step < VOLUME_STEP_MIN ? VOLUME_STEP_MIN : step > VOLUME_STEP_MAX ? VOLUME_STEP_MAX : step;
	input_set_volume_step(step);
}

void services_apply_power()
{
	applyPowerSettings();
	services_apply_screen_off();
}

void services_apply_screen_off()
{
	const int seconds = (int)config_get_int("power", "screen_off_seconds", 30);
	power_set_screen_off_timeout((uint32_t)seconds * 1000);
	power_set_screen_off_enabled(seconds > 0);
}

void services_start(const QString &cardRoot)
{
	auto *routing = new QTimer(App::instance());
	routing->setInterval(ROUTING_WATCH_MS);
	QObject::connect(routing, &QTimer::timeout, routing, [routing] { routingWatch(routing); });
	routing->start();

	// A few seconds after the start: look for music added or removed while the
	// player was off, and turn change detection on for a library in use.
	const QByteArray root = cardRoot.toUtf8();
	QTimer::singleShot(BOOT_CHECK_DELAY_MS, App::instance(), [root] {
		if (!library_detect_changes_chosen() && library_is_open() && library_track_count() > 0)
			library_set_detect_changes(true);
		library_card_returned(root.constData());
	});
}
