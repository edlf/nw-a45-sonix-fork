#include "shell.h"

#include "app.h"
#include "appearance.h"
#include "player.h"
#include "registry.h"

#include <QtQml>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
#include "src/system/audio/alsa-controls.h"
#include "src/system/audio/usbaudio.h"
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/core/config.h"
#include "src/system/core/lang.h"
#include "src/system/device/clock.h"
#include "src/system/device/power.h"
#include "src/system/device/system.h"
#include "src/system/device/usb.h"
}

namespace {

// The jacks and the USB-C port: fast enough that the glyph changes while the
// plug is still going in.
const int OUTPUTS_MS = 250;

// The battery watch. Not stopped with the screen: a battery left playing runs
// out with the screen dark.
const int BATTERY_MS = 5000;
const int WARN_PERCENT = 5;
// The notice comes back only after a charge: the gauge reads the cell's
// voltage, which climbs a few points whenever the load drops.
const int WARN_AGAIN_PERCENT = 10;
const int OFF_PERCENT = 1;
// Readings in a row at OFF_PERCENT or under before the countdown starts: a
// voltage gauge dips under a burst of load, and the first reading after a
// boot or a wake can be stale.
const int OFF_READINGS = 3;
// A cell still above this is not empty, whatever the gauge says: a gauge that
// reads 0 must not switch the player off at every boot.
const int OFF_MAX_MV = 3600;
const int COUNTDOWN_S = 10;

// The codec family's colour, Adwaita's: orange SBC, green AAC, purple aptX,
// blue LDAC. By family, compared on letters and digits in lower case; a codec
// never heard of gets no colour rather than a wrong one.
QString codecColorFor(const char *codec, bool dark)
{
	char key[BT_CODEC_MAX];
	size_t used = 0;
	for (const char *p = codec; *p && used + 1 < sizeof(key); p++)
		if (isalnum((unsigned char)*p))
			key[used++] = (char)tolower((unsigned char)*p);
	key[used] = '\0';
	if (strncmp(key, "ldac", 4) == 0)
		return QString::fromLatin1(dark ? "#62a0ea" : "#1a5fb4");
	if (strncmp(key, "aptx", 4) == 0)
		return QString::fromLatin1(dark ? "#dc8add" : "#813d9c");
	if (strncmp(key, "aac", 3) == 0)
		return QString::fromLatin1(dark ? "#57e389" : "#26a269");
	if (strncmp(key, "sbc", 3) == 0)
		return QString::fromLatin1(dark ? "#ffa348" : "#c64600");
	return QString();
}

// The codec the link carries, whichever way it runs: headphones fed from
// here, or a phone sending to this player.
QString currentCodec()
{
	if (bluetooth_audio_active()) {
		char offered[BT_MAX_CODECS][BT_CODEC_MAX];
		char selected[BT_CODEC_MAX] = "";
		bluetooth_get_codecs(offered, BT_MAX_CODECS, selected, sizeof(selected));
		return QString::fromUtf8(selected);
	}
	bt_stream_t stream;
	if (bluetooth_receiver_stream(&stream))
		return QString::fromUtf8(stream.codec);
	return QString();
}

int batteryLevel()
{
	sync_battery_from_sysfs();
	const char *text = read_battery_percent();
	if (!text || text[0] < '0' || text[0] > '9')
		return -1;
	return atoi(text);
}

bool onBattery() { return !usb_vbus_present() && !read_battery_charging(); }

} // namespace

SONIX_QML_REGISTER(shell, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Shell", Shell::instance());
	Shell::instance()->start();
})

Shell *Shell::instance()
{
	static Shell *s = new Shell;
	return s;
}

Shell::Shell()
{
	connect(&m_outputs, &QTimer::timeout, this, &Shell::pollOutputs);
	connect(&m_battery, &QTimer::timeout, this, &Shell::checkBattery);
	connect(&m_countdownTimer, &QTimer::timeout, this, &Shell::countdownTick);
	m_countdownTimer.setInterval(1000);
	connect(App::instance(), &App::renderingChanged, this, [this] {
		if (App::instance()->rendering()) {
			pollOutputs();
			m_outputs.start(OUTPUTS_MS);
		} else {
			m_outputs.stop();
		}
	});
	connect(Appearance::instance(), &Appearance::changed, this, &Shell::pollOutputs);
}

void Shell::start()
{
	pollOutputs();
	m_outputs.start(OUTPUTS_MS);
	m_battery.start(BATTERY_MS);
}

// ---------------------------------------------------------------------------
// The status bar's outputs
// ---------------------------------------------------------------------------

void Shell::pollOutputs()
{
	usbaudio_poll();
	const bool usb = usbaudio_active();
	// The DAC left the port: nobody is listening any more. The 3.5 mm jack is
	// not handled here: its switch is an input event, acted on by the key
	// thread at once, screen on or off.
	if (m_lastUsb == 1 && !usb)
		Player::instance()->outputUnplugged(QStringLiteral("the USB-C DAC"));
	m_lastUsb = usb ? 1 : 0;

	const bool phones = headphone_jack_state() != JACK_NONE;
	QString color;
	if (bluetooth_get_enabled()) {
		const QString codec = currentCodec();
		if (!codec.isEmpty())
			color = codecColorFor(codec.toUtf8().constData(), Appearance::instance()->dark());
	}
	if (usb == m_usb && phones == m_headphones && color == m_codecColor)
		return;
	m_usb = usb;
	m_headphones = phones;
	m_codecColor = color;
	emit outputsChanged();
}

// ---------------------------------------------------------------------------
// The battery
// ---------------------------------------------------------------------------

void Shell::checkBattery()
{
	if (m_countdown > 0)
		return;
	const int percent = batteryLevel();
	if (percent >= WARN_AGAIN_PERCENT)
		m_warned = false;
	if (percent < 0 || !onBattery()) {
		m_lowReadings = 0;
		return;
	}
	if (percent <= OFF_PERCENT) {
		const int mv = read_battery_millivolts();
		if (mv >= OFF_MAX_MV) {
			m_lowReadings = 0;
			return;
		}
		if (++m_lowReadings >= OFF_READINGS) {
			m_lowReadings = 0;
			printf("power: battery at %d%% or under (%d mV), shutting down in %d s\n", OFF_PERCENT, mv, COUNTDOWN_S);
			if (!power_screen_is_on())
				power_screen_on();
			m_countdown = COUNTDOWN_S;
			m_countdownTimer.start();
			emit countdownChanged();
		}
		return;
	}
	m_lowReadings = 0;
	// Only in the band above the shutdown: a player switched on at 1 % goes
	// straight to the countdown.
	if (!m_warned && percent <= WARN_PERCENT) {
		m_warned = true;
		printf("power: battery at %d%%\n", percent);
		emit lowBattery(percent);
	}
}

void Shell::countdownTick()
{
	if (!onBattery()) {
		printf("power: charger plugged in, low battery shutdown called off\n");
		m_countdownTimer.stop();
		m_countdown = 0;
		m_lowReadings = 0;
		emit countdownChanged();
		return;
	}
	if (--m_countdown > 0) {
		emit countdownChanged();
		return;
	}
	m_countdownTimer.stop();
	printf("power: battery empty, shutting down\n");
	fflush(stdout);
	power_shutdown("battery empty");
}

// ---------------------------------------------------------------------------
// The first start
// ---------------------------------------------------------------------------

// Not "is the language Italian": Italian is also what someone chooses. The
// absence of the line is what counts.
bool Shell::languageNeeded() const { return config_get("ui", "language", nullptr) == nullptr; }

QString Shell::firstStep() const
{
	if (!qEnvironmentVariableIsEmpty("SONIX_SHOT"))
		return qEnvironmentVariable("SONIX_SHOT_FIRST");
	// Two questions, in this order: the language, then the time -- so the
	// clock is asked in the language just chosen.
	if (languageNeeded())
		return QStringLiteral("welcome");
	if (!clock_is_set())
		return QStringLiteral("time");
	return QString();
}

void Shell::confirmLanguage()
{
	config_set("ui", "language", lang_current());
	config_save();
}

void Shell::holdScreen(bool hold)
{
	power_hold_screen_on(hold);
	if (!hold)
		power_notify_activity();
}
