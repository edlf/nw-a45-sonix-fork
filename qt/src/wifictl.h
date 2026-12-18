#pragma once

// The Wi-Fi radio as QML sees it (`Wifi`): the switch, where the radio is,
// the networks around, and what the pages ask of it (src/system/net/wifi.h).
//
// The backend has no callbacks: everything is polled. Slowly whenever the
// screen is lit, so a binding to `enabled` or `state` (the control centre)
// follows the radio; twice a second while a Wi-Fi page is watching, which is
// also when the outcome of a connect or a forget is reported (toasts, and
// passwordNeeded when a passphrase was refused).

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class Wifi : public QObject {
	Q_OBJECT
	// False when the device has no Wi-Fi at all.
	Q_PROPERTY(bool available READ available NOTIFY stateChanged)
	// The switch, as the user left it ([wireless] wifi).
	Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY stateChanged)
	// The radio is being brought up or down.
	Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
	// Up and answering: a scan started now finds something.
	Q_PROPERTY(bool ready READ ready NOTIFY stateChanged)
	// Wifi.Off, On, Connecting, Connected.
	Q_PROPERTY(int state READ state NOTIFY stateChanged)
	Q_PROPERTY(QString ssid READ ssid NOTIFY stateChanged)
	// 0..3, the live link's.
	Q_PROPERTY(int bars READ bars NOTIFY stateChanged)
	Q_PROPERTY(bool scanning READ scanning NOTIFY stateChanged)
	// What the network list should say while it has nothing to show yet: a
	// sweep running, the radio coming up, or the first sweep not asked for.
	Q_PROPERTY(bool searching READ searching NOTIFY stateChanged)
	// The network in use ({} when none), and the others, strongest first:
	// { ssid, signal, bars, secured, saved, current }.
	Q_PROPERTY(QVariantMap current READ current NOTIFY networksChanged)
	Q_PROPERTY(QVariantList networks READ networks NOTIFY networksChanged)
	// "Keep Wi-Fi on" ([wireless] keep_on).
	Q_PROPERTY(bool keepOn READ keepOn WRITE setKeepOn NOTIFY keepOnChanged)

	// The first-start setup (WifiSetup.qml): the status line under the list.
	Q_PROPERTY(QString setupStatus READ setupStatus NOTIFY setupChanged)
	Q_PROPERTY(bool setupJoining READ setupJoining NOTIFY setupChanged)

public:
	enum State { Off = 0, On, Connecting, Connected };
	Q_ENUM(State)

	static Wifi *instance();

	bool available() const { return m_available; }
	bool enabled() const { return m_enabled; }
	void setEnabled(bool on);
	bool busy() const { return m_busy; }
	bool ready() const { return m_enabled && !m_busy; }
	int state() const { return m_state; }
	QString ssid() const { return m_ssid; }
	int bars() const { return m_bars; }
	bool scanning() const { return m_scanning; }
	bool searching() const;
	QVariantMap current() const { return m_current; }
	QVariantList networks() const { return m_networks; }
	bool keepOn() const;
	void setKeepOn(bool on);
	QString setupStatus() const { return m_setupStatus; }
	bool setupJoining() const { return m_setupJoining; }

	// A page that shows the radio calls watch() when it comes on screen and
	// unwatch() when it goes: the fast poll, and the outcome reports.
	Q_INVOKABLE void watch();
	Q_INVOKABLE void unwatch();
	Q_INVOKABLE void scan();
	// A tap on a network: joins it, or asks (passwordNeeded) for a passphrase
	// for a secured network not saved yet.
	Q_INVOKABLE void tap(const QString &ssid);
	Q_INVOKABLE void join(const QString &ssid, const QString &psk);
	Q_INVOKABLE void disconnectNetwork();
	Q_INVOKABLE void forget(const QString &ssid);
	// The details of a network: ssid, ip, mac, signal (dBm, 0 unknown),
	// security (a name, "" for open, absent when unknown), secured.
	Q_INVOKABLE QVariantMap details(const QString &ssid) const;

	// The first-start setup: turns the radio on for the time of it, scans
	// again every ten seconds, and ends with setupFinished.
	Q_INVOKABLE void setupBegin();
	Q_INVOKABLE void setupJoin(const QString &ssid, const QString &psk);
	Q_INVOKABLE void setupSkip();

signals:
	void stateChanged();
	void networksChanged();
	void keepOnChanged();
	void setupChanged();
	// A passphrase is wanted: a secured network tapped, or a passphrase the
	// access point turned down.
	void passwordNeeded(const QString &ssid);
	void setupPasswordNeeded(const QString &ssid);
	void setupFinished(bool joined);

private:
	Wifi();
	void poll();
	void pollSetup();
	void takeResult();
	void setupEnd(bool joined);
	void updateTimer();
	void toast(const char *key);

	QTimer m_poll;
	int m_watchers = 0;
	bool m_available = false;
	bool m_enabled = false;
	bool m_busy = false;
	int m_state = Off;
	QString m_ssid;
	int m_bars = 0;
	bool m_scanning = false;
	bool m_scannedSinceOn = false;
	unsigned m_serial = 0xffffffffu;
	bool m_drawnSearching = false;
	bool m_drawnEnabled = false;
	QVariantMap m_current;
	QVariantList m_networks;

	bool m_setup = false;
	bool m_setupRadioWasOn = false;
	bool m_setupJoining = false;
	QString m_setupPending;
	QString m_setupStatus;
	qint64 m_setupLastScan = 0;
	unsigned m_setupSerial = 0;
};
