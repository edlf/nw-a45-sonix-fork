#ifndef DACEQ_H
#define DACEQ_H

#include <stdbool.h>

// The Walkman codec's own equaliser: five biquads inside the CXD3778GF, after
// everything this player does to the samples, at no CPU cost. The driver takes
// coefficients ("DAC EQ Coefficients"); the curve is designed here, with the
// same designer the software equalisers use (biquad.c).
//
// Five fixed bands: a low shelf at 100 Hz, peaks at 400 Hz, 1.5 kHz and 4 kHz,
// a high shelf at 10 kHz. Whole dB from -12 to +6. A boost never raises the
// level: the curve is pulled down until its highest point is 0 dB, since the
// codec has no headroom to spare and does not limit.
//
// Flat while it is off and while bit-perfect is on. Absent (daceq_available
// false) on a driver without the control, and on the host build.

#define DACEQ_BANDS 5
#define DACEQ_GAIN_MIN_DB (-12)
#define DACEQ_GAIN_MAX_DB 6

extern const int daceq_band_freq[DACEQ_BANDS];

bool daceq_available(void);

// Loads the switch and the gains from the config. Call once at boot.
void daceq_init(void);

// The setters save to the config and write the codec.
void daceq_set_enabled(bool on);
bool daceq_get_enabled(void);
void daceq_set_band(int band, int db);
int daceq_get_band(int band);
void daceq_reset(void); // every band to 0 dB

// Writes the codec from the settings and bit-perfect, when that differs from
// what it was last given. Also what to call after bit-perfect changes.
void daceq_apply(void);

// What the anti-clipping pull-down takes off, in tenths of a dB (0 or less).
int daceq_headroom_tenths(void);

#endif
