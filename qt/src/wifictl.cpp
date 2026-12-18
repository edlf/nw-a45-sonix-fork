#include "wifictl.h"

#include "app.h"
#include "registry.h"
#include "translator.h"

#include <QDateTime>
#include <QQmlEngine>

extern "C" {
#include "src/system/core/config.h"
#include "src/system/device/power.h"
#include "src/system/net/wifi.h"
}

#include <cstring>

SONIX_QML_REGISTER(wifi, [] { qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Wifi", Wifi::instance()); })

namespace {

// Twice a second while a page watches (the LVGL page's poll); every two
// seconds otherwise, for whoever binds to the switch.
const int POLL_WATCHED_MS = 500;
const int POLL_IDLE_MS = 2000;
// The first-start list is scanned again this often when left alone, so a
// network switched on while it is up appears without a button to ask for it.
const int SETUP_RESCAN_MS = 10000;

QString text(const char *key)
{
	return Translator::instance()->t(QString::fromUtf8(key));
}

QVariantMap networkMap(const wifi_network_t &n)
{
	return {
		{ QStringLiteral("ssid"), QString::fromUtf8(n.ssid) },
		{ QStringLiteral("signal"), n.signal },
		{ QStringLiteral("bars"), n.bars },
		{ QStringLiteral("secured"), n.secured },
		{ QStringLiteral("saved"), n.saved },
		{ QStringLiteral("current"), n.current },
	};
}

} // namespace

Wifi *Wifi::instance()
{
	static Wifi *w = new Wifi;
	return w;
}

Wifi::Wifi()
{
	connect(&m_poll, &QTimer::timeout, this, &Wifi::poll);
	connect(App::instance(), &App::renderingChanged, this, [this] {
		updateTimer();
		if (App::instance()->rendering())
			poll();
	});
	poll();
	updateTimer();
}

void Wifi::updateTimer()
{
	// The setup runs over the first start and keeps the screen lit itself.
	if (!App::instance()->rendering() && !m_setup) {
		m_poll.stop();
		return;
	}
	const int interval = (m_watchers > 0 || m_setup) ? POLL_WATCHED_MS : POLL_IDLE_MS;
	if (!m_poll.isActive() || m_poll.interval() != interval)
		m_poll.start(interval);
}

void Wifi::toast(const char *key)
{
	App::instance()->showToast(text(key));
}

bool Wifi::searching() const
{
	if (!m_enabled || !m_available)
		return false;
	return m_scanning || m_busy || !m_scannedSinceOn;
}

void Wifi::poll()
{
	const bool available = wifi_available();
	const bool enabled = wifi_get_enabled();
	const bool busy = wifi_busy();
	wifi_status_t status;
	wifi_get_status(&status);

	// The first sweep after the radio comes up. Nothing else asks for it
	// when Wi-Fi is switched on from the page itself, and a page that has
	// not looked yet must not say there is nothing there.
	if (!enabled) {
		m_scannedSinceOn = false;
	} else if (m_watchers > 0 && !m_scannedSinceOn && !busy) {
		wifi_scan_start();
		m_scannedSinceOn = true;
	}

	const bool scanning = wifi_scan_running();
	const QString ssid = QString::fromUtf8(status.ssid);
	if (available != m_available || enabled != m_enabled || busy != m_busy || (int)status.state != m_state ||
	    ssid != m_ssid || status.bars != m_bars || scanning != m_scanning) {
		m_available = available;
		m_enabled = enabled;
		m_busy = busy;
		m_state = (int)status.state;
		m_ssid = ssid;
		m_bars = status.bars;
		m_scanning = scanning;
		emit stateChanged();
	}

	const unsigned serial = wifi_networks_serial();
	const bool on = enabled && available;
	const bool searchingNow = searching();
	if (serial != m_serial || on != m_drawnEnabled || searchingNow != m_drawnSearching) {
		m_serial = serial;
		m_drawnEnabled = on;
		m_drawnSearching = searchingNow;
		QVariantMap current;
		QVariantList others;
		if (on) {
			wifi_network_t list[WIFI_MAX_NETWORKS];
			const int count = wifi_get_networks(list, WIFI_MAX_NETWORKS);
			for (int i = 0; i < count; i++) {
				if (list[i].current && current.isEmpty())
					current = networkMap(list[i]);
				else
					others.append(networkMap(list[i]));
			}
		}
		m_current = current;
		m_networks = others;
		emit networksChanged();
	}

	if (m_setup)
		pollSetup();
	else if (m_watchers > 0)
		takeResult();
}

// What the last connect, disconnect or forget came to, said once.
void Wifi::takeResult()
{
	char ssid[WIFI_SSID_MAX] = "";
	switch (wifi_take_op_result(ssid, sizeof(ssid))) {
	case WIFI_OP_OK:
		// Only joining a network names it. Leaving one or forgetting it are
		// things that happened rather than things achieved.
		switch (wifi_last_op_kind()) {
		case WIFI_OPKIND_FORGET:
			toast("wifi_network_forgotten");
			break;
		case WIFI_OPKIND_DISCONNECT:
			toast("wifi_network_disconnected");
			break;
		case WIFI_OPKIND_CONNECT:
		default:
			if (ssid[0])
				App::instance()->showToast(QString::fromUtf8(ssid));
			else
				toast("done");
			break;
		}
		break;
	case WIFI_OP_FAILED:
		// A passphrase the access point turned down is the one failure the
		// user can do something about: the keyboard comes back with that
		// network's name on it. Without this a saved network with a mistyped
		// password is a dead end -- tapping it re-uses the stored one.
		if (wifi_last_failure() == WIFI_FAIL_WRONG_KEY) {
			toast("wifi_incorrect_password");
			if (ssid[0])
				emit passwordNeeded(QString::fromUtf8(ssid));
		} else if (wifi_last_failure() == WIFI_FAIL_WPA3_ONLY) {
			// Not the password, and asking for it again would say it was.
			toast("wifi_wpa3_unsupported");
		} else {
			toast("wifi_connection_failed");
		}
		break;
	default:
		break;
	}
}

void Wifi::setEnabled(bool on)
{
	if (on && !wifi_available()) {
		toast("wifi_wi_fi_not_available");
		emit stateChanged(); // the switch goes back
		return;
	}
	wifi_set_enabled(on);
	poll();
}

bool Wifi::keepOn() const
{
	return power_wifi_keep_on();
}

void Wifi::setKeepOn(bool on)
{
	if (on == power_wifi_keep_on())
		return;
	config_set_bool("wireless", "keep_on", on);
	config_save();
	power_set_wifi_keep_on(on);
	emit keepOnChanged();
}

void Wifi::watch()
{
	m_watchers++;
	// Arriving on the page is reason enough to start a sweep.
	if (m_watchers == 1 && wifi_get_enabled()) {
		wifi_scan_start();
		m_scannedSinceOn = true;
	}
	m_serial = 0xffffffffu;
	updateTimer();
	poll();
}

void Wifi::unwatch()
{
	if (m_watchers > 0)
		m_watchers--;
	updateTimer();
}

void Wifi::scan()
{
	if (!ready())
		return;
	wifi_scan_start();
	poll();
}

void Wifi::tap(const QString &ssid)
{
	if (ssid.isEmpty())
		return;
	for (const QVariant &v : std::as_const(m_networks)) {
		const QVariantMap n = v.toMap();
		if (n.value(QStringLiteral("ssid")).toString() != ssid)
			continue;
		if (n.value(QStringLiteral("saved")).toBool() || !n.value(QStringLiteral("secured")).toBool())
			join(ssid, QString());
		else
			emit passwordNeeded(ssid);
		return;
	}
	join(ssid, QString());
}

void Wifi::join(const QString &ssid, const QString &psk)
{
	const QByteArray s = ssid.toUtf8();
	const QByteArray p = psk.toUtf8();
	wifi_connect(s.constData(), psk.isEmpty() ? nullptr : p.constData());
	poll();
}

void Wifi::disconnectNetwork()
{
	wifi_disconnect();
	poll();
}

void Wifi::forget(const QString &ssid)
{
	wifi_forget(ssid.toUtf8().constData());
	poll();
}

QVariantMap Wifi::details(const QString &ssid) const
{
	wifi_status_t status;
	wifi_get_status(&status);
	const QByteArray wanted = ssid.toUtf8();

	QVariantMap d;
	d[QStringLiteral("ssid")] = status.ssid[0] ? QString::fromUtf8(status.ssid) : ssid;
	d[QStringLiteral("ip")] = QString::fromUtf8(status.ip);
	d[QStringLiteral("mac")] = QString::fromUtf8(status.mac);
	d[QStringLiteral("signal")] = status.signal;

	// For the network the radio is on, what the link negotiated; otherwise,
	// or when the link cannot tell (open and WEP both say NONE), what the
	// scan says the network offers.
	const char *security = nullptr;
	if (status.state == WIFI_STATE_CONNECTED && strcmp(status.ssid, wanted.constData()) == 0)
		security = wifi_link_security_name(status.key_mgmt);
	bool secured = false;
	if (!security) {
		wifi_network_t list[WIFI_MAX_NETWORKS];
		const int count = wifi_get_networks(list, WIFI_MAX_NETWORKS);
		for (int i = 0; i < count; i++) {
			if (strcmp(list[i].ssid, wanted.constData()) == 0) {
				security = wifi_security_name(list[i].security);
				secured = list[i].secured;
				break;
			}
		}
	}
	if (security)
		d[QStringLiteral("security")] = QString::fromUtf8(security);
	d[QStringLiteral("secured")] = secured;
	return d;
}

// --- The first-start setup ----------------------------------------------------

void Wifi::setupBegin()
{
	if (!wifi_available()) {
		emit setupFinished(false);
		return;
	}
	m_setupRadioWasOn = wifi_get_enabled();
	if (!m_setupRadioWasOn)
		wifi_set_enabled(true);
	m_setup = true;
	m_setupJoining = false;
	m_setupPending.clear();
	m_setupLastScan = 0;
	m_setupSerial = wifi_networks_serial() - 1; // the first poll says what it found
	m_setupStatus = text("wifi_searching_again");
	emit setupChanged();
	power_hold_screen_on(true);
	updateTimer();
	poll();
}

void Wifi::setupJoin(const QString &ssid, const QString &psk)
{
	if (!m_setup || m_setupJoining || ssid.isEmpty())
		return;
	m_setupPending = ssid;
	wifi_connect(ssid.toUtf8().constData(), psk.isEmpty() ? nullptr : psk.toUtf8().constData());
	m_setupJoining = true;
	m_setupStatus = text("setupwifi_connecting").replace(QStringLiteral("%s"), ssid);
	emit setupChanged();
}

void Wifi::setupSkip()
{
	if (m_setup)
		setupEnd(false);
}

// On to the next step. A radio that was off before the setup is turned off
// again when no network was joined.
void Wifi::setupEnd(bool joined)
{
	m_setup = false;
	m_setupJoining = false;
	if (!joined && !m_setupRadioWasOn)
		wifi_set_enabled(false);
	power_hold_screen_on(false);
	emit setupChanged();
	updateTimer();
	emit setupFinished(joined);
}

void Wifi::pollSetup()
{
	wifi_status_t status;
	wifi_get_status(&status);

	char ssid[WIFI_SSID_MAX] = "";
	const wifi_op_t op = wifi_take_op_result(ssid, sizeof(ssid));
	if (op == WIFI_OP_OK || (status.state == WIFI_STATE_CONNECTED && !m_setupJoining)) {
		// Joined, from here or by the radio itself to a network it knew.
		const QString name = QString::fromUtf8(ssid[0] ? ssid : status.ssid);
		setupEnd(true);
		App::instance()->showToast(name);
		return;
	}
	if (op == WIFI_OP_FAILED) {
		m_setupJoining = false;
		const wifi_fail_t fail = wifi_last_failure();
		const bool wrongKey = fail == WIFI_FAIL_WRONG_KEY;
		const char *why = wrongKey ? "wifi_incorrect_password"
				  : fail == WIFI_FAIL_WPA3_ONLY ? "wifi_wpa3_unsupported" : "wifi_connection_failed";
		m_setupStatus = text(why);
		emit setupChanged();
		toast(why);
		if (wrongKey && !m_setupPending.isEmpty())
			emit setupPasswordNeeded(m_setupPending);
		return;
	}

	if (!wifi_get_enabled() || wifi_busy()) {
		if (m_setupStatus != text("turning_on")) {
			m_setupStatus = text("turning_on");
			emit setupChanged();
		}
		return;
	}

	const qint64 now = QDateTime::currentMSecsSinceEpoch();
	if (!m_setupJoining && !wifi_scan_running() &&
	    (m_setupLastScan == 0 || now - m_setupLastScan >= SETUP_RESCAN_MS)) {
		m_setupLastScan = now;
		wifi_scan_start();
	}

	const unsigned serial = wifi_networks_serial();
	if (serial != m_setupSerial && !m_setupJoining) {
		m_setupSerial = serial;
		// Only what is on the air: a saved network out of range cannot be
		// joined from here.
		int shown = 0;
		for (const QVariant &v : std::as_const(m_networks)) {
			const QVariantMap n = v.toMap();
			if (!n.value(QStringLiteral("ssid")).toString().isEmpty() && n.value(QStringLiteral("signal")).toInt())
				shown++;
		}
		m_setupStatus = shown ? QString()
				      : text(wifi_scan_running() ? "wifi_searching_again" : "wifi_no_networks_found");
		emit setupChanged();
	}
}
