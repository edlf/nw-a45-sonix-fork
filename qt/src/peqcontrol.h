#pragma once

// The parametric equaliser (`Peq` in QML): ten bands of shape, frequency,
// gain and Q, the pre-gain, the response curve, and the presets (Equalizer
// APO files in <card>/PEQ). The switch is Sound.peqEnabled.

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class PeqControl : public QObject {
	Q_OBJECT
	// [{ on, type, freq, gain (tenths), q (hundredths) }, ...]
	Q_PROPERTY(QVariantList bands READ bands NOTIFY changed)
	Q_PROPERTY(int preamp READ preamp WRITE setPreamp NOTIFY changed)
	// What the engine takes off the level on its own, tenths (<= 0).
	Q_PROPERTY(int headroom READ headroom NOTIFY changed)
	// The response at GRAPH_POINTS frequencies, 20 Hz to 20 kHz by decade,
	// tenths of a dB.
	Q_PROPERTY(QVariantList curve READ curve NOTIFY changed)
	Q_PROPERTY(int count READ count CONSTANT)

	// The sliders' ranges, in steps.
	Q_PROPERTY(int freqSteps READ freqSteps CONSTANT)
	Q_PROPERTY(int gainSteps READ gainSteps CONSTANT)
	Q_PROPERTY(int qSteps READ qSteps CONSTANT)
	Q_PROPERTY(int preampSteps READ preampSteps CONSTANT)

public:
	static PeqControl *instance();

	QVariantList bands() const;
	int preamp() const;
	void setPreamp(int tenths);
	int headroom() const;
	QVariantList curve() const;
	int count() const;
	int freqSteps() const;
	int gainSteps() const;
	int qSteps() const;
	int preampSteps() const;

	// One field of a band: "on", "type", "freq", "gain", "q". Clamped and
	// saved by the engine.
	Q_INVOKABLE void setBand(int band, const QString &field, int value);
	Q_INVOKABLE void resetBand(int band);
	Q_INVOKABLE void reset();

	// Frequency and Q move on their sliders logarithmically: on a linear
	// 20..20000 one, all below 500 Hz would fit in its first two percent.
	Q_INVOKABLE int freqFromIndex(int index) const;
	Q_INVOKABLE int indexFromFreq(int hz) const;
	Q_INVOKABLE int gainFromIndex(int index) const;
	Q_INVOKABLE int indexFromGain(int tenths) const;
	Q_INVOKABLE int qFromIndex(int index) const;
	Q_INVOKABLE int indexFromQ(int cent) const;
	Q_INVOKABLE int preampFromIndex(int index) const;
	Q_INVOKABLE int indexFromPreamp(int tenths) const;

	// What the keypad typed, "12,5" or "-3", into a band's gain (kind 0), its
	// Q (1) or the preamp (2), clamped to its limits.
	Q_INVOKABLE void enter(int kind, int band, const QString &text);

	Q_INVOKABLE QStringList presets() const;
	// -1 when the file cannot be used; otherwise how many of its filters were
	// left out.
	Q_INVOKABLE int loadPreset(const QString &name);
	Q_INVOKABLE bool savePreset(const QString &name);
	Q_INVOKABLE bool deletePreset(const QString &name);

	// For AutoEq: something else changed the chain.
	void reload() { emit changed(); }

signals:
	void changed();

private:
	PeqControl();
};
