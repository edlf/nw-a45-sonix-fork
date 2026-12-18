#pragma once

// The Bluetooth radio as QML sees it (`Bluetooth`): the switch, the devices,
// pairing, the player's own name, and the headphone side of the audio
// (src/system/bluetooth/bluetooth.h).
//
// Polled, like the backend expects: every two seconds while the screen is lit,
// so a binding to `enabled` or `connected` (the control centre) follows the
// radio, and twice a second while a Bluetooth page watches, which is also when
// the outcome of a connect, a disconnect or a forget is reported. A pairing is
// watched on its own until the device is really connected, whatever page is
// on screen by then.

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <QElapsedTimer>

class Bluetooth : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool available READ available NOTIFY stateChanged)
	// The switch ([wireless] bluetooth).
	Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY stateChanged)
	// The stack is being loaded or taken down (ten seconds the first time).
	Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
	// Up and answering: a scan started now finds something.
	Q_PROPERTY(bool ready READ ready NOTIFY stateChanged)
	// Bluetooth.Off, On, Connected.
	Q_PROPERTY(int state READ state NOTIFY stateChanged)
	Q_PROPERTY(bool connected READ connected NOTIFY stateChanged)
	// The name of the device on the other end, "" when none.
	Q_PROPERTY(QString connectedName READ connectedName NOTIFY stateChanged)
	Q_PROPERTY(bool scanning READ scanning NOTIFY stateChanged)
	// Headphones are the output now.
	Q_PROPERTY(bool audioActive READ audioActive NOTIFY stateChanged)
	// The player's own name, as other devices see it.
	Q_PROPERTY(QString localName READ localName NOTIFY stateChanged)

	// Paired devices, then the ones a scan turned up: { mac, name, connected }.
	Q_PROPERTY(QVariantList paired READ paired NOTIFY devicesChanged)
	Q_PROPERTY(QVariantList found READ found NOTIFY devicesChanged)

	// A pairing under way (BtPairing.qml) and the device's name.
	Q_PROPERTY(bool pairing READ pairing NOTIFY pairingChanged)
	Q_PROPERTY(QString pairingName READ pairingName NOTIFY pairingChanged)

	// The codec the headphones are on, "" when nothing is connected.
	Q_PROPERTY(QString codec READ codec NOTIFY audioChanged)
	// The rows of the codec page: { label, codec, ldac, inUse }. LDAC comes
	// three times, one per bit rate.
	Q_PROPERTY(QVariantList codecRows READ codecRows NOTIFY audioChanged)
	Q_PROPERTY(bool volumeSync READ volumeSync WRITE setVolumeSync NOTIFY audioChanged)
	Q_PROPERTY(bool hires READ hires WRITE setHires NOTIFY audioChanged)
	// [bluetooth] resample: every track reaches the headphones at their rate.
	Q_PROPERTY(bool resample READ resample WRITE setResample NOTIFY audioChanged)

public:
	enum State { Off = 0, On, Connected };
	Q_ENUM(State)

	static Bluetooth *instance();

	bool available() const { return m_available; }
	bool enabled() const { return m_enabled; }
	void setEnabled(bool on);
	bool busy() const { return m_busy; }
	bool ready() const { return m_available && m_enabled && !m_busy; }
	int state() const { return m_state; }
	bool connected() const { return m_state == Connected; }
	QString connectedName() const { return m_connectedName; }
	bool scanning() const { return m_scanning; }
	bool audioActive() const { return m_audioActive; }
	QString localName() const { return m_localName; }
	QVariantList paired() const { return m_paired; }
	QVariantList found() const { return m_found; }
	bool pairing() const { return m_pairingTimer.isActive(); }
	QString pairingName() const { return m_pairingName; }
	QString codec() const { return m_codec; }
	QVariantList codecRows() const { return m_codecRows; }
	bool volumeSync() const;
	void setVolumeSync(bool on);
	bool hires() const;
	void setHires(bool on);
	bool resample() const;
	void setResample(bool on);

	// A page that shows the radio: the fast poll and the outcome reports.
	Q_INVOKABLE void watch();
	Q_INVOKABLE void unwatch();
	// Visible to other devices: only while the Bluetooth page is open.
	Q_INVOKABLE void setDiscoverable(bool on);
	// Starts a sweep, or stops the one running.
	Q_INVOKABLE void toggleScan();
	Q_INVOKABLE void stopScan();
	Q_INVOKABLE void refresh();
	Q_INVOKABLE void connectDevice(const QString &mac);
	Q_INVOKABLE void disconnectDevice(const QString &mac);
	Q_INVOKABLE void forget(const QString &mac);
	// The name a paired device is shown under here; "" gives it back its
	// own. False when Bluetooth is off.
	Q_INVOKABLE bool rename(const QString &mac, const QString &name);
	// Pairs a found device and watches until it is connected.
	Q_INVOKABLE void pair(const QString &mac);
	// False for a name that is empty once trimmed.
	Q_INVOKABLE bool setLocalName(const QString &name);
	Q_INVOKABLE void refreshCodecs();
	// Moves the link that is up onto a codec (and LDAC onto a bit rate).
	Q_INVOKABLE void chooseCodec(const QString &codec, const QString &ldac);

signals:
	void stateChanged();
	void devicesChanged();
	void pairingChanged();
	void audioChanged();
	// The pairing ended without a connection.
	void pairingFailed();
	// Something to say in a notice that has to be acknowledged: a key of the
	// language file.
	void notice(const QString &key);

private:
	Bluetooth();
	void poll();
	void pollAudio();
	void watchPairing();
	void stopPairing();
	void updateTimer();
	void toast(const char *key);

	enum Action { ActionNone, ActionConnect, ActionDisconnect, ActionForget };

	QTimer m_poll;
	QTimer m_pairingTimer;
	QElapsedTimer m_pairingClock;
	int m_watchers = 0;
	bool m_available = false;
	bool m_enabled = false;
	bool m_busy = false;
	int m_state = Off;
	QString m_connectedName;
	bool m_scanning = false;
	bool m_audioActive = false;
	QString m_localName;
	unsigned m_serial = 0xffffffffu;
	bool m_drawnEnabled = false;
	QVariantList m_paired;
	QVariantList m_found;
	Action m_lastAction = ActionNone;
	QString m_pairingMac;
	QString m_pairingName;
	QString m_codec;
	QVariantList m_codecRows;
};
