#include "usb.h"

#include <stdbool.h>
#include <stdlib.h>

#include "src/system/core/utils.h"

// VBUS detection. Which of these nodes exists and flips to 1 depends on the
// charger driver, so *all* of them are polled and any reading 1 means a cable
// -- the same any-supply logic the battery scan uses.
static const char *const VBUS_CANDIDATES[] = {
	"/sys/class/power_supply/usb/online",
	"/sys/class/power_supply/bq24262-charger/online", // Sony NW-A45
};

bool usb_vbus_present(void) {
	for (size_t i = 0; i < sizeof(VBUS_CANDIDATES) / sizeof(VBUS_CANDIDATES[0]); i++) {
		char *content = read_file_content(VBUS_CANDIDATES[i]);
		if (!content) {
			continue;
		}
		bool on = content[0] == '1';
		free(content);
		if (on) {
			return true;
		}
	}
	return false;
}
