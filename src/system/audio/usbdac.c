#include "usbdac.h"

#include <errno.h>
#include <spawn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "src/system/audio/audio.h"
#include "src/system/audio/fmradio.h"
#include "src/system/bluetooth/btreceiver.h"
#include "src/system/core/config.h"
#include "src/system/device/system.h"

#define USBMODE_BIN "/usr/sbin/usbmode"
#define USBMODE_STATE "/run/usbmode"
#define BRIDGE_STATUS "/run/usb-dac.status"
#define CHARGE_BEHAVIOUR "/sys/class/power_supply/battery/charge_behaviour"

// How long the player's own stream is given to close before the mode goes on
// anyway: a paused track lets go at once, a gapless hold within a second.
#define RELEASE_WAIT_MS 3000

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static bool busy;		 // the worker is running usbmode
static bool busy_stopping; // ...to turn the mode off
static char error[128];	 // the last failure, cleared by the next attempt
static unsigned bumps;	 // folded into the serial for changes not in the files

// ---------------------------------------------------------------------------
// reading the state
// ---------------------------------------------------------------------------

// The first line of a small file, without its newline. Empty when absent.
static void read_line(const char *path, char *out, size_t size) {
	out[0] = '\0';
	FILE *f = fopen(path, "re");
	if (!f) {
		return;
	}
	if (fgets(out, (int)size, f)) {
		out[strcspn(out, "\r\n")] = '\0';
	}
	fclose(f);
}

static bool mode_is_dac(void) {
	char mode[32];
	read_line(USBMODE_STATE, mode, sizeof(mode));
	return strcmp(mode, "dac") == 0;
}

// The bridge's key=value status. Absent between streams on an older bridge, or
// before it first writes: read as idle.
static void read_bridge(usbdac_state_t *st) {
	FILE *f = fopen(BRIDGE_STATUS, "re");
	if (!f) {
		return;
	}
	char line[128];
	while (fgets(line, sizeof(line), f)) {
		line[strcspn(line, "\r\n")] = '\0';
		char *eq = strchr(line, '=');
		if (!eq) {
			continue;
		}
		*eq = '\0';
		const char *val = eq + 1;
		if (strcmp(line, "state") == 0) {
			st->streaming = strcmp(val, "streaming") == 0;
		} else if (strcmp(line, "rate") == 0) {
			st->sample_rate = atoi(val);
		} else if (strcmp(line, "mode") == 0 && strcmp(val, "-") != 0) {
			snprintf(st->mode, sizeof(st->mode), "%s", val);
		}
	}
	fclose(f);
	if (!st->streaming) {
		st->sample_rate = 0;
		st->mode[0] = '\0';
	}
}

void usbdac_get_state(usbdac_state_t *out) {
	memset(out, 0, sizeof(*out));
	pthread_mutex_lock(&lock);
	out->starting = busy && !busy_stopping;
	out->stopping = busy && busy_stopping;
	snprintf(out->error, sizeof(out->error), "%s", error);
	pthread_mutex_unlock(&lock);

	out->active = mode_is_dac();
	if (out->active) {
		read_bridge(out);
	}
}

bool usbdac_is_active(void) { return mode_is_dac(); }

unsigned usbdac_serial(void) {
	usbdac_state_t st;
	usbdac_get_state(&st);
	// FNV-1a over what the page shows: cheap, and equal only when nothing it
	// draws has changed.
	unsigned h = 2166136261u;
	const unsigned char *p = (const unsigned char *)&st;
	for (size_t i = 0; i < sizeof(st); i++) {
		h = (h ^ p[i]) * 16777619u;
	}
	pthread_mutex_lock(&lock);
	h ^= bumps;
	pthread_mutex_unlock(&lock);
	return h;
}

// ---------------------------------------------------------------------------
// charging
// ---------------------------------------------------------------------------

static int charging_cache = -1; // -1 = not read from config yet

bool usbdac_charging_enabled(void) {
	if (charging_cache < 0) {
		charging_cache = config_get_bool("usb", "dac_charge_disable", false) ? 0 : 1;
	}
	return charging_cache == 1;
}

// Holds the charge off (or lets it go) at the charger. The cable keeps
// supplying the player either way.
static void charger_hold(bool hold) {
	FILE *f = fopen(CHARGE_BEHAVIOUR, "we");
	if (f) {
		fputs(hold ? "inhibit-charge" : "auto", f);
		if (fclose(f) != 0) {
			fprintf(stderr, "usbdac: charge_behaviour: %s\n", strerror(errno));
		}
	}
	// With the charge held off the battery icon must stop claiming it charges.
	system_suppress_charging(hold);
}

static void apply_charging(void) {
	bool hold = mode_is_dac() && !usbdac_charging_enabled();
	charger_hold(hold);
	printf("usbdac: charging %s\n", hold ? "held off" : "allowed");
}

void usbdac_set_charging(bool enabled) {
	charging_cache = enabled ? 1 : 0;
	config_set_bool("usb", "dac_charge_disable", !enabled);
	config_save();
	apply_charging();
}

void usbdac_init(void) {
	if (mode_is_dac()) {
		printf("usbdac: DAC mode was left on\n");
		apply_charging();
	}
}

// ---------------------------------------------------------------------------
// switching
// ---------------------------------------------------------------------------

// Runs `usbmode <mode>` and waits for it. Its output goes to our log.
extern char **environ;

static int run_usbmode(const char *mode) {
	// posix_spawn rather than fork: no copy of a large, threaded process.
	char *const argv[] = {(char *)"usbmode", (char *)mode, NULL};
	pid_t pid;
	int err = posix_spawn(&pid, USBMODE_BIN, NULL, NULL, argv, environ);
	if (err != 0) {
		return err == ENOENT ? 127 : -1;
	}
	int status = 0;
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
	}
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void set_error(const char *text) {
	pthread_mutex_lock(&lock);
	snprintf(error, sizeof(error), "%s", text ? text : "");
	bumps++;
	pthread_mutex_unlock(&lock);
}

// Everything that could be holding the codec lets go of it: the bridge opens
// hw:0,0 itself when the host starts, and one PCM takes one writer.
static void release_codec(void) {
	audio_stop();
	if (fmradio_is_on()) {
		fmradio_stop();
	}
	if (btreceiver_is_active()) {
		btreceiver_stop();
	}
	for (int waited = 0; audio_device_is_open() && waited < RELEASE_WAIT_MS; waited += 50) {
		usleep(50 * 1000);
	}
	if (audio_device_is_open()) {
		fprintf(stderr, "usbdac: the player's stream is still open, going on anyway\n");
	}
}

static void *start_worker(void *arg) {
	(void)arg;
	release_codec();
	int rc = run_usbmode("dac");
	if (rc != 0 || !mode_is_dac()) {
		fprintf(stderr, "usbdac: usbmode dac failed (%d)\n", rc);
		set_error(rc == 127 ? "usbmode is missing from this system" : "Could not start DAC mode");
	} else {
		printf("usbdac: on\n");
		apply_charging();
	}
	pthread_mutex_lock(&lock);
	busy = false;
	bumps++;
	pthread_mutex_unlock(&lock);
	return NULL;
}

static void *stop_worker(void *arg) {
	(void)arg;
	int rc = run_usbmode("adb");
	if (rc != 0) {
		// usbmode falls back to adb by itself when a mode fails; anything
		// else is in the log.
		fprintf(stderr, "usbdac: usbmode adb returned %d\n", rc);
	}
	// The charger back, whatever the mode ended as.
	charger_hold(false);
	printf("usbdac: off\n");
	pthread_mutex_lock(&lock);
	busy = false;
	bumps++;
	pthread_mutex_unlock(&lock);
	return NULL;
}

static bool spawn(void *(*fn)(void *), bool stopping) {
	pthread_mutex_lock(&lock);
	if (busy) {
		pthread_mutex_unlock(&lock);
		return false;
	}
	busy = true;
	busy_stopping = stopping;
	error[0] = '\0';
	bumps++;
	pthread_mutex_unlock(&lock);

	pthread_t t;
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
	int err = pthread_create(&t, &attr, fn, NULL);
	pthread_attr_destroy(&attr);
	if (err != 0) {
		pthread_mutex_lock(&lock);
		busy = false;
		pthread_mutex_unlock(&lock);
		set_error("Could not start DAC mode");
		return false;
	}
	return true;
}

bool usbdac_start(void) {
	if (mode_is_dac()) {
		return true;
	}
	return spawn(start_worker, false);
}

void usbdac_stop(void) {
	if (!mode_is_dac()) {
		return;
	}
	spawn(stop_worker, true);
}
