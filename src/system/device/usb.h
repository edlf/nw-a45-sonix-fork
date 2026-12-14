#ifndef USB_H
#define USB_H

#include <stdbool.h>

// True while a cable is supplying VBUS (a PC or a charger). Read straight
// from the power-supply nodes, so it is current rather than cached.
bool usb_vbus_present(void);

#endif /* USB_H */
