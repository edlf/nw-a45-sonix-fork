#pragma once

// What the shell keeps above every page (`Shell` in QML): the first start
// (the language question), the low battery watch, and the
// status bar's readings Status does not carry (the jacks, the USB-C port, the
// Bluetooth codec).

#include <QObject>
#include <QString>
#include <QTimer>

class Shell : public QObject {
	Q_OBJECT
	// The status bar: headphones in the jack, a DAC on the USB-C port, and the
	// colour of the Bluetooth codec in use ("" for none).
	Q_PROPERTY(bool headphones READ headphones NOTIFY outputsChanged)
	Q_PROPERTY(bool usbAudio READ usbAudio NOTIFY outputsChanged)
	Q_PROPERTY(QString codecColor READ codecColor NOTIFY outputsChanged)

	// The low battery shutdown: seconds left, 0 while none is under way.
	Q_PROPERTY(int countdown READ countdown NOTIFY countdownChanged)


public:
	static Shell *instance();
	void start();

	bool headphones() const { return m_headphones; }
	bool usbAudio() const { return m_usb; }
	QString codecColor() const { return m_codecColor; }
	int countdown() const { return m_countdown; }

	// Nobody has answered the language question yet: the first start.
	Q_INVOKABLE bool languageNeeded() const;
	// Which step of the first start to show now: "welcome", "time" or "".
	// A screenshot run (SONIX_SHOT) shows none, unless SONIX_SHOT_FIRST names
	// one ("welcome", "language", "time").
	Q_INVOKABLE QString firstStep() const;
	// The language on the list is the answer: written down.
	Q_INVOKABLE void confirmLanguage();
	// Held while a first-start panel is up: blanking would take the touch
	// screen with it.
	Q_INVOKABLE void holdScreen(bool hold);

signals:
	void outputsChanged();
	void countdownChanged();
	// The 5 % notice.
	void lowBattery(int percent);

private:
	Shell();
	void pollOutputs();
	void checkBattery();
	void countdownTick();

	QTimer m_outputs, m_battery, m_countdownTimer;
	bool m_headphones = false, m_usb = false;
	int m_lastUsb = -1;
	QString m_codecColor;
	int m_countdown = 0;
	int m_lowReadings = 0;
	bool m_warned = false;
};
