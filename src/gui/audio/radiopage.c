#include "radiopage.h"

#include <stdint.h>
#include <stdio.h>

#include "src/gui/fonts/fonts.h"
#include "src/gui/shell/icons.h"
#include "src/gui/shell/pagetimer.h"
#include "src/gui/shell/settingsrow.h"
#include "src/gui/shell/theme.h"
#include "src/system/audio/audio.h"
#include "src/system/audio/fmradio.h"
#include "src/system/core/config.h"
#include "src/system/core/lang.h"

lv_obj_t *radiopage_screen;

#define RADIO_SECTION "radio"
#define PRESET_COUNT 6
#define DEFAULT_KHZ 94000

static lv_obj_t *power_switch;
static lv_obj_t *freq_label;
static lv_obj_t *unit_label;
static lv_obj_t *stereo_label;
static lv_obj_t *signal_bar;
static lv_obj_t *status_label;
static lv_obj_t *tune_buttons[4];
static lv_obj_t *step_pills[2];
static lv_obj_t *preset_pills[PRESET_COUNT];
static lv_timer_t *poll_timer;

static int step_khz = 100; // 50 or 100, kept in the config; never finer than the raster
static bool was_busy;
static bool preset_long_pressed; // the long press saved: the click after it is not a tap

// ---------------------------------------------------------------------------
// the config
// ---------------------------------------------------------------------------

static int saved_khz(void) { return (int)config_get_int(RADIO_SECTION, "frequency", DEFAULT_KHZ); }

static void remember_khz(bool save) {
	config_set_int(RADIO_SECTION, "frequency", fmradio_khz());
	if (save) {
		config_save();
	}
}

static int preset_khz(int slot) {
	char key[24];
	snprintf(key, sizeof(key), "preset%d", slot + 1);
	return (int)config_get_int(RADIO_SECTION, key, 0);
}

static void preset_store(int slot, int khz) {
	char key[24];
	snprintf(key, sizeof(key), "preset%d", slot + 1);
	config_set_int(RADIO_SECTION, key, khz);
	config_save();
}

// ---------------------------------------------------------------------------
// painting
// ---------------------------------------------------------------------------

// "94.0", "94.05": the second decimal only when the station needs it, which is
// how frequencies are written on a dial.
static void format_mhz(int khz, char *out, size_t size) {
	if (khz % 100 == 0) {
		snprintf(out, size, "%d.%d", khz / 1000, (khz % 1000) / 100);
	} else {
		snprintf(out, size, "%d.%02d", khz / 1000, (khz % 1000) / 10);
	}
}

static void paint_presets(void) {
	int now = fmradio_khz();
	for (int i = 0; i < PRESET_COUNT; i++) {
		if (!preset_pills[i]) {
			continue;
		}
		int khz = preset_khz(i);
		char text[24];
		if (khz > 0) {
			format_mhz(khz, text, sizeof(text));
		} else {
			snprintf(text, sizeof(text), "%d", i + 1);
		}
		lv_obj_t *label = lv_obj_get_child(preset_pills[i], 0);
		lv_label_set_text(label, text);
		settingsrow_pill_active(preset_pills[i], khz > 0 && khz == now && fmradio_is_on());
		lv_obj_set_style_text_opa(label, khz > 0 ? LV_OPA_COVER : LV_OPA_50, 0);
	}
}

static void paint_steps(void) {
	settingsrow_pill_active(step_pills[0], step_khz == 50);
	settingsrow_pill_active(step_pills[1], step_khz == 100);
}

static void paint_tune_buttons(void) {
	for (int i = 0; i < 4; i++) {
		lv_obj_set_style_bg_color(tune_buttons[i], theme()->surface_pressed, 0);
		lv_obj_set_style_bg_color(tune_buttons[i], theme()->accent, LV_STATE_PRESSED);
	}
}

static void paint_frequency(void) {
	char text[24];
	format_mhz(fmradio_khz(), text, sizeof(text));
	lv_label_set_text(freq_label, text);
}

// The signal line: stereo or mono and the bar, or what the radio is doing
// instead of playing.
static void paint_status(void) {
	bool on = fmradio_is_on();
	lv_obj_set_style_opa(freq_label, on ? LV_OPA_COVER : LV_OPA_40, 0);
	lv_obj_set_style_opa(unit_label, on ? LV_OPA_COVER : LV_OPA_40, 0);

	if (!on) {
		lv_label_set_text(stereo_label, "");
		lv_bar_set_value(signal_bar, 0, LV_ANIM_OFF);
		lv_label_set_text(status_label, tr("fm_radio_off_note"));
		return;
	}
	if (fmradio_seeking()) {
		lv_label_set_text(status_label, tr("fm_radio_seeking"));
		return;
	}
	int percent = 0;
	bool stereo = false;
	if (fmradio_signal(&percent, &stereo)) {
		lv_label_set_text(stereo_label, tr(stereo ? "fm_radio_stereo" : "fm_radio_mono"));
		lv_bar_set_value(signal_bar, percent, LV_ANIM_ON);
	}
	lv_label_set_text(status_label, tr("fm_radio_antenna_note"));
}

static void paint_all(void) {
	if (lv_obj_has_state(power_switch, LV_STATE_CHECKED) != fmradio_is_on()) {
		if (fmradio_is_on()) {
			lv_obj_add_state(power_switch, LV_STATE_CHECKED);
		} else {
			lv_obj_remove_state(power_switch, LV_STATE_CHECKED);
		}
	}
	paint_frequency();
	paint_status();
	paint_presets();
}

static void theme_refresh(void) {
	if (!freq_label) {
		return;
	}
	paint_tune_buttons();
	paint_steps();
	paint_presets();
}

// ---------------------------------------------------------------------------
// on and off
// ---------------------------------------------------------------------------

static void radio_on(void) {
	// One thing on the headphones at a time: the music waits where it was.
	if (audio_get_status() == AUDIO_STATUS_PLAYING) {
		audio_pause();
	}
	if (!fmradio_start(saved_khz())) {
		gui_notify_popup("fm_radio_unavailable");
	}
	was_busy = fmradio_busy(); // the first tune
	paint_all();
}

static void radio_off(void) {
	if (fmradio_is_on()) {
		remember_khz(true);
	}
	fmradio_stop();
	paint_all();
}

static void power_cb(lv_event_t *e) {
	(void)e;
	if (lv_obj_has_state(power_switch, LV_STATE_CHECKED)) {
		radio_on();
	} else {
		radio_off();
	}
}

static void loaded_cb(lv_event_t *e) {
	(void)e;
	radio_on();
}

static void unloaded_cb(lv_event_t *e) {
	(void)e;
	radio_off();
}

// Twice a second while the page is up: the signal line, the end of a seek,
// and music started over the radio from the player sheet or the play key,
// which wins -- the radio goes off rather than playing on top of it.
static void poll_cb(lv_timer_t *timer) {
	(void)timer;
	if (lv_screen_active() != radiopage_screen) {
		return;
	}
	if (fmradio_is_on() && audio_get_status() == AUDIO_STATUS_PLAYING) {
		printf("radiopage: music started; radio off\n");
		radio_off();
		return;
	}
	// A tune or a seek just ended: the tuner has said where it really is.
	bool busy = fmradio_busy();
	if (was_busy && !busy) {
		remember_khz(true);
		paint_frequency();
		paint_presets();
	}
	was_busy = busy;
	paint_status();
}

// ---------------------------------------------------------------------------
// tuning
// ---------------------------------------------------------------------------

static bool radio_ready(void) {
	if (!fmradio_is_on()) {
		gui_notify_popup("fm_radio_turn_on_first");
		return false;
	}
	return !fmradio_seeking();
}

static void tune_to(int khz) {
	if (!radio_ready()) {
		return;
	}
	if (fmradio_tune(khz)) {
		was_busy = true;
	}
	paint_frequency();
	paint_presets();
}

enum { TUNE_SEEK_DOWN, TUNE_DOWN, TUNE_UP, TUNE_SEEK_UP };

static bool tune_repeated; // a held step button has been stepping: its release is not one more

static void tune_cb(lv_event_t *e) {
	int what = (int)(intptr_t)lv_event_get_user_data(e);
	lv_event_code_t code = lv_event_get_code(e);
	if (code == LV_EVENT_PRESSED) {
		tune_repeated = false;
		return;
	}
	if (code == LV_EVENT_LONG_PRESSED_REPEAT) {
		tune_repeated = true;
	} else if (tune_repeated) {
		return;
	}
	if (!radio_ready()) {
		return;
	}
	switch (what) {
	case TUNE_SEEK_DOWN:
	case TUNE_SEEK_UP:
		if (fmradio_seek(what == TUNE_SEEK_UP)) {
			was_busy = true;
			paint_status();
		}
		break;
	case TUNE_DOWN: {
		int khz = fmradio_khz() - step_khz;
		// Past the bottom of the band to its top, as a seek does: holding
		// one button goes all the way round.
		tune_to(khz < fmradio_min_khz() ? fmradio_max_khz() : khz);
		break;
	}
	case TUNE_UP: {
		int khz = fmradio_khz() + step_khz;
		tune_to(khz > fmradio_max_khz() ? fmradio_min_khz() : khz);
		break;
	}
	}
}

static void step_cb(lv_event_t *e) {
	step_khz = (int)(intptr_t)lv_event_get_user_data(e);
	config_set_int(RADIO_SECTION, "step", step_khz);
	config_save();
	paint_steps();
}

// A tap tunes to the preset, or keeps the station in it when it is empty; a
// long press keeps the station in it whatever it held.
static void preset_cb(lv_event_t *e) {
	lv_obj_t *pill = lv_event_get_current_target(e);
	int slot = -1;
	for (int i = 0; i < PRESET_COUNT; i++) {
		if (preset_pills[i] == pill) {
			slot = i;
		}
	}
	if (slot < 0) {
		return;
	}
	lv_event_code_t code = lv_event_get_code(e);
	if (code == LV_EVENT_PRESSED) {
		preset_long_pressed = false; // a long press that ended in a drag sends no click
		return;
	}
	if (code == LV_EVENT_LONG_PRESSED) {
		preset_long_pressed = true;
	} else if (preset_long_pressed) {
		preset_long_pressed = false; // the release of the long press
		return;
	}
	if (!radio_ready()) {
		return;
	}
	int khz = preset_khz(slot);
	if (code == LV_EVENT_LONG_PRESSED || khz <= 0) {
		preset_store(slot, fmradio_khz());
		gui_notify_popup("fm_radio_preset_saved");
		paint_presets();
		return;
	}
	tune_to(khz);
}

// ---------------------------------------------------------------------------
// building
// ---------------------------------------------------------------------------

static lv_obj_t *tune_button(lv_obj_t *parent, int what, const lv_image_dsc_t *icon, const char *text) {
	lv_obj_t *btn = lv_btn_create(parent);
	lv_obj_set_height(btn, 72);
	lv_obj_set_flex_grow(btn, 1);
	lv_obj_set_style_radius(btn, 0, 0);
	lv_obj_set_style_shadow_width(btn, 0, 0);
	lv_obj_set_style_border_width(btn, 0, 0);
	lv_obj_set_style_pad_all(btn, 0, 0);
	lv_obj_add_event_cb(btn, tune_cb, LV_EVENT_CLICKED, (void *)(intptr_t)what);
	lv_obj_add_event_cb(btn, tune_cb, LV_EVENT_PRESSED, (void *)(intptr_t)what);
	if (what == TUNE_DOWN || what == TUNE_UP) {
		lv_obj_add_event_cb(btn, tune_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)what);
	}
	if (icon) {
		lv_obj_t *image = lv_image_create(btn);
		lv_image_set_src(image, icon);
		lv_obj_add_style(image, &theme_style_icon, 0);
		lv_obj_center(image);
	} else {
		lv_obj_t *label = lv_label_create(btn);
		lv_label_set_text(label, text);
		lv_obj_add_style(label, &theme_style_text, 0);
		lv_obj_set_style_text_font(label, &font_ui_32, 0);
		lv_obj_center(label);
	}
	return btn;
}

static lv_obj_t *plain_box(lv_obj_t *parent, lv_flex_flow_t flow) {
	lv_obj_t *box = lv_obj_create(parent);
	lv_obj_set_size(box, lv_pct(100), LV_SIZE_CONTENT);
	lv_obj_set_style_bg_opa(box, 0, 0);
	lv_obj_set_style_border_width(box, 0, 0);
	lv_obj_set_style_pad_all(box, 0, 0);
	lv_obj_set_scrollable(box, false);
	lv_obj_set_event_bubble(box, true);
	lv_obj_set_flex_flow(box, flow);
	return box;
}

void radiopage_init(gui_config_t *cfg) {
	lv_obj_t *container = settingsrow_page(radiopage_screen, cfg, "fm_radio");

	step_khz = config_get_int(RADIO_SECTION, "step", 100) == 50 ? 50 : 100;
	if (step_khz < fmradio_raster_khz()) {
		step_khz = fmradio_raster_khz();
	}

	power_switch = NULL;
	settingsrow_toggle(container, "fm_radio_power", &power_switch, power_cb);

	// The dial: the frequency large, the unit beside it, and the reception
	// under them.
	lv_obj_t *dial = lv_obj_create(container);
	lv_obj_set_size(dial, lv_pct(100), LV_SIZE_CONTENT);
	theme_menu_item(dial);
	lv_obj_set_style_shadow_width(dial, 0, 0);
	lv_obj_set_style_pad_all(dial, 20, 0);
	lv_obj_set_style_pad_row(dial, 14, 0);
	lv_obj_set_scrollable(dial, false);
	lv_obj_set_event_bubble(dial, true);
	lv_obj_set_flex_flow(dial, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(dial, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

	lv_obj_t *readout = plain_box(dial, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(readout, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
	lv_obj_set_style_pad_column(readout, 10, 0);

	freq_label = lv_label_create(readout);
	lv_obj_add_style(freq_label, &theme_style_text, 0);
	lv_obj_set_style_text_font(freq_label, &font_ui_64_bold, 0);

	unit_label = lv_label_create(readout);
	lv_obj_add_style(unit_label, &theme_style_text_dim, 0);
	lv_obj_set_style_text_font(unit_label, &font_ui_28, 0);
	lv_obj_set_style_pad_bottom(unit_label, 10, 0);
	lv_label_set_text(unit_label, "MHz");

	lv_obj_t *reception = plain_box(dial, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(reception, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_column(reception, 16, 0);

	stereo_label = lv_label_create(reception);
	lv_obj_add_style(stereo_label, &theme_style_text_dim, 0);
	lv_obj_set_style_text_font(stereo_label, &font_ui_22, 0);
	lv_obj_set_style_min_width(stereo_label, 90, 0);
	lv_label_set_text(stereo_label, "");

	signal_bar = lv_bar_create(reception);
	lv_obj_set_height(signal_bar, 10);
	lv_obj_set_flex_grow(signal_bar, 1);
	lv_bar_set_range(signal_bar, 0, 100);
	lv_obj_add_style(signal_bar, &theme_style_slider_track, LV_PART_MAIN);
	lv_obj_add_style(signal_bar, &theme_style_accent_bg, LV_PART_INDICATOR);
	lv_obj_set_style_radius(signal_bar, 0, LV_PART_MAIN);
	lv_obj_set_style_radius(signal_bar, 0, LV_PART_INDICATOR);

	status_label = lv_label_create(dial);
	lv_obj_set_width(status_label, lv_pct(100));
	lv_label_set_long_mode(status_label, LV_LABEL_LONG_WRAP);
	lv_obj_add_style(status_label, &theme_style_text_dim, 0);
	lv_obj_set_style_text_font(status_label, &font_ui_20, 0);
	lv_obj_set_style_text_align(status_label, LV_TEXT_ALIGN_CENTER, 0);

	// Seek down, a step down, a step up, seek up.
	lv_obj_t *tune_row = plain_box(container, LV_FLEX_FLOW_ROW);
	lv_obj_set_style_pad_column(tune_row, 12, 0);
	tune_buttons[0] = tune_button(tune_row, TUNE_SEEK_DOWN, &icon_skip_back, NULL);
	tune_buttons[1] = tune_button(tune_row, TUNE_DOWN, NULL, "\xe2\x88\x92"); // minus sign
	tune_buttons[2] = tune_button(tune_row, TUNE_UP, NULL, "+");
	tune_buttons[3] = tune_button(tune_row, TUNE_SEEK_UP, &icon_skip_forward, NULL);
	paint_tune_buttons();

	lv_obj_t *pills = NULL;
	// A choice of step only where the tuner has a 50 kHz raster: on a coarser
	// one the step is the raster, and there is nothing to choose.
	lv_obj_t *step_card = settingsrow_pills(container, "fm_radio_step", &pills);
	step_pills[0] = settingsrow_pill_text(pills, "0.05 MHz", 50, step_cb);
	step_pills[1] = settingsrow_pill_text(pills, "0.1 MHz", 100, step_cb);
	lv_obj_set_hidden(step_card, fmradio_raster_khz() > 50);
	paint_steps();

	lv_obj_t *preset_card = settingsrow_pills(container, "fm_radio_presets", &pills);
	for (int i = 0; i < PRESET_COUNT; i++) {
		preset_pills[i] = settingsrow_pill_text(pills, "", i, preset_cb);
		lv_obj_set_width(preset_pills[i], lv_pct(30));
		lv_obj_set_style_pad_hor(preset_pills[i], 0, 0);
		lv_obj_add_event_cb(preset_pills[i], preset_cb, LV_EVENT_LONG_PRESSED, NULL);
		lv_obj_add_event_cb(preset_pills[i], preset_cb, LV_EVENT_PRESSED, NULL);
	}
	lv_obj_t *hint = lv_label_create(preset_card);
	lv_obj_set_width(hint, lv_pct(100));
	lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
	lv_obj_add_style(hint, &theme_style_text_dim, 0);
	lv_obj_set_style_text_font(hint, &font_ui_20, 0);
	lv_label_set_text(hint, tr("fm_radio_presets_note"));

	paint_all();
	theme_register_refresh(theme_refresh);

	lv_obj_add_event_cb(radiopage_screen, loaded_cb, LV_EVENT_SCREEN_LOADED, NULL);
	lv_obj_add_event_cb(radiopage_screen, unloaded_cb, LV_EVENT_SCREEN_UNLOADED, NULL);

	poll_timer = lv_timer_create(poll_cb, 500, NULL);
	pagetimer_bind(poll_timer, radiopage_screen, NULL);
}
