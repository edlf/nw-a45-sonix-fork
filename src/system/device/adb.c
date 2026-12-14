#include "adb.h"

#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// True when a pid names a process that has already exited and is only waiting
// to be collected.
//
// A dead child keeps its entry in /proc, name and all, until somebody waits
// for it, so matching on the name alone answers "running" for a process that
// is gone.
//
// The state is the field after the command in /proc/<pid>/stat, and the
// command is in parentheses and may contain one itself -- hence the last
// bracket rather than the first.
static bool process_is_zombie(const char *pid) {
	char path[320];
	snprintf(path, sizeof(path), "/proc/%.32s/stat", pid);

	FILE *f = fopen(path, "r");
	if (!f) {
		return false;
	}

	char line[512];
	bool zombie = false;
	if (fgets(line, sizeof(line), f)) {
		const char *close = strrchr(line, ')');
		if (close && close[1] == ' ') {
			zombie = (close[2] == 'Z');
		}
	}
	fclose(f);
	return zombie;
}

// How many live processes run under this name (zombies left out): pidof, from
// /proc rather than from another fork.
static int scan_processes(const char *name) {
	DIR *proc = opendir("/proc");
	if (!proc) {
		return 0;
	}

	int count = 0;
	struct dirent *de;

	while ((de = readdir(proc)) != NULL) {
		if (de->d_name[0] < '0' || de->d_name[0] > '9') {
			continue; // not a pid
		}

		char path[320];
		snprintf(path, sizeof(path), "/proc/%s/comm", de->d_name);

		FILE *f = fopen(path, "r");
		if (!f) {
			continue;
		}

		char comm[64] = "";
		bool match = false;
		if (fgets(comm, sizeof(comm), f)) {
			comm[strcspn(comm, "\r\n")] = '\0';
			match = (strcmp(comm, name) == 0);
		}
		fclose(f);

		// The second read costs one open, and only for the entry that matched.
		if (!match || process_is_zombie(de->d_name)) {
			continue;
		}
		count++;
	}

	closedir(proc);
	return count;
}

static bool process_running(const char *name) { return scan_processes(name) > 0; }

bool adb_is_running(void) { return process_running("adbd"); }

// The USB gadget (adb + a network link, /etc/init.d/S50usb) is the rootfs's:
// it is what the device is debugged through, and nothing here starts or stops
// it. The switch only shows whether adbd runs.
bool adb_set_enabled(bool enabled) {
	printf("adb: the USB gadget belongs to S50usb on this device; not %s it\n", enabled ? "starting" : "stopping");
	return adb_is_running() == enabled;
}
