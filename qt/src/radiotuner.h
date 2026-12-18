#pragma once

// The FM radio (`Radio` in QML): the tuner (fmradio.c), its frequency, step
// and six presets in [radio]. The page turns it on when it opens and off when
// it closes; while it is on, it is polled twice a second for the signal, the
// end of a seek, and music started over it -- which wins.

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

class RadioTuner : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool on READ on NOTIFY changed)
	Q_PROPERTY(bool seeking READ seeking NOTIFY changed)
	Q_PROPERTY(int khz READ khz NOTIFY changed)
	// "94.0", "94.05".
	Q_PROPERTY(QString mhz READ mhz NOTIFY changed)
	// -1 while there is no reading.
	Q_PROPERTY(int signal READ signal NOTIFY changed)
	Q_PROPERTY(bool stereo READ stereo NOTIFY changed)
	// 50 or 100 kHz; never finer than the raster.
	Q_PROPERTY(int step READ step WRITE setStep NOTIFY changed)
	// Whether the tuner's raster allows a choice of step.
	Q_PROPERTY(bool stepChoice READ stepChoice CONSTANT)
	// Six slots, kHz, 0 when empty.
	Q_PROPERTY(QList<int> presets READ presets NOTIFY changed)

public:
	static RadioTuner *instance();

	bool on() const;
	bool seeking() const;
	int khz() const;
	QString mhz() const { return format(khz()); }
	int signal() const { return m_signal; }
	bool stereo() const { return m_stereo; }
	int step() const { return m_step; }
	void setStep(int khz);
	bool stepChoice() const;
	QList<int> presets() const;

	Q_INVOKABLE static QString format(int khz);
	Q_INVOKABLE void powerOn();
	Q_INVOKABLE void powerOff();
	// -2 seek down, -1 step down, 1 step up, 2 seek up.
	Q_INVOKABLE void tune(int what);
	// A tap tunes to the preset, or keeps the station in it when it is empty;
	// `store` keeps it whatever it held.
	Q_INVOKABLE void preset(int slot, bool store);

signals:
	void changed();

private:
	RadioTuner();
	void poll();
	bool ready();
	void tuneTo(int khz);
	void remember();

	QTimer m_timer;
	int m_step = 100;
	bool m_wasBusy = false;
	int m_signal = -1;
	bool m_stereo = false;
};
