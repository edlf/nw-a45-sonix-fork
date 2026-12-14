#include "systempage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl/lvgl.h"

#include "src/gui/shell/easteregg.h"
#include "src/gui/fonts/fonts.h"
#include "src/gui/settings/settings.h"
#include "src/gui/shell/settingsrow.h"
#include "src/gui/shell/switcher.h"
#include "src/gui/shell/theme.h"
#include "src/system/core/config.h"
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/core/lang.h"
#include "src/system/device/sysinfo.h"
#include "src/system/device/system.h"

lv_obj_t *systempage_screen;
lv_obj_t *sysinfo_screen;

// ---------------------------------------------------------------------------
// storage: internal and microSD card
// ---------------------------------------------------------------------------

// The Adwaita red, from the same palette as the rest of the interface.
#define BAR_RED lv_color_make(224, 27, 36)

// Below this share of free space the bar turns red.
#define STORAGE_LOW_PERCENT 10

typedef struct {
	sysinfo_storage_kind_t kind;
	const char *missing; // tr() key shown when nothing is mounted
	lv_obj_t *value;
	lv_obj_t *bar;
} storage_row_t;

static storage_row_t storage_rows[] = {
	{SYSINFO_STORAGE_INTERNAL, NULL, NULL, NULL},
	{SYSINFO_STORAGE_CARD, "system_no_card", NULL, NULL},
};

#define STORAGE_ROWS (sizeof(storage_rows) / sizeof(storage_rows[0]))

static void storage_row_refresh(storage_row_t *row) {
	if (!row->value || !row->bar) {
		return;
	}

	sysinfo_storage_t usage;
	if (!sysinfo_storage_usage(row->kind, &usage)) {
		// No internal storage means the partition is missing or shared over
		// USB: an em dash, there being nothing to say that fits every case.
		lv_label_set_text(row->value, row->missing ? tr(row->missing) : "\xE2\x80\x94");
		lv_obj_set_hidden(row->bar, true);
		return;
	}

	char used[32], total[32], text[160];
	sysinfo_format_size(usage.used, used, sizeof(used));
	sysinfo_format_size(usage.total, total, sizeof(total));
	// A read-only volume is worth saying here rather than leaving the user to
	// discover it as five separate features that quietly do nothing.
	if (!usage.read_only) {
		snprintf(text, sizeof(text), "%s / %s", used, total);
	} else {
		snprintf(text, sizeof(text), "%s / %s  (%s)", used, total, tr("system_read_only"));
	}
	lv_label_set_text(row->value, text);

	lv_obj_set_hidden(row->bar, false);
	lv_bar_set_value(row->bar, usage.used_percent, LV_ANIM_OFF);

	// Red once free space drops below the threshold. The comparison is integer
	// and multiplies instead of dividing: a percentage computed first would
	// lose exactly the borderline cases, and on a two-terabyte card free * 100
	// still fits comfortably in 64 bits.
	bool low = usage.free * 100 <= usage.total * STORAGE_LOW_PERCENT;
	lv_obj_set_style_bg_color(row->bar, low ? BAR_RED : theme()->accent, LV_PART_INDICATOR);
}

static void storage_refresh(void) {
	for (size_t i = 0; i < STORAGE_ROWS; i++) {
		storage_row_refresh(&storage_rows[i]);
	}
}

// A card with the name on the left, the usage on the right and a bar
// underneath.
static void storage_row_build(lv_obj_t *container, const char *name_key, storage_row_t *row) {
	lv_obj_t *card = lv_obj_create(container);
	lv_obj_set_width(card, lv_pct(100));
	lv_obj_set_height(card, 116);
	theme_menu_item(card);
	lv_obj_set_style_shadow_width(card, 0, 0);
	lv_obj_set_style_pad_hor(card, 20, 0);
	lv_obj_set_style_pad_ver(card, 16, 0);
	lv_obj_set_scrollable(card, false);
	lv_obj_set_clickable(card, false);

	lv_obj_t *name = lv_label_create(card);
	lv_label_set_text(name, tr(name_key));
	lv_obj_add_style(name, &theme_style_text, 0);
	lv_obj_set_style_text_font(name, &font_ui_24, 0);
	lv_obj_align(name, LV_ALIGN_TOP_LEFT, 0, 0);

	row->value = lv_label_create(card);
	lv_obj_add_style(row->value, &theme_style_text_dim, 0);
	lv_obj_set_style_text_font(row->value, &font_ui_20, 0);
	lv_obj_align(row->value, LV_ALIGN_TOP_RIGHT, 0, 0);
	lv_label_set_text(row->value, "");

	row->bar = lv_bar_create(card);
	lv_obj_set_width(row->bar, lv_pct(100));
	lv_obj_set_height(row->bar, 10);
	lv_obj_align(row->bar, LV_ALIGN_BOTTOM_MID, 0, 0);
	lv_bar_set_range(row->bar, 0, 100);
	lv_obj_set_style_radius(row->bar, 0, LV_PART_MAIN);
	lv_obj_set_style_bg_color(row->bar, theme()->text_secondary, LV_PART_MAIN);
	lv_obj_set_style_bg_opa(row->bar, LV_OPA_40, LV_PART_MAIN);
	lv_obj_set_style_radius(row->bar, 0, LV_PART_INDICATOR);
	lv_obj_set_style_bg_color(row->bar, theme()->accent, LV_PART_INDICATOR);
}

// ---------------------------------------------------------------------------
// The two versions, and the five taps
//
// As on Android: developer options stay hidden until the build number is tapped
// five times. Not security -- anyone reading this knows how -- but keeping a
// page that serves two people out of everyone else's way.
// ---------------------------------------------------------------------------

#define DEVOPTIONS_TAPS 5

// The tap from which the remaining count is announced. Nothing is said before
// that, or there would be no discovery left.
#define DEVOPTIONS_HINT_FROM 3

static int build_taps;

bool systempage_devoptions_unlocked(void) { return config_get_int("system", "devoptions_unlocked", 0) != 0; }

static void build_tapped_cb(lv_event_t *e) {
	(void)e;

	if (systempage_devoptions_unlocked()) {
		gui_notify_popup("system_devoptions_already_on");
		return;
	}

	build_taps++;
	int missing = DEVOPTIONS_TAPS - build_taps;

	if (missing > 0) {
		if (build_taps >= DEVOPTIONS_HINT_FROM) {
			char text[96];
			snprintf(text, sizeof(text), tr("system_devoptions_countdown"), missing);
			gui_notify_popup(text);
		}
		return;
	}

	config_set_int("system", "devoptions_unlocked", 1);
	config_save();
	build_taps = 0;

	settings_refresh_devoptions();
	gui_notify_popup("system_devoptions_on");
}

// ---------------------------------------------------------------------------
// building the two pages
// ---------------------------------------------------------------------------

// A card with the name on the left and the value on the right, like any other
// row, but not clickable: the versions and the card usage are information, not
// commands. `value_out` receives the right-hand label.
static lv_obj_t *info_row(lv_obj_t *parent, const char *name, lv_obj_t **value_out) {
	lv_obj_t *row = settingsrow_add(parent, name, value_out, NULL, NULL);
	lv_obj_set_clickable(row, false);
	return row;
}

// The Wi-Fi and Bluetooth addresses: the live one while the radio is on, else
// the one it will be given. An em dash when neither is known.
static lv_obj_t *wifi_mac_value;
static lv_obj_t *bt_mac_value;

static void mac_refresh(void) {
	char mac[24];
	if (wifi_mac_value) {
		lv_label_set_text(wifi_mac_value, sysinfo_wifi_mac(mac, sizeof(mac)) ? mac : "\xE2\x80\x94");
	}
	if (bt_mac_value) {
		lv_label_set_text(bt_mac_value, bluetooth_local_address(mac, sizeof(mac)) ? mac : "\xE2\x80\x94");
	}
}

static void sysinfo_loaded_cb(lv_event_t *e) {
	(void)e;
	// A radio switched on or off since the last opening changes its row.
	mac_refresh();
	// Storage usage changes while the player runs, so it is re-read on every
	// opening, and the tap counters start over.
	storage_refresh();
	build_taps = 0;
	easteregg_reset();
}

// The usage bars are redrawn with the new palette.
static void refresh_theme(void) { storage_refresh(); }

static void build_sysinfo_page(gui_config_t *cfg) {
	lv_obj_t *container = settingsrow_page(sysinfo_screen, cfg, "system_about");

	// --- device and DAC: two read-only rows ---
	// Both come from system-info.json, which is the one place that knows which
	// player this is; neither goes through tr(), a device name and a silicon
	// part number being the same in every language.
	lv_obj_t *device_value = NULL;
	info_row(container, "system_device", &device_value);
	const char *device = sysinfo_device_name();
	lv_label_set_text(device_value, device[0] ? device : "\xE2\x80\x94");

	lv_obj_t *dac_value = NULL;
	info_row(container, "dac", &dac_value);
	const char *dac = sysinfo_dac_info();
	lv_label_set_text(dac_value, dac[0] ? dac : "\xE2\x80\x94");

	// The two radios' addresses. Filled in on every opening (mac_refresh):
	// while a radio is on, the address it is running with is the one shown.
	info_row(container, "system_wifi_mac_address", &wifi_mac_value);
	info_row(container, "system_bluetooth_mac_address", &bt_mac_value);
	mac_refresh();

	// --- storage: value on the right, bar underneath ---
	storage_row_build(container, "system_internal_storage", &storage_rows[0]);
	storage_row_build(container, "system_sd_card", &storage_rows[1]);

	// --- the versions ---
	// The system version carries the thank-you (see easteregg.c), so it stays
	// clickable where the rows above it are not.
	lv_obj_t *os_value = NULL;
	lv_obj_t *os_row = settingsrow_add(container, "system_operating_system_version", &os_value, NULL, NULL);
	const char *os = sysinfo_os_version();
	lv_label_set_text(os_value, os[0] ? os : "\xE2\x80\x94"); // em dash
	easteregg_attach(os_row);

	// The kernel's own release string, not translated: an identifier.
	lv_obj_t *kernel_value = NULL;
	info_row(container, "system_kernel_version", &kernel_value);
	const char *kernel = sysinfo_kernel_version();
	lv_label_set_text(kernel_value, kernel[0] ? kernel : "\xE2\x80\x94");

	// Five taps reveal the developer options.
	lv_obj_t *build_value = NULL;
	settingsrow_add(container, "system_build_number", &build_value, build_tapped_cb, NULL);
	const char *build = sysinfo_build_version();
	lv_label_set_text(build_value, build[0] ? build : "\xE2\x80\x94");

	lv_obj_add_event_cb(sysinfo_screen, sysinfo_loaded_cb, LV_EVENT_SCREEN_LOADED, NULL);
	switcher_attach_back_gesture(sysinfo_screen);
	theme_register_refresh(refresh_theme);
}

void systempage_init(gui_config_t *cfg) {
	// system-info.json was read at startup, before the display: the simulator
	// sizes its window from the model named in it.
	build_sysinfo_page(cfg);

	lv_obj_t *container = settingsrow_page(systempage_screen, cfg, "system");

	settingsrow_add(container, "system_about", NULL, switch_screen_cb, sysinfo_screen);

	switcher_attach_back_gesture(systempage_screen);
}
