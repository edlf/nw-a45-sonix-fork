#pragma once

// Settings, as QML sees them (`Config`): the config file (section/key), plus
// the settings that have to act on the backend when they change.

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class Settings : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool gapless READ gapless WRITE setGapless NOTIFY changed)
	Q_PROPERTY(int brightness READ brightness WRITE setBrightness NOTIFY changed)
	Q_PROPERTY(int maxBrightness READ maxBrightness CONSTANT)
	// Index into screenOffChoices.
	Q_PROPERTY(int screenOff READ screenOff WRITE setScreenOff NOTIFY changed)
	Q_PROPERTY(QVariantList screenOffChoices READ screenOffChoices CONSTANT)
	Q_PROPERTY(bool autoOff READ autoOff WRITE setAutoOff NOTIFY changed)
	Q_PROPERTY(int autoOffTime READ autoOffTime WRITE setAutoOffTime NOTIFY changed)
	Q_PROPERTY(QVariantList autoOffChoices READ autoOffChoices CONSTANT)
	Q_PROPERTY(bool standby READ standby WRITE setStandby NOTIFY changed)
	Q_PROPERTY(int standbyTime READ standbyTime WRITE setStandbyTime NOTIFY changed)
	Q_PROPERTY(QVariantList standbyChoices READ standbyChoices CONSTANT)
	// 0..4: 80, 85, 90, 95, 100 %.
	Q_PROPERTY(int chargeLimit READ chargeLimit WRITE setChargeLimit NOTIFY changed)
	Q_PROPERTY(bool chargeLimitSupported READ chargeLimitSupported CONSTANT)
	Q_PROPERTY(bool keyLock READ keyLock WRITE setKeyLock NOTIFY changed)
	Q_PROPERTY(bool skipArticles READ skipArticles WRITE setSkipArticles NOTIFY changed)
	Q_PROPERTY(int volumeStep READ volumeStep WRITE setVolumeStep NOTIFY changed)
	Q_PROPERTY(bool screenshots READ screenshots WRITE setScreenshots NOTIFY changed)
	Q_PROPERTY(QString language READ language NOTIFY changed)
	Q_PROPERTY(QVariantList languages READ languages CONSTANT)

public:
	static Settings *instance();

	Q_INVOKABLE bool getBool(const QString &section, const QString &key, bool fallback) const;
	Q_INVOKABLE int getInt(const QString &section, const QString &key, int fallback) const;
	Q_INVOKABLE QString get(const QString &section, const QString &key, const QString &fallback) const;
	Q_INVOKABLE void setBool(const QString &section, const QString &key, bool value);
	Q_INVOKABLE void setInt(const QString &section, const QString &key, int value);
	Q_INVOKABLE void set(const QString &section, const QString &key, const QString &value);
	Q_INVOKABLE bool setLanguage(const QString &name);

	bool gapless() const;
	void setGapless(bool on);
	int brightness() const;
	void setBrightness(int value);
	int maxBrightness() const;
	int screenOff() const;
	void setScreenOff(int index);
	QVariantList screenOffChoices() const;
	bool autoOff() const;
	void setAutoOff(bool on);
	int autoOffTime() const;
	void setAutoOffTime(int index);
	QVariantList autoOffChoices() const;
	bool standby() const;
	void setStandby(bool on);
	int standbyTime() const;
	void setStandbyTime(int index);
	QVariantList standbyChoices() const;
	int chargeLimit() const;
	void setChargeLimit(int index);
	bool chargeLimitSupported() const;
	bool keyLock() const;
	void setKeyLock(bool on);
	bool skipArticles() const;
	void setSkipArticles(bool on);
	int volumeStep() const;
	void setVolumeStep(int step);
	bool screenshots() const;
	void setScreenshots(bool on);
	QString language() const;
	QVariantList languages() const;

signals:
	void changed();

private:
	Settings() = default;
};
