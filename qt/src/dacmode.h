#pragma once

// USB DAC mode (`Dac` in QML): the player as a sound card for a computer
// (usbdac.c). Polled twice a second while a page watches it.

#include <QObject>
#include <QString>
#include <QTimer>

class DacMode : public QObject {
	Q_OBJECT
	// On or on its way, and not on its way off: what the switch shows. A start
	// that failed does not leave the switch on.
	Q_PROPERTY(bool on READ on NOTIFY changed)
	Q_PROPERTY(bool active READ active NOTIFY changed)
	// 0 off, 1 starting, 2 waiting for the computer, 3 streaming, 4 error.
	Q_PROPERTY(int state READ state NOTIFY changed)
	// "44.1 kHz", "DXD  352.8 kHz", "DSD64"; empty unless streaming.
	Q_PROPERTY(QString format READ format NOTIFY changed)
	Q_PROPERTY(QString error READ error NOTIFY changed)
	Q_PROPERTY(bool charging READ charging NOTIFY changed)
	// Set by the page while it is up: the poll runs only then.
	Q_PROPERTY(bool watching READ watching WRITE setWatching NOTIFY watchingChanged)

public:
	static DacMode *instance();

	bool on() const;
	bool active() const;
	int state() const;
	QString format() const;
	QString error() const;
	bool charging() const;
	bool watching() const { return m_watching; }
	void setWatching(bool on);

	Q_INVOKABLE void setOn(bool on);
	// Says in words what it did: the two glyphs differ by one thin stroke.
	Q_INVOKABLE void toggleCharging();

signals:
	void changed();
	void watchingChanged();

private:
	DacMode();
	void poll();

	QTimer m_timer;
	unsigned m_serial = (unsigned)-1;
	bool m_watching = false;
};
