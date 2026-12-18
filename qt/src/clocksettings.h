#pragma once

// The date, the time and the time zone (`ClockSettings` in QML): the Date and
// time page, from the settings or as the last step of the first start.

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class ClockSettings : public QObject {
	Q_OBJECT
	// Set by the network (true) or by hand.
	Q_PROPERTY(bool automatic READ automatic WRITE setAutomatic NOTIFY changed)
	Q_PROPERTY(bool use24h READ use24h WRITE setUse24h NOTIFY changed)
	Q_PROPERTY(bool dst READ dst WRITE setDst NOTIFY changed)
	Q_PROPERTY(bool isSet READ isSet NOTIFY changed)
	// The zones of the list: { minutes, offset ("UTC+01:00"), places (a key) }.
	Q_PROPERTY(QVariantList zones READ zones CONSTANT)
	// The entry in use, or -1 while none has been chosen.
	Q_PROPERTY(int zoneIndex READ zoneIndex NOTIFY changed)
	// The zone row's value: the offset, the city the network found, or "".
	Q_PROPERTY(QString zoneText READ zoneText NOTIFY changed)
	Q_PROPERTY(bool zoneAutomatic READ zoneAutomatic NOTIFY changed)
	// The line under the tabs in automatic: a translation key.
	Q_PROPERTY(QString autoStatus READ autoStatus NOTIFY changed)
	// Bumped when the local time may have moved (a zone, daylight saving, the
	// network): the page puts its wheels back on the clock.
	Q_PROPERTY(int clockRev READ clockRev NOTIFY clockMoved)

public:
	static ClockSettings *instance();

	bool automatic() const;
	void setAutomatic(bool on);
	bool use24h() const;
	void setUse24h(bool on);
	bool dst() const;
	void setDst(bool on);
	bool isSet() const;
	QVariantList zones() const;
	int zoneIndex() const;
	QString zoneText() const;
	bool zoneAutomatic() const;
	QString autoStatus() const;
	int clockRev() const { return m_rev; }

	// The page is up (or down): the automatic mode's once-a-second watch runs
	// only while it is. `firstBoot`: the last step of the first start, where
	// automatic is chosen when the Wi-Fi step has connected.
	Q_INVOKABLE void pageShown(bool firstBoot);
	Q_INVOKABLE void pageHidden();
	Q_INVOKABLE void setZone(int index);
	// What the clock says now: { year, month (1-12), day, hour (0-23), minute }.
	Q_INVOKABLE QVariantMap now() const;
	// The user's date and time. False when the clock could not be set.
	Q_INVOKABLE bool setTime(int year, int month, int day, int hour, int minute);
	// The answer to askEnableWifi.
	Q_INVOKABLE void enableWifi();
	// First boot: is a clock still needed?
	Q_INVOKABLE bool needed() const;

	static const int YEAR_FIRST = 2025;
	static const int YEAR_LAST = 2044;

signals:
	void changed();
	void clockMoved();
	// Automatic chosen with Wi-Fi off: the page asks whether to turn it on.
	void askEnableWifi();

private:
	ClockSettings();
	void tick();
	void autoStart();
	void resetRetries();
	bool wifiOnline() const;

	QTimer m_tick;
	int m_rev = 0;
	unsigned m_seenSyncs = 0;
	bool m_waitingWifi = false;
	int m_retriesLeft = 0;
	bool m_retryPending = false;
	qint64 m_retrySince = 0;
	bool m_shown = false;
};
