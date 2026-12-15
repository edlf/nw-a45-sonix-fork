#ifndef GUI_MOREPAGE_H
#define GUI_MOREPAGE_H

#include "src/gui/shell/gui.h"

#include "lvgl/lvgl.h"

// The More page: a tile of the main menu.
//
// The main menu has six places and not one more -- a 2x3 grid filling the
// screen -- so one of them is the door to everything that does not fit: the
// USB DAC and the file manager, and whatever comes next.
//
// It is a section page like Music and Wireless: same grid, same tiles, same
// size.

extern lv_obj_t *morepage_screen;

void morepage_init(gui_config_t *cfg);

#endif /* GUI_MOREPAGE_H */
