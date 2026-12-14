#ifndef RADIOPAGE_H
#define RADIOPAGE_H

#include "src/gui/shell/gui.h"

#include "lvgl/lvgl.h"

// The FM radio, on the Walkman only (see fmradio.h). The radio plays while
// this page is on screen: arriving switches it on and pauses the music,
// leaving switches it off. The last station and six presets are kept in the
// config, section "radio".
extern lv_obj_t *radiopage_screen;

void radiopage_init(gui_config_t *cfg);

#endif /* RADIOPAGE_H */
