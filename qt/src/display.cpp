// The panel: its size, its touch node, and switching it off (DPMS) through
// the DRM device Qt's eglfs holds.

#include <QByteArray>
#include <QDir>
#include <QGuiApplication>
#include <qpa/qplatformnativeinterface.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <linux/input.h>
#include <unistd.h>

#ifndef SONIX_HOST
#include <xf86drm.h>
#include <xf86drmMode.h>
#endif

extern "C" {
#include "src/system/core/panel.h"
#include "src/system/core/ui.h"
#include "src/system/device/sysinfo.h"
}

static const int PANEL_MIN_WIDTH = 320;
static const int PANEL_MIN_HEIGHT = 480;

extern "C" void panel_size(int *width, int *height)
{
	const sysinfo_model_t *model = sysinfo_model();
	*width = model ? model->panel_width : SYSINFO_PANEL_WIDTH;
	*height = model ? model->panel_height : SYSINFO_PANEL_HEIGHT;
	const char *env = getenv("SONIX_PANEL");
	int w = 0, h = 0;
	if (env && sscanf(env, "%dx%d", &w, &h) == 2 && w > 0 && h > 0) {
		*width = w;
		*height = h;
	}
	if (*width < PANEL_MIN_WIDTH || *height < PANEL_MIN_HEIGHT) {
		*width = SYSINFO_PANEL_WIDTH;
		*height = SYSINFO_PANEL_HEIGHT;
	}
}

// The evdev node that reports multi-touch positions: the panel. Found once,
// before Qt starts (main.cpp hands it to Qt's touch input), and watched by the
// backend for the double-tap wake.
extern "C" const char *panel_touch_device(void)
{
#ifdef SONIX_HOST
	return nullptr;
#else
	static char node[32];
	static bool looked;
	if (looked)
		return node[0] ? node : nullptr;
	looked = true;
	for (int i = 0; i < 16; i++) {
		char path[32];
		snprintf(path, sizeof(path), "/dev/input/event%d", i);
		int fd = open(path, O_RDONLY | O_CLOEXEC);
		if (fd < 0)
			continue;
		unsigned long abs[(ABS_MAX + 1) / (8 * sizeof(long)) + 1] = {};
		const bool mt = ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(abs)), abs) >= 0 &&
				(abs[ABS_MT_POSITION_X / (8 * sizeof(long))] >> (ABS_MT_POSITION_X % (8 * sizeof(long)))) & 1;
		close(fd);
		if (mt) {
			snprintf(node, sizeof(node), "%s", path);
			break;
		}
	}
	return node[0] ? node : nullptr;
#endif
}

extern "C" bool display_set_screen_power(bool on)
{
#ifdef SONIX_HOST
	(void)on;
	return false;
#else
	// eglfs_kms is the DRM master: its descriptor is the one that may change
	// the connector.
	QPlatformNativeInterface *native = QGuiApplication::platformNativeInterface();
	void *res = native ? native->nativeResourceForIntegration("dri_fd") : nullptr;
	const int fd = (int)(qintptr)res;
	if (!res || fd <= 0)
		return false;
	drmModeRes *r = drmModeGetResources(fd);
	if (!r)
		return false;
	bool done = false;
	for (int i = 0; i < r->count_connectors && !done; i++) {
		drmModeConnector *c = drmModeGetConnector(fd, r->connectors[i]);
		if (!c)
			continue;
		if (c->connection == DRM_MODE_CONNECTED) {
			for (int p = 0; p < c->count_props; p++) {
				drmModePropertyRes *prop = drmModeGetProperty(fd, c->props[p]);
				if (prop && strcmp(prop->name, "DPMS") == 0) {
					if (drmModeConnectorSetProperty(fd, c->connector_id, prop->prop_id,
									on ? DRM_MODE_DPMS_ON : DRM_MODE_DPMS_OFF) < 0)
						perror("drm: DPMS");
					done = true;
				}
				drmModeFreeProperty(prop);
				if (done)
					break;
			}
		}
		drmModeFreeConnector(c);
	}
	drmModeFreeResources(r);
	return done;
#endif
}
