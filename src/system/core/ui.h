#ifndef SONIX_UI_H
#define SONIX_UI_H

// What the backend asks of the interface.
//
// The backend (src/system) knows nothing of how the interface is drawn: these
// are the few things it has to tell it, or ask of it, and the interface
// (qt/src/uihooks.cpp) provides them. Any thread may call them unless said
// otherwise; the interface hands the work to its own thread.

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Runs cb(user) on the interface thread, soon. False when it could not be
// queued: a caller that passed heap memory owns it again.
bool ui_post(void (*cb)(void *), void *user);

typedef enum {
	UI_KEY_PLAY_PAUSE,
	UI_KEY_NEXT,
	UI_KEY_PREV,
} ui_key_t;

// A side key or a remote's transport key.
void ui_notify_key(ui_key_t key);
// The volume changed (already applied to the hardware): percent 0..100.
void ui_notify_volume(int percent);
// The power key was held down.
void ui_notify_power_menu(void);
// A short notice; `text` is a translation key.
void ui_notify_popup(const char *text);
// A short notice; `text` is already translated.
void ui_toast(const char *text);
// The headphones (or other output) went away while playing: pause.
void ui_output_unplugged(const char *what);
// The language changed (lang_set): every text is to be read again.
void ui_language_changed(void);

// The album-art thumbnail cache lives on the card, beside the music: where,
// or NULL to move it to /tmp (the card went away).
void ui_art_cache_dir(const char *sd_root);
// The card came back and may be another one: reopen the cache if its file
// was replaced.
void ui_art_cache_reopen_if_replaced(void);

// Milliseconds on a monotonic clock, for timing on the interface thread.
unsigned ui_ticks_ms(void);
// Milliseconds since the panel was last touched.
unsigned ui_inactive_ms(void);
// Counts as a touch: the idle time starts again.
void ui_trigger_activity(void);
// Touch input on or off (off while the screen is dark). When turned back on, a
// finger still on the panel is ignored until it lifts.
void ui_input_enable(bool enable);
// The interface stops (or starts again) drawing: the screen is dark.
void ui_rendering_pause(bool paused);
// Draw a whole frame now (the panel is coming back on).
void ui_redraw_now(void);

// Screen power through the display (DPMS). False when there is no display
// control and the caller should fall back to the framebuffer's blank node.
bool display_set_screen_power(bool on);
// The panel's size in pixels: SONIX_PANEL ("480x800") or the model's.
void panel_size(int *width, int *height);

#ifdef __cplusplus
}
#endif

#endif
