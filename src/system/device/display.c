#include "display.h"

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <linux/input.h>
#include <unistd.h>

#ifdef HOST_BUILD
#include <SDL2/SDL.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#endif

#ifndef HOST_BUILD
#include "lvgl/src/indev/lv_indev_private.h"
#endif
#include "src/system/core/config.h"
#include "src/system/core/panel.h"
#include "src/system/device/power.h"
#include "src/system/device/sysinfo.h"
#include "src/system/device/system.h"
#include "src/system/input/keymap.h"

// ---------------------------------------------------------------------------
// Kinetic scroll tuning.
//
// LVGL has kinetic scrolling of its own -- the list glides and brakes when the
// finger lifts -- but with the factory values it is barely noticeable on this
// screen. Two knobs, both per-indev:
//
//   * scroll_throw: the percentage the velocity drops on each frame of the
//     throw animation. The default 10 kills the glide in half a second; at 7
//     it lasts a little longer and travels about 1.4 times as far. Lower than
//     that, a flick sends a long list sailing past what was being looked for.
//   * scroll_limit: how many pixels the finger must move before LVGL calls it
//     a scroll rather than a tap. The default 10 is a lot on a 480x720 panel
//     and the scroll starts late; at 4 the list latches on immediately.
//
// Applied to both the device touch panel and the simulator mouse, so the two
// feel the same.
// ---------------------------------------------------------------------------

#define SCROLL_THROW_DECAY_PCT 7
#define SCROLL_START_LIMIT_PX 4

// ---------------------------------------------------------------------------
// A drag is not a tap.
// ---------------------------------------------------------------------------
//
// LVGL drops the click only when a scrollable container claimed the gesture.
// This drops it for every other drag too: an indev event callback remembers
// where the finger landed and, when SHORT_CLICKED or CLICKED arrives more than
// TAP_SLOP_PX away from there, lv_indev_stop_processing() keeps the object from
// receiving it. RELEASED still arrives, for the handlers that drive a drag.
//
// The distance is from the press point to the release point; the indev
// callback is not offered PRESSING, so the path in between is not seen.
#define TAP_SLOP_PX 12

// Called on every press before the pressed object hears of it (see
// display_set_press_hook).
static void (*press_hook)(void);

void display_set_press_hook(void (*hook)(void)) { press_hook = hook; }

static void tap_guard_cb(lv_event_t *e) {
	lv_indev_t *indev = lv_indev_active();
	if (!indev || lv_indev_get_type(indev) != LV_INDEV_TYPE_POINTER) {
		return;
	}

	// One point for all pointers: there is only ever one pointer pressed.
	static lv_point_t press_at;

	lv_point_t p;
	lv_indev_get_point(indev, &p);

	lv_event_code_t code = lv_event_get_code(e);
	if (code == LV_EVENT_PRESSED) {
		press_at = p;
		if (press_hook) {
			press_hook();
		}
		return;
	}
	if (code != LV_EVENT_SHORT_CLICKED && code != LV_EVENT_CLICKED) {
		return;
	}

	int32_t dx = p.x - press_at.x;
	int32_t dy = p.y - press_at.y;
	if (dx * dx + dy * dy > TAP_SLOP_PX * TAP_SLOP_PX) {
		lv_indev_stop_processing(indev);
	}
}

static void tune_kinetic_scroll(lv_indev_t *indev) {
	if (!indev) {
		return;
	}
	lv_indev_set_scroll_throw(indev, SCROLL_THROW_DECAY_PCT);
	lv_indev_set_scroll_limit(indev, SCROLL_START_LIMIT_PX);
}

// Kinetic scrolling and the tap guard, for the touch panel and the simulator mouse.
static void tune_pointer(lv_indev_t *indev) {
	if (!indev) {
		return;
	}
	tune_kinetic_scroll(indev);
	lv_indev_add_event_cb(indev, tap_guard_cb, LV_EVENT_ALL, NULL);
}

// The NW-A45's panel, which an unknown device-name falls back to as well.
#define SCREEN_WIDTH SYSINFO_PANEL_WIDTH
#define SCREEN_HEIGHT SYSINFO_PANEL_HEIGHT

// The smallest panel the pages can be laid out on. Comfortably under the real
// one: this is not a size anybody should reach, it is the floor under which
// the arithmetic in the pages stops meaning anything.
#define PANEL_MIN_WIDTH 320
#define PANEL_MIN_HEIGHT 480

// The panel size for gui_config_t: SONIX_PANEL ("480x800") when it is set,
// else the model's (sysinfo.h). The framebuffer's size is never used: the
// pages subtract from these unsigned numbers, and an unexpected size wraps
// them.
void panel_size(int *width, int *height) {
	const sysinfo_model_t *model = sysinfo_model();
	*width = model ? model->panel_width : SCREEN_WIDTH;
	*height = model ? model->panel_height : SCREEN_HEIGHT;

	const char *env = getenv("SONIX_PANEL");
	int w = 0, h = 0;
	if (env && sscanf(env, "%dx%d", &w, &h) == 2 && w > 0 && h > 0) {
		*width = w;
		*height = h;
	}

	// Whatever the answer came from, it has to be a panel this interface can be
	// laid out on. The pages subtract a title row and a bar from the height in
	// unsigned arithmetic, so anything shorter than that does not crowd the
	// layout, it wraps: the fallback is the only safe answer.
	if (*width < PANEL_MIN_WIDTH || *height < PANEL_MIN_HEIGHT) {
		printf("panel: %dx%d is too small to lay out, using %dx%d\n", *width, *height, SCREEN_WIDTH, SCREEN_HEIGHT);
		*width = SCREEN_WIDTH;
		*height = SCREEN_HEIGHT;
	}
}

#ifdef HOST_BUILD
static lv_display_t *host_display;

// The keyboard stands in for the buttons on the case: B next, N play/pause,
// M previous.
static const struct {
	SDL_Keycode key;
	int code;
} HOST_BUTTONS[] = {
	{SDLK_p, KEY_POWER},		{SDLK_u, KEY_VOLUMEUP},		{SDLK_i, KEY_VOLUMEDOWN},
	{SDLK_b, KEY_NEXTSONG},		{SDLK_n, KEY_PLAYPAUSE},	{SDLK_m, KEY_PREVIOUSSONG},
};

static int host_key_watch(void *userdata, SDL_Event *event) {
	(void)userdata;
	if (event->type != SDL_KEYDOWN && event->type != SDL_KEYUP) {
		return 1;
	}
	if (event->key.repeat) {
		return 1;
	}
	for (size_t i = 0; i < sizeof(HOST_BUTTONS) / sizeof(HOST_BUTTONS[0]); i++) {
		if (HOST_BUTTONS[i].key == event->key.keysym.sym) {
			input_host_button(HOST_BUTTONS[i].code, event->type == SDL_KEYDOWN);
			break;
		}
	}
	return 1;
}

static lv_display_t *init_host_display(void) {
	int width = 0, height = 0;
	panel_size(&width, &height); // the window is made from it: nothing to ask

	lv_display_t *disp = lv_sdl_window_create(width, height);
	if (!disp) {
		fprintf(stderr, "Error: Failed to create SDL2 window\n");
		return NULL;
	}

	// Non-resizeable, which also makes tiling window managers float it.
	lv_sdl_window_set_resizeable(disp, false);

	// Flushing the backbuffers once here avoids the initial viewport shift.
	SDL_Renderer *renderer = (SDL_Renderer *)lv_sdl_window_get_renderer(disp);
	if (renderer) {
		SDL_RenderClear(renderer);	 // Clear backbuffer state
		SDL_RenderPresent(renderer); // Flush context out to Wayland surface
		SDL_Delay(50);				 // Brief pause to allow the compositor coordinates to settle
	}

	lv_indev_t *mouse = lv_sdl_mouse_create();
	if (mouse) {
		lv_indev_set_display(mouse, disp);
		tune_pointer(mouse);
	}

	host_display = disp;

	lv_indev_t *kbd = lv_sdl_keyboard_create();
	if (kbd) {
		lv_indev_set_display(kbd, disp);
	}

	SDL_AddEventWatch(host_key_watch, NULL);
	fprintf(stderr, "input: keyboard buttons -- p power, u vol+, i vol-, b prev, n play/pause, m next\n");

	return disp;
}

// No panel to re-arm on the host: the SDL window never blanks.
void display_wake_begin(lv_display_t *disp) { (void)disp; }
void display_wake_end(lv_display_t *disp) { (void)disp; }
bool display_set_screen_power(bool on) {
	(void)on;
	return false;
}


// The touch panel on the simulator is the mouse inside the SDL window: there
// is no evdev node.
const char *panel_touch_device(void) { return NULL; }

// There is no framebuffer to read on the simulator, but the SDL renderer can
// be read back. The rest of the path is identical (same copy, same flash, same
// PNG writer); only the source of the pixels differs.
uint16_t *display_capture_frame(int *out_w, int *out_h) {
	SDL_Renderer *renderer = host_display ? (SDL_Renderer *)lv_sdl_window_get_renderer(host_display) : NULL;
	if (!renderer) {
		return NULL;
	}

	int w = 0, h = 0;
	if (SDL_GetRendererOutputSize(renderer, &w, &h) != 0 || w <= 0 || h <= 0) {
		return NULL;
	}

	// A single reused block, the same rule as the framebuffer version below,
	// so callers behave identically in both builds.
	static uint16_t *copy;
	static size_t copy_size;
	size_t want = (size_t)w * (size_t)h * sizeof(uint16_t);
	if (!copy || copy_size != want) {
		free(copy);
		copy = malloc(want);
		copy_size = copy ? want : 0;
	}
	if (!copy) {
		return NULL;
	}
	if (SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_RGB565, copy, w * (int)sizeof(uint16_t)) != 0) {
		fprintf(stderr, "fb: SDL_RenderReadPixels: %s\n", SDL_GetError());
		return NULL;
	}

	if (out_w) {
		*out_w = w;
	}
	if (out_h) {
		*out_h = h;
	}
	return copy;
}
#else
#ifdef SONIX_DRM
// ---------------------------------------------------------------------------
// DRM/KMS, for kernels with no /dev/fb0 (the Walkman's mainline kernel).
//
// The same scheme as the framebuffer below: two RGB565 dumb buffers, LVGL
// draws straight into the one not on screen (DIRECT mode) and the flush of
// the last area page-flips to it. The flush waits for the flip to complete,
// so LVGL never draws into the buffer the panel is still scanning out.
// Screen off and on is the connector's DPMS (display_set_screen_power).
// ---------------------------------------------------------------------------
#include <poll.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm_fourcc.h>

typedef struct {
	uint32_t handle;
	uint32_t fb_id;
	uint32_t pitch;
	size_t size;
	uint8_t *map;
} drm_buf_t;

static int drm_fd = -1;
static drm_buf_t drm_bufs[2];
static int drm_front; // the buffer on screen
static uint32_t drm_crtc_id;
static uint32_t drm_conn_id;
static uint32_t drm_dpms_prop;
static drmModeModeInfo drm_mode;
static bool drm_flip_done;
// The CRTC is set from the GUI thread (flush, wake) and the connector's DPMS
// from power.c's unblank thread.
static pthread_mutex_t drm_lock = PTHREAD_MUTEX_INITIALIZER;

static void drm_flip_handler(int fd, unsigned int seq, unsigned int sec, unsigned int usec, void *data) {
	(void)fd;
	(void)seq;
	(void)sec;
	(void)usec;
	(void)data;
	drm_flip_done = true;
}

static int drm_set_crtc_locked(int buf) {
	return drmModeSetCrtc(drm_fd, drm_crtc_id, drm_bufs[buf].fb_id, 0, 0, &drm_conn_id, 1, &drm_mode);
}

static void drm_show(int buf) {
	pthread_mutex_lock(&drm_lock);
	drm_flip_done = false;
	if (drmModePageFlip(drm_fd, drm_crtc_id, drm_bufs[buf].fb_id, DRM_MODE_PAGE_FLIP_EVENT, NULL) == 0) {
		drmEventContext ev = {.version = 2, .page_flip_handler = drm_flip_handler};
		struct pollfd pfd = {.fd = drm_fd, .events = POLLIN};
		// A flip lands on the next vblank; 100 ms is far beyond any refresh.
		while (!drm_flip_done && poll(&pfd, 1, 100) > 0) {
			drmHandleEvent(drm_fd, &ev);
		}
		if (!drm_flip_done) {
			static bool warned;
			if (!warned) {
				fprintf(stderr, "drm: page flip event did not arrive\n");
				warned = true;
			}
		}
	} else if (drm_set_crtc_locked(buf) < 0) {
		// The CRTC off (screen blanked) refuses flips: set it outright.
		static bool warned;
		if (!warned) {
			perror("drm: drmModeSetCrtc");
			warned = true;
		}
	}
	drm_front = buf;
	pthread_mutex_unlock(&drm_lock);
}

static void drm_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px) {
	(void)area;
	if (lv_display_flush_is_last(disp)) {
		int buf = (px >= drm_bufs[1].map && px < drm_bufs[1].map + drm_bufs[1].size) ? 1 : 0;
		drm_show(buf);
	}
	lv_display_flush_ready(disp);
}

static void drm_free_bufs(void) {
	for (int i = 0; i < 2; i++) {
		drm_buf_t *b = &drm_bufs[i];
		if (b->map) {
			munmap(b->map, b->size);
		}
		if (b->fb_id) {
			drmModeRmFB(drm_fd, b->fb_id);
		}
		if (b->handle) {
			struct drm_mode_destroy_dumb d = {.handle = b->handle};
			drmIoctl(drm_fd, DRM_IOCTL_MODE_DESTROY_DUMB, &d);
		}
		memset(b, 0, sizeof(*b));
	}
}

static bool drm_create_buf(drm_buf_t *b, uint32_t w, uint32_t h) {
	struct drm_mode_create_dumb create = {.width = w, .height = h, .bpp = 16};
	if (drmIoctl(drm_fd, DRM_IOCTL_MODE_CREATE_DUMB, &create) < 0) {
		perror("drm: create dumb buffer");
		return false;
	}
	b->handle = create.handle;
	b->pitch = create.pitch;
	b->size = create.size;

	uint32_t handles[4] = {b->handle}, pitches[4] = {b->pitch}, offsets[4] = {0};
	if (drmModeAddFB2(drm_fd, w, h, DRM_FORMAT_RGB565, handles, pitches, offsets, &b->fb_id, 0) < 0) {
		perror("drm: drmModeAddFB2");
		return false;
	}

	struct drm_mode_map_dumb map = {.handle = b->handle};
	if (drmIoctl(drm_fd, DRM_IOCTL_MODE_MAP_DUMB, &map) < 0) {
		perror("drm: map dumb buffer");
		return false;
	}
	void *mem = mmap(NULL, b->size, PROT_READ | PROT_WRITE, MAP_SHARED, drm_fd, (off_t)map.offset);
	if (mem == MAP_FAILED) {
		perror("drm: mmap");
		return false;
	}
	b->map = mem;
	memset(b->map, 0, b->size);
	return true;
}

// The CRTC that can drive `conn`: its encoder's current one, else the first
// one any of its encoders can use.
static bool drm_pick_crtc(drmModeRes *res, drmModeConnector *conn) {
	if (conn->encoder_id) {
		drmModeEncoder *enc = drmModeGetEncoder(drm_fd, conn->encoder_id);
		if (enc) {
			uint32_t crtc = enc->crtc_id;
			drmModeFreeEncoder(enc);
			if (crtc) {
				drm_crtc_id = crtc;
				return true;
			}
		}
	}
	for (int e = 0; e < conn->count_encoders; e++) {
		drmModeEncoder *enc = drmModeGetEncoder(drm_fd, conn->encoders[e]);
		if (!enc) {
			continue;
		}
		for (int c = 0; c < res->count_crtcs; c++) {
			if (enc->possible_crtcs & (1u << c)) {
				drm_crtc_id = res->crtcs[c];
				drmModeFreeEncoder(enc);
				return true;
			}
		}
		drmModeFreeEncoder(enc);
	}
	return false;
}

// A connected connector with a mode on the open card, and its CRTC.
static bool drm_pick_output(void) {
	drmModeRes *res = drmModeGetResources(drm_fd);
	if (!res) {
		return false;
	}
	bool found = false;
	for (int i = 0; i < res->count_connectors && !found; i++) {
		drmModeConnector *conn = drmModeGetConnector(drm_fd, res->connectors[i]);
		if (!conn) {
			continue;
		}
		if (conn->connection == DRM_MODE_CONNECTED && conn->count_modes > 0 && drm_pick_crtc(res, conn)) {
			drm_conn_id = conn->connector_id;
			drm_mode = conn->modes[0];
			for (int m = 0; m < conn->count_modes; m++) {
				if (conn->modes[m].type & DRM_MODE_TYPE_PREFERRED) {
					drm_mode = conn->modes[m];
					break;
				}
			}
			for (int p = 0; p < conn->count_props; p++) {
				drmModePropertyRes *prop = drmModeGetProperty(drm_fd, conn->props[p]);
				if (prop) {
					if (strcmp(prop->name, "DPMS") == 0) {
						drm_dpms_prop = prop->prop_id;
					}
					drmModeFreeProperty(prop);
				}
			}
			found = true;
		}
		drmModeFreeConnector(conn);
	}
	drmModeFreeResources(res);
	return found;
}

// The first card that can drive a panel. simpledrm (the boot loader's
// framebuffer, handed over to the real driver once that probes) is skipped:
// it cannot flip.
static bool drm_open_card(void) {
	for (int n = 0; n < 4; n++) {
		char node[32];
		snprintf(node, sizeof(node), "/dev/dri/card%d", n);
		int fd = open(node, O_RDWR | O_CLOEXEC);
		if (fd < 0) {
			continue;
		}
		drmVersion *ver = drmGetVersion(fd);
		bool simple = ver && strcmp(ver->name, "simpledrm") == 0;
		if (ver) {
			printf("drm: %s is %s\n", node, ver->name);
			drmFreeVersion(ver);
		}
		drm_fd = fd;
		if (!simple && drm_pick_output()) {
			return true;
		}
		close(fd);
		drm_fd = -1;
	}
	return false;
}

static lv_display_t *try_drm_display(void) {
	if (!drm_open_card()) {
		fprintf(stderr, "drm: no card with a connected panel\n");
		return NULL;
	}
	uint32_t w = drm_mode.hdisplay, h = drm_mode.vdisplay;
	printf("drm: connector %u on CRTC %u, %ux%u@%u\n", drm_conn_id, drm_crtc_id, w, h, drm_mode.vrefresh);

	if (!drm_create_buf(&drm_bufs[0], w, h) || !drm_create_buf(&drm_bufs[1], w, h)) {
		goto fail;
	}
	// LVGL renders with a stride of width * 2.
	if (drm_bufs[0].pitch != w * 2) {
		fprintf(stderr, "drm: buffer pitch %u is not %u\n", drm_bufs[0].pitch, w * 2);
		goto fail;
	}
	if (drm_set_crtc_locked(0) < 0) {
		perror("drm: drmModeSetCrtc");
		goto fail;
	}
	drm_front = 0;

	lv_display_t *disp = lv_display_create((int32_t)w, (int32_t)h);
	if (!disp) {
		goto fail;
	}
	lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
	// LVGL starts drawing into the first buffer it is given: the one not on
	// screen.
	lv_display_set_buffers(disp, drm_bufs[1].map, drm_bufs[0].map, (uint32_t)(w * 2 * h),
						   LV_DISPLAY_RENDER_MODE_DIRECT);
	lv_display_set_flush_cb(disp, drm_flush_cb);
	printf("drm: double-buffered, page flip on vblank (%ux%u)\n", w, h);
	return disp;

fail:
	drm_free_bufs();
	close(drm_fd);
	drm_fd = -1;
	return NULL;
}

#ifdef SONIX_GL
// ---------------------------------------------------------------------------
// OpenGL ES on the GPU (the Walkman's Mali-450, Mesa's lima driver).
//
// LVGL's own DRM driver with its EGL backend, presented by a GBM page flip on
// vblank, and one of LVGL's GL draw units (lv_conf.h picks it):
//
// - OpenGL ES (the default): each task is rendered in software once, kept
//   as a texture and drawn from it on the GPU. Built with LVGL patched
//   (sonix-lvgl's 0001 patch) to cache labels by their text, which upstream
//   renders and uploads again on every frame unless the text is static.
// - NanoVG (SONIX_GL_NANOVG): draws the whole frame on the GPU itself.
//
// Off unless SONIX_GL=1 is in the environment: all of them are slower than
// the CPU. Scrolling the All tracks list, frames a second:
//
//   dumb buffers, software renderer (NEON)          ~48   CPU ~50%
//   NanoVG, as LVGL sets it up (4x multisampling)    ~9   GPU ~90% busy
//   NanoVG, no multisampling, its own edge AA       ~12   GPU ~85% busy
//   LVGL's OpenGL ES draw unit, upstream            ~14   CPU ~75%
//   the same with the label cache (kernel #83)      ~14   CPU ~52%
//
// With the cache the CPU is no longer the limit: the single pixel processor
// runs about 4 jobs of 17 ms each a frame (the unit's render passes), so
// the frame rate stays where it was.
//
// The Mali-450 here has one pixel processor (PP1-3 are fused off) at
// 500 MHz, and NanoVG draws everything with one general fragment shader: a
// full frame takes it 30-40 ms. The OpenGL ES unit does not draw on the GPU
// at all; it renders each task in software and uploads it as a texture, the
// labels with their own text again on every frame.
// ---------------------------------------------------------------------------
#include "lvgl/src/drivers/display/drm/lv_linux_drm_egl_private.h"
#include "lvgl/src/drivers/opengles/lv_opengles_private.h"
#include "lvgl/src/core/lv_global.h"
#include "lvgl/src/draw/lv_draw_private.h"
#include "lvgl/src/display/lv_display_private.h"

static lv_display_t *gl_disp;
static int gl_fd = -1;
static uint32_t gl_conn_id;
static uint32_t gl_dpms_prop;

#if LV_USE_DRAW_NANOVG

// A screenshot: NanoVG draws into the EGL back buffer, which is gone once
// it is swapped, so the frame is read just before, in a flush callback put
// in front of LVGL's (the GL work for the frame is all issued by then).
static lv_display_flush_cb_t gl_flush_lvgl;
static bool gl_capture_wanted;
static bool gl_captured;
static uint8_t *gl_rgba;

static void gl_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map) {
	if (gl_capture_wanted && gl_rgba && lv_display_flush_is_last(disp)) {
		int w = (int)lv_display_get_horizontal_resolution(disp);
		int h = (int)lv_display_get_vertical_resolution(disp);
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, gl_rgba);
		gl_captured = glGetError() == GL_NO_ERROR;
		gl_capture_wanted = false;
	}
	gl_flush_lvgl(disp, area, px_map);
}
#endif

// The card that drives the panel: not simpledrm, not a render-only GPU
// (lima has no connectors). LVGL opens it by path.
static bool gl_pick_card(char *out, size_t out_size) {
	for (int n = 0; n < 4; n++) {
		char node[32];
		snprintf(node, sizeof(node), "/dev/dri/card%d", n);
		int fd = open(node, O_RDWR | O_CLOEXEC);
		if (fd < 0) {
			continue;
		}
		bool usable = false;
		drmVersion *ver = drmGetVersion(fd);
		if (ver && strcmp(ver->name, "simpledrm") != 0) {
			drmModeRes *res = drmModeGetResources(fd);
			usable = res && res->count_connectors > 0 && res->count_crtcs > 0;
			if (res) {
				drmModeFreeResources(res);
			}
		}
		if (ver) {
			drmFreeVersion(ver);
		}
		close(fd);
		if (usable) {
			snprintf(out, out_size, "%s", node);
			return true;
		}
	}
	return false;
}

static lv_display_t *try_gl_display(void) {
	char card[32];
	if (!gl_pick_card(card, sizeof(card))) {
		return NULL;
	}
	lv_display_t *disp = lv_linux_drm_create();
	if (!disp) {
		return NULL;
	}
#if LV_USE_DRAW_NANOVG
	// NanoVG needs a stencil buffer, and the GPU has none with RGB565: the
	// surface is XRGB8888 (8-bit stencil, 4x multisampling).
	lv_display_set_color_format(disp, LV_COLOR_FORMAT_XRGB8888);
#endif
	if (lv_linux_drm_set_file(disp, card, -1) != LV_RESULT_OK) {
		fprintf(stderr, "gl: no EGL display on %s, back to dumb buffers\n", card);
		// EGL keeps a duplicate of the card's file when it fails half way,
		// and with it KMS master: the dumb-buffer path could not set a mode.
		// The duplicate shares the open file, so dropping master here lets go.
		lv_drm_ctx_t *ctx = lv_display_get_driver_data(disp);
		if (ctx && ctx->fd > 0) {
			drmDropMaster(ctx->fd);
		}
		lv_display_delete(disp);
		return NULL;
	}

	lv_drm_ctx_t *ctx = lv_display_get_driver_data(disp);
	gl_fd = ctx->fd;
	gl_conn_id = ctx->drm_connector ? ctx->drm_connector->connector_id : 0;
	drmModeObjectProperties *props = drmModeObjectGetProperties(gl_fd, gl_conn_id, DRM_MODE_OBJECT_CONNECTOR);
	for (uint32_t i = 0; props && i < props->count_props; i++) {
		drmModePropertyRes *prop = drmModeGetProperty(gl_fd, props->props[i]);
		if (prop) {
			if (strcmp(prop->name, "DPMS") == 0) {
				gl_dpms_prop = prop->prop_id;
			}
			drmModeFreeProperty(prop);
		}
	}
	if (props) {
		drmModeFreeObjectProperties(props);
	}

#if LV_USE_DRAW_NANOVG
	gl_flush_lvgl = disp->flush_cb;
	lv_display_set_flush_cb(disp, gl_flush_cb);
#endif

	printf("gl: %s, %dx%d, OpenGL ES: %s on %s\n", card, (int)lv_display_get_horizontal_resolution(disp),
		   (int)lv_display_get_vertical_resolution(disp), (const char *)glGetString(GL_VERSION),
		   (const char *)glGetString(GL_RENDERER));
	gl_disp = disp;
	return disp;
}

static bool gl_set_screen_power(bool on) {
	if (!gl_disp) {
		return false;
	}
	if (gl_dpms_prop &&
		drmModeConnectorSetProperty(gl_fd, gl_conn_id, gl_dpms_prop, on ? DRM_MODE_DPMS_ON : DRM_MODE_DPMS_OFF) < 0) {
		perror("gl: DPMS");
	}
	return true;
}

#if LV_USE_DRAW_NANOVG
// The frame on screen, drawn once more and read back as it is flushed,
// packed to RGB565.
static uint16_t *gl_capture_frame(int *out_w, int *out_h) {
	int w = (int)lv_display_get_horizontal_resolution(gl_disp);
	int h = (int)lv_display_get_vertical_resolution(gl_disp);
	static uint16_t *copy;
	if (!copy) {
		copy = malloc((size_t)w * h * 2);
		gl_rgba = malloc((size_t)w * h * 4);
	}
	if (!copy || !gl_rgba) {
		return NULL;
	}
	gl_capture_wanted = true;
	gl_captured = false;
	lv_obj_invalidate(lv_display_get_screen_active(gl_disp));
	lv_refr_now(gl_disp);
	gl_capture_wanted = false;
	if (!gl_captured) {
		fprintf(stderr, "gl: the frame cannot be read back\n");
		return NULL;
	}
	// RGBA in memory, the bottom row first.
	for (int y = 0; y < h; y++) {
		const uint8_t *row = gl_rgba + (size_t)(h - 1 - y) * w * 4;
		uint16_t *out = copy + (size_t)y * w;
		for (int x = 0; x < w; x++) {
			const uint8_t *p = row + (size_t)x * 4;
			out[x] = (uint16_t)(((p[0] >> 3) << 11) | ((p[1] >> 2) << 5) | (p[2] >> 3));
		}
	}
	if (out_w) {
		*out_w = w;
	}
	if (out_h) {
		*out_h = h;
	}
	return copy;
}
#else
// The frame the GPU composed last, read back from the display's texture
// (the OpenGL ES unit draws into it) through a framebuffer object and packed
// to RGB565.
static uint16_t *gl_capture_frame(int *out_w, int *out_h) {
	int w = (int)lv_display_get_horizontal_resolution(gl_disp);
	int h = (int)lv_display_get_vertical_resolution(gl_disp);
	unsigned int tex = lv_opengles_texture_get_texture_id(gl_disp);
	if (!tex) {
		return NULL;
	}
	static uint16_t *copy;
	static uint8_t *rgba;
	if (!copy) {
		copy = malloc((size_t)w * h * 2);
		rgba = malloc((size_t)w * h * 4);
	}
	if (!copy || !rgba) {
		return NULL;
	}
	GLint old_fbo = 0;
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old_fbo);
	GLuint fbo;
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
	bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	if (ok) {
		glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)old_fbo);
	glDeleteFramebuffers(1, &fbo);
	if (!ok) {
		fprintf(stderr, "gl: the display texture cannot be read back\n");
		return NULL;
	}
	// The texture holds the display as LVGL draws it (BGRA in memory);
	// glReadPixels returns it bottom row first.
	for (int y = 0; y < h; y++) {
		const uint8_t *row = rgba + (size_t)(h - 1 - y) * w * 4;
		uint16_t *out = copy + (size_t)y * w;
		for (int x = 0; x < w; x++) {
			const uint8_t *p = row + (size_t)x * 4;
			out[x] = (uint16_t)(((p[2] >> 3) << 11) | ((p[1] >> 2) << 5) | (p[0] >> 3));
		}
	}
	if (out_w) {
		*out_w = w;
	}
	if (out_h) {
		*out_h = h;
	}
	return copy;
}
#endif

// LVGL's GL draw units claim the draw tasks of any display once they exist:
// the OpenGL ES one, registered at lv_init(), asserts in dispatch() on the
// dumb-buffer fallback (its layer has no texture) and the UI thread never gets
// out of it. Without a GL display they are turned off here, and the software
// renderer gets every task. (NanoVG's is only created with a GL display.)
static int32_t gl_unit_off_dispatch(lv_draw_unit_t *unit, lv_layer_t *layer) {
	(void)unit;
	(void)layer;
	return -1;
}

static int32_t gl_unit_off_evaluate(lv_draw_unit_t *unit, lv_draw_task_t *task) {
	(void)unit;
	(void)task;
	return 0;
}

static void gl_draw_unit_off(void) {
	for (lv_draw_unit_t *u = LV_GLOBAL_DEFAULT()->draw_info.unit_head; u; u = u->next) {
		if (u->name && (strcmp(u->name, "OPENGLES") == 0 || strcmp(u->name, "NANOVG") == 0)) {
			u->dispatch_cb = gl_unit_off_dispatch;
			u->evaluate_cb = gl_unit_off_evaluate;
		}
	}
}
#endif

bool display_set_screen_power(bool on) {
#ifdef SONIX_GL
	if (gl_set_screen_power(on)) {
		return true;
	}
#endif
	if (drm_fd < 0) {
		return false;
	}
	if (drm_dpms_prop) {
		pthread_mutex_lock(&drm_lock);
		if (drmModeConnectorSetProperty(drm_fd, drm_conn_id, drm_dpms_prop,
										on ? DRM_MODE_DPMS_ON : DRM_MODE_DPMS_OFF) < 0) {
			perror("drm: DPMS");
		}
		pthread_mutex_unlock(&drm_lock);
	}
	return true;
}
#else
bool display_set_screen_power(bool on) {
	(void)on;
	return false;
}
#endif

// ---------------------------------------------------------------------------
// Double-buffered framebuffer with page flipping.
//
// LVGL's stock fbdev driver memcpy()s every dirty area straight into the one
// visible buffer, so the panel scans out a half-updated frame and the
// interface tears whenever it moves. Here LVGL draws directly into the
// off-screen half of a double-height framebuffer, refr_sync_areas() keeps the
// two pages coherent, and the flush of the last area pans with
// FBIOPAN_DISPLAY, which the display driver latches on vsync. A framebuffer
// that cannot give two pages falls back to LVGL's plain driver.
// ---------------------------------------------------------------------------

static int fb_fd = -1;
static uint8_t *fb_mem;
static size_t fb_page_size;
static struct fb_var_screeninfo fb_var;

static void fb_pan_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px) {
	(void)area;
	bool second_page = (px >= fb_mem + fb_page_size);

	if (lv_display_flush_is_last(disp)) {
		fb_var.yoffset = second_page ? fb_var.yres : 0;
		if (ioctl(fb_fd, FBIOPAN_DISPLAY, &fb_var) < 0) {
			// One warning, not one per frame.
			static bool warned;
			if (!warned) {
				perror("fb: FBIOPAN_DISPLAY");
				warned = true;
			}
		}
	}
	lv_display_flush_ready(disp);
}

static lv_display_t *try_panned_display(void) {
	fb_fd = open("/dev/fb0", O_RDWR);
	if (fb_fd < 0) {
		perror("fb: /dev/fb0");
		return NULL;
	}

	struct fb_fix_screeninfo fix;
	if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &fb_var) < 0 || ioctl(fb_fd, FBIOGET_FSCREENINFO, &fix) < 0) {
		perror("fb: cannot read the screen info");
		close(fb_fd);
		fb_fd = -1;
		return NULL;
	}

	// Said out loud before anything is decided from it. The panel is the one
	// thing about this device the player cannot work out for itself, it is what
	// the whole interface is then laid out against, and it is the first thing
	// anyone needs when the interface does not appear.
	printf("fb: %ux%u (virtual %ux%u), %u bpp, stride %u, %u bytes of memory\n", fb_var.xres, fb_var.yres,
		   fb_var.xres_virtual, fb_var.yres_virtual, fb_var.bits_per_pixel, fix.line_length, fix.smem_len);

	// LVGL renders with a stride of xres * bytespp; a padded framebuffer line
	// would shear the picture, so refuse and fall back.
	uint32_t bytespp = fb_var.bits_per_pixel / 8;
	if (bytespp != 2 || fix.line_length != fb_var.xres * bytespp) {
		printf("fb: not 16 bits with a tight stride, so no page flipping\n");
		close(fb_fd);
		fb_fd = -1;
		return NULL;
	}

	// Ask for two pages.
	fb_var.yres_virtual = fb_var.yres * 2;
	fb_var.xres_virtual = fb_var.xres;
	fb_var.yoffset = 0;
	if (ioctl(fb_fd, FBIOPUT_VSCREENINFO, &fb_var) < 0) {
		close(fb_fd);
		fb_fd = -1;
		return NULL;
	}
	ioctl(fb_fd, FBIOGET_FSCREENINFO, &fix); // smem_len may have been updated

	fb_page_size = (size_t)fix.line_length * fb_var.yres;
	if ((size_t)fix.smem_len < fb_page_size * 2) {
		printf("fb: %u bytes of memory is under the %zu two pages need, so no page flipping\n", fix.smem_len,
			   fb_page_size * 2);
		close(fb_fd);
		fb_fd = -1;
		return NULL;
	}

	fb_mem = mmap(NULL, fb_page_size * 2, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
	if (fb_mem == MAP_FAILED) {
		close(fb_fd);
		fb_fd = -1;
		return NULL;
	}

	lv_display_t *disp = lv_display_create((int32_t)fb_var.xres, (int32_t)fb_var.yres);
	if (!disp) {
		munmap(fb_mem, fb_page_size * 2);
		close(fb_fd);
		fb_fd = -1;
		return NULL;
	}

	lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
	lv_display_set_buffers(disp, fb_mem, fb_mem + fb_page_size, (uint32_t)fb_page_size,
						   LV_DISPLAY_RENDER_MODE_DIRECT);
	lv_display_set_flush_cb(disp, fb_pan_flush_cb);

	printf("fb: double-buffered, page flip on FBIOPAN_DISPLAY (%ux%u)\n", fb_var.xres, fb_var.yres);
	return disp;
}

// A copy of what the panel is showing right now.
//
// fb_var.yoffset says which of the two pages is on screen, and the flush
// updates it at every swap: zero is the first page, yres the second.
uint16_t *display_capture_frame(int *out_w, int *out_h) {
#ifdef SONIX_GL
	if (gl_disp) {
		return gl_capture_frame(out_w, out_h);
	}
#endif
#ifdef SONIX_DRM
	if (drm_fd >= 0) {
		static uint16_t *drm_copy;
		size_t size = (size_t)drm_mode.hdisplay * drm_mode.vdisplay * 2;
		if (!drm_copy) {
			drm_copy = malloc(size); // kept for the life of the process, as below
		}
		if (!drm_copy) {
			fprintf(stderr, "drm: no memory for the screen copy (%zu bytes)\n", size);
			return NULL;
		}
		memcpy(drm_copy, drm_bufs[drm_front].map, size);
		if (out_w) {
			*out_w = drm_mode.hdisplay;
		}
		if (out_h) {
			*out_h = drm_mode.vdisplay;
		}
		return drm_copy;
	}
#endif
	if (!fb_mem || fb_page_size == 0) {
		return NULL; // plain fbdev fallback, no second page
	}

	// One block, kept for the life of the process instead of allocating one
	// per shot: nearly 700 KB contiguous, which is exactly the request malloc
	// refuses on this device while a decoder is open.
	//
	// The caller must not free it (see screenshot.c): the block stays here.
	static uint16_t *copy;
	static size_t copy_size;
	if (!copy || copy_size != fb_page_size) {
		free(copy);
		copy = malloc(fb_page_size);
		copy_size = copy ? fb_page_size : 0;
	}
	if (!copy) {
		fprintf(stderr, "fb: no memory for the screen copy (%zu bytes)\n", fb_page_size);
		return NULL;
	}

	const uint8_t *page = fb_mem + (fb_var.yoffset ? fb_page_size : 0);
	memcpy(copy, page, fb_page_size);

	if (out_w) {
		*out_w = (int)fb_var.xres;
	}
	if (out_h) {
		*out_h = (int)fb_var.yres;
	}
	return copy;
}

// ---------------------------------------------------------------------------
// Wake-from-blank kick (called by power.c around the wake repaint).
//
// The sysfs blank/unblank cycle tears down the panel's scan-out, and some
// drivers also reset the video mode -- which for the page-flipping display
// means losing the double-height virtual resolution, after which every
// FBIOPAN_DISPLAY to the second page fails and the panel stays black. So on
// wake the mode is put back explicitly (ACTIVATE_NOW | FORCE re-arms scan-out
// even when nothing changed) and the current page is re-panned. The plain
// fbdev fallback has its own mechanism: force_refresh makes its next flush
// issue the same re-arming FBIOPUT_VSCREENINFO.
//
// lv_linux_fbdev_set_force_refresh() must only be called on that fallback: on
// the page-flipping display it dereferences fbdev driver data the display does
// not have, and the SIGSEGV parks the process with the panel dark.
// ---------------------------------------------------------------------------

void display_wake_begin(lv_display_t *disp) {
#ifdef SONIX_GL
	// The panel back on: the CRTC kept its mode and buffer, and the wake
	// repaint flips to the next one.
	if (gl_disp) {
		gl_set_screen_power(true);
		return;
	}
#endif
#ifdef SONIX_DRM
	// Panel up and the CRTC scanning out the current buffer again, before the
	// wake repaint flips to the next one.
	if (drm_fd >= 0) {
		display_set_screen_power(true);
		pthread_mutex_lock(&drm_lock);
		if (drm_set_crtc_locked(drm_front) < 0) {
			perror("drm: drmModeSetCrtc (wake)");
		}
		pthread_mutex_unlock(&drm_lock);
		return;
	}
#endif
	if (fb_fd >= 0) {
		fb_var.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
		if (ioctl(fb_fd, FBIOPUT_VSCREENINFO, &fb_var) < 0) {
			perror("fb: FBIOPUT_VSCREENINFO (wake)");
		}
		if (ioctl(fb_fd, FBIOPAN_DISPLAY, &fb_var) < 0) {
			perror("fb: FBIOPAN_DISPLAY (wake)");
		}
		return;
	}
	lv_linux_fbdev_set_force_refresh(disp, true);
}

void display_wake_end(lv_display_t *disp) {
#ifdef SONIX_GL
	if (gl_disp) {
		return;
	}
#endif
#ifdef SONIX_DRM
	if (drm_fd >= 0) {
		return;
	}
#endif
	if (fb_fd >= 0) {
		return; // the wake repaint's own flush pans to the freshly drawn page
	}
	lv_linux_fbdev_set_force_refresh(disp, false);
}

// The node lv_evdev_create() actually opened. Remembered because the input
// threads must watch exactly that one instead of guessing: touch is event1 on
// this device, but the event0 fallback exists because that is not guaranteed.
static char fb_touch_node[32];

const char *panel_touch_device(void) { return fb_touch_node[0] ? fb_touch_node : NULL; }

// ---------------------------------------------------------------------------
// Taps that come and go between two reads
//
// LVGL's evdev driver drains the panel's queue on every read and keeps only
// where it ended. A tap that starts and ends while the GUI thread is busy --
// a page being built (gui.c, deferred pages), a long redraw -- ends "released"
// and LVGL never sees the press: the tap is simply lost.
//
// So the same panel is opened a second time, and that copy is drained here,
// on the GUI thread, just before LVGL drains its own: every event reaches
// both. When this side saw a finger go down and LVGL is about to report
// "released" without having reported the press, the press is handed to LVGL
// first, where the finger went down, and the release on the read straight
// after it (continue_reading), so the tap lands where it was made. Several
// taps in one busy stretch become one: a second tap would land on whatever
// the first one opened.
//
// Not while LVGL is waiting for a release (lv_indev_wait_release(): the
// panel coming back on, a list being reset under the finger): what was
// touched then is meant to be dropped.
// ---------------------------------------------------------------------------

static lv_indev_read_cb_t touch_evdev_read;
static int touch_latch_fd = -1;
static bool touch_reported_pressed;
static bool touch_release_owed;
static lv_point_t touch_owed_point;

// The second copy's own view of the finger.
static int32_t latch_x, latch_y;
static bool latch_down;
static bool latch_edge_open; // went down, position not complete until SYN_REPORT

// Drains the second copy; true when a finger went down since the last read,
// with where it went down in *press_at.
static bool latch_drain(lv_point_t *press_at) {
	bool pressed = false;
	struct input_event in;
	while (read(touch_latch_fd, &in, sizeof(in)) == (ssize_t)sizeof(in)) {
		bool down = latch_down;
		if (in.type == EV_ABS) {
			if (in.code == ABS_X || in.code == ABS_MT_POSITION_X) {
				latch_x = in.value;
			} else if (in.code == ABS_Y || in.code == ABS_MT_POSITION_Y) {
				latch_y = in.value;
			} else if (in.code == ABS_MT_TRACKING_ID) {
				down = in.value != -1;
			}
		} else if (in.type == EV_KEY && in.code == BTN_TOUCH) {
			down = in.value != 0;
		} else if (in.type == EV_SYN && in.code == SYN_REPORT && latch_edge_open) {
			press_at->x = latch_x;
			press_at->y = latch_y;
			latch_edge_open = false;
			pressed = true;
		}
		if (down && !latch_down) {
			latch_edge_open = true;
		}
		latch_down = down;
	}
	return pressed;
}

static void touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data) {
	if (touch_release_owed) {
		// The second half of a tap that was over before LVGL could see it.
		// The panel's queue is left for the next read.
		touch_release_owed = false;
		touch_reported_pressed = false;
		data->point = touch_owed_point;
		data->state = LV_INDEV_STATE_RELEASED;
		return;
	}

	bool waiting = indev->wait_until_release;
	lv_point_t press_at = {0, 0};
	bool went_down = touch_latch_fd >= 0 && latch_drain(&press_at);

	touch_evdev_read(indev, data);

	if (went_down && !waiting && !touch_reported_pressed && data->state == LV_INDEV_STATE_RELEASED) {
		data->point = press_at;
		data->state = LV_INDEV_STATE_PRESSED;
		data->continue_reading = true;
		touch_owed_point = press_at;
		touch_release_owed = true;
		touch_reported_pressed = true;
		return;
	}
	touch_reported_pressed = data->state == LV_INDEV_STATE_PRESSED;
}

static void keep_quick_taps(lv_indev_t *touch, const char *node) {
	touch_latch_fd = open(node, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (touch_latch_fd < 0) {
		perror("touch: second copy of the panel");
		return;
	}
	touch_evdev_read = touch->read_cb;
	lv_indev_set_read_cb(touch, touch_read_cb);
}

// The touch panel among /dev/input/event*.
//
// Its number is not fixed: it is the order the drivers probed in, and a touch
// controller that comes up late -- the R1's after a firmware update, with its
// loader script broken -- lands on a later one, while event1 goes to a key
// device. Opened as the pointer, that leaves a screen that looks frozen. So
// the panel is recognised by what it reports: absolute coordinates, and
// preferably the "direct" property a touchscreen sets (a touchpad does not).
// The cable remote, which also lives here, is never it.
//
// Waits up to TOUCH_PROBE_WAIT_MS for one to appear, in case it is still
// probing; false when none does.
#define TOUCH_PROBE_WAIT_MS 2000

static bool input_bit(const unsigned long *bits, int bit) {
	return (bits[bit / (8 * (int)sizeof(long))] >> (bit % (8 * (int)sizeof(long)))) & 1UL;
}

static bool find_touch_node(char *out, size_t out_size) {
	for (int waited = 0; waited <= TOUCH_PROBE_WAIT_MS; waited += 100) {
		int fallback = -1;
		for (int n = 0; n < 16; n++) {
			char node[32];
			snprintf(node, sizeof(node), "/dev/input/event%d", n);
			int fd = open(node, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
			if (fd < 0) {
				continue;
			}
			unsigned long types[(EV_MAX + 8 * sizeof(long)) / (8 * sizeof(long))] = {0};
			unsigned long props[(INPUT_PROP_MAX + 8 * sizeof(long)) / (8 * sizeof(long))] = {0};
			char name[64] = {0};
			bool abs = ioctl(fd, EVIOCGBIT(0, sizeof(types)), types) >= 0 && input_bit(types, EV_ABS);
			bool direct = ioctl(fd, EVIOCGPROP(sizeof(props)), props) >= 0 && input_bit(props, INPUT_PROP_DIRECT);
			ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name);
			close(fd);
			if (!abs || strncmp(name, "earpods_", 8) == 0) {
				continue;
			}
			if (direct) {
				snprintf(out, out_size, "%s", node);
				printf("input: %s is the touch panel (%s)\n", node, name);
				return true;
			}
			if (fallback < 0) {
				fallback = n;
			}
		}
		if (fallback >= 0) {
			snprintf(out, out_size, "/dev/input/event%d", fallback);
			printf("input: %s is the touch panel (absolute axes, no direct property)\n", out);
			return true;
		}
		usleep(100 * 1000);
	}
	fprintf(stderr, "input: no touch panel among the event devices\n");
	return false;
}

static lv_display_t *init_target_display(void) {
	lv_display_t *disp = NULL;
#ifdef SONIX_GL
	// The GPU when asked for (SONIX_GL=1; the OpenGL ES section says why not
	// by default)...
	const char *gl = getenv("SONIX_GL");
	if (gl && strcmp(gl, "1") == 0) {
		disp = try_gl_display();
	}
	if (!disp) {
		gl_draw_unit_off();
	}
#endif
#ifdef SONIX_DRM
	// ...KMS dumb buffers where the kernel has KMS, the framebuffer otherwise.
	if (!disp) {
		disp = try_drm_display();
	}
#endif
	// Tear-free page flipping when the framebuffer supports it...
	if (!disp) {
		disp = try_panned_display();
	}

	// ...and LVGL's plain single-buffer driver when it does not.
	if (!disp) {
		fprintf(stderr, "fb: page flipping unavailable, falling back to the plain fbdev driver\n");
		disp = lv_linux_fbdev_create();
		if (!disp) {
			fprintf(stderr, "Error: Failed to create Linux framebuffer display\n");
			return NULL;
		}
		lv_linux_fbdev_set_file(disp, "/dev/fb0");
	}

	// The panel as the kernel describes it, not by its number; event1 and then
	// event0, as before, only when nothing answers to that description.
	char found[sizeof(fb_touch_node)];
	lv_indev_t *touch = NULL;
	if (find_touch_node(found, sizeof(found))) {
		touch = lv_evdev_create(LV_INDEV_TYPE_POINTER, found);
		if (touch) {
			snprintf(fb_touch_node, sizeof(fb_touch_node), "%s", found);
		}
	}
	if (!touch) {
		touch = lv_evdev_create(LV_INDEV_TYPE_POINTER, "/dev/input/event1");
		if (touch) {
			snprintf(fb_touch_node, sizeof(fb_touch_node), "%s", "/dev/input/event1");
		}
	}
	if (!touch) {
		fprintf(stderr, "Warning: Failed to open /dev/input/event1. Trying event0...\n");
		touch = lv_evdev_create(LV_INDEV_TYPE_POINTER, "/dev/input/event0");
		if (touch) {
			snprintf(fb_touch_node, sizeof(fb_touch_node), "%s", "/dev/input/event0");
		}
	}

	if (touch) {
		lv_indev_set_display(touch, disp);
		tune_pointer(touch);
		keep_quick_taps(touch, fb_touch_node);
		printf("Touch screen input driver successfully registered.\n");
	} else {
		fprintf(stderr, "Warning: No touch input device found.\n");
	}

	return disp;
}
#endif

lv_display_t *display_init(void) {
#ifdef HOST_BUILD
	return init_host_display();
#else
	return init_target_display();
#endif
}
