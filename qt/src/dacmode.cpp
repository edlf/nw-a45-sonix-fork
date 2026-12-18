#include "dacmode.h"

#include "app.h"
#include "registry.h"
#include "translator.h"

#include <QQmlEngine>

#include <cstring>

extern "C" {
#include "src/system/audio/usbdac.h"
}

namespace {
usbdac_state_t readState()
{
	usbdac_state_t st;
	usbdac_get_state(&st);
	return st;
}
} // namespace

SONIX_QML_REGISTER(dac, [] { qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Dac", DacMode::instance()); })

DacMode *DacMode::instance()
{
	static DacMode *d = new DacMode;
	return d;
}

DacMode::DacMode()
{
	m_timer.setInterval(500);
	connect(&m_timer, &QTimer::timeout, this, &DacMode::poll);
	auto follow = [this] {
		if (m_watching && App::instance()->rendering())
			m_timer.start();
		else
			m_timer.stop();
	};
	connect(this, &DacMode::watchingChanged, this, follow);
	connect(App::instance(), &App::renderingChanged, this, follow);
}

void DacMode::setWatching(bool on)
{
	if (on == m_watching)
		return;
	m_watching = on;
	m_serial = (unsigned)-1;
	emit watchingChanged();
	poll();
}

void DacMode::poll()
{
	const unsigned now = usbdac_serial();
	if (now == m_serial)
		return;
	m_serial = now;
	emit changed();
}

bool DacMode::on() const
{
	const usbdac_state_t st = readState();
	return (st.active || st.starting) && !st.stopping;
}

bool DacMode::active() const { return usbdac_is_active(); }

int DacMode::state() const
{
	const usbdac_state_t st = readState();
	if (st.error[0])
		return 4;
	if (st.starting)
		return 1;
	if (!st.active || st.stopping)
		return 0;
	return st.streaming ? 3 : 2;
}

// The rate is the host's choice: the gadget announces the whole range and the
// computer picks one. DoP is named by its DSD rate rather than the PCM
// carrier's, and DXD gets its name: the codec plays both at half.
QString DacMode::format() const
{
	const usbdac_state_t st = readState();
	if (st.error[0] || st.starting || !st.active || st.stopping || !st.streaming)
		return QString();
	const QString rate = st.sample_rate % 1000 == 0 ? QStringLiteral("%1 kHz").arg(st.sample_rate / 1000)
							: QStringLiteral("%1 kHz").arg(st.sample_rate / 1000.0, 0, 'f', 1);
	if (strncmp(st.mode, "DoP ", 4) == 0)
		return QString::fromUtf8(st.mode + 4);
	if (st.mode[0] && strcmp(st.mode, "PCM") != 0)
		return QString::fromUtf8(st.mode) + QStringLiteral("  ") + rate;
	return rate;
}

QString DacMode::error() const { return QString::fromUtf8(readState().error); }

bool DacMode::charging() const { return usbdac_charging_enabled(); }

void DacMode::setOn(bool on)
{
	if (on)
		usbdac_start(); // a failure lands in the state, and the page shows it
	else
		usbdac_stop();
	m_serial = (unsigned)-1;
	emit changed();
}

void DacMode::toggleCharging()
{
	if (!usbdac_is_active()) {
		App::instance()->showToast(Translator::instance()->t(QStringLiteral("dac_turn_dac_mode_on_first")));
		return;
	}
	// Kept in the config: a player set never to charge in DAC mode stays so.
	const bool now = !usbdac_charging_enabled();
	usbdac_set_charging(now);
	emit changed();
	App::instance()->showToast(Translator::instance()->t(now ? QStringLiteral("dac_usb_charging_on")
								  : QStringLiteral("dac_usb_charging_off")));
}
