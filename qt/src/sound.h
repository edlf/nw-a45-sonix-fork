#pragma once

// The sound settings, as QML sees them (`Sound`): bit-perfect and what it
// holds off, ReplayGain, the two equalisers' switches, the effects
// (soundfield, crossfeed, balance, mono), the fade, the volume limit and the
// codec's own controls (gain mode, DAC EQ). The engines are the backend's
// (eq.c, replaygain.c, alsa-controls.c, daceq.c); this is their switchboard,
// shared by the Audio settings pages and the control centre, so a change made
// in one place shows in the other.

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class Sound : public QObject {
	Q_OBJECT
	// While on, the samples reach the DAC as decoded; the settings below that
	// touch the sound are held off and put back afterwards.
	Q_PROPERTY(bool bitPerfect READ bitPerfect WRITE setBitPerfect NOTIFY changed)
	// replaygain_mode_t: 0 off, 1 track, 2 album, 3 track when shuffled.
	Q_PROPERTY(int replayGain READ replayGain WRITE setReplayGain NOTIFY changed)
	Q_PROPERTY(bool eqEnabled READ eqEnabled WRITE setEqEnabled NOTIFY changed)
	Q_PROPERTY(bool peqEnabled READ peqEnabled WRITE setPeqEnabled NOTIFY changed)

	Q_PROPERTY(bool soundfield READ soundfield WRITE setSoundfield NOTIFY changed)
	// Hundredths, 0..200 in steps of 5.
	Q_PROPERTY(int soundfieldWidth READ soundfieldWidth WRITE setSoundfieldWidth NOTIFY changed)

	Q_PROPERTY(bool crossfeed READ crossfeed WRITE setCrossfeed NOTIFY changed)
	Q_PROPERTY(int crossfeedLevel READ crossfeedLevel WRITE setCrossfeedLevel NOTIFY changed)
	Q_PROPERTY(int crossfeedCutoff READ crossfeedCutoff WRITE setCrossfeedCutoff NOTIFY changed)
	Q_PROPERTY(int crossfeedDelay READ crossfeedDelay WRITE setCrossfeedDelay NOTIFY changed)

	Q_PROPERTY(bool balance READ balance WRITE setBalance NOTIFY changed)
	// Tenths of a dB, -200..200 in steps of 5; negative leans left.
	Q_PROPERTY(int balanceValue READ balanceValue WRITE setBalanceValue NOTIFY changed)
	Q_PROPERTY(bool mono READ mono WRITE setMono NOTIFY changed)

	Q_PROPERTY(bool fade READ fade WRITE setFade NOTIFY changed)
	Q_PROPERTY(int fadeSeconds READ fadeSeconds WRITE setFadeSeconds NOTIFY changed)

	Q_PROPERTY(bool volumeLimit READ volumeLimit WRITE setVolumeLimit NOTIFY changed)
	Q_PROPERTY(int limitPhones READ limitPhones NOTIFY changed)
	Q_PROPERTY(int limitUsb READ limitUsb NOTIFY changed)
	Q_PROPERTY(int limitMin READ limitMin CONSTANT)

	// The driver's volume tables, by its names; empty without any.
	Q_PROPERTY(QStringList gainModes READ gainModes CONSTANT)
	Q_PROPERTY(int gainMode READ gainMode WRITE setGainMode NOTIFY changed)

	Q_PROPERTY(bool dacEqAvailable READ dacEqAvailable CONSTANT)
	Q_PROPERTY(bool dacEq READ dacEq WRITE setDacEq NOTIFY changed)
	// [{ name: "100 Hz", db: 0 }, ...]
	Q_PROPERTY(QVariantList dacEqBands READ dacEqBands NOTIFY changed)
	Q_PROPERTY(int dacEqMin READ dacEqMin CONSTANT)
	Q_PROPERTY(int dacEqMax READ dacEqMax CONSTANT)
	// What the codec's anti-clipping takes off, tenths of a dB (0 or more).
	Q_PROPERTY(int dacEqPulled READ dacEqPulled NOTIFY changed)

public:
	static Sound *instance();

	// At startup, before anything plays: bit-perfect, the fade, the gain mode,
	// the DAC EQ, and the bit-perfect hold made to agree with its switch.
	static void applyAtBoot();

	bool bitPerfect() const;
	void setBitPerfect(bool on);
	int replayGain() const;
	void setReplayGain(int mode);
	// The switch: back on, to whichever mode was chosen last.
	Q_INVOKABLE void setReplayGainOn(bool on);
	bool eqEnabled() const;
	void setEqEnabled(bool on);
	bool peqEnabled() const;
	void setPeqEnabled(bool on);

	bool soundfield() const;
	void setSoundfield(bool on);
	int soundfieldWidth() const;
	void setSoundfieldWidth(int hundredths);

	bool crossfeed() const;
	void setCrossfeed(bool on);
	int crossfeedLevel() const;
	void setCrossfeedLevel(int v);
	int crossfeedCutoff() const;
	void setCrossfeedCutoff(int v);
	int crossfeedDelay() const;
	void setCrossfeedDelay(int v);
	Q_INVOKABLE void crossfeedDefaults();

	bool balance() const;
	void setBalance(bool on);
	int balanceValue() const;
	void setBalanceValue(int tenths);
	bool mono() const;
	void setMono(bool on);

	bool fade() const;
	void setFade(bool on);
	int fadeSeconds() const;
	void setFadeSeconds(int seconds);

	bool volumeLimit() const;
	void setVolumeLimit(bool on);
	int limitPhones() const;
	int limitUsb() const;
	int limitMin() const;
	// output: 0 the jack, 1 USB. Written as it moves; saveLimits() on release.
	Q_INVOKABLE void setLimit(int output, int percent);
	Q_INVOKABLE void saveLimits();

	QStringList gainModes() const;
	int gainMode() const;
	void setGainMode(int index);

	bool dacEqAvailable() const;
	bool dacEq() const;
	void setDacEq(bool on);
	QVariantList dacEqBands() const;
	int dacEqMin() const;
	int dacEqMax() const;
	int dacEqPulled() const;
	// Writes the codec: on release only, each write dips the output.
	Q_INVOKABLE void setDacEqBand(int band, int db);
	Q_INVOKABLE void resetDacEq();

	// Something switched the engines behind this object's back (the control
	// centre): every binding reads them again.
	Q_INVOKABLE void refresh() { emit changed(); }

	// A notice at the foot of the screen, of a language key.
	Q_INVOKABLE void toast(const QString &key);

signals:
	void changed();

private:
	Sound() = default;
	void hold(bool on);
	void volumeMoved();
};
