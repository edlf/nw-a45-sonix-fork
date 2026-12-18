#include "status.h"

#include "app.h"

#include <ctime>
#include <cstdlib>

extern "C" {
#include "src/system/audio/alsa-controls.h"
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/device/clock.h"
#include "src/system/device/power.h"
#include "src/system/net/wifi.h"
#include "src/system/playback/device_state.h"
}

Status *Status::instance()
{
	static Status *s = new Status;
	return s;
}

Status::Status()
{
	connect(&m_clock, &QTimer::timeout, this, &Status::pollClock);
	connect(&m_battery_t, &QTimer::timeout, this, &Status::pollBattery);
	connect(&m_radios, &QTimer::timeout, this, &Status::pollRadios);
	// With the screen dark nothing is drawn: the clock and the radios stop.
	// The battery poll is only slowed -- it also drives the status LED.
	connect(App::instance(), &App::renderingChanged, this, [this] {
		const bool on = App::instance()->rendering();
		if (on) {
			pollClock();
			pollBattery();
			pollRadios();
			m_clock.start(1000);
			m_radios.start(2000);
			m_battery_t.start(1000);
		} else {
			m_clock.stop();
			m_radios.stop();
			m_battery_t.start(5000);
		}
	});
}

void Status::start()
{
	pollClock();
	pollBattery();
	pollRadios();
	m_clock.start(1000);
	m_battery_t.start(1000);
	m_radios.start(2000);
}

void Status::pollClock()
{
	QString t = QStringLiteral("--:--"), suffix;
	if (clock_is_set()) {
		time_t now = ::time(nullptr);
		struct tm local;
		localtime_r(&now, &local);
		char hm[16] = "", sfx[8] = "";
		clock_format_hm_parts(hm, sizeof(hm), sfx, sizeof(sfx), local.tm_hour, local.tm_min);
		t = QString::fromUtf8(hm);
		suffix = QString::fromUtf8(sfx);
	}
	if (t != m_time || suffix != m_suffix) {
		m_time = t;
		m_suffix = suffix;
		emit timeChanged();
	}
}

void Status::pollBattery()
{
	device_state_refresh_battery();
	device_state_t st;
	device_state_get(&st);
	int percent = -1;
	if (st.battery_percent[0] >= '0' && st.battery_percent[0] <= '9') {
		percent = atoi(st.battery_percent);
		percent = percent < 0 ? 0 : percent > 100 ? 100 : percent;
	}
	// A cable that supplies, with the battery full or held at the limit, is
	// not a charge in progress.
	const bool done = st.battery_charging && percent >= 0 && (percent >= 100 || power_charging_held());
	const int charge = !st.battery_charging ? 0 : (done ? 1 : 2);
	const int volume = (int)st.volume;
	if (percent != m_battery || charge != m_charge) {
		m_battery = percent;
		m_charge = charge;
		emit batteryChanged();
	}
	if (volume != m_volume) {
		m_volume = volume;
		emit volumeChanged();
	}
}

void Status::pollRadios()
{
	const bool btOn = bluetooth_get_enabled();
	const bool btConn = btOn && bluetooth_connected_device(nullptr);
	wifi_status_t ws;
	wifi_get_status(&ws);
	const bool wifiOn = wifi_get_enabled();
	const int bars = ws.state == WIFI_STATE_CONNECTED ? ws.bars : -1;
	if (btOn != m_btOn || btConn != m_btConnected || wifiOn != m_wifiOn || bars != m_wifiBars) {
		m_btOn = btOn;
		m_btConnected = btConn;
		m_wifiOn = wifiOn;
		m_wifiBars = bars;
		emit radiosChanged();
	}
}

void Status::changeVolume(int delta)
{
	device_state_change_volume_percent(delta);
	volumeFromBackend(device_state_get_volume_percent());
}

void Status::setVolume(int percent)
{
	set_volume_percent(percent);
	volumeFromBackend(device_state_get_volume_percent());
}

void Status::volumeFromBackend(int percent)
{
	if (percent != m_volume) {
		m_volume = percent;
		emit volumeChanged();
	}
	emit volumeKeyed();
}
