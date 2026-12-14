#ifndef SYSINFO_H
#define SYSINFO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// What the information page has to show: the version numbers, and how much
// space is left on the card.

// ---------------------------------------------------------------------------
// versions
// ---------------------------------------------------------------------------
//
// Not compiled into the binary but read from /usr/resource/sonix/components/system-info.json, a
// text file next to the language directory:
//
//     {
//         "device-name": "Sony NW-A45",
//         "dac-info": "Sony CXD3778GF",
//         "OS_version": "1.0",
//         "Build_version": "182"
//     }
//
// This way updating the build number does not mean rebuilding, and whoever
// assembles a firmware image can write it from the build script. A missing or
// unreadable file is not an error: the entries show a dash.

// Rereads the file. Called once at startup; the functions below do not touch
// the disk.
void sysinfo_load(void);

// "" when the file is missing or does not carry the key.
const char *sysinfo_os_version(void);
const char *sysinfo_build_version(void);

// The running kernel's release, as uname -r gives it ("6.18.1-sonix"). Asked
// of the kernel rather than written into system-info.json, so a kernel flashed
// on its own still shows its own number. "" if uname() fails.
const char *sysinfo_kernel_version(void);

// The name of the player, verbatim from the file: "Sony NW-A45". "" when the
// file does not say.
const char *sysinfo_device_name(void);

// The converter, verbatim from the file, for the information page to print.
// The player never decides anything by it.
const char *sysinfo_dac_info(void);

// ---------------------------------------------------------------------------
// the model
// ---------------------------------------------------------------------------
//
// The panel is written here rather than read from the framebuffer: the pages
// subtract from screen_height in unsigned arithmetic, and a display driver can
// report another size until it is set up (panel_size() in display.c). The
// simulator is laid out at the same size.
#define SYSINFO_PANEL_WIDTH 480
#define SYSINFO_PANEL_HEIGHT 800

typedef struct {
	const char *name; // as written in system-info.json
	int panel_width;
	int panel_height;
} sysinfo_model_t;

// The entry for the name in the file, or NULL when the file says nothing or
// names a player this binary does not know. This binary is the Sony NW-A45's
// (mainline kernel: CXD3778GF, BQ24262, MUSB) and knows no other.
const sysinfo_model_t *sysinfo_model(void);

// The Wi-Fi address in use: wlan0's own while the interface is there. Upper
// case. False when it is not known.
bool sysinfo_wifi_mac(char *out, size_t size);

// ---------------------------------------------------------------------------
// storage: the internal music partition and the microSD card
// ---------------------------------------------------------------------------

typedef struct {
	bool present;	 // false when nothing of that kind is mounted
	bool read_only;	 // mounted read-only (a card the kernel gave up writing to)
	uint64_t total;	 // bytes
	uint64_t used;	 // bytes
	uint64_t free;	 // bytes available to this process, not counting reserved
	int used_percent; // 0..100, rounded
} sysinfo_storage_t;

typedef enum {
	SYSINFO_STORAGE_INTERNAL, // the eMMC music partition, <root>/internal
	SYSINFO_STORAGE_CARD,	  // every other mount below the root: the microSD card
} sysinfo_storage_kind_t;

// The rootfs mounts each volume in its own directory below storage_sd_root()
// (/media/internal, /media/mmcblk1p1, ...); this measures the mounts of one
// kind, summed should a card carry more than one partition. False when none is
// mounted or none can be queried.
bool sysinfo_storage_usage(sysinfo_storage_kind_t kind, sysinfo_storage_t *out);

// "12.3 GB", "512 MB", "48 KB". Decimal point rather than comma: it is the same
// string in every language and does not pass through tr().
void sysinfo_format_size(uint64_t bytes, char *out, size_t out_size);

#endif /* SYSINFO_H */
