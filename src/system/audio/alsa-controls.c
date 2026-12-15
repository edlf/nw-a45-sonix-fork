#include "alsa-controls.h"

#include "src/system/audio/audio.h"
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/core/config.h"
#include "src/system/audio/swvolume.h"
#include "src/system/audio/usbaudio.h"
#include "src/system/core/utils.h"

#include <alsa/asoundlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static long current_volume;
static int current_percent = 50;

// ---------------------------------------------------------------------------
// The audio board (Sony NW-A45, mainline kernel)
//
// One Sony CXD3778GF, clocked as I2S master, and a 3.5 mm socket. Its driver
// has a single volume control, "Headphone Playback Volume", 0..120: the index
// into Sony's own volume table (a firmware file on the device), 0 silent.
// ---------------------------------------------------------------------------

#define WALKMAN_VOLUME_CONTROL "Headphone Playback Volume"
#define WALKMAN_VOLUME_STEPS 120

// The player's 0..100 onto the codec's table, rounding to nearest: Sony's
// table is the whole volume law.
static long walkman_volume_step(int percent) {
	if (percent <= 0) {
		return 0;
	}
	if (percent > 100) {
		percent = 100;
	}
	return (percent * WALKMAN_VOLUME_STEPS + 50) / 100;
}

// The volume law a USB device with a volume control of its own is set to
// (usbaudio.c), in attenuation steps of 0.5 dB per index 0..100. It steps
// 0.5 dB per index from 100 down to 45, 1 dB down to 10, then 2 and 5: fine
// adjustment at the top of the scale and coarse at the bottom. Index 0 is an
// explicit mute, not a point on the scale.
static const int USB_VOLUME_LAW[101] = {
	255, 188, 178, 168, 158, 154, 150, 146, 142, 138, //
	136, 134, 132, 130, 128, 126, 124, 122, 120, 118, //
	116, 114, 112, 110, 108, 106, 104, 102, 100, 98,  //
	96,  94,  92,  90,  88,  86,  84,  82,  80,  78,   //
	76,  74,  72,  70,  68,  67,  66,  65,  64,  63,   //
	62,  61,  60,  59,  58,  57,  56,  55,  54,  53,   //
	52,  51,  50,  49,  48,  47,  46,  45,  44,  43,   //
	42,  41,  40,  39,  38,  37,  36,  35,  34,  33,   //
	32,  31,  30,  29,  28,  27,  26,  25,  24,  23,   //
	22,  21,  20,  19,  18,  17,  16,  15,  14,  13,   //
	12};

long alsa_volume_gain_db100(int percent) {
	if (percent <= 0) {
		return ALSA_VOLUME_MUTE_DB100;
	}
	if (percent > 100) {
		percent = 100;
	}
	// One step is 0.5 dB.
	return -(long)USB_VOLUME_LAW[percent] * 50;
}

// Every mixer control the card publishes, with its range and its value now.
void alsa_list_controls(char *out, size_t out_size) {
	snd_ctl_t *ctl;
	snd_ctl_elem_list_t *list;

	if (!out || out_size == 0) {
		return;
	}
	out[0] = '\0';

	if (snd_ctl_open(&ctl, "hw:0", 0) < 0) {
		snprintf(out, out_size, "  (no hw:0 card)\n");
		return;
	}

	snd_ctl_elem_list_alloca(&list);
	if (snd_ctl_elem_list(ctl, list) < 0) {
		snprintf(out, out_size, "  (list not readable)\n");
		snd_ctl_close(ctl);
		return;
	}

	unsigned int count = snd_ctl_elem_list_get_count(list);
	if (snd_ctl_elem_list_alloc_space(list, count) < 0 || snd_ctl_elem_list(ctl, list) < 0) {
		snprintf(out, out_size, "  (%u controls, space could not be allocated)\n", count);
		snd_ctl_elem_list_free_space(list);
		snd_ctl_close(ctl);
		return;
	}

	// Once, out here: alloca space is only given back when the function
	// returns, so inside the loop it would grow the stack by every control.
	snd_ctl_elem_id_t *id;
	snd_ctl_elem_info_t *info;
	snd_ctl_elem_value_t *value;
	snd_ctl_elem_id_alloca(&id);
	snd_ctl_elem_info_alloca(&info);
	snd_ctl_elem_value_alloca(&value);

	size_t at = 0;
	for (unsigned int i = 0; i < count; i++) {
		snd_ctl_elem_info_clear(info);
		snd_ctl_elem_value_clear(value);
		snd_ctl_elem_list_get_id(list, i, id);
		snd_ctl_elem_info_set_id(info, id);
		if (snd_ctl_elem_info(ctl, info) < 0) {
			continue;
		}
		snd_ctl_elem_value_set_id(value, id);

		const char *name = snd_ctl_elem_info_get_name(info);
		char line[160];
		if (snd_ctl_elem_info_get_type(info) == SND_CTL_ELEM_TYPE_INTEGER) {
			long now = snd_ctl_elem_read(ctl, value) < 0 ? -1 : snd_ctl_elem_value_get_integer(value, 0);
			snprintf(line, sizeof(line), "  %s = %ld (%ld..%ld)\n", name, now,
					 snd_ctl_elem_info_get_min(info), snd_ctl_elem_info_get_max(info));
		} else {
			snprintf(line, sizeof(line), "  %s\n", name);
		}

		size_t len = strlen(line);
		if (at + len + 1 >= out_size) {
			break;
		}
		memcpy(out + at, line, len);
		at += len;
		out[at] = '\0';
	}

	if (!at) {
		snprintf(out, out_size, "  (no controls)\n");
	}

	snd_ctl_elem_list_free_space(list);
	snd_ctl_close(ctl);
}

int alsa_set_control(const char *name, long value) {
	snd_ctl_t *ctl;
	snd_ctl_elem_id_t *id;
	snd_ctl_elem_value_t *elem;
	int err;

	err = snd_ctl_open(&ctl, "hw:0", 0);
	if (err < 0) {
		return err;
	}

	snd_ctl_elem_id_alloca(&id);
	snd_ctl_elem_value_alloca(&elem);

	snd_ctl_elem_id_set_interface(id, SND_CTL_ELEM_IFACE_MIXER);
	snd_ctl_elem_id_set_name(id, name);

	snd_ctl_elem_value_set_id(elem, id);
	snd_ctl_elem_value_set_integer(elem, 0, value);

	err = snd_ctl_elem_write(ctl, elem);

	snd_ctl_close(ctl);
	return err;
}

// The gain modes: the cxd3778gf driver's "Headphone Gain Mode" enum,
// one item per Sony volume table it was given (the first is the quietest, the
// one it starts with). Absent on a driver or firmware without them.
// ---------------------------------------------------------------------------

#define WALKMAN_GAIN_MODE_CONTROL "Headphone Gain Mode"

// Leaving an EU table for a non-EU one makes the same step much louder: the
// volume is brought down to this first. Every other change keeps it.
#define GAIN_MODE_SAFE_PERCENT 30

static int gain_mode_count = -1;
static char gain_mode_names[ALSA_GAIN_MODES_MAX][ALSA_GAIN_MODE_NAME_MAX];
static int gain_mode_current = -1;

static void gain_modes_load(void) {
	if (gain_mode_count >= 0) {
		return;
	}
	gain_mode_count = 0;

	snd_ctl_t *ctl;
	if (snd_ctl_open(&ctl, "hw:0", 0) < 0) {
		gain_mode_count = -1; // the card may not be up yet: ask again later
		return;
	}
	snd_ctl_elem_info_t *info;
	snd_ctl_elem_info_alloca(&info);
	snd_ctl_elem_info_set_interface(info, SND_CTL_ELEM_IFACE_MIXER);
	snd_ctl_elem_info_set_name(info, WALKMAN_GAIN_MODE_CONTROL);
	if (snd_ctl_elem_info(ctl, info) == 0 && snd_ctl_elem_info_get_type(info) == SND_CTL_ELEM_TYPE_ENUMERATED) {
		unsigned items = snd_ctl_elem_info_get_items(info);
		for (unsigned i = 0; i < items && i < ALSA_GAIN_MODES_MAX; i++) {
			snd_ctl_elem_info_set_item(info, i);
			if (snd_ctl_elem_info(ctl, info) < 0) {
				break;
			}
			snprintf(gain_mode_names[i], sizeof(gain_mode_names[i]), "%s", snd_ctl_elem_info_get_item_name(info));
			gain_mode_count = (int)i + 1;
		}

		snd_ctl_elem_value_t *elem;
		snd_ctl_elem_value_alloca(&elem);
		snd_ctl_elem_value_set_interface(elem, SND_CTL_ELEM_IFACE_MIXER);
		snd_ctl_elem_value_set_name(elem, WALKMAN_GAIN_MODE_CONTROL);
		if (snd_ctl_elem_read(ctl, elem) == 0) {
			gain_mode_current = (int)snd_ctl_elem_value_get_enumerated(elem, 0);
		}
	}
	snd_ctl_close(ctl);
	printf("gain modes: %d from the codec\n", gain_mode_count);
}

int alsa_gain_mode_count(void) {
	gain_modes_load();
	return gain_mode_count < 0 ? 0 : gain_mode_count;
}

const char *alsa_gain_mode_name(int index) {
	if (index < 0 || index >= alsa_gain_mode_count()) {
		return "";
	}
	return gain_mode_names[index];
}

int alsa_gain_mode_find(const char *name) {
	for (int i = 0; name && i < alsa_gain_mode_count(); i++) {
		if (strcmp(gain_mode_names[i], name) == 0) {
			return i;
		}
	}
	return -1;
}

// An EU table, by Sony's naming: "EU" as a word of the name ("A40 EU").
static bool gain_mode_is_eu(int index) {
	const char *name = alsa_gain_mode_name(index);
	for (const char *p = strstr(name, "EU"); p; p = strstr(p + 1, "EU")) {
		bool starts = p == name || p[-1] == ' ';
		bool ends = p[2] == '\0' || p[2] == ' ';
		if (starts && ends) {
			return true;
		}
	}
	return false;
}

int alsa_gain_mode(void) {
	gain_modes_load();
	return gain_mode_current < 0 ? 0 : gain_mode_current;
}

bool alsa_set_gain_mode(int index, bool lower_volume_first) {
	if (index < 0 || index >= alsa_gain_mode_count()) {
		return false;
	}
	if (index == alsa_gain_mode()) {
		return true;
	}
	// Down first, then the new table: never the other way round.
	if (lower_volume_first && gain_mode_is_eu(alsa_gain_mode()) && !gain_mode_is_eu(index) &&
		get_volume_percent() > GAIN_MODE_SAFE_PERCENT) {
		set_volume_percent(GAIN_MODE_SAFE_PERCENT);
	}

	snd_ctl_t *ctl;
	if (snd_ctl_open(&ctl, "hw:0", 0) < 0) {
		return false;
	}
	snd_ctl_elem_value_t *elem;
	snd_ctl_elem_value_alloca(&elem);
	snd_ctl_elem_value_set_interface(elem, SND_CTL_ELEM_IFACE_MIXER);
	snd_ctl_elem_value_set_name(elem, WALKMAN_GAIN_MODE_CONTROL);
	snd_ctl_elem_value_set_enumerated(elem, 0, (unsigned)index);
	int err = snd_ctl_elem_write(ctl, elem);
	snd_ctl_close(ctl);
	if (err < 0) {
		fprintf(stderr, "gain mode %d: %s\n", index, snd_strerror(err));
		return false;
	}
	gain_mode_current = index;
	printf("gain mode %d (%s)\n", index, gain_mode_names[index]);
	return true;
}

static void apply_volume_hw(int percent);

// The codec's step, from the index in force.
static void write_dac_attenuation(void) {
	current_volume = walkman_volume_step(current_percent);
	alsa_set_control(WALKMAN_VOLUME_CONTROL, current_volume);
}

// ---------------------------------------------------------------------------
// Two volumes, one knob
//
// 55 in a pair of earbuds and 50 on a desk amp are not the same choice, so a
// level belongs to a profile and the profile follows wherever the sound is
// going. All three levels are held here, beside the one the hardware is
// actually at; every change lands in whichever profile is current, and the
// swap is driven by the audio routing rather than by a config key.
//
// Three profiles, one per place the sound can come out of: the jack, a USB
// device (whose level goes to the device out there rather than to the codec,
// so it is not even the same attenuation) and Bluetooth.
static volume_output_t profile_out = VOLUME_OUTPUT_PHONES;
static int level[VOLUME_OUTPUT_COUNT] = {-1, -1, -1}; // -1 = never set, so the first reading adopts it
static bool profile_dirty;

// Where each level is written down. The first and the last are the historical
// key names, so a player updating from a build with only two profiles finds its
// jack level and its Bluetooth level exactly where it left them; USB simply
// starts without one.
static const struct {
	const char *section;
	const char *key;
} PROFILE_KEYS[VOLUME_OUTPUT_COUNT] = {
	[VOLUME_OUTPUT_PHONES] = {"player", "volume"},
	[VOLUME_OUTPUT_USB] = {"player", "volume_usb"},
	[VOLUME_OUTPUT_BLUETOOTH] = {"wireless", "bt_volume"},
};

static const char *PROFILE_NAMES[VOLUME_OUTPUT_COUNT] = {
	[VOLUME_OUTPUT_PHONES] = "3.5 mm",
	[VOLUME_OUTPUT_USB] = "usb-c",
	[VOLUME_OUTPUT_BLUETOOTH] = "bluetooth",
};

static bool output_in_range(volume_output_t out) { return out >= 0 && out < VOLUME_OUTPUT_COUNT; }

// ---------------------------------------------------------------------------
// The volume limit (see alsa-controls.h)
// ---------------------------------------------------------------------------

static bool limit_loaded;
static bool limit_on;
static int limit_level[VOLUME_OUTPUT_COUNT] = {100, 100, 100};

static const char *const LIMIT_KEYS[VOLUME_OUTPUT_COUNT] = {
	[VOLUME_OUTPUT_PHONES] = "volume_limit_phones",
	[VOLUME_OUTPUT_USB] = "volume_limit_usb",
};

static int limit_clamp_value(int percent) {
	return percent < VOLUME_LIMIT_MIN ? VOLUME_LIMIT_MIN : (percent > 100 ? 100 : percent);
}

// Read on first use rather than at init: the first level is applied by
// audio_init(), after the config is loaded but before anything here is set up.
static void limit_load(void) {
	if (limit_loaded) {
		return;
	}
	limit_loaded = true;
	limit_on = config_get_int("audio", "volume_limit", 0) != 0;
	for (int i = 0; i < VOLUME_OUTPUT_COUNT; i++) {
		if (LIMIT_KEYS[i]) {
			limit_level[i] = limit_clamp_value((int)config_get_int("audio", LIMIT_KEYS[i], 100));
		}
	}
}

// The ceiling in force for `out` right now: 100 with the limit off and for the
// outputs it does not cover.
static int limit_ceiling(volume_output_t out) {
	limit_load();
	if (!limit_on || !output_in_range(out) || !LIMIT_KEYS[out]) {
		return 100;
	}
	return limit_level[out];
}

bool volume_limit_enabled(void) {
	limit_load();
	return limit_on;
}

int volume_limit(volume_output_t out) {
	limit_load();
	if (!output_in_range(out) || !LIMIT_KEYS[out]) {
		return 100;
	}
	return limit_level[out];
}


// Brings the remembered level of `out` under its ceiling, and the hardware with
// it when that is the output playing.
static void limit_enforce(volume_output_t out) {
	int ceiling = limit_ceiling(out);
	if (level[out] > ceiling) {
		level[out] = ceiling;
		profile_dirty = true;
	}
	if (out != profile_out) {
		return;
	}
	if (current_percent > ceiling) {
		profile_dirty = true;
		apply_volume_hw(ceiling);
	}
}

void volume_limit_set_enabled(bool on) {
	limit_load();
	limit_on = on;
	config_set_int("audio", "volume_limit", on ? 1 : 0);
	config_save();
	if (on) {
		limit_enforce(VOLUME_OUTPUT_PHONES);
		limit_enforce(VOLUME_OUTPUT_USB);
		volume_profile_persist();
	}
}

void volume_limit_set(volume_output_t out, int percent) {
	limit_load();
	if (!output_in_range(out) || !LIMIT_KEYS[out]) {
		return;
	}
	limit_level[out] = limit_clamp_value(percent);
	config_set_int("audio", LIMIT_KEYS[out], limit_level[out]);
	limit_enforce(out);
}

void volume_profile_set_level(volume_output_t out, int percent) {
	if (!output_in_range(out)) {
		return;
	}
	level[out] = (percent >= 0 && percent <= 100) ? percent : -1;
	if (level[out] > limit_ceiling(out)) {
		level[out] = limit_ceiling(out);
	}
}

void volume_profile_init(int wired_percent, int bt_percent) {
	for (int i = 0; i < VOLUME_OUTPUT_COUNT; i++) {
		level[i] = -1;
	}
	volume_profile_set_level(VOLUME_OUTPUT_PHONES, wired_percent);
	volume_profile_set_level(VOLUME_OUTPUT_BLUETOOTH, bt_percent);
	profile_dirty = false;
}

volume_output_t volume_profile_output(void) { return profile_out; }

bool volume_profile_is_bluetooth(void) { return profile_out == VOLUME_OUTPUT_BLUETOOTH; }

int volume_profile_level(bool bluetooth) {
	return bluetooth ? level[VOLUME_OUTPUT_BLUETOOTH] : level[VOLUME_OUTPUT_PHONES];
}

static void write_profiles(void) {
	for (int i = 0; i < VOLUME_OUTPUT_COUNT; i++) {
		if (level[i] >= 0) {
			config_set_int(PROFILE_KEYS[i].section, PROFILE_KEYS[i].key, level[i]);
		}
	}
	config_save();
}

// Writes the levels down, but only when one of them has moved. Called from a
// poll rather than from every step of a held volume key, so a long press costs
// one config write instead of fifty.
void volume_profile_persist(void) {
	if (!profile_dirty) {
		return;
	}
	profile_dirty = false;
	write_profiles();
}

// The same, whether or not anything has moved: for the moment the user switches
// "Remember volume" on and every level in hand becomes the one to come back to.
void volume_profile_persist_now(void) {
	profile_dirty = false;
	write_profiles();
}

void volume_profile_set_output(volume_output_t out) {
	if (!output_in_range(out) || out == profile_out) {
		return;
	}

	level[profile_out] = current_percent; // the level the outgoing profile is at
	volume_output_t leaving = profile_out;
	profile_out = out;
	profile_dirty = true;

	int wanted = level[out];
	if (wanted < 0) {
		wanted = current_percent; // no level for this output yet: keep the one in hand
	}
	printf("volume: %s -> %s, %d%%\n", PROFILE_NAMES[leaving], PROFILE_NAMES[out], wanted);
	set_volume_percent(wanted);
	volume_profile_persist();
}

void volume_profile_set_bluetooth(bool bluetooth) {
	if (bluetooth) {
		volume_profile_set_output(VOLUME_OUTPUT_BLUETOOTH);
	} else if (profile_out == VOLUME_OUTPUT_BLUETOOTH) {
		volume_profile_set_output(VOLUME_OUTPUT_PHONES);
	}
}

int get_volume_percent(void) { return current_percent; }

// The level, on the hardware, without touching the saved profile levels.
static void apply_volume_hw(int percent) {
	current_percent = percent;
	write_dac_attenuation();

	// And, if the sound is leaving over USB, on the device out there: the
	// codec's volume is not in that path at all. Free when
	// nothing is plugged in -- the call looks at one integer and returns.
	usbaudio_apply_volume(percent);

	// ...and, when that device turns out to have no volume control of its own,
	// on the samples themselves before they are handed to it. Which of the two
	// answers is in force is decided in swvolume.c; this call only says what
	// the index is now.
	swvolume_set_index(percent);

	// The codec's volume does nothing to a stream that is being encoded
	// and sent over the air, so connected headphones are told separately over
	// AVRCP. Free when Bluetooth is off or the setting is: the call looks at
	// two booleans and returns.
	bluetooth_notify_volume(percent);

	printf("set volume to %d%% (step %ld)\n", percent, current_volume);
}

void set_volume_percent(int percent) {
	if (percent < 0) {
		percent = 0;
	}
	if (percent > 100) {
		percent = 100;
	}

	// No higher than the ceiling of the output in use.
	int ceiling = limit_ceiling(profile_out);
	if (percent > ceiling) {
		percent = ceiling;
	}

	if (current_percent != percent || level[profile_out] != percent) {
		profile_dirty = true;
	}
	level[profile_out] = percent;

	apply_volume_hw(percent);
}

void change_volume_percent(int delta) { set_volume_percent(get_volume_percent() + delta); }

static volatile int jack_switch = -1; // SW_HEADPHONE_INSERT, -1 before it is read

void headphone_jack_set(bool inserted) { jack_switch = inserted ? 1 : 0; }

// Which jack is occupied right now: from the kernel's headphone-detect switch,
// or on a kernel without one, the Android headset switch node.
int headphone_jack_state(void) {
	if (jack_switch >= 0) {
		return jack_switch ? JACK_HEADSET : JACK_NONE;
	}
	if (file_matches("/sys/class/switch/headset/state", "1")) {
		return JACK_HEADSET;
	}
	return JACK_NONE;
}
