#ifndef FMRADIO_H
#define FMRADIO_H

#include <stdbool.h>

// The Walkman's FM tuner: the Si4708 behind the V4L2 node /dev/radio0
// (radio-si470x-i2c), whose audio goes straight into the codec. There is no
// PCM stream: the codec's "Tuner Playback Switch" puts the tuner on the
// headphones, at the level "Headphone Playback Volume" and the gain mode say,
// which the volume code already drives. The headphone cable is the antenna.
//
// The tuner is powered for as long as /dev/radio0 is open, so the descriptor
// stays open from fmradio_start() to fmradio_stop().
//
// Frequencies are in kHz throughout (94000 is 94.0 MHz). Every call is for
// the GUI thread except fmradio_is_on(), which the power code asks from its
// own.

// Whether there is a tuner at all: /dev/radio0 opens (never on the host build). The
// open is tried once and the answer kept. The first call, at start-up, also
// switches the tuner's audio off, in case the last run was killed with it on.
bool fmradio_available(void);

// Powers the tuner up, tunes it to `khz` (clamped to the band) and switches
// its audio on. False when the node does not open; the radio is then off.
bool fmradio_start(int khz);

// Audio off, then the node closed. Nothing when the radio is off.
void fmradio_stop(void);

bool fmradio_is_on(void);

// The band the tuner reports (76000-108000 on the NW-A45).
int fmradio_min_khz(void);
int fmradio_max_khz(void);

// The channel raster the tuner was loaded with, in kHz: 50, 100 or 200 (the
// si470x module's "space" parameter; 100 on the NW-A45, Europe's). The chip
// only tunes to channels on it, so a finer step would be rounded back to the
// station it started from.
int fmradio_raster_khz(void);

// The frequency in force: the one last asked for at once, then what the
// tuner reads back once the tune or the seek is over.
int fmradio_khz(void);

// Tuning and seeking run on a worker thread of their own (see fmradio.c:
// either can hold the tuner for seconds) and these only post the request.
//
// Tunes to `khz`, clamped to the band and rounded to the raster. False
// while off or seeking.
bool fmradio_tune(int khz);

// Seeks to the next station up or down the band, wrapping at the ends.
// fmradio_seeking() is true until it is over. False when it could not be
// started (off, or a seek already running).
bool fmradio_seek(bool up);
bool fmradio_seeking(void);

// True while a tune or a seek is waiting or running.
bool fmradio_busy(void);

// Signal strength 0..100 and whether the station is received in stereo.
// False, with nothing written, while off or busy.
bool fmradio_signal(int *percent, bool *stereo);

#endif /* FMRADIO_H */
