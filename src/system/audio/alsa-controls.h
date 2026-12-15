#ifndef ALSA_CONTROLS_H
#define ALSA_CONTROLS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

int alsa_set_control(const char *name, long value);
// Every mixer control the card has, one per line, with the range and the
// current value for the integer ones.
void alsa_list_controls(char *out, size_t out_size);

// The card is the Sony NW-A45's CXD3778GF: one 3.5 mm socket, and a single
// volume control, "Headphone Playback Volume", 0..120 steps of Sony's own
// volume table. No routes, no digital filter, no DoP: DSD is played as PCM.

// The codec's gain modes, the driver's "Headphone Gain Mode": one per Sony
// volume table it was given, by the names it gives them. None (count 0) on a
// driver without them. A change the user makes passes lower_volume_first:
// going from an EU table to a non-EU one, much louder at the same step, then
// brings the volume down to a safe level first. Restoring the mode they left
// at boot need not.
#define ALSA_GAIN_MODES_MAX 16
#define ALSA_GAIN_MODE_NAME_MAX 32
int alsa_gain_mode_count(void);
const char *alsa_gain_mode_name(int index);
int alsa_gain_mode_find(const char *name); // -1 when the driver has no such mode
int alsa_gain_mode(void);
bool alsa_set_gain_mode(int index, bool lower_volume_first);

// What is plugged into the jack right now.
#define JACK_NONE 0
#define JACK_HEADSET 1 // 3.5 mm
int headphone_jack_state(void);
// What the kernel's headphone-detect switch says (system.c's key thread);
// once set, headphone_jack_state() goes by it.
void headphone_jack_set(bool inserted);

// The level a volume index stands for, in hundredths of a dB (0 at the top,
// negative below). ALSA_VOLUME_MUTE_DB100 at index 0. A USB device with a
// volume control of its own is set to it (usbaudio.c), so the same index
// sounds alike there.
#define ALSA_VOLUME_MUTE_DB100 (-9999999L)
long alsa_volume_gain_db100(int percent);

// The UI and the key handlers work in plain percent, 0 = silent and 100 =
// loudest; the codec's step is worked out from it.
int get_volume_percent(void);
void set_volume_percent(int percent);

// Every output keeps its own level, and every change lands in whichever one is
// current. volume_profile_set_output() saves the level the outgoing output was
// at and applies the one the incoming output was left at;
// volume_profile_persist() writes them down and does nothing when none has
// moved. Call init once at startup with what the config holds.
//
// Three and not one because the jack, a USB DAC and Bluetooth are different
// headphones, and in the USB case an attenuation applied by another device
// entirely. Carrying one number across them is how a change of output becomes
// a change of loudness nobody asked for.
typedef enum {
	VOLUME_OUTPUT_PHONES = 0, // 3.5 mm, and what an unplugged player counts as
	VOLUME_OUTPUT_USB,		  // a DAC or a headset on the USB port
	VOLUME_OUTPUT_BLUETOOTH,
	VOLUME_OUTPUT_COUNT,
} volume_output_t;

void volume_profile_init(int wired_percent, int bt_percent);
// Seeds one output's remembered level, for the two the call above does not
// carry. Silent about a percent outside 0..100: that is "no level yet".
void volume_profile_set_level(volume_output_t out, int percent);
void volume_profile_set_output(volume_output_t out);
volume_output_t volume_profile_output(void);
// Bluetooth on or off, resolving the wired side to the 3.5 mm profile. Kept for
// callers that only know whether the sound is going over the air.
void volume_profile_set_bluetooth(bool bluetooth);
bool volume_profile_is_bluetooth(void);
int volume_profile_level(bool bluetooth);
void volume_profile_persist(void);
// Writes every level down whether or not one has moved.
void volume_profile_persist_now(void);
void change_volume_percent(int delta);

// The volume limit: a ceiling for the jack and for USB, which the level cannot
// be raised past while the limit is on, by any route -- the keys, the slider.
// Lowering a ceiling under the level an output was left at brings that level
// down to it, at once if it is the output in use. Bluetooth is not limited:
// the headphones out there keep a volume of their own. Off, with every ceiling
// at 100, until it is set.
//
// The ceilings are written to the config as they move, without saving: the
// page saves on release, so a drag is one write and not ninety.
#define VOLUME_LIMIT_MIN 10
bool volume_limit_enabled(void);
void volume_limit_set_enabled(bool on);
int volume_limit(volume_output_t out); // 100 for an output that has none
void volume_limit_set(volume_output_t out, int percent);

#endif
