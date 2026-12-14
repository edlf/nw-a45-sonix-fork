#include "biquad.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Double math on purpose: powf/sinf/cosf are GLIBC_2.27 symbols and the HiBy
// players run glibc 2.22, which caused a bootloop. This only runs on a settings
// change.
bool biquad_design(biquad_coefs_t *c, biquad_type_t type, double freq, double gain_db, double q, double rate) {
	if (freq <= 0.0 || freq * 2.0 >= rate || q <= 0.0) {
		return false;
	}

	double A = pow(10.0, gain_db / 40.0);
	double w0 = 2.0 * M_PI * freq / rate;
	double cosw = cos(w0);
	double sinw = sin(w0);
	double alpha = sinw / (2.0 * q);
	double b0, b1, b2, a0, a1, a2;

	if (type == BIQUAD_LOWPASS || type == BIQUAD_HIGHPASS) {
		// Q here is the resonance at the knee: at 0.707 the curve is
		// Butterworth (flat up to the cutoff).
		if (type == BIQUAD_LOWPASS) {
			b0 = (1.0 - cosw) / 2.0;
			b1 = 1.0 - cosw;
			b2 = (1.0 - cosw) / 2.0;
		} else {
			b0 = (1.0 + cosw) / 2.0;
			b1 = -(1.0 + cosw);
			b2 = (1.0 + cosw) / 2.0;
		}
		a0 = 1.0 + alpha;
		a1 = -2.0 * cosw;
		a2 = 1.0 - alpha;
	} else if (type == BIQUAD_PEAK) {
		b0 = 1.0 + alpha * A;
		b1 = -2.0 * cosw;
		b2 = 1.0 - alpha * A;
		a0 = 1.0 + alpha / A;
		a1 = -2.0 * cosw;
		a2 = 1.0 - alpha / A;
	} else {
		// The shelf takes its width from Q, the same field and the same
		// arithmetic the peak uses, rather than from RBJ's shelf-slope form
		// with S fixed at 1. The two meet at Q = 1/sqrt(2).
		double sqA = sqrt(A);
		if (type == BIQUAD_LOWSHELF) {
			b0 = A * ((A + 1.0) - (A - 1.0) * cosw + 2.0 * sqA * alpha);
			b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosw);
			b2 = A * ((A + 1.0) - (A - 1.0) * cosw - 2.0 * sqA * alpha);
			a0 = (A + 1.0) + (A - 1.0) * cosw + 2.0 * sqA * alpha;
			a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosw);
			a2 = (A + 1.0) + (A - 1.0) * cosw - 2.0 * sqA * alpha;
		} else {
			b0 = A * ((A + 1.0) + (A - 1.0) * cosw + 2.0 * sqA * alpha);
			b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosw);
			b2 = A * ((A + 1.0) + (A - 1.0) * cosw - 2.0 * sqA * alpha);
			a0 = (A + 1.0) - (A - 1.0) * cosw + 2.0 * sqA * alpha;
			a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosw);
			a2 = (A + 1.0) - (A - 1.0) * cosw - 2.0 * sqA * alpha;
		}
	}

	c->b0 = b0 / a0;
	c->b1 = b1 / a0;
	c->b2 = b2 / a0;
	c->a1 = a1 / a0;
	c->a2 = a2 / a0;
	return true;
}

void biquad_identity(biquad_coefs_t *c) {
	c->b0 = 1.0;
	c->b1 = c->b2 = c->a1 = c->a2 = 0.0;
}

double biquad_power_ratio_at(const biquad_coefs_t *c, double cos1, double sin1, double cos2, double sin2) {
	// z^-1 = cos(w) - j sin(w), hence the minus signs on the imaginary parts.
	double num_re = c->b0 + c->b1 * cos1 + c->b2 * cos2;
	double num_im = -(c->b1 * sin1 + c->b2 * sin2);
	double den_re = 1.0 + c->a1 * cos1 + c->a2 * cos2;
	double den_im = -(c->a1 * sin1 + c->a2 * sin2);

	double num2 = num_re * num_re + num_im * num_im;
	double den2 = den_re * den_re + den_im * den_im;
	if (den2 <= 0.0 || num2 <= 0.0) {
		return 1.0; // nothing sensible to report: read as 0 dB
	}
	return num2 / den2;
}

double biquad_gain_db(const biquad_coefs_t *c, double freq, double rate) {
	double w = 2.0 * M_PI * freq / rate;
	// 10*log10 of a power ratio: already squared, so no square root.
	return 10.0 * log10(biquad_power_ratio_at(c, cos(w), sin(w), cos(2.0 * w), sin(2.0 * w)));
}
