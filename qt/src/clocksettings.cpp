#include "clocksettings.h"

#include "registry.h"

#include <QDateTime>
#include <QtQml>

#include <ctime>

extern "C" {
#include "src/system/device/clock.h"
#include "src/system/device/power.h"
#include "src/system/net/wifi.h"
}

namespace {

// Fixed offsets, as the original firmware treats them; daylight saving is a
// separate choice. `places` is a translation key: the cities beside the offset
// are read in the user's language, the offset is the same in every one.
struct Zone {
	int minutes;
	const char *places;
};

const Zone ZONES[] = {
	{ -12 * 60, "timeset_tz_baker_island" },  { -11 * 60, "timeset_tz_pago_pago" },
	{ -10 * 60, "timeset_tz_honolulu" },	  { -9 * 60 - 30, "timeset_tz_marquesas" },
	{ -9 * 60, "timeset_tz_anchorage" },	  { -8 * 60, "timeset_tz_los_angeles" },
	{ -7 * 60, "timeset_tz_denver" },		  { -6 * 60, "timeset_tz_chicago" },
	{ -5 * 60, "timeset_tz_new_york" },		  { -4 * 60, "timeset_tz_halifax" },
	{ -3 * 60 - 30, "timeset_tz_newfoundland" }, { -3 * 60, "timeset_tz_sao_paulo" },
	{ -2 * 60, "timeset_tz_noronha" },		  { -1 * 60, "timeset_tz_azores" },
	{ 0, "timeset_tz_london" },				  { 1 * 60, "timeset_tz_rome" },
	{ 2 * 60, "timeset_tz_athens" },		  { 3 * 60, "timeset_tz_moscow" },
	{ 3 * 60 + 30, "timeset_tz_tehran" },	  { 4 * 60, "timeset_tz_dubai" },
	{ 4 * 60 + 30, "timeset_tz_kabul" },	  { 5 * 60, "timeset_tz_karachi" },
	{ 5 * 60 + 30, "timeset_tz_new_delhi" },  { 5 * 60 + 45, "timeset_tz_kathmandu" },
	{ 6 * 60, "timeset_tz_dhaka" },			  { 6 * 60 + 30, "timeset_tz_yangon" },
	{ 7 * 60, "timeset_tz_bangkok" },		  { 8 * 60, "timeset_tz_beijing" },
	{ 8 * 60 + 45, "timeset_tz_eucla" },	  { 9 * 60, "timeset_tz_tokyo" },
	{ 9 * 60 + 30, "timeset_tz_adelaide" },	  { 10 * 60, "timeset_tz_sydney" },
	{ 10 * 60 + 30, "timeset_tz_lord_howe" }, { 11 * 60, "timeset_tz_noumea" },
	{ 12 * 60, "timeset_tz_auckland" },		  { 12 * 60 + 45, "timeset_tz_chatham" },
	{ 13 * 60, "timeset_tz_samoa" },		  { 14 * 60, "timeset_tz_kiritimati" },
};

// A link that has only just come up can fail the first request (no route or
// no DNS yet): the attempts made for Wi-Fi switched on from here are tried
// again, this many times this far apart, before a failure is shown.
const int FRESH_RETRIES = 2;
const qint64 FRESH_RETRY_MS = 3000;

// "UTC+01:00": always a sign and two digits, so the column can be scanned.
QString formatOffset(int minutes)
{
	const unsigned a = minutes < 0 ? 0u - (unsigned)minutes : (unsigned)minutes;
	return QStringLiteral("UTC%1%2:%3")
		.arg(minutes < 0 ? QLatin1Char('-') : QLatin1Char('+'))
		.arg((a / 60) % 100, 2, 10, QLatin1Char('0'))
		.arg(a % 60, 2, 10, QLatin1Char('0'));
}

} // namespace

SONIX_QML_REGISTER(clocksettings, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "ClockSettings", ClockSettings::instance());
})

ClockSettings *ClockSettings::instance()
{
	static ClockSettings *c = new ClockSettings;
	return c;
}

ClockSettings::ClockSettings()
{
	m_tick.setInterval(1000);
	connect(&m_tick, &QTimer::timeout, this, &ClockSettings::tick);
}

bool ClockSettings::automatic() const { return clock_auto_enabled(); }

void ClockSettings::setAutomatic(bool on)
{
	if (on == clock_auto_enabled())
		return;
	clock_set_auto(on);
	if (!on)
		resetRetries();
	// The count as it is now: a result from before the switch is not news.
	m_seenSyncs = clock_network_sync_result(nullptr, nullptr);
	m_rev++;
	emit clockMoved();
	emit changed();
	if (m_shown)
		m_tick.start();
	if (on)
		autoStart();
}

bool ClockSettings::use24h() const { return clock_use_24h(); }

void ClockSettings::setUse24h(bool on)
{
	clock_set_use_24h(on);
	emit changed();
}

bool ClockSettings::dst() const { return clock_dst_enabled(); }

// Changing daylight saving changes what time it is now: the wheels follow.
void ClockSettings::setDst(bool on)
{
	if (on == clock_dst_enabled())
		return;
	clock_set_dst(on);
	m_rev++;
	emit clockMoved();
	emit changed();
}

bool ClockSettings::isSet() const { return clock_is_set(); }
bool ClockSettings::needed() const { return !clock_is_set(); }

QVariantList ClockSettings::zones() const
{
	QVariantList out;
	for (const Zone &z : ZONES) {
		QVariantMap m;
		m[QStringLiteral("minutes")] = z.minutes;
		m[QStringLiteral("offset")] = formatOffset(z.minutes);
		m[QStringLiteral("places")] = QString::fromLatin1(z.places);
		out << m;
	}
	return out;
}

// -1 until someone has chosen: on the first boot the zone is unknown, and
// ticking London would state something the user never said.
int ClockSettings::zoneIndex() const
{
	if (!clock_utc_offset_known())
		return -1;
	const int minutes = clock_utc_offset_minutes();
	for (size_t i = 0; i < std::size(ZONES); i++)
		if (ZONES[i].minutes == minutes)
			return (int)i;
	return -1;
}

bool ClockSettings::zoneAutomatic() const { return clock_zone_automatic(); }

QString ClockSettings::zoneText() const
{
	const QString offset = formatOffset(clock_utc_offset_minutes());
	if (clock_zone_automatic()) {
		// The place the network found, by the last part of its name:
		// "America/Argentina/Buenos_Aires" is "Buenos Aires".
		QString city = QString::fromUtf8(clock_zone_name()).section(QLatin1Char('/'), -1);
		city.replace(QLatin1Char('_'), QLatin1Char(' '));
		return QStringLiteral("%1 (%2)").arg(city, offset);
	}
	return zoneIndex() < 0 ? QString() : offset;
}

void ClockSettings::setZone(int index)
{
	if (index < 0 || index >= (int)std::size(ZONES))
		return;
	clock_set_utc_offset_minutes(ZONES[index].minutes);
	// Changing the zone changes what time it is now: otherwise confirming
	// would write the old time under the new offset.
	m_rev++;
	emit clockMoved();
	emit changed();
}

QVariantMap ClockSettings::now() const
{
	const time_t t = time(nullptr);
	struct tm local;
	localtime_r(&t, &local);
	int year = local.tm_year + 1900;
	if (year < YEAR_FIRST || year > YEAR_LAST) {
		year = YEAR_FIRST;
		local.tm_mon = 0;
		local.tm_mday = 1;
		local.tm_hour = 12;
		local.tm_min = 0;
	}
	QVariantMap m;
	m[QStringLiteral("year")] = year;
	m[QStringLiteral("month")] = local.tm_mon + 1;
	m[QStringLiteral("day")] = local.tm_mday;
	m[QStringLiteral("hour")] = local.tm_hour;
	m[QStringLiteral("minute")] = local.tm_min;
	return m;
}

bool ClockSettings::setTime(int year, int month, int day, int hour, int minute)
{
	const bool ok = clock_set(year, month, day, hour, minute);
	m_rev++;
	emit clockMoved();
	emit changed();
	return ok;
}

bool ClockSettings::wifiOnline() const
{
	wifi_status_t w;
	wifi_get_status(&w);
	return w.state == WIFI_STATE_CONNECTED && w.ip[0] != '\0';
}

void ClockSettings::resetRetries()
{
	m_waitingWifi = false;
	m_retriesLeft = 0;
	m_retryPending = false;
}

// Asks the network now, or, with Wi-Fi off, whether to switch it on for that.
void ClockSettings::autoStart()
{
	if (wifiOnline())
		clock_network_sync_now();
	else if (wifi_get_enabled())
		m_waitingWifi = true; // asked once the link has an address
	else if (wifi_available())
		emit askEnableWifi();
	emit changed();
}

void ClockSettings::enableWifi()
{
	wifi_set_enabled(true);
	m_waitingWifi = true;
	m_retriesLeft = FRESH_RETRIES;
	m_retryPending = false;
	emit changed();
}

void ClockSettings::pageShown(bool firstBoot)
{
	m_shown = true;
	resetRetries();
	m_seenSyncs = clock_network_sync_result(nullptr, nullptr);
	bool start = false;
	if (firstBoot) {
		// Automatic when the Wi-Fi step before has connected, and the network
		// may already have answered; manual otherwise.
		wifi_status_t w;
		wifi_get_status(&w);
		const bool connected = w.state == WIFI_STATE_CONNECTED;
		if (connected != clock_auto_enabled())
			clock_set_auto(connected);
		start = connected;
	}
	// Setting a date takes as long as it takes: the screen must not blank
	// halfway through.
	power_hold_screen_on(true);
	m_tick.start();
	m_rev++;
	emit clockMoved();
	emit changed();
	if (start)
		autoStart();
}

void ClockSettings::pageHidden()
{
	if (!m_shown)
		return;
	m_shown = false;
	m_tick.stop();
	resetRetries();
	power_hold_screen_on(false);
	power_notify_activity();
}

// Once a second while the page is up in automatic: the wheels follow the clock
// the network keeps, and Wi-Fi switched on from here is used as soon as it has
// a network.
void ClockSettings::tick()
{
	if (!clock_auto_enabled())
		return;
	if (m_waitingWifi && wifiOnline()) {
		m_waitingWifi = false;
		clock_network_sync_now();
	}
	if (m_retriesLeft > 0) {
		bool running = false, ok = false;
		const unsigned syncs = clock_network_sync_result(&running, &ok);
		if (m_retryPending) {
			if (QDateTime::currentMSecsSinceEpoch() - m_retrySince >= FRESH_RETRY_MS) {
				m_retryPending = false;
				m_retriesLeft--;
				clock_network_sync_now();
			}
		} else if (!running && syncs != m_seenSyncs) {
			if (ok) {
				m_retriesLeft = 0;
			} else {
				// Not shown: another attempt follows.
				m_seenSyncs = syncs;
				m_retryPending = true;
				m_retrySince = QDateTime::currentMSecsSinceEpoch();
			}
		}
	}
	// The zone may have come in with the time, and daylight saving may have
	// started or ended since the last tick.
	clock_poll();
	m_rev++;
	emit clockMoved();
	emit changed();
}

// The line under the tabs: what the network has done, or why it cannot.
QString ClockSettings::autoStatus() const
{
	bool running = false, ok = false;
	const unsigned syncs = clock_network_sync_result(&running, &ok);
	wifi_status_t w;
	wifi_get_status(&w);
	const bool joining =
		m_waitingWifi && (w.state == WIFI_STATE_CONNECTING || w.state == WIFI_STATE_CONNECTED);
	const char *tag;
	if (running || m_retryPending || joining)
		tag = "timeset_auto_syncing";
	else if (syncs != m_seenSyncs && !ok)
		tag = "timeset_auto_failed";
	else if (syncs != m_seenSyncs && !clock_zone_automatic())
		tag = "timeset_auto_no_zone";
	else if (syncs != m_seenSyncs)
		tag = "timeset_auto_synced";
	else if (!wifi_get_enabled() || w.state == WIFI_STATE_OFF)
		tag = "timeset_auto_wifi_off";
	else if (w.state != WIFI_STATE_CONNECTED)
		tag = "timeset_auto_no_network";
	else if (clock_is_set())
		tag = "timeset_auto_synced";
	else
		tag = "timeset_auto_syncing";
	return QString::fromLatin1(tag);
}
