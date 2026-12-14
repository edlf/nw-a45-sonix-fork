#include "main_menu.h"

#include <stdint.h>

#include "src/gui/shell/gridpage.h"
#include "src/gui/shell/gui.h"
#include "src/gui/shell/icons.h"
#include "src/gui/audio/radiopage.h"
#include "src/gui/library/filespage.h"
#include "src/gui/library/music.h"
#include "src/gui/settings/musicsettings.h"
#include "src/gui/settings/settings.h"
#include "src/gui/wireless/wireless.h"
#include "src/gui/shell/switcher.h"

#include "lvgl/lvgl.h"
#include "src/system/audio/fmradio.h"


lv_obj_t *main_menu_screen;

void main_menu_init(gui_config_t *cfg) {
	// Music opens with the card out or at a computer, and says so on its own
	// page.
	grid_entry_t entries[] = {
		{"music", &icon_menu_music, &music_screen, NULL},
		// The sound settings; the library and playback ones stay behind the
		// Music section's gear.
		{"audio_settings", &icon_menu_audio_settings, &audiosettings_screen, NULL},
		// An action rather than a screen: the listing is read when the page is
		// entered, so a card that changed under the player shows what is on it
		// now.
		{"file_explorer", &icon_menu_file_explorer, NULL, filespage_open},
		{"wireless", &icon_menu_wireless, &wireless_screen, NULL},
		{"settings", &icon_menu_settings, &settings_screen, NULL},
		// The FM tuner: the last tile, taken out below when there is none.
		{"fm_radio", &icon_menu_radio, &radiopage_screen, NULL},
	};
	int count = (int)(sizeof(entries) / sizeof(entries[0]));

	if (!fmradio_available()) {
		count--; // the radio tile, which is the last
	}

	gridpage_build(main_menu_screen, cfg, entries, count, 2, 3, false);
}
