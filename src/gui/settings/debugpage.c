#include "debugpage.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

#include "src/gui/shell/pagetimer.h"
#include "src/gui/shell/settingsrow.h"
#include "src/system/audio/alsa-controls.h"
#include "src/system/audio/fmradio.h"
#include "src/system/audio/usbdac.h"
#include "src/system/core/lang.h"

lv_obj_t *debugpage_screen;

#define REFRESH_MS 1000

#define PSY "/sys/class/power_supply"
#define BATTERY PSY "/battery/"
#define CHARGER PSY "/bq24262-charger/"
#define DEBUGFS "/sys/kernel/debug"
#define REGMAP DEBUGFS "/regmap/"
#define AUXADC "/sys/bus/iio/devices/"
#define PCM_PARAMS "/proc/asound/card0/pcm0p/sub0/hw_params"

#define DASH "\xE2\x80\x94" // em dash: not known

// ---------------------------------------------------------------------------
// reading
// ---------------------------------------------------------------------------

// The file's first line, without its newline. False when it cannot be read.
static bool read_text(const char *path, char *out, size_t size) {
	out[0] = '\0';
	FILE *f = fopen(path, "re");
	if (!f) {
		return false;
	}
	bool ok = fgets(out, (int)size, f) != NULL;
	fclose(f);
	out[strcspn(out, "\r\n")] = '\0';
	return ok;
}

static bool read_long(const char *path, long *out) {
	char buf[32];
	if (!read_text(path, buf, sizeof(buf)) || !buf[0]) {
		return false;
	}
	char *end;
	errno = 0;
	*out = strtol(buf, &end, 10);
	return errno == 0 && end != buf;
}

// The chosen value of a "[a] b c" attribute (charge_behaviour).
static void read_choice(const char *path, char *out, size_t size) {
	char buf[96];
	if (!read_text(path, buf, sizeof(buf))) {
		snprintf(out, size, DASH);
		return;
	}
	char *open = strchr(buf, '['), *close = open ? strchr(open, ']') : NULL;
	if (open && close) {
		*close = '\0';
		snprintf(out, size, "%s", open + 1);
	} else {
		snprintf(out, size, "%s", buf);
	}
}

// One register through regmap's debugfs "registers" file. Each line is
// "<addr>: <value>\n" with both fields padded to a fixed width, so a register
// is a pread at its line, and only that register is read from the chip -- the
// PMIC's map has 32768 of them behind the SoC's wrapper. The line read back
// is checked against the address, in case the map has holes.
typedef struct {
	const char *dev;
	bool probed;
	bool ok;
	int line_len;
	unsigned stride;
} regfile_t;

static void regfile_probe(regfile_t *r) {
	r->probed = true;
	r->ok = false;
	char path[96], buf[64];
	snprintf(path, sizeof(path), REGMAP "%s/registers", r->dev);
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0) {
		return;
	}
	ssize_t n = read(fd, buf, sizeof(buf) - 1);
	close(fd);
	if (n <= 0) {
		return;
	}
	buf[n] = '\0';
	char *nl = strchr(buf, '\n');
	if (!nl) {
		return;
	}
	r->line_len = (int)(nl - buf) + 1;
	unsigned a0, a1, v;
	if (sscanf(buf, "%x: %x", &a0, &v) != 2 || sscanf(nl + 1, "%x: %x", &a1, &v) != 2 || a1 <= a0) {
		return;
	}
	r->stride = a1 - a0;
	r->ok = true;
}

static bool regfile_get(regfile_t *r, unsigned reg, unsigned *val) {
	if (!r->probed) {
		regfile_probe(r);
	}
	if (!r->ok || reg % r->stride) {
		return false;
	}
	char path[96], buf[32];
	snprintf(path, sizeof(path), REGMAP "%s/registers", r->dev);
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0) {
		return false;
	}
	ssize_t n = pread(fd, buf, (size_t)r->line_len, (off_t)(reg / r->stride) * r->line_len);
	close(fd);
	if (n != r->line_len || (size_t)n >= sizeof(buf)) {
		return false;
	}
	buf[n] = '\0';
	unsigned addr;
	return sscanf(buf, "%x: %x", &addr, val) == 2 && addr == reg;
}

static regfile_t charger_regs = {.dev = "2-006b"};
static regfile_t codec_regs = {.dev = "0-004e"};
static regfile_t pmic_regs = {.dev = "1000d000.pwrap"};

// regmap's files live in debugfs, which the root filesystem does not mount.
static void ensure_debugfs(void) {
	struct stat st;
	if (stat(REGMAP, &st) == 0) {
		return;
	}
	if (mount("debugfs", DEBUGFS, "debugfs", 0, NULL) != 0 && errno != EBUSY) {
		fprintf(stderr, "debugpage: mount debugfs: %s\n", strerror(errno));
	}
	charger_regs.probed = codec_regs.probed = pmic_regs.probed = false;
}

// The MT6323's AUXADC as iio:deviceN, found by name once.
static char auxadc_dir[96];

static void find_auxadc(void) {
	auxadc_dir[0] = '\0';
	DIR *d = opendir(AUXADC);
	if (!d) {
		return;
	}
	struct dirent *e;
	while ((e = readdir(d)) != NULL) {
		char path[160], name[48];
		snprintf(path, sizeof(path), AUXADC "%.60s/name", e->d_name);
		if (read_text(path, name, sizeof(name)) && strcmp(name, "mt6323-auxadc") == 0) {
			snprintf(auxadc_dir, sizeof(auxadc_dir), AUXADC "%.60s/", e->d_name);
			break;
		}
	}
	closedir(d);
}

// A channel in mV: raw x scale.
static bool auxadc_mv(int channel, double *mv) {
	if (!auxadc_dir[0]) {
		return false;
	}
	char path[160], buf[32];
	long raw;
	snprintf(path, sizeof(path), "%sin_voltage%d_raw", auxadc_dir, channel);
	if (!read_long(path, &raw)) {
		return false;
	}
	snprintf(path, sizeof(path), "%sin_voltage%d_scale", auxadc_dir, channel);
	if (!read_text(path, buf, sizeof(buf))) {
		return false;
	}
	*mv = (double)raw * strtod(buf, NULL);
	return true;
}

// ---------------------------------------------------------------------------
// rows
// ---------------------------------------------------------------------------

// A read-only row: the name is a signal or register name and is not
// translated; the value is on the right.
static lv_obj_t *info(lv_obj_t *parent, const char *label) {
	lv_obj_t *value = NULL;
	lv_obj_t *row = settingsrow_add(parent, "", &value, NULL, NULL);
	lv_obj_set_clickable(row, false);
	lv_label_set_text(settingsrow_name_label(row), label);
	lv_label_set_text(value, DASH);
	return value;
}

// Only when it changed, so a page refreshed every second redraws only what
// moved.
static void set_value(lv_obj_t *label, const char *text) {
	if (label && strcmp(lv_label_get_text(label), text) != 0) {
		lv_label_set_text(label, text);
	}
}

// --- charger and battery ---

static lv_obj_t *bat_status, *bat_health, *bat_capacity, *bat_voltage, *chg_input, *chg_ilimit, *chg_ichg, *chg_vreg,
	*chg_iterm, *chg_limit, *chg_behaviour, *ic_state, *ic_ce, *ic_vbreg, *ic_ts, *ic_regs;

static void psy_value(lv_obj_t *label, const char *path, long div, const char *unit) {
	char text[48];
	long v;
	if (read_long(path, &v)) {
		snprintf(text, sizeof(text), "%ld %s", v / div, unit);
	} else {
		snprintf(text, sizeof(text), DASH);
	}
	set_value(label, text);
}

static void psy_text(lv_obj_t *label, const char *path) {
	char text[48];
	if (!read_text(path, text, sizeof(text)) || !text[0]) {
		snprintf(text, sizeof(text), DASH);
	}
	set_value(label, text);
}

static void refresh_charger(void) {
	char text[96];
	long v;

	psy_text(bat_status, BATTERY "status");
	psy_text(bat_health, BATTERY "health");
	psy_value(bat_capacity, BATTERY "capacity", 1, "%");
	psy_value(bat_voltage, BATTERY "voltage_now", 1000, "mV");
	if (read_long(CHARGER "online", &v)) {
		set_value(chg_input, v ? "USB" : "None");
	} else {
		set_value(chg_input, DASH);
	}
	psy_value(chg_ilimit, CHARGER "input_current_limit", 1000, "mA");
	psy_value(chg_ichg, BATTERY "constant_charge_current", 1000, "mA");
	psy_value(chg_vreg, BATTERY "constant_charge_voltage", 1000, "mV");
	psy_value(chg_iterm, BATTERY "charge_term_current", 1000, "mA");
	psy_value(chg_limit, BATTERY "charge_control_end_threshold", 1, "%");
	read_choice(BATTERY "charge_behaviour", text, sizeof(text));
	set_value(chg_behaviour, text);

	// The chip's own registers (BQ24262 datasheet; field names as the driver).
	unsigned r[7];
	bool ok = true;
	for (unsigned i = 0; i < 7 && ok; i++) {
		ok = regfile_get(&charger_regs, i, &r[i]);
	}
	if (!ok) {
		set_value(ic_state, DASH);
		set_value(ic_ce, DASH);
		set_value(ic_vbreg, DASH);
		set_value(ic_ts, DASH);
		set_value(ic_regs, "no regmap");
		return;
	}
	static const char *const STAT[] = {"Ready", "Charging", "Done", "Fault"};
	unsigned stat = (r[0] >> 4) & 3, fault = r[0] & 7;
	if (fault) {
		snprintf(text, sizeof(text), "%s, fault %u", STAT[stat], fault);
	} else {
		snprintf(text, sizeof(text), "%s", STAT[stat]);
	}
	set_value(ic_state, text);
	set_value(ic_ce, (r[1] & 0x02) ? "Held off" : "Enabled");
	snprintf(text, sizeof(text), "%u mV", 3500 + 20 * ((r[2] >> 2) & 0x3f));
	set_value(ic_vbreg, text);
	if (!(r[6] & 0x08)) {
		snprintf(text, sizeof(text), "Off");
	} else {
		static const char *const TS[] = {"Normal", "Hot or cold", "Cool", "Warm"};
		snprintf(text, sizeof(text), "%s", TS[(r[6] >> 1) & 3]);
	}
	set_value(ic_ts, text);
	snprintf(text, sizeof(text), "%02x %02x %02x %02x %02x %02x %02x", r[0], r[1], r[2], r[3], r[4], r[5], r[6]);
	set_value(ic_regs, text);
}

// --- DAC ---

static lv_obj_t *dac_chip, *dac_amp, *dac_clock, *dac_stream, *dac_volume, *dac_gain, *dac_playvol, *dac_tuner,
	*dac_usb;

// The stream as ALSA has it: "S32_LE, 44100 Hz, 2 ch", or Closed.
static void stream_text(char *out, size_t size) {
	FILE *f = fopen(PCM_PARAMS, "re");
	if (!f) {
		snprintf(out, size, DASH);
		return;
	}
	char line[96], format[32] = "", rate[32] = "", channels[8] = "";
	bool closed = false;
	while (fgets(line, sizeof(line), f)) {
		line[strcspn(line, "\r\n")] = '\0';
		if (strcmp(line, "closed") == 0) {
			closed = true;
		} else {
			sscanf(line, "format: %31s", format);
			sscanf(line, "rate: %31s", rate);
			sscanf(line, "channels: %7s", channels);
		}
	}
	fclose(f);
	if (closed || !format[0]) {
		snprintf(out, size, "Closed");
	} else {
		snprintf(out, size, "%s, %s Hz, %s ch", format, rate, channels);
	}
}

static void refresh_dac(void) {
	char text[96];
	unsigned id, rev, v;

	if (regfile_get(&codec_regs, 0x00, &id) && regfile_get(&codec_regs, 0x01, &rev)) {
		snprintf(text, sizeof(text), "ID 0x%02x, rev 0x%02x", id, rev);
		set_value(dac_chip, text);
	} else {
		set_value(dac_chip, "no regmap");
	}
	// HPOUT2_CTRL1: LDO (bits 1:0) and driver (bits 3:2) of the headphone amp.
	if (regfile_get(&codec_regs, 0x67, &v)) {
		snprintf(text, sizeof(text), "%s (0x%02x)", (v & 0x0c) ? "On" : "Off", v);
		set_value(dac_amp, text);
	} else {
		set_value(dac_amp, DASH);
	}
	// OSC_SEL bit 4: the 48 kHz family's crystal.
	if (regfile_get(&codec_regs, 0x05, &v)) {
		set_value(dac_clock, (v & 0x10) ? "48 kHz family" : "44.1 kHz family");
	} else {
		set_value(dac_clock, DASH);
	}
	if (regfile_get(&codec_regs, 0x25, &v)) {
		snprintf(text, sizeof(text), "0x%02x", v);
		set_value(dac_playvol, text);
	} else {
		set_value(dac_playvol, DASH);
	}

	stream_text(text, sizeof(text));
	set_value(dac_stream, text);
	snprintf(text, sizeof(text), "%d %%", get_volume_percent());
	set_value(dac_volume, text);
	int mode = alsa_gain_mode();
	set_value(dac_gain, alsa_gain_mode_count() > 0 ? alsa_gain_mode_name(mode) : DASH);
	set_value(dac_tuner, fmradio_is_on() ? "On" : "Off");

	usbdac_state_t dac;
	usbdac_get_state(&dac);
	if (!dac.active) {
		snprintf(text, sizeof(text), "Off");
	} else if (!dac.streaming) {
		snprintf(text, sizeof(text), "On, idle");
	} else {
		snprintf(text, sizeof(text), "%s, %d Hz", dac.mode[0] ? dac.mode : "PCM", dac.sample_rate);
	}
	set_value(dac_usb, text);
}

// --- PMIC ---

// The MT6323 AUXADC channels, by the IIO channel number (dt-bindings).
static const struct {
	int channel;
	const char *name;
} ADC_CHANNELS[] = {
	{7, "BATSNS (battery)"}, {6, "ISENSE"},		 {4, "VCDT (charger in)"}, {5, "BATON1 (battery NTC)"},
	{2, "BAT_TEMP"},		 {3, "CHIP_TEMP"},	 {0, "BATON2"},			   {1, "CH6"},
	{8, "ACCDET"},
};
#define ADC_COUNT (sizeof(ADC_CHANNELS) / sizeof(ADC_CHANNELS[0]))

static lv_obj_t *pmic_cid;
static lv_obj_t *adc_values[ADC_COUNT];
static lv_obj_t *pmic_container;

// One row per regulator, built when the page opens: some appear only once
// their module loads.
#define REG_MAX 48
static int reg_count;
static char reg_dirs[REG_MAX][24];
static lv_obj_t *reg_rows[REG_MAX];
static lv_obj_t *reg_values[REG_MAX];

static int reg_number(const char *name) { return atoi(name + strlen("regulator.")); }

static int compare_regs(const void *a, const void *b) {
	return reg_number((const char *)a) - reg_number((const char *)b);
}

static void build_regulator_rows(void) {
	for (int i = 0; i < reg_count; i++) {
		lv_obj_delete(reg_rows[i]);
	}
	reg_count = 0;

	DIR *d = opendir("/sys/class/regulator");
	if (!d) {
		return;
	}
	struct dirent *e;
	while ((e = readdir(d)) != NULL && reg_count < REG_MAX) {
		if (strncmp(e->d_name, "regulator.", 10) == 0) {
			snprintf(reg_dirs[reg_count++], sizeof(reg_dirs[0]), "%.23s", e->d_name);
		}
	}
	closedir(d);
	qsort(reg_dirs, (size_t)reg_count, sizeof(reg_dirs[0]), compare_regs);

	int kept = 0;
	for (int i = 0; i < reg_count; i++) {
		char path[96], name[48];
		snprintf(path, sizeof(path), "/sys/class/regulator/%.23s/name", reg_dirs[i]);
		if (!read_text(path, name, sizeof(name)) || strcmp(name, "regulator-dummy") == 0) {
			continue;
		}
		memmove(reg_dirs[kept], reg_dirs[i], sizeof(reg_dirs[0]));
		lv_obj_t *value = info(pmic_container, name);
		reg_rows[kept] = lv_obj_get_parent(value);
		reg_values[kept] = value;
		kept++;
	}
	reg_count = kept;
}

static void refresh_pmic(void) {
	char text[64];
	unsigned v;

	if (regfile_get(&pmic_regs, 0x0100, &v)) {
		snprintf(text, sizeof(text), "0x%04x", v);
		set_value(pmic_cid, text);
	} else {
		set_value(pmic_cid, "no regmap");
	}

	for (size_t i = 0; i < ADC_COUNT; i++) {
		double mv;
		if (auxadc_mv(ADC_CHANNELS[i].channel, &mv)) {
			snprintf(text, sizeof(text), "%.0f mV", mv);
		} else {
			snprintf(text, sizeof(text), DASH);
		}
		set_value(adc_values[i], text);
	}

	for (int i = 0; i < reg_count; i++) {
		char path[96], state[24];
		long uv, users = 0;
		snprintf(path, sizeof(path), "/sys/class/regulator/%.23s/microvolts", reg_dirs[i]);
		bool has_uv = read_long(path, &uv);
		snprintf(path, sizeof(path), "/sys/class/regulator/%.23s/state", reg_dirs[i]);
		// "on"/"off"; nothing for a regulator that does not report it (a
		// GPIO or fixed one).
		char st[8] = "";
		if (read_text(path, state, sizeof(state))) {
			if (strcmp(state, "enabled") == 0) {
				snprintf(st, sizeof(st), "on, ");
			} else if (strcmp(state, "disabled") == 0) {
				snprintf(st, sizeof(st), "off, ");
			}
		}
		snprintf(path, sizeof(path), "/sys/class/regulator/%.23s/num_users", reg_dirs[i]);
		read_long(path, &users);
		const char *noun = users == 1 ? "user" : "users";
		if (has_uv) {
			snprintf(text, sizeof(text), "%ld.%03ld V, %s%ld %s", uv / 1000000, (uv / 1000) % 1000, st, users, noun);
		} else {
			snprintf(text, sizeof(text), "%s%ld %s", st, users, noun);
		}
		set_value(reg_values[i], text);
	}
}

// ---------------------------------------------------------------------------
// page
// ---------------------------------------------------------------------------

static void refresh(void) {
	refresh_charger();
	refresh_dac();
	refresh_pmic();
}

static void timer_cb(lv_timer_t *timer) {
	(void)timer;
	if (lv_screen_active() == debugpage_screen) {
		refresh();
	}
}

static void loaded_cb(lv_event_t *e) {
	(void)e;
	ensure_debugfs();
	if (!auxadc_dir[0]) {
		find_auxadc();
	}
	build_regulator_rows();
	refresh();
}

void debugpage_init(gui_config_t *cfg) {
	lv_obj_t *c = settingsrow_page(debugpage_screen, cfg, "debug");

	settingsrow_heading(c, "debug_charger");
	bat_status = info(c, "Status");
	bat_health = info(c, "Health");
	bat_capacity = info(c, "Capacity");
	bat_voltage = info(c, "Battery voltage");
	chg_input = info(c, "Input");
	chg_ilimit = info(c, "Input current limit");
	chg_ichg = info(c, "Charge current");
	chg_vreg = info(c, "Charge voltage");
	chg_iterm = info(c, "Termination current");
	chg_limit = info(c, "Charge limit");
	chg_behaviour = info(c, "Charge behaviour");
	ic_state = info(c, "IC status");
	ic_ce = info(c, "IC charging (CE)");
	ic_vbreg = info(c, "IC VBREG");
	ic_ts = info(c, "IC TS");
	ic_regs = info(c, "IC registers 00-06");

	settingsrow_heading(c, "dac");
	dac_chip = info(c, "CXD3778GF");
	dac_amp = info(c, "Headphone amp");
	dac_clock = info(c, "Clock");
	dac_stream = info(c, "Stream");
	dac_volume = info(c, "Volume");
	dac_gain = info(c, "Gain mode");
	dac_playvol = info(c, "PLAYVOL (0x25)");
	dac_tuner = info(c, "FM tuner path");
	dac_usb = info(c, "USB DAC");

	settingsrow_heading(c, "debug_pmic");
	pmic_cid = info(c, "MT6323 CID");
	for (size_t i = 0; i < ADC_COUNT; i++) {
		adc_values[i] = info(c, ADC_CHANNELS[i].name);
	}
	pmic_container = c; // the regulators follow, built when the page opens

	lv_obj_add_event_cb(debugpage_screen, loaded_cb, LV_EVENT_SCREEN_LOADED, NULL);

	lv_timer_t *timer = lv_timer_create(timer_cb, REFRESH_MS, NULL);
	pagetimer_bind(timer, debugpage_screen, NULL);
}
