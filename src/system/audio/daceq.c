#include "daceq.h"

#include <alsa/asoundlib.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "src/system/audio/audio.h"
#include "src/system/audio/biquad.h"
#include "src/system/core/config.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// The control as the cxd3778gf driver has it: for the 44.1 kHz family, then
// the 48 kHz family, five biquads of { b0, b1, b2, a1, a2 } in Q3.37, a1 and a2
// with the usual sign (the driver negates them for the chip).
#define CONTROL "DAC EQ Coefficients"
#define FAMILIES 2
#define VALUES (FAMILIES * DACEQ_BANDS * 5)
#define Q37 137438953472.0 // 1 << 37
#define Q37_MAX ((1LL << 39) - 1)

// The codec runs the filters at four times the family's base rate, whatever
// rate the stream itself has: 176.4 kHz and 192 kHz.
static const double FAMILY_RATE[FAMILIES] = {176400.0, 192000.0};

const int daceq_band_freq[DACEQ_BANDS] = {100, 400, 1500, 4000, 10000};
static const biquad_type_t BAND_TYPE[DACEQ_BANDS] = {BIQUAD_LOWSHELF, BIQUAD_PEAK, BIQUAD_PEAK, BIQUAD_PEAK,
													 BIQUAD_HIGHSHELF};
static const double BAND_Q[DACEQ_BANDS] = {0.707, 0.9, 0.9, 0.9, 0.707};

// The curve's highest point is looked for from 20 Hz to 20 kHz, 24 points an
// octave.
#define PEAK_POINTS 240

static int available = -1;
static bool enabled;
static int gains[DACEQ_BANDS];
static int headroom_tenths;

// What the codec holds: written only when this changes.
static long long written[VALUES];
static bool written_valid;

bool daceq_available(void) {
	if (available >= 0) {
		return available != 0;
	}
#ifdef HOST_BUILD
	available = 0;
	return false;
#endif
	snd_ctl_t *ctl;
	if (snd_ctl_open(&ctl, "hw:0", 0) < 0) {
		return false; // the card may not be up yet: ask again later
	}
	snd_ctl_elem_info_t *info;
	snd_ctl_elem_info_alloca(&info);
	snd_ctl_elem_info_set_interface(info, SND_CTL_ELEM_IFACE_MIXER);
	snd_ctl_elem_info_set_name(info, CONTROL);
	available = snd_ctl_elem_info(ctl, info) == 0 && snd_ctl_elem_info_get_type(info) == SND_CTL_ELEM_TYPE_INTEGER64 &&
				snd_ctl_elem_info_get_count(info) == VALUES;
	snd_ctl_close(ctl);
	printf("daceq: %s\n", available ? "codec EQ present" : "no codec EQ");
	return available != 0;
}

static int clamp_db(long db) {
	return db < DACEQ_GAIN_MIN_DB ? DACEQ_GAIN_MIN_DB : (db > DACEQ_GAIN_MAX_DB ? DACEQ_GAIN_MAX_DB : (int)db);
}

static void band_key(char *out, size_t size, int band) { snprintf(out, size, "daceq_band%d", band + 1); }

void daceq_init(void) {
	enabled = config_get_int("audio", "daceq", 0) != 0;
	for (int i = 0; i < DACEQ_BANDS; i++) {
		char key[32];
		band_key(key, sizeof(key), i);
		gains[i] = clamp_db(config_get_int("audio", key, 0));
	}
}

static bool curve_is_flat(void) {
	for (int i = 0; i < DACEQ_BANDS; i++) {
		if (gains[i] != 0) {
			return false;
		}
	}
	return true;
}

// One family's five filters, pulled down so that together they peak at 0 dB.
// Returns the pull-down in dB (0 or less).
static double design_family(biquad_coefs_t f[DACEQ_BANDS], double rate) {
	bool boosts = false;
	for (int i = 0; i < DACEQ_BANDS; i++) {
		// Zero gain is the exact identity rather than RBJ's near-identity.
		if (gains[i] == 0 ||
			!biquad_design(&f[i], BAND_TYPE[i], (double)daceq_band_freq[i], (double)gains[i], BAND_Q[i], rate)) {
			biquad_identity(&f[i]);
		}
		boosts |= gains[i] > 0;
	}
	if (!boosts) {
		return 0.0;
	}

	double peak = 0.0;
	for (int p = 0; p <= PEAK_POINTS; p++) {
		double freq = 20.0 * pow(1000.0, (double)p / PEAK_POINTS);
		double w = 2.0 * M_PI * freq / rate;
		double c1 = cos(w), s1 = sin(w), c2 = cos(2.0 * w), s2 = sin(2.0 * w);
		double ratio = 1.0;
		for (int i = 0; i < DACEQ_BANDS; i++) {
			ratio *= biquad_power_ratio_at(&f[i], c1, s1, c2, s2);
		}
		double db = 10.0 * log10(ratio);
		if (db > peak) {
			peak = db;
		}
	}
	double scale = pow(10.0, -peak / 20.0);
	f[0].b0 *= scale;
	f[0].b1 *= scale;
	f[0].b2 *= scale;
	return -peak;
}

// Q3.37, saturating rather than wrapping: a wrapped coefficient is an unstable
// filter.
static long long to_q37(double v) {
	double q = round(v * Q37);
	if (q > (double)Q37_MAX) {
		return Q37_MAX;
	}
	if (q < (double)(-Q37_MAX - 1)) {
		return -Q37_MAX - 1;
	}
	return (long long)q;
}

static void build_values(long long out[VALUES], bool flat) {
	headroom_tenths = 0;
	for (int fam = 0; fam < FAMILIES; fam++) {
		biquad_coefs_t f[DACEQ_BANDS];
		if (flat) {
			for (int i = 0; i < DACEQ_BANDS; i++) {
				biquad_identity(&f[i]);
			}
		} else {
			double pulled = design_family(f, FAMILY_RATE[fam]);
			if (fam == 0) {
				headroom_tenths = (int)lround(pulled * 10.0);
			}
		}
		for (int i = 0; i < DACEQ_BANDS; i++) {
			long long *v = &out[(fam * DACEQ_BANDS + i) * 5];
			v[0] = to_q37(f[i].b0);
			v[1] = to_q37(f[i].b1);
			v[2] = to_q37(f[i].b2);
			v[3] = to_q37(f[i].a1);
			v[4] = to_q37(f[i].a2);
		}
	}
}

void daceq_apply(void) {
	if (!daceq_available()) {
		return;
	}
	bool flat = !enabled || audio_get_bit_perfect() || curve_is_flat();
	long long values[VALUES];
	build_values(values, flat);
	if (written_valid && memcmp(values, written, sizeof(values)) == 0) {
		return;
	}

	snd_ctl_t *ctl;
	if (snd_ctl_open(&ctl, "hw:0", 0) < 0) {
		return;
	}
	snd_ctl_elem_value_t *elem;
	snd_ctl_elem_value_alloca(&elem);
	snd_ctl_elem_value_set_interface(elem, SND_CTL_ELEM_IFACE_MIXER);
	snd_ctl_elem_value_set_name(elem, CONTROL);
	for (int i = 0; i < VALUES; i++) {
		snd_ctl_elem_value_set_integer64(elem, (unsigned)i, values[i]);
	}
	int err = snd_ctl_elem_write(ctl, elem);
	snd_ctl_close(ctl);
	if (err < 0) {
		fprintf(stderr, "daceq: %s\n", snd_strerror(err));
		written_valid = false;
		return;
	}
	memcpy(written, values, sizeof(values));
	written_valid = true;
	printf("daceq: %s, %d %d %d %d %d dB, headroom %d tenths\n", flat ? "flat" : "on", gains[0], gains[1], gains[2],
		   gains[3], gains[4], headroom_tenths);
}

void daceq_set_enabled(bool on) {
	enabled = on;
	config_set_int("audio", "daceq", on ? 1 : 0);
	config_save();
	daceq_apply();
}

bool daceq_get_enabled(void) { return enabled; }

void daceq_set_band(int band, int db) {
	if (band < 0 || band >= DACEQ_BANDS) {
		return;
	}
	char key[32];
	band_key(key, sizeof(key), band);
	gains[band] = clamp_db(db);
	config_set_int("audio", key, gains[band]);
	config_save();
	daceq_apply();
}

int daceq_get_band(int band) { return (band >= 0 && band < DACEQ_BANDS) ? gains[band] : 0; }

void daceq_reset(void) {
	for (int i = 0; i < DACEQ_BANDS; i++) {
		char key[32];
		band_key(key, sizeof(key), i);
		gains[i] = 0;
		config_set_int("audio", key, 0);
	}
	config_save();
	daceq_apply();
}

int daceq_headroom_tenths(void) {
	if (!enabled || curve_is_flat()) {
		return 0;
	}
	long long values[VALUES];
	build_values(values, false);
	return headroom_tenths;
}
