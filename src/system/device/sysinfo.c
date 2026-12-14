#include "sysinfo.h"

#include "src/system/core/respath.h"
#include "src/system/device/system.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>

#define SYSINFO_FILE SONIX_RESOURCE_DIR "/components/system-info.json"

static char os_version[64];
static char build_version[64];
static char device_name[64];
static char dac_info[96];

static const sysinfo_model_t MODELS[] = {
	{
		// The Sony NW-A45 on a mainline kernel (the walkman Buildroot tree).
		.name = "Sony NW-A45",
		.panel_width = SYSINFO_PANEL_WIDTH,
		.panel_height = SYSINFO_PANEL_HEIGHT,
	},
};

// ---------------------------------------------------------------------------
// the version file
// ---------------------------------------------------------------------------

// Case-insensitive strstr. Needed because the key name is typed by hand by
// whoever assembles the firmware image, and "os_version" instead of
// "OS_version" would leave the page showing two dashes and no explanation.
// (strcasestr exists but is a GNU extension needing a feature-test macro; ten
// lines cost less.)
static const char *find_nocase(const char *haystack, const char *needle) {
	size_t n = strlen(needle);
	if (n == 0) {
		return haystack;
	}
	for (const char *p = haystack; *p; p++) {
		size_t i = 0;
		while (i < n && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
			i++;
		}
		if (i == n) {
			return p;
		}
	}
	return NULL;
}

// A miniature JSON reader, deliberately so: it looks for "key", then the colon,
// then the string that follows. It handles no numbers, nesting or escape
// sequences, and does not need to -- the file is defined here and holds two
// strings. All it has to do is survive a badly written file: on anything
// unexpected the field stays empty and the page shows a dash.
static bool json_string_field(const char *text, const char *key, char *out, size_t out_size) {
	out[0] = '\0';

	// The key in quotes, so "Build_version" is not matched inside a longer key
	// that contains it.
	char quoted[64];
	if (snprintf(quoted, sizeof(quoted), "\"%s\"", key) >= (int)sizeof(quoted)) {
		return false;
	}

	const char *p = find_nocase(text, quoted);
	if (!p) {
		return false;
	}
	p += strlen(quoted);

	while (*p && isspace((unsigned char)*p)) {
		p++;
	}
	if (*p != ':') {
		return false;
	}
	p++;
	while (*p && isspace((unsigned char)*p)) {
		p++;
	}
	if (*p != '"') {
		return false;
	}
	p++;

	const char *end = strchr(p, '"');
	if (!end) {
		return false;
	}

	size_t len = (size_t)(end - p);
	if (len >= out_size) {
		len = out_size - 1;
	}
	memcpy(out, p, len);
	out[len] = '\0';
	return true;
}

void sysinfo_load(void) {
	os_version[0] = '\0';
	build_version[0] = '\0';
	device_name[0] = '\0';
	dac_info[0] = '\0';

	FILE *f = fopen(SYSINFO_FILE, "rb");
	if (!f) {
		printf("sysinfo: %s missing, versions not available\n", SYSINFO_FILE);
		return;
	}

	// The file is a handful of lines; anything longer is not the expected file
	// and gets truncated without ceremony.
	char buf[1024];
	size_t n = fread(buf, 1, sizeof(buf) - 1, f);
	fclose(f);
	buf[n] = '\0';

	// The names the file uses, matched case-insensitively by find_nocase.
	json_string_field(buf, "OS_version", os_version, sizeof(os_version));
	json_string_field(buf, "Build_version", build_version, sizeof(build_version));
	json_string_field(buf, "device-name", device_name, sizeof(device_name));
	json_string_field(buf, "dac-info", dac_info, sizeof(dac_info));

	printf("sysinfo: device '%s' (%s), system '%s', build '%s'\n", device_name,
		   sysinfo_model() ? "known" : "NOT a model this build knows", os_version, build_version);
}

const char *sysinfo_os_version(void) { return os_version; }
const char *sysinfo_build_version(void) { return build_version; }

const char *sysinfo_kernel_version(void) {
	static char release[sizeof(((struct utsname *)0)->release)];
	if (!release[0]) {
		struct utsname u;
		if (uname(&u) == 0)
			snprintf(release, sizeof(release), "%s", u.release);
	}
	return release;
}
const char *sysinfo_device_name(void) { return device_name; }
const char *sysinfo_dac_info(void) { return dac_info; }

// Matched without regard to case: the name is typed by hand into a text file.
const sysinfo_model_t *sysinfo_model(void) {
	if (!device_name[0]) {
		return NULL;
	}
	for (size_t i = 0; i < sizeof(MODELS) / sizeof(MODELS[0]); i++) {
		if (strcasecmp(device_name, MODELS[i].name) == 0) {
			return &MODELS[i];
		}
	}
	return NULL;
}

// ---------------------------------------------------------------------------
// space on the internal storage and the card
// ---------------------------------------------------------------------------

// Adds one mounted filesystem's figures to `out`. False when it cannot be read.
static bool storage_add(const char *dir, bool read_only, sysinfo_storage_t *out) {
	struct statvfs st;
	if (statvfs(dir, &st) != 0) {
		return false;
	}

	// f_frsize is the block size f_blocks is counted in; f_bsize is the
	// preferred I/O size and not the same thing, even though they match on many
	// filesystems. Some leave f_frsize at zero.
	uint64_t unit = st.f_frsize ? (uint64_t)st.f_frsize : (uint64_t)st.f_bsize;
	if (unit == 0 || st.f_blocks == 0) {
		return false;
	}

	uint64_t total = (uint64_t)st.f_blocks * unit;
	// f_bfree counts reserved blocks too, f_bavail only those an ordinary
	// process can really use. For "how much is left" f_bavail is the honest
	// answer; used space is measured against f_bfree, or the figures would not
	// add up to the total.
	uint64_t used = total - (uint64_t)st.f_bfree * unit;
	if (used > total) {
		used = total;
	}

	out->present = true;
	out->read_only = out->read_only || read_only || (st.f_flag & ST_RDONLY);
	out->total += total;
	out->used += used;
	out->free += (uint64_t)st.f_bavail * unit;
	return true;
}

// Whether a /proc/mounts options field says "ro".
static bool options_read_only(const char *opts) {
	return strcmp(opts, "ro") == 0 || strncmp(opts, "ro,", 3) == 0 || strstr(opts, ",ro,") != NULL;
}

bool sysinfo_storage_usage(sysinfo_storage_kind_t kind, sysinfo_storage_t *out) {
	if (!out) {
		return false;
	}
	memset(out, 0, sizeof(*out));

	const char *root = storage_sd_root();
	if (!root || !root[0]) {
		return false;
	}
	// While the card is shared with a computer, or after it was pulled, its
	// mount can linger for a moment; the storage layer knows before
	// /proc/mounts does.
	if (kind == SYSINFO_STORAGE_CARD && !storage_card_attached()) {
		return false;
	}

	// The root itself is a plain directory on the root filesystem: statvfs()
	// on it would measure the system partition. Only the mounts below it count.
	size_t root_len = strlen(root);
	while (root_len > 1 && root[root_len - 1] == '/') {
		root_len--;
	}

	FILE *f = fopen("/proc/mounts", "re");
	if (f) {
		char line[512];
		while (fgets(line, sizeof(line), f)) {
			char dev[128], dir[256], type[64], opts[256];
			if (sscanf(line, "%127s %255s %63s %255s", dev, dir, type, opts) != 4) {
				continue;
			}
			if (strncmp(dir, root, root_len) != 0 || dir[root_len] != '/') {
				continue;
			}
			const char *name = dir + root_len + 1;
			if (!name[0] || strchr(name, '/')) {
				continue; // only the volumes themselves, not mounts inside them
			}
			bool internal = strcmp(name, "internal") == 0;
			if (internal != (kind == SYSINFO_STORAGE_INTERNAL)) {
				continue;
			}
			storage_add(dir, options_read_only(opts), out);
		}
		fclose(f);
	}

#ifdef HOST_BUILD
	// On a PC the "card" is usually a plain directory with nothing mounted
	// below it: measure the directory itself.
	if (!out->present && kind == SYSINFO_STORAGE_CARD) {
		storage_add(root, false, out);
	}
#endif

	if (!out->present) {
		return false;
	}
	out->used_percent = (int)((out->used * 100 + out->total / 2) / out->total);
	if (out->used_percent > 100) {
		out->used_percent = 100;
	}
	return true;
}

void sysinfo_format_size(uint64_t bytes, char *out, size_t out_size) {
	const uint64_t KB = 1024;
	const uint64_t MB = KB * 1024;
	const uint64_t GB = MB * 1024;

	if (bytes >= GB) {
		// One decimal: "58.9 GB" says what is needed, "58.94 GB" does not.
		unsigned long long whole = bytes / GB;
		unsigned long long tenths = ((bytes % GB) * 10) / GB;
		snprintf(out, out_size, "%llu.%llu GB", whole, tenths);
	} else if (bytes >= MB) {
		snprintf(out, out_size, "%llu MB", (unsigned long long)((bytes + MB / 2) / MB));
	} else {
		snprintf(out, out_size, "%llu KB", (unsigned long long)((bytes + KB / 2) / KB));
	}
}

// ---------------------------------------------------------------------------
// radio address
// ---------------------------------------------------------------------------

bool sysinfo_wifi_mac(char *out, size_t size) {
	FILE *f = fopen("/sys/class/net/wlan0/address", "r");
	if (f) {
		char line[32] = "";
		bool got = fgets(line, sizeof(line), f) != NULL;
		fclose(f);
		line[strcspn(line, "\r\n")] = '\0';
		if (got && strlen(line) == 17) {
			for (char *c = line; *c; c++) {
				*c = (char)toupper((unsigned char)*c);
			}
			snprintf(out, size, "%s", line);
			return true;
		}
	}
	return false;
}
