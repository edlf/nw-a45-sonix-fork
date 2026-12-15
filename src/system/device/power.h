#ifndef POWER_H
#define POWER_H

#include <stdbool.h>
#include <stdint.h>

#include "lvgl/lvgl.h"

// Power / display management.
//
//   - Short-pressing the power button toggles the screen off/on. Music keeps
//     playing while the screen is off.
//   - After screen_off_timeout_ms with no user input the screen turns off on
//     its own (even while music is playing).
//   - Suspend-to-RAM, a while after the screen goes dark: only when stopped,
//     with no ALSA object alive, Wi-Fi parked and sync() done. Disabled with
//     [power] standby_mem = 0.
//
// The state machine runs on the LVGL/main thread via an lv_timer. Input
// threads (physical buttons) feed it through the thread-safe power_notify_*
// functions; touch input is tracked automatically via LVGL's inactivity clock.
//
// Wi-Fi parking in standby has no switch: a minute after the screen goes dark
// with nothing wanting the radio it powers itself down, and wifi_in_use() in
// power.c keeps it up while something is using it -- an update. The wait is [power] radio_park_seconds.
//
// Every knob here is driven at runtime from the settings pages, so the config is
// copied into the module and exposed through setters and getters.

typedef struct {
	// sysfs / device paths. A NULL path disables the corresponding action,
	// which is how the host (SDL) build stays safe -- e.g. it must never write
	// "mem" to the developer's own /sys/power/state.
	const char *brightness_path;	 // e.g. /sys/class/backlight/backlight_pwm0/brightness
	const char *max_brightness_path; // e.g. /sys/class/backlight/backlight_pwm0/max_brightness
	const char *blank_path;			 // e.g. /sys/class/graphics/fb0/blank (screen on/off: 0=on, 1=off)
	const char *power_state_path;	 // e.g. /sys/power/state ("mem" = suspend to RAM); NULL = never
	// A CPU taken offline while the screen is dark, e.g.
	// /sys/devices/system/cpu/cpu1/online; NULL = leave the CPUs alone
	const char *spare_cpu_online_path;

	// Desired on-screen backlight level in raw backlight units. If <= 0 at
	// init, the current sysfs value is adopted as the on-level instead.
	long brightness;

	bool screen_off_enabled;
	uint32_t screen_off_timeout_ms;

} power_config_t;

// Initialize the power manager and start its state-machine timer. Copies cfg
// (does not retain the pointer) and remembers disp for inactivity tracking and
// display blanking. Call once, after lv_init() and gui_init().
void power_init(const power_config_t *cfg, lv_display_t *disp);

// Implemented by display.c, because only the display owner knows which
// framebuffer path is in use (the page-flipping display or LVGL's plain fbdev
// driver -- calling the fbdev driver's functions on the page-flipping display
// dereferences driver data it does not have). The blank/unblank cycle tears
// down the panel's scan-out and may reset the video mode, so waking needs a
// display-specific kick: `begin` is called right after the unblank, before
// the wake repaint (it restores the video mode and re-arms scan-out), `end`
// right after the repaint. Both are no-ops on the host build.
void display_wake_begin(lv_display_t *disp);
void display_wake_end(lv_display_t *disp);

// Screen on or off through the display itself, for a display that has its own
// switch (DRM/KMS: the connector's DPMS). False when it has none and the
// framebuffer's blank node does the job instead. May be called from any thread.
bool display_set_screen_power(bool on);

// A copy of what is on screen right now, in RGB565, for screenshots. Lives in
// display.c for the same reason as the three above: only the framebuffer owner
// knows which of the two pages is the visible one.
//
// Must be called from the GUI thread: the pages are swapped inside the flush,
// and a copy taken from another thread at that moment would read half of one
// frame and half of the other.
//
// NULL on the plain fbdev fallback with no second page, or when the display
// cannot be read back.
//
// The buffer belongs to the module, not the caller, and must not be freed:
// there is one, kept aside and reused for every shot, valid until the next
// call. That is deliberate -- it is 700 kB contiguous, and reallocating it per
// shot is how it returns NULL exactly when memory is tight (a download running,
// a decoder open, a cover just decoded). Shots are taken one at a time, so
// reuse is safe.
uint16_t *display_capture_frame(int *out_w, int *out_h);

// --- Screen control (must be called on the LVGL/main thread) ---
void power_screen_on(void);
void power_screen_off(void);
void power_toggle_screen(void);
bool power_screen_is_on(void);

// For the main loop, after every pass of lv_timer_handler(). LVGL starts its
// animation timer again whenever an animation is created or ends, so the pause
// put on it at the blank lasts only until the first animation started in the
// dark -- a title that starts scrolling at a track change -- and from there it
// runs every 16 ms until the screen comes back. With the panel off this puts it
// back to sleep; power_screen_on() catches every animation up on the way back.
void power_keep_animations_paused(void);

// --- Activity notifications (thread-safe; call from any thread) ---
// Reset the idle timers because the user did something (e.g. a physical
// button press). Touch input is already accounted for automatically.
void power_notify_activity(void);

// Register an lv_timer that only exists to paint. It is paused when the panel
// goes dark and resumed -- and run once immediately -- when it comes back.
// With the screen off nothing is presented, so a painting timer is pure drain.
// Register once, at creation; power.c never unregisters, so the timer must live
// for the life of the program.
void power_pause_in_standby(lv_timer_t *timer);

// The same, for a timer that cannot simply stop: slowed to
// `standby_period_ms` while the panel is dark, back to its own period -- and
// run once immediately -- at the wake.
void power_slow_in_standby(lv_timer_t *timer, uint32_t standby_period_ms);

// Queue a power-button short-press. Consumed on the next state-machine tick,
// which toggles the screen (or is absorbed as the wake event after suspend).
void power_notify_power_button(void);

// --- Runtime configuration (driven by the settings pages) ---
void power_set_brightness(long value); // raw backlight units, clamped to [0, max]
long power_get_brightness(void);	   // current on-level
long power_get_max_brightness(void);   // -1 if unknown

// While held, the idle timer never blanks the screen. Used by anything the
// user is expected to look at and think about before touching again -- the
// date picker being the obvious one.
void power_hold_screen_on(bool hold);

// The same, held by what is on the screen rather than by a job: the lyrics in
// the player, for as long as they are on show. A flag of its own, so that one
// of the two letting go does not release the other.
void power_hold_screen_for_view(bool hold);

// Stops charging once the battery reaches `percent` (80..100; 100 means no
// limit), through the BQ24262 driver's charge_control_end_threshold, and saves
// it for the next boot. power_charge_limit_supported() says whether the node
// is there.
void power_set_charge_limit(int percent);
int power_get_charge_limit(void); // 100 when no limit is set
bool power_charge_limit_supported(void);

// The limit as saved for the next boot (/usr/data/charge-limit, which
// S12charge-limit applies), or -1 when there is none.
int power_saved_charge_limit(void);

// True while the driver is holding the charge at the limit. The cable is still
// in and the player still runs off it; nothing is going into the battery. What
// the status bar follows, so it does not claim a charge that is not happening.
bool power_charging_held(void);

// Switches the device off the whole way: the playing position and the clock
// saved, the card's databases closed and the
// card unmounted, then `poweroff` through init. Does not return. The power
// menu and the automatic shutdown both end here.
void power_shutdown(void);

// Powers the device off after `minutes` with no input and nothing playing.
void power_set_auto_off(bool enabled, uint32_t minutes);

void power_set_screen_off_enabled(bool enabled);

// The HOLD slider: the touch screen takes no input while it is on (the
// buttons are held in system.c). Any thread.
void power_set_touch_hold(bool hold);
void power_set_screen_off_timeout(uint32_t ms);

// "Keep Wi-Fi on": with it, Wi-Fi is never switched off when the screen goes
// dark, on battery too, and the device does not go into standby while Wi-Fi
// is on (the kernel cannot keep the chip alive through a suspend). Off by
// default.
void power_set_wifi_keep_on(bool on);
bool power_wifi_keep_on(void);

// Suspend-to-RAM after a wait with the screen dark (60 s unless set below),
// driven by the switch in the Power settings. No effect on the simulator:
// /sys/power/state does not exist there.
void power_set_standby_enabled(bool enabled);

// How long the screen stays dark before standby, in seconds (Settings > Power,
// [power] standby_mem_seconds). Never less than 15.
void power_set_standby_after(uint32_t seconds);

// Powers the Bluetooth radio and its daemons down, in order, through
// bluetooth_power_down_stack(). The stock init script starts the whole stack at
// every boot -- rfkill on, patchram, bluetoothd, bluealsa -- and with the
// Bluetooth switch off that is pure drain.
// Called once at startup, and only when the config says Bluetooth is off.
void power_bluetooth_off(void);

// Snapshot the live configuration (reflects any runtime changes).
void power_get_config(power_config_t *out);

#endif // POWER_H
