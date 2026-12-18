#pragma once

// The graphic equaliser (`Eq` in QML): its ten bands, their width, the curve
// the engine builds from them, and the presets -- the ready-made curves and
// the user's own in <card>/.local/eq. The switch is Sound.eqEnabled.

#include <QObject>
#include <QStringList>
#include <QVariantList>

class EqControl : public QObject {
	Q_OBJECT
	// Tenths of a dB, one per band.
	Q_PROPERTY(QVariantList bands READ bands NOTIFY changed)
	// EQ_WIDTH_*: 0 wide, 1 normal, 2 narrow.
	Q_PROPERTY(int width READ width WRITE setWidth NOTIFY changed)
	// What the engine takes off the level against clipping, tenths (<= 0).
	Q_PROPERTY(int headroom READ headroom NOTIFY changed)
	Q_PROPERTY(QVariantList freqs READ freqs CONSTANT)
	Q_PROPERTY(int maxDb READ maxDb CONSTANT)
	Q_PROPERTY(int stepTenths READ stepTenths CONSTANT)
	// The ready-made curves, by language key.
	Q_PROPERTY(QStringList defaultPresets READ defaultPresets CONSTANT)

public:
	static EqControl *instance();

	QVariantList bands() const;
	int width() const;
	void setWidth(int width);
	int headroom() const;
	QVariantList freqs() const;
	int maxDb() const;
	int stepTenths() const;
	QStringList defaultPresets() const;

	// Clamped and rounded to the step; not written to the file until save().
	Q_INVOKABLE void setBand(int band, int tenths);
	Q_INVOKABLE void save();
	Q_INVOKABLE void reset();

	// The response, tenths of a dB, at each frequency of `freqs` (Hz), at the
	// rate the page draws it for.
	Q_INVOKABLE QVariantList response(const QVariantList &freqs) const;

	Q_INVOKABLE void applyDefault(int index);
	Q_INVOKABLE QStringList savedPresets() const;
	Q_INVOKABLE bool loadPreset(const QString &name);
	Q_INVOKABLE bool savePreset(const QString &name);
	Q_INVOKABLE bool deletePreset(const QString &name);

signals:
	void changed();

private:
	EqControl();
};
