#pragma once

#include <QString>

// Settings that act on the backend, applied once at startup: the sound
// (before the volume is restored) and the power manager (after power_init).
void services_apply_audio();
void services_apply_power();
// The screen-off timeout from the config, into the power manager.
void services_apply_screen_off();
// The output routing watch and the library's boot check.
void services_start(const QString &cardRoot);
