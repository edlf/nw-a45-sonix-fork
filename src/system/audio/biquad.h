#ifndef BIQUAD_H
#define BIQUAD_H

#include <stdbool.h>

// Biquad design, shared by everything that filters: the software equalisers
// (eq.c) and the Walkman codec's hardware EQ (daceq.c). Coefficients only --
// running them on samples is the caller's business, in whatever arithmetic
// its target has.
//
// RBJ audio-EQ-cookbook, normalised so a0 = 1, for
//     y = b0 x + b1 x1 + b2 x2 - a1 y1 - a2 y2

typedef enum {
	BIQUAD_PEAK,
	BIQUAD_LOWSHELF,
	BIQUAD_HIGHSHELF,
	BIQUAD_LOWPASS,
	BIQUAD_HIGHPASS,
} biquad_type_t;

typedef struct {
	double b0, b1, b2, a1, a2;
} biquad_coefs_t;

// Shelves take their width from q like peaks do (q 0.7071 is RBJ's S = 1).
// The pass filters ignore gain_db. False, leaving *c alone, for a frequency
// at or above half the rate, or a q that is not positive.
bool biquad_design(biquad_coefs_t *c, biquad_type_t type, double freq, double gain_db, double q, double rate);

// The filter that does nothing.
void biquad_identity(biquad_coefs_t *c);

// |H|^2 at one point of the unit circle, from cos/sin of w and 2w: callers
// that walk many filters across the same frequencies work these out once.
double biquad_power_ratio_at(const biquad_coefs_t *c, double cos1, double sin1, double cos2, double sin2);

// The gain at one frequency, in dB.
double biquad_gain_db(const biquad_coefs_t *c, double freq, double rate);

#endif
