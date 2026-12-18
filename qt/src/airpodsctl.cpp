#include "airpodsctl.h"

#include "app.h"
#include "registry.h"

#include <QQmlEngine>

extern "C" {
#include "src/system/bluetooth/airpods.h"
}

SONIX_QML_REGISTER(airpods, [] { qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "AirPods", AirPods::instance()); })

namespace {

const int POLL_MS = 700;

QVariantMap level(const airpods_level_t &l)
{
	// A part that is not reporting -- an earbud in the case, a case not
	// opened -- is drawn faint with a dash rather than left out.
	return {
		{ QStringLiteral("known"), l.known },
		{ QStringLiteral("reporting"), l.known && l.charge != AIRPODS_CHARGE_ABSENT },
		{ QStringLiteral("percent"), l.percent },
		{ QStringLiteral("charging"), l.charge == AIRPODS_CHARGE_CHARGING },
	};
}

} // namespace

AirPods *AirPods::instance()
{
	static AirPods *a = new AirPods;
	return a;
}

AirPods::AirPods()
{
	m_poll.setInterval(POLL_MS);
	connect(&m_poll, &QTimer::timeout, this, [this] { poll(false); });
	connect(App::instance(), &App::renderingChanged, this, &AirPods::updateTimer);
	poll(true);
}

void AirPods::updateTimer()
{
	if (m_watchers > 0 && App::instance()->rendering()) {
		if (!m_poll.isActive()) {
			poll(false);
			m_poll.start();
		}
	} else {
		m_poll.stop();
	}
}

void AirPods::watch()
{
	m_watchers++;
	poll(true);
	updateTimer();
}

void AirPods::unwatch()
{
	if (m_watchers > 0)
		m_watchers--;
	updateTimer();
}

void AirPods::poll(bool force)
{
	airpods_state_t s;
	const bool present = airpods_get(&s);
	if (!force && present == m_present && s.serial == m_serial)
		return;
	m_serial = s.serial;
	m_present = present;
	m_name = present ? QString::fromUtf8(s.name) : QString();
	m_model = present ? (int)s.model : Unknown;
	m_haveBattery = present && s.have_battery;
	m_left = level(s.left);
	m_right = level(s.right);
	m_single = level(s.single);
	m_case = level(s.charging_case);
	m_hasNoise = present && s.has_noise_control;
	m_hasAdaptive = present && s.has_adaptive;
	m_hasPressHold = present && s.has_press_hold;
	m_noise = present ? (int)s.noise : NoiseUnknown;
	m_cycle = present ? s.noise_cycle : 0;
	emit changed();
}

void AirPods::setNoise(int mode)
{
	airpods_set_noise((airpods_noise_t)mode);
}

void AirPods::setCycleMode(int bit, bool on)
{
	airpods_state_t s;
	airpods_get(&s);
	uint8_t wanted = s.noise_cycle;
	if (on)
		wanted |= (uint8_t)bit;
	else
		wanted &= (uint8_t)~bit;
	// Refused rather than sent when it would leave fewer than two; the
	// redraw puts the switch back where the state says it is.
	airpods_set_noise_cycle(wanted);
	poll(true);
}
