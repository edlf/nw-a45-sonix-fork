#include "bluetoothctl.h"

#include "app.h"
#include "registry.h"
#include "translator.h"

#include <QQmlEngine>

extern "C" {
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/core/config.h"
}

#include <strings.h>

#include <cstdio>
#include <cstring>

SONIX_QML_REGISTER(bluetooth,
		   [] { qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Bluetooth", Bluetooth::instance()); })

namespace {

const int POLL_WATCHED_MS = 500;
const int POLL_IDLE_MS = 2000;

// Pairing is the slowest thing here: bluez rediscovers the device, pairs it,
// and only then brings the A2DP link up -- half a minute on a good day. The
// notice stays up until the device is really connected, watched this often,
// for this long at most.
const int PAIRING_WATCH_MS = 300;
const int PAIRING_TIMEOUT_MS = 90000;

QVariantList deviceList(const bt_device_t *devices, int count)
{
	QVariantList list;
	for (int i = 0; i < count; i++) {
		list.append(QVariantMap {
			{ QStringLiteral("mac"), QString::fromUtf8(devices[i].mac) },
			{ QStringLiteral("name"), QString::fromUtf8(devices[i].name) },
			{ QStringLiteral("connected"), devices[i].connected },
		});
	}
	return list;
}

// Best first, which is the order the automatic choice walks.
int codecOrder(const char *name)
{
	if (strcasecmp(name, "LDAC") == 0)
		return 50;
	if (strcasecmp(name, "aptX-HD") == 0)
		return 40;
	if (strcasecmp(name, "aptX") == 0)
		return 30;
	if (strcasecmp(name, "AAC") == 0)
		return 20;
	if (strcasecmp(name, "SBC") == 0)
		return 10;
	return 5; // something this build has not heard of: after the known ones
}

} // namespace

Bluetooth *Bluetooth::instance()
{
	static Bluetooth *b = new Bluetooth;
	return b;
}

Bluetooth::Bluetooth()
{
	connect(&m_poll, &QTimer::timeout, this, &Bluetooth::poll);
	m_pairingTimer.setInterval(PAIRING_WATCH_MS);
	connect(&m_pairingTimer, &QTimer::timeout, this, &Bluetooth::watchPairing);
	connect(App::instance(), &App::renderingChanged, this, [this] {
		updateTimer();
		if (App::instance()->rendering())
			poll();
	});
	poll();
	updateTimer();
}

void Bluetooth::updateTimer()
{
	if (!App::instance()->rendering()) {
		m_poll.stop();
		return;
	}
	const int interval = m_watchers > 0 ? POLL_WATCHED_MS : POLL_IDLE_MS;
	if (!m_poll.isActive() || m_poll.interval() != interval)
		m_poll.start(interval);
}

void Bluetooth::toast(const char *key)
{
	App::instance()->showToast(Translator::instance()->t(QString::fromUtf8(key)));
}

void Bluetooth::poll()
{
	const bool available = bluetooth_available();
	const bool enabled = bluetooth_get_enabled();
	const bool busy = bluetooth_busy();
	const int state = (int)bluetooth_get_state();
	const bool scanning = bluetooth_scan_running();
	const bool audio = bluetooth_audio_active();
	const QString localName = QString::fromUtf8(bluetooth_local_name());
	bt_device_t device;
	const QString connectedName = bluetooth_connected_device(&device) ? QString::fromUtf8(device.name) : QString();

	if (available != m_available || enabled != m_enabled || busy != m_busy || state != m_state ||
	    scanning != m_scanning || audio != m_audioActive || localName != m_localName ||
	    connectedName != m_connectedName) {
		m_available = available;
		m_enabled = enabled;
		m_busy = busy;
		m_state = state;
		m_scanning = scanning;
		m_audioActive = audio;
		m_localName = localName;
		m_connectedName = connectedName;
		emit stateChanged();
	}

	const unsigned serial = bluetooth_devices_serial();
	const bool on = enabled && available;
	if (serial != m_serial || on != m_drawnEnabled) {
		m_serial = serial;
		m_drawnEnabled = on;
		QVariantList paired, found;
		if (on) {
			bt_device_t devices[BT_MAX_DEVICES];
			paired = deviceList(devices, bluetooth_get_paired(devices, BT_MAX_DEVICES));
			found = deviceList(devices, bluetooth_get_found(devices, BT_MAX_DEVICES));
		}
		m_paired = paired;
		m_found = found;
		emit devicesChanged();
	}

	if (m_watchers == 0)
		return;

	pollAudio();

	// While a pairing is in flight its own watch owns the result: taking it
	// here too would mean whichever ran first swallowed it.
	if (pairing())
		return;

	switch (bluetooth_take_op_result(nullptr, 0)) {
	case BT_OP_OK:
		// The radio says the same "it worked" for all three, so the action
		// asked for picks the wording.
		switch (m_lastAction) {
		case ActionConnect:
			toast("bt_device_connected");
			break;
		case ActionDisconnect:
			toast("bt_device_disconnected");
			break;
		case ActionForget:
			toast("bt_device_removed");
			break;
		default:
			toast("done");
			break;
		}
		m_lastAction = ActionNone;
		break;
	case BT_OP_FAILED:
		m_lastAction = ActionNone;
		emit notice(QStringLiteral("bt_connect_failed"));
		break;
	default:
		break;
	}
}

// The codec in use and the list of the others, for the audio page.
void Bluetooth::pollAudio()
{
	char offered[BT_MAX_CODECS][BT_CODEC_MAX];
	char selected[BT_CODEC_MAX] = "";
	int count = bluetooth_get_codecs(offered, BT_MAX_CODECS, selected, sizeof(selected));
	if (count < 0)
		count = 0;

	bt_device_t device;
	const bool connected = bluetooth_connected_device(&device);
	const QString codec = connected && selected[0] ? QString::fromUtf8(selected) : QString();

	QVariantList rows;
	if (bluetooth_audio_active() && count > 0) {
		// Sorted in place: a handful of entries.
		for (int i = 0; i < count; i++) {
			for (int j = i + 1; j < count; j++) {
				if (codecOrder(offered[j]) > codecOrder(offered[i])) {
					char swap[BT_CODEC_MAX];
					memcpy(swap, offered[i], BT_CODEC_MAX);
					memcpy(offered[i], offered[j], BT_CODEC_MAX);
					memcpy(offered[j], swap, BT_CODEC_MAX);
				}
			}
		}
		const char *quality = bluetooth_ldac_quality();
		auto add = [&](const QString &label, const char *name, const char *ldac) {
			const bool ldacMatches = !ldac || (quality && strcmp(ldac, quality) == 0);
			rows.append(QVariantMap {
				{ QStringLiteral("label"), label },
				{ QStringLiteral("codec"), QString::fromUtf8(name) },
				{ QStringLiteral("ldac"), ldac ? QString::fromUtf8(ldac) : QString() },
				{ QStringLiteral("inUse"), selected[0] && strcasecmp(selected, name) == 0 && ldacMatches },
			});
		};
		for (int i = 0; i < count; i++) {
			offered[i][BT_CODEC_MAX - 1] = '\0';
			if (strcasecmp(offered[i], "LDAC") == 0) {
				// Its bit rate is a separate setting from the codec: 990
				// and 660 fixed, and adaptive. The stock player lays them
				// out the same way.
				add(QStringLiteral("LDAC 990"), "LDAC", "high");
				add(QStringLiteral("LDAC 660"), "LDAC", "standard");
				add(QStringLiteral("LDAC"), "LDAC", "abr");
				continue;
			}
			add(QString::fromUtf8(offered[i]), offered[i], nullptr);
		}
	}

	if (codec != m_codec || rows != m_codecRows) {
		m_codec = codec;
		m_codecRows = rows;
		emit audioChanged();
	}
}

void Bluetooth::setEnabled(bool on)
{
	if (on && !bluetooth_available()) {
		emit notice(QStringLiteral("bt_bluetooth_not_available"));
		emit stateChanged(); // the switch goes back
		return;
	}
	bluetooth_set_enabled(on);
	poll();
}

void Bluetooth::watch()
{
	m_watchers++;
	m_serial = 0xffffffffu;
	updateTimer();
	poll();
}

void Bluetooth::unwatch()
{
	if (m_watchers > 0)
		m_watchers--;
	updateTimer();
}

void Bluetooth::setDiscoverable(bool on)
{
	bluetooth_set_discoverable(on);
}

void Bluetooth::toggleScan()
{
	if (!ready())
		return;
	if (bluetooth_scan_running())
		bluetooth_scan_stop();
	else
		bluetooth_scan_start();
	poll();
}

void Bluetooth::stopScan()
{
	if (bluetooth_scan_running())
		bluetooth_scan_stop(); // a scan nobody is watching only costs battery
}

void Bluetooth::refresh()
{
	bluetooth_refresh();
}

void Bluetooth::connectDevice(const QString &mac)
{
	m_lastAction = ActionConnect;
	bluetooth_connect(mac.toUtf8().constData());
}

void Bluetooth::disconnectDevice(const QString &mac)
{
	m_lastAction = ActionDisconnect;
	bluetooth_disconnect(mac.toUtf8().constData());
}

void Bluetooth::forget(const QString &mac)
{
	m_lastAction = ActionForget;
	bluetooth_forget(mac.toUtf8().constData());
}

bool Bluetooth::rename(const QString &mac, const QString &name)
{
	const bool ok = bluetooth_rename(mac.toUtf8().constData(), name.toUtf8().constData());
	toast(ok ? "bt_name_changed" : "bt_bluetooth_off");
	if (ok) {
		m_serial = 0xffffffffu;
		poll();
	}
	return ok;
}

bool Bluetooth::setLocalName(const QString &name)
{
	if (!bluetooth_set_local_name(name.toUtf8().constData()))
		return false;
	toast("bt_name_changed");
	poll();
	return true;
}

// --- Pairing ---------------------------------------------------------------------

void Bluetooth::pair(const QString &mac)
{
	if (mac.isEmpty() || pairing())
		return;
	// The name before pairing starts: the notice names the headphones, not
	// their address.
	QString name;
	for (const QVariant &v : std::as_const(m_found)) {
		const QVariantMap d = v.toMap();
		if (d.value(QStringLiteral("mac")).toString() == mac) {
			name = d.value(QStringLiteral("name")).toString();
			break;
		}
	}
	bluetooth_pair(mac.toUtf8().constData());
	m_pairingMac = mac;
	m_pairingName = name;
	m_pairingClock.start();
	m_pairingTimer.start();
	emit pairingChanged();
}

void Bluetooth::stopPairing()
{
	m_pairingTimer.stop();
	m_pairingMac.clear();
	emit pairingChanged();
}

void Bluetooth::watchPairing()
{
	if (m_pairingMac.isEmpty()) {
		stopPairing();
		return;
	}

	// Only once the link is really up: the Connected flag bluez publishes,
	// the same source the list is drawn from.
	bt_device_t devices[BT_MAX_DEVICES];
	const int count = bluetooth_get_paired(devices, BT_MAX_DEVICES);
	const QByteArray mac = m_pairingMac.toUtf8();
	for (int i = 0; i < count; i++) {
		if (devices[i].connected && strcmp(devices[i].mac, mac.constData()) == 0) {
			bluetooth_take_op_result(nullptr, 0); // so the page does not report it too
			stopPairing();
			toast("bt_device_connected");
			poll();
			return;
		}
	}

	// The worker gave up before the link came up, the radio was switched
	// off, or nothing ever came of the request.
	char reported[BT_NAME_MAX];
	if (bluetooth_take_op_result(reported, sizeof(reported)) == BT_OP_FAILED || !bluetooth_get_enabled() ||
	    m_pairingClock.elapsed() > PAIRING_TIMEOUT_MS) {
		stopPairing();
		emit pairingFailed();
	}
}

// --- Audio -------------------------------------------------------------------------

void Bluetooth::refreshCodecs()
{
	bluetooth_refresh_codecs();
	pollAudio();
}

void Bluetooth::chooseCodec(const QString &codec, const QString &ldac)
{
	if (!ldac.isEmpty())
		bluetooth_set_ldac_quality(ldac.toUtf8().constData());
	bluetooth_set_codec(codec.toUtf8().constData());
}

bool Bluetooth::volumeSync() const
{
	return bluetooth_volume_sync();
}

void Bluetooth::setVolumeSync(bool on)
{
	bluetooth_set_volume_sync(on);
	emit audioChanged();
}

bool Bluetooth::hires() const
{
	return bluetooth_hires();
}

void Bluetooth::setHires(bool on)
{
	if (on == bluetooth_hires())
		return;
	bluetooth_set_hires(on);
	toast(on ? "btaudio_hires_on" : "btaudio_hires_off");
	emit audioChanged();
}

bool Bluetooth::resample() const
{
	return config_get_bool("bluetooth", "resample", true);
}

// Takes effect from the next track (audio.c, bluetooth_resampler()).
void Bluetooth::setResample(bool on)
{
	if (on == resample())
		return;
	config_set_bool("bluetooth", "resample", on);
	config_save();
	if (!on)
		toast("btaudio_resample_off");
	emit audioChanged();
}
