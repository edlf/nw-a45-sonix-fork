#ifndef SWVOLUME_H
#define SWVOLUME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// A volume curve applied to the samples themselves, for the one route that
// has nowhere else to put the volume: a USB device with no volume control of
// its own. It is not part of the volume law on the jack, where the codec's own
// table is the whole of it.
//
// The curve is 101 attenuations in tenths of a dB, turned into a linear gain
// by
//
//     gain = 10 ^ (SW[index] / 200)
//
// and then into a Q31 fixed-point coefficient by multiplying by 2^31. The
// division by 200 rather than 20 is the tenths: SW[index] = dB x 10.

// The UI volume index, 0..100. Cheap -- it stores an int; the coefficients were
// worked out once at startup.
void swvolume_set_index(int percent);

// The gain for a device on the USB-C port, in hundredths of a dB (0 or
// below), set by usbaudio.c: the whole level when the device has no volume
// control of its own, or whatever its control cannot reach. `mute` silences
// the stream. While set, it replaces the index curve above.
void swvolume_set_usb_gain(long db100, bool mute);
void swvolume_clear_usb_gain(void);

// Whether the attenuation is being applied to the stream right now. Only ever
// on the USB port: on the jack the codec holds the level and over
// Bluetooth the headphones do. There it is the gain usbaudio.c set, when that
// is below unity, or the index curve for a device with no control of its own
// before usbaudio.c has set one.
bool swvolume_active(void);

// The attenuation for an index, in tenths of a dB, straight off the curve.
int swvolume_millibel(int percent);

// The Q31 coefficient for an index: the number the stock binary computes. Index
// 0 is 0 -- silence, and not the -150 dB entry the curve carries there.
int64_t swvolume_coefficient(int percent);

// The scaling itself, applied in place to interleaved samples. `count` is
// samples, not frames.
//
// One per PCM format, and the caller has to pick by the format the device was
// opened with rather than by the sample width: 24-bit is S24_3LE, three bytes
// per sample with no padding, and handing that buffer to the 32-bit routine
// reads across sample boundaries and writes past the last frame. 8-bit is
// unsigned, with silence at 128 rather than 0.
//
// All four return at once when the software volume is not in circuit, and fill
// the buffer with silence at index 0.
void swvolume_apply_u8(unsigned char *samples, int count);
void swvolume_apply_s16(short *samples, int count);
void swvolume_apply_s24_3le(unsigned char *samples, int count);
void swvolume_apply_s32(int32_t *samples, int count);

#endif /* SWVOLUME_H */
