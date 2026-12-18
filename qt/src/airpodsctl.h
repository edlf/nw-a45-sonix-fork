#pragma once

// A pair of AirPods on the other end (`AirPods` in QML): battery, noise
// control and the stem's press-and-hold cycle (src/system/bluetooth/airpods.h).
// The backend finds the pair by itself; this only reads what it found,
// every 700 ms while a page that shows it is watching.

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantMap>

class AirPods : public QObject {
	Q_OBJECT
	// The protocol session is up: there is a pair to show.
	Q_PROPERTY(bool present READ present NOTIFY changed)
	// "AirPods Pro 2": a product name, never translated; "" when unknown.
	Q_PROPERTY(QString name READ name NOTIFY changed)
	// AirPods.Unknown, Gen1 .. Gen4, Pro, Max: for the pictures.
	Q_PROPERTY(int model READ model NOTIFY changed)
	Q_PROPERTY(bool haveBattery READ haveBattery NOTIFY changed)
	// Each { known, reporting, percent, charging }. `single` is the Max's one
	// battery, known only on a Max.
	Q_PROPERTY(QVariantMap left READ left NOTIFY changed)
	Q_PROPERTY(QVariantMap right READ right NOTIFY changed)
	Q_PROPERTY(QVariantMap single READ single NOTIFY changed)
	Q_PROPERTY(QVariantMap chargingCase READ chargingCase NOTIFY changed)
	Q_PROPERTY(bool hasNoiseControl READ hasNoiseControl NOTIFY changed)
	Q_PROPERTY(bool hasAdaptive READ hasAdaptive NOTIFY changed)
	Q_PROPERTY(bool hasPressHold READ hasPressHold NOTIFY changed)
	// AirPods.NoiseUnknown, NoiseOff, Cancellation, Transparency, Adaptive.
	Q_PROPERTY(int noise READ noise NOTIFY changed)
	// The AirPods.Cycle* bits the long press steps through.
	Q_PROPERTY(int cycle READ cycle NOTIFY changed)

public:
	enum Model { Unknown = 0, Gen1, Gen2, Gen3, Gen4, Pro, Max };
	Q_ENUM(Model)
	enum Noise { NoiseUnknown = 0, NoiseOff, Cancellation, Transparency, Adaptive };
	Q_ENUM(Noise)
	enum CycleBit { CycleCancellation = 0x02, CycleTransparency = 0x04, CycleAdaptive = 0x08 };
	Q_ENUM(CycleBit)

	static AirPods *instance();

	bool present() const { return m_present; }
	QString name() const { return m_name; }
	int model() const { return m_model; }
	bool haveBattery() const { return m_haveBattery; }
	QVariantMap left() const { return m_left; }
	QVariantMap right() const { return m_right; }
	QVariantMap single() const { return m_single; }
	QVariantMap chargingCase() const { return m_case; }
	bool hasNoiseControl() const { return m_hasNoise; }
	bool hasAdaptive() const { return m_hasAdaptive; }
	bool hasPressHold() const { return m_hasPressHold; }
	int noise() const { return m_noise; }
	int cycle() const { return m_cycle; }

	Q_INVOKABLE void watch();
	Q_INVOKABLE void unwatch();
	Q_INVOKABLE void setNoise(int mode);
	// One mode in or out of the cycle. Refused (the state stays) when it
	// would leave fewer than two: the headphones require two.
	Q_INVOKABLE void setCycleMode(int bit, bool on);

signals:
	void changed();

private:
	AirPods();
	void poll(bool force);
	void updateTimer();

	QTimer m_poll;
	int m_watchers = 0;
	unsigned m_serial = 0xffffffffu;
	bool m_present = false;
	QString m_name;
	int m_model = Unknown;
	bool m_haveBattery = false;
	QVariantMap m_left, m_right, m_single, m_case;
	bool m_hasNoise = false, m_hasAdaptive = false, m_hasPressHold = false;
	int m_noise = NoiseUnknown;
	int m_cycle = 0;
};
