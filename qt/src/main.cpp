// Sonix Player, Qt Quick interface: start-up.
//
// The order is the LVGL player's (src/main.c at the port): settings and text
// first, then the window, then the card and everything kept on it, the radios,
// the playback state, and last the power manager. Comments there say why each
// step is where it is; the ones here say what differs.

#include "app.h"
#include "registry.h"
#include "artprovider.h"
#include "iconprovider.h"
#include "library.h"
#include "librarymodel.h"
#include "player.h"
#include "services.h"
#include "settings.h"
#include "status.h"
#include "translator.h"

#include <QDir>
#include <QImage>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QQmlContext>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>

#include <csignal>
#include <QSocketNotifier>
#include <sys/eventfd.h>
#include <cstdio>
#include <cstdlib>
#include <pthread.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <unistd.h>

extern "C" {
#include "src/system/audio/alsa-controls.h"
#include "src/system/audio/audio.h"
#include "src/system/audio/eq.h"
#include "src/system/audio/usbaudio.h"
#include "src/system/audio/usbdac.h"
#include "src/system/audio/waveform.h"
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/bluetooth/btlog.h"
#include "src/system/bluetooth/btplayer.h"
#include "src/system/core/config.h"
#include "src/system/core/guard.h"
#include "src/system/core/lang.h"
#include "src/system/core/logging.h"
#include "src/system/core/panel.h"
#include "src/system/core/respath.h"
#include "src/system/core/ui.h"
#include "src/system/device/clock.h"
#include "src/system/device/power.h"
#include "src/system/device/sysinfo.h"
#include "src/system/device/system.h"
#include "src/system/input/keymap.h"
#include "src/system/library/library.h"
#include "src/system/library/playlists.h"
#include "src/system/net/tls.h"
#include "src/system/net/wifi.h"
#include "src/system/playback/device_state.h"
#include "src/system/playback/playlist.h"
#include "src/system/playback/sleeptimer.h"
}

// The device's real-time throttling, at most nine tenths of each period: one
// real-time thread that stops blocking must not hold the core for good.
static void limit_realtime_share()
{
#ifndef SONIX_HOST
	auto readLong = [](const char *path) {
		long v = 0;
		if (FILE *f = fopen(path, "r")) {
			if (fscanf(f, "%ld", &v) != 1)
				v = 0;
			fclose(f);
		}
		return v;
	};
	const long period = readLong("/proc/sys/kernel/sched_rt_period_us");
	const long runtime = readLong("/proc/sys/kernel/sched_rt_runtime_us");
	if (period <= 0)
		return;
	const long wanted = period / 10 * 9;
	if (runtime >= 0 && runtime <= wanted)
		return;
	if (FILE *f = fopen("/proc/sys/kernel/sched_rt_runtime_us", "w")) {
		fprintf(f, "%ld", wanted);
		fclose(f);
	}
#endif
}

// What a reboot, a SIGINT or a SIGTERM does before the process ends: the databases
// closed and the card unmounted.
static void release_for_reboot()
{
	storage_wait_for_repair();
	device_state_remember_flush();
	clock_shutdown();
	power_screen_off();
	storage_release_for_shutdown();
	sync();
}

void sonix_reboot()
{
	printf("power: rebooting\n");
	power_note("reboot", "power menu");
	release_for_reboot();
	signal(SIGTERM, SIG_DFL); // as power_shutdown(): nothing left to save
	// Through init, so the daemons stop and the file systems are put away;
	// the syscall only if init never gets there.
	int rc = system("reboot");
	(void)rc;
	sleep(8);
	reboot(RB_AUTOBOOT);
}

#ifdef SONIX_HOST
// The folder that stands in for the memory card: SONIX_SD_ROOT, else the
// Music folder.
static QString host_card_root()
{
	const QByteArray forced = qgetenv("SONIX_SD_ROOT");
	if (!forced.isEmpty())
		return QString::fromUtf8(forced);
	return QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
}
#endif

// Qt's platform: eglfs on the panel through KMS, with touch from the panel's
// own node (and nothing else: the keys are the backend's).
static void setup_platform()
{
#ifndef SONIX_HOST
	qputenv("QT_QPA_PLATFORM", qgetenv("QT_QPA_PLATFORM").isEmpty() ? "eglfs" : qgetenv("QT_QPA_PLATFORM"));
	if (qgetenv("QT_QPA_EGLFS_INTEGRATION").isEmpty())
		qputenv("QT_QPA_EGLFS_INTEGRATION", "eglfs_kms");
	qputenv("QT_QPA_EGLFS_HIDECURSOR", "1");
	qputenv("QT_QPA_EGLFS_DISABLE_INPUT", "1");
	if (const char *touch = panel_touch_device())
		qputenv("QT_QPA_GENERIC_PLUGINS", QByteArray("evdevtouch:") + touch);
	if (qgetenv("QT_QPA_FONTDIR").isEmpty())
		qputenv("QT_QPA_FONTDIR", SONIX_RESOURCE_DIR "/fonts");
	// The display is the card with connectors; lima's render-only card has
	// none.
	if (qgetenv("QT_QPA_EGLFS_KMS_CONFIG").isEmpty()) {
		QDir drm(QStringLiteral("/sys/class/drm"));
		for (const QString &entry : drm.entryList({ QStringLiteral("card*-*") })) {
			const QString card = entry.section(QLatin1Char('-'), 0, 0);
			const QString path = QStringLiteral("/tmp/sonix-kms.json");
			if (FILE *f = fopen(path.toUtf8().constData(), "w")) {
				fprintf(f, "{ \"device\": \"/dev/dri/%s\", \"hwcursor\": false }\n", qPrintable(card));
				fclose(f);
				qputenv("QT_QPA_EGLFS_KMS_CONFIG", path.toUtf8());
			}
			break;
		}
	}
#else
	qputenv("QT_QPA_FONTDIR", SONIX_RESOURCE_DIR "/fonts");
#endif
}

#ifndef SONIX_HOST
// SIGTERM and SIGINT end the event loop, so main() still closes the
// databases, saves the position, releases the card and notes the stop in the
// shutdown log. SIGTERM is how init's `reboot` and S90sonix stop end the
// player. Installed last, once the window exists: eglfs's VT handler takes
// both signals while the platform starts up and kills the process outright.
// The handler only writes to an eventfd; the quit happens in the event loop.
static int g_quit_fd = -1;

static void quit_signal(int)
{
	uint64_t one = 1;
	ssize_t n = write(g_quit_fd, &one, sizeof(one));
	(void)n;
}

static void quit_on_term(QCoreApplication *app)
{
	g_quit_fd = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
	if (g_quit_fd < 0) {
		perror("eventfd");
		return;
	}
	auto *notifier = new QSocketNotifier(g_quit_fd, QSocketNotifier::Read, app);
	QObject::connect(notifier, &QSocketNotifier::activated, app, [] {
		uint64_t n;
		ssize_t r = read(g_quit_fd, &n, sizeof(n));
		(void)r;
		printf("stopping: asked by a signal\n");
		QCoreApplication::quit();
	});
	struct sigaction sa = {};
	sa.sa_handler = quit_signal;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGTERM, &sa, nullptr);
	sigaction(SIGINT, &sa, nullptr);
}
#endif

// The controls' style (style/), linked in statically.
Q_IMPORT_QML_PLUGIN(SonixStylePlugin)

int main(int argc, char **argv)
{
	install_signal_guards();
	signal(SIGINT, [](int) { QMetaObject::invokeMethod(qApp, &QCoreApplication::quit, Qt::QueuedConnection); });
	logging_init();
	printf("Starting sonix_player (Qt)...\n");
#ifndef SONIX_HOST
	set_oom_priority("-500");
	limit_realtime_share();
	report_memory("startup");
#endif

	const char *config_file = getenv("SONIX_CONFIG");
#ifndef SONIX_HOST
	if (!config_file)
		config_file = "/usr/data/device_config.ini";
#endif
	config_init(config_file);
	const char *lang_dir = getenv("SONIX_LANG_DIR");
	lang_init(lang_dir && lang_dir[0] ? lang_dir : LANG_DIR);
	playlist_set_mode((playback_mode_t)config_get_int("player", "playback_mode", 0));
	eq_init();
	audio_set_gapless(config_get_int("audio", "gapless", 0) != 0);
	clock_init();
	keymap_init();
	sysinfo_load();

	setup_platform();
	// The controls' style. Not through QQuickStyle: linking Qt Quick
	// Controls' library embeds its module description, and the engine then
	// looks for the module's plugin in the resources instead of on disk.
	qputenv("QT_QUICK_CONTROLS_STYLE", "SonixStyle");
	QGuiApplication app(argc, argv);

	App *ui = App::instance();
#ifdef SONIX_HOST
	const QString cardRoot = host_card_root();
	fprintf(stderr, "card: %s\n", qPrintable(cardRoot));
#endif

	// --- The window, before the card: a check of the card is shown in it.
	QQmlApplicationEngine engine;
	engine.addImageProvider(QStringLiteral("art"), new ArtProvider);
	engine.addImageProvider(QStringLiteral("icon"), new IconProvider);
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "App", ui);
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Player", Player::instance());
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Library", Library::instance());
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Status", Status::instance());
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Config", Settings::instance());
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Tr", Translator::instance());
	qmlRegisterType<LibraryModel>("Sonix.Backend", 1, 0, "LibraryModel");
	sonix::run_qml_registrations();
	QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
			 Qt::QueuedConnection);
	engine.loadFromModule("Sonix", "Main");
	if (engine.rootObjects().isEmpty())
		return 1;
	auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
	ui->setWindow(window);

	// --- The card.
	storage_config_t storage_cfg = {};
	storage_cfg.device = nullptr;
#ifdef SONIX_HOST
	storage_cfg.mount_point = nullptr;
	battery_config_t battery_cfg = { getenv("SONIX_BATTERY_CAPACITY"), getenv("SONIX_BATTERY_STATUS") };
#else
	storage_cfg.mount_point = "/media";
	battery_config_t battery_cfg = { nullptr, nullptr };
#endif
	storage_cfg.manage_mount = false;
	system_config_t system_cfg = { &storage_cfg, &battery_cfg };

	storage_set_check_callback(&App::cardCheckNotify);
	storage_set_repair_prompt([](storage_repair_question_t q) { return App::cardRepairPrompt((int)q); },
				  &App::cardRepairCancel);
	system_start_services(&system_cfg, [](const char *message, void *) { ui_notify_popup(message); }, nullptr);
	usbdac_init();

#ifndef SONIX_HOST
	logging_attach_sd(storage_sd_root());
	btlog_card_attach(storage_sd_root());
	logging_report_previous_run();
	// SONIX_SD_ROOT: another folder as the card, for running the device build
	// under qemu-arm on a PC.
	const QString cardRoot = !qgetenv("SONIX_SD_ROOT").isEmpty()
		? QString::fromUtf8(qgetenv("SONIX_SD_ROOT"))
		: QString::fromUtf8(storage_sd_root() ? storage_sd_root() : "");
#endif
	ui->setCardRoot(cardRoot);
	const QByteArray root = cardRoot.toUtf8();

	ArtProvider::setCacheRoot(root.constData());
	waveform_set_cache_dir(root.constData());
	waveform_start();
	playlists_init(root.constData());
	playlist_set_card_root(root.constData());
	eq_presets_set_dir(root.constData());
	peq_presets_set_dir(root.constData());

	if (!root.isEmpty()) {
		const char *db_root = root.constData();
		if (!storage_sd_writable()) {
			db_root = "/tmp";
			mkdir("/tmp/.local", 0755);
			fprintf(stderr, "main: the card is read-only, so the databases live in /tmp for this session\n");
		}
		library_set_skip_articles(config_get_int("player", "skip_articles", 1) != 0);
		char db_path[600];
		snprintf(db_path, sizeof(db_path), "%s/.local/library.db", db_root);
		if (storage_card_databases_enabled())
			library_open(db_path);
		else
			fprintf(stderr, "main: the card was not repaired, so the library database stays closed\n");
	}

	tls_set_card_root(root.constData());
	if (!tls_available())
		fprintf(stderr, "tls: unavailable; https requests cannot be made\n");

	wifi_init();
	btlog_init();
	bluetooth_init();
	sleeptimer_init();

	// --- What the pages show.
	Library::instance()->start();
	emit Library::instance()->changed();
	Player::instance()->start();
	Status::instance()->start();
	services_apply_audio();
	services_start(cardRoot);

	usbaudio_init();
	usbaudio_poll();

	// "Remember volume": every output's level, then the one in force now.
	if (config_get_int("player", "remember_volume", 0)) {
		const int wired = (int)config_get_int("player", "volume", get_volume_percent());
		const int usb = (int)config_get_int("player", "volume_usb", wired);
		const int bt = (int)config_get_int("wireless", "bt_volume", wired);
		volume_profile_init(wired, bt);
		volume_profile_set_level(VOLUME_OUTPUT_USB, usb);
		int level = wired;
		if (bluetooth_audio_active()) {
			level = bt;
			volume_profile_set_output(VOLUME_OUTPUT_BLUETOOTH);
		} else if (usbaudio_active()) {
			level = usb;
			volume_profile_set_output(VOLUME_OUTPUT_USB);
		}
		set_volume_percent(level);
	}

	// "Remember track": at once with "Show Now Playing at startup", else a
	// moment after the first frames.
	if (config_get_int("player", "remember_track", 0)) {
		if (config_get_bool("music", "nowplaying_at_boot", false)) {
			if (Player::instance()->restoreSaved())
				emit ui->openNowPlaying();
		} else {
			QTimer::singleShot(600, Player::instance(), [] { Player::instance()->restoreSaved(); });
		}
	}

	btplayer_init();

	power_config_t power_cfg = {};
#ifndef SONIX_HOST
	power_cfg.brightness_path = "/sys/class/backlight/backlight/brightness";
	power_cfg.max_brightness_path = "/sys/class/backlight/backlight/max_brightness";
	power_cfg.blank_path = "/sys/class/graphics/fb0/blank";
	power_cfg.power_state_path = "/sys/power/state";
	power_cfg.spare_cpu_online_path = "/sys/devices/system/cpu/cpu1/online";
#endif
	power_cfg.screen_off_timeout_ms = (uint32_t)config_get_int("power", "screen_off_seconds", 0) * 1000;
	power_cfg.screen_off_enabled = power_cfg.screen_off_timeout_ms > 0;
	power_cfg.brightness = config_get_int("screen", "brightness", -1);
	power_init(&power_cfg);
	services_apply_power();
	ui->startPowerTick();

#ifndef SONIX_HOST
	// Bluetooth off when its switch is off: the init scripts leave the stack
	// running. On a thread, since it waits for the daemons to go.
	if (config_get_int("power", "bluetooth_off", 1) && !config_get_int("wireless", "bluetooth", 0)) {
		pthread_t t;
		if (pthread_create(&t, nullptr, [](void *) -> void * { power_bluetooth_off(); return nullptr; }, nullptr) == 0)
			pthread_detach(t);
	}
#endif

	// The watchdog's heartbeat: it names the hang when this thread stops.
	QTimer heartbeat;
	QObject::connect(&heartbeat, &QTimer::timeout, [] { ui_heartbeat++; });
	heartbeat.start(1000);
	QObject::connect(ui, &App::renderingChanged, &heartbeat,
			 [&heartbeat, ui] { heartbeat.setInterval(ui->rendering() ? 1000 : 2000); });
	watchdog_start();
#ifndef SONIX_HOST
	lock_code_pages_in_background();
#endif

	// SONIX_SHOT=<file.png> [SONIX_SHOT_PAGE=<page>]: open that page, render
	// it to the file and quit -- to look at the interface without the device
	// (the ARM build under qemu-arm with QT_QPA_PLATFORM=offscreen).
	const QByteArray shot = qgetenv("SONIX_SHOT");
	if (!shot.isEmpty()) {
		const QString page = QString::fromUtf8(qgetenv("SONIX_SHOT_PAGE"));
		QTimer::singleShot(800, window, [window, page] {
			if (!page.isEmpty())
				QMetaObject::invokeMethod(window, "openShot", Q_ARG(QVariant, page));
		});
		const int delay = qEnvironmentVariableIntValue("SONIX_SHOT_DELAY");
		QTimer::singleShot(delay > 0 ? delay : 2500, window, [window, shot] {
			const QImage img = window->grabWindow();
			const bool ok = img.save(QString::fromUtf8(shot));
			fprintf(stderr, "shot: %dx%d -> %s: %s\n", img.width(), img.height(), shot.constData(),
				ok ? "written" : "FAILED");
			QCoreApplication::quit();
		});
	}

#ifndef SONIX_HOST
	quit_on_term(&app);
#endif
	printf("Entering main event loop...\n");
	const int rc = app.exec();

#ifndef SONIX_HOST
	printf("stopping: releasing the card for a reboot\n");
	power_note("player stop", NULL);
	fflush(stdout);
	release_for_reboot();
#endif
	return rc;
}
