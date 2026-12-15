#ifndef USBDAC_H
#define USBDAC_H

#include <stdbool.h>

// USB DAC mode: the player stops being a player and becomes a sound card.
//
// On the Walkman the work is the root filesystem's, not the player's:
//
//   /usr/sbin/usbmode dac   tears down the adb gadget, builds a UAC2 one
//                           (async, 44.1-384 kHz) and starts usb-dac-bridge;
//   /usr/sbin/usbmode adb   puts adb back.
//
// usb-dac-bridge copies what the host plays to the codec. It opens the codec
// only while the host streams, and says what it is doing in
// /run/usb-dac.status (state=streaming|idle, rate=, mode=PCM|DXD|DoP DSD64...).
// /run/usbmode holds the mode, so the state survives a restart of the player.
//
// The player's part: let go of the codec before the bridge wants it, keep its
// own transport out of the way while the mode is on, and show the status.

typedef struct {
	bool starting;	 // being switched on: usbmode is running
	bool stopping;	 // being switched off
	bool active;	 // DAC mode is on: the gadget is up
	bool streaming;	 // ...and the host is actually sending audio
	int sample_rate; // what the host chose
	char mode[24];	 // "PCM", "DXD", "DoP DSD64", ... as the bridge says
	char error[128];
} usbdac_state_t;

// Turns DAC mode on: stops local playback, waits for the codec to be free and
// runs `usbmode dac`. Returns at once; the work happens on a worker thread
// because usbmode takes a second or two. Watch `starting`, then `active` or
// `error`.
bool usbdac_start(void);

// Back to normal: `usbmode adb`, on the same worker.
void usbdac_stop(void);

bool usbdac_is_active(void);
void usbdac_get_state(usbdac_state_t *out);

// Changes whenever the state does, so a page can redraw only when there is
// something new -- the rate changing under it included.
unsigned usbdac_serial(void);

// Re-applies the charging choice when the player starts in a DAC mode left on
// by a previous run.
void usbdac_init(void);

// ---------------------------------------------------------------------------
// Charging
// ---------------------------------------------------------------------------
//
// A DAC drawing charge current off the same cable it takes audio from is a
// noise source, and some people would rather run off the battery. Off, the
// charger holds the charge (charge_behaviour = inhibit-charge) while the cable
// keeps supplying the player. Remembered as [usb] dac_charge_disable and
// applied only while DAC mode is on.
void usbdac_set_charging(bool enabled);
bool usbdac_charging_enabled(void);

#endif /* USBDAC_H */
