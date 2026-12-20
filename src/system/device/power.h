#ifndef POWER_H
#define POWER_H

#include <stdbool.h>
#include <stdint.h>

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
// The state machine runs on the interface thread: the interface calls
// power_tick() on a timer, at the period it returns. Input threads (physical
// buttons) feed it through the thread-safe power_notify_* functions; touch
// input comes from the interface's idle time (ui_inactive_ms()).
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

// Initialize the power manager. Copies cfg (does not retain the pointer).
// Call once, after the interface is up; then call power_tick() on a timer.
void power_init(const power_config_t *cfg);

// One pass of the state machine, on the interface thread. Returns how many
// milliseconds to wait before the next one (longer with the screen dark).
unsigned power_tick(void);

// --- Screen control (must be called on the interface thread) ---
void power_screen_on(void);
void power_screen_off(void);
void power_toggle_screen(void);
bool power_screen_is_on(void);

// --- Activity notifications (thread-safe; call from any thread) ---
// Reset the idle timers because the user did something (e.g. a physical
// button press). Touch input is already accounted for automatically.
void power_notify_activity(void);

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
// menu and the automatic shutdown both end here. `why` goes into the shutdown
// log (see power_note).
void power_shutdown(const char *why);

// Appends "<time> boot <id> up <s> battery <%>: <what>, <why>" to shutdown.log
// beside the settings file, synced at once. `why` may be NULL.
void power_note(const char *what, const char *why);

// Whether power_note() writes anything (system/shutdown_log, on by default).
bool power_shutdown_log(void);
void power_set_shutdown_log(bool on);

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
