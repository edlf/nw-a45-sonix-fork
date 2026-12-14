#ifndef ADB_H
#define ADB_H

#include <stdbool.h>

// ADB. The rootfs runs it (/etc/init.d/S50usb, adb and a network link on the
// one USB gadget); the player only looks.

// True if adbd is currently running.
bool adb_is_running(void);

// What the developer options' switch asks for. Nothing is started or stopped:
// the gadget is the rootfs's. Returns whether adbd is already in the state
// asked for.
bool adb_set_enabled(bool enabled);

#endif /* ADB_H */
