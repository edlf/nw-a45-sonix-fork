#pragma once

// The status bar's readings (`Status` in QML): time, battery, volume, radios.

#include <QObject>
#include <QString>
#include <QTimer>

class Status : public QObject {
	Q_OBJECT
	Q_PROPERTY(QString time READ time NOTIFY timeChanged)
	Q_PROPERTY(QString timeSuffix READ timeSuffix NOTIFY timeChanged)
	Q_PROPERTY(int battery READ battery NOTIFY batteryChanged)
	// 0 no cable, 1 cable but nothing going in (full, or held at the limit),
	// 2 charging.
	Q_PROPERTY(int charge READ charge NOTIFY batteryChanged)
	Q_PROPERTY(int volume READ volume NOTIFY volumeChanged)
	Q_PROPERTY(bool bluetoothOn READ bluetoothOn NOTIFY radiosChanged)
	Q_PROPERTY(bool bluetoothConnected READ bluetoothConnected NOTIFY radiosChanged)
	Q_PROPERTY(bool wifiOn READ wifiOn NOTIFY radiosChanged)
	// 0..3, -1 when not connected.
	Q_PROPERTY(int wifiBars READ wifiBars NOTIFY radiosChanged)

public:
	static Status *instance();
	void start();

	QString time() const { return m_time; }
	QString timeSuffix() const { return m_suffix; }
	int battery() const { return m_battery; }
	int charge() const { return m_charge; }
	int volume() const { return m_volume; }
	bool bluetoothOn() const { return m_btOn; }
	bool bluetoothConnected() const { return m_btConnected; }
	bool wifiOn() const { return m_wifiOn; }
	int wifiBars() const { return m_wifiBars; }

	Q_INVOKABLE void changeVolume(int delta);
	Q_INVOKABLE void setVolume(int percent);
	// From the backend (ui_notify_volume).
	void volumeFromBackend(int percent);

signals:
	void timeChanged();
	void batteryChanged();
	void volumeChanged();
	void radiosChanged();
	// The level moved by a key or a remote: the pop-up shows.
	void volumeKeyed();

private:
	Status();
	void pollClock();
	void pollBattery();
	void pollRadios();

	QTimer m_clock, m_battery_t, m_radios;
	QString m_time, m_suffix;
	int m_battery = -1, m_charge = 0, m_volume = 0;
	bool m_btOn = false, m_btConnected = false, m_wifiOn = false;
	int m_wifiBars = -1;
};
