// Screenshots: the window as drawn, to <card>/Screenshots as PNG. The picture
// is taken on the interface thread and written on a thread of its own.

#include "app.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QQuickWindow>

#include <atomic>
#include <thread>

extern "C" {
#include "src/system/core/config.h"
#include "src/system/core/ui.h"
#include "src/system/device/screenshot.h"
#include "src/system/device/system.h"
}

static const char *SCREENSHOT_DIR = "Screenshots";
static std::atomic<bool> g_busy{ false };

extern "C" bool screenshot_enabled(void)
{
	return config_get_bool("system", "screenshots", false);
}

extern "C" void screenshot_set_enabled(bool enabled)
{
	config_set_bool("system", "screenshots", enabled);
	config_save();
}

extern "C" const char *screenshot_folder_name(void)
{
	return SCREENSHOT_DIR;
}

static void take(const QString &to)
{
	QQuickWindow *w = App::instance()->window();
	if (!w) {
		g_busy = false;
		return;
	}
	const QImage img = w->grabWindow();
	if (img.isNull()) {
		ui_notify_popup(to.isEmpty() ? "screenshot_unavailable" : "");
		g_busy = false;
		return;
	}
	if (to.isEmpty())
		emit App::instance()->screenshotTaken();

	QString path = to;
	if (path.isEmpty()) {
		const char *root = storage_sd_root();
		if (!root || !*root) {
			ui_notify_popup("screenshot_failed_no_card");
			g_busy = false;
			return;
		}
		const QString dir = QString::fromUtf8(root) + QLatin1Char('/') + QLatin1String(SCREENSHOT_DIR);
		if (!QDir().mkpath(dir)) {
			ui_notify_popup("screenshot_failed");
			g_busy = false;
			return;
		}
		const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
		path = dir + QStringLiteral("/screenshot-") + stamp + QStringLiteral(".png");
		for (int n = 1; QFile::exists(path) && n < 100; n++)
			path = dir + QStringLiteral("/screenshot-%1-%2.png").arg(stamp).arg(n);
	}
	std::thread([img, path, quiet = !to.isEmpty()] {
		const QString part = path + QStringLiteral(".part");
		if (img.save(part, "PNG") && QFile::rename(part, path)) {
			printf("screenshot: %s\n", qPrintable(path));
		} else {
			QFile::remove(part);
			printf("screenshot: cannot write %s\n", qPrintable(path));
			if (!quiet)
				ui_notify_popup("screenshot_failed");
		}
		g_busy = false;
	}).detach();
}

static bool claim()
{
	bool expected = false;
	if (!g_busy.compare_exchange_strong(expected, true)) {
		printf("screenshot: one is already in progress, skipping this one\n");
		return false;
	}
	return true;
}

extern "C" void screenshot_request(void)
{
	if (!claim())
		return;
	QMetaObject::invokeMethod(App::instance(), [] { take(QString()); }, Qt::QueuedConnection);
}

extern "C" void screenshot_request_to(const char *path)
{
	if (!path || !claim())
		return;
	const QString to = QString::fromUtf8(path);
	QMetaObject::invokeMethod(App::instance(), [to] { take(to); }, Qt::QueuedConnection);
}
