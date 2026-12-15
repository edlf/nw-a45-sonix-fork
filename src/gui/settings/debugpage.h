#ifndef DEBUGPAGE_H
#define DEBUGPAGE_H

#include "src/gui/shell/gui.h"

#include "lvgl/lvgl.h"

// The "Debug" page under Developer options: what the hardware itself reports,
// read once a second while the page is on screen.
//
//   Charger and battery  the BQ24262's power-supply nodes and its registers
//   DAC                  the CXD3778GF: chip, amplifier, clock, the stream
//   PMIC                 the MT6323: chip ID, its AUXADC channels, regulators
//
// Registers come from regmap's debugfs (/sys/kernel/debug/regmap), mounted
// when the page opens if nothing mounted it. Labels are register and signal
// names, deliberately not translated.
extern lv_obj_t *debugpage_screen;

void debugpage_init(gui_config_t *cfg);

#endif /* DEBUGPAGE_H */
