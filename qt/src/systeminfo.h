#pragma once

// System > About (`SystemInfo` in QML): the device, its versions, the radios'
// addresses, the storage, and the five taps that unlock the developer options.

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class SystemInfo : public QObject {
	Q_OBJECT
	Q_PROPERTY(QString device READ device CONSTANT)
	Q_PROPERTY(QString dac READ dac CONSTANT)
	Q_PROPERTY(QString osVersion READ osVersion CONSTANT)
	Q_PROPERTY(QString kernelVersion READ kernelVersion CONSTANT)
	Q_PROPERTY(QString buildNumber READ buildNumber CONSTANT)
	Q_PROPERTY(QString wifiMac READ wifiMac NOTIFY changed)
	Q_PROPERTY(QString bluetoothMac READ bluetoothMac NOTIFY changed)
	// [ { name (a key), present, text, percent, low } ]: internal, then card.
	Q_PROPERTY(QVariantList storage READ storage NOTIFY changed)
	Q_PROPERTY(bool devOptionsUnlocked READ devOptionsUnlocked NOTIFY changed)

public:
	static SystemInfo *instance();

	QString device() const;
	QString dac() const;
	QString osVersion() const;
	QString kernelVersion() const;
	QString buildNumber() const;
	QString wifiMac() const { return m_wifiMac; }
	QString bluetoothMac() const { return m_btMac; }
	QVariantList storage() const { return m_storage; }
	bool devOptionsUnlocked() const;

	// The page has opened: the addresses and the storage are read again, and
	// the tap count starts over.
	Q_INVOKABLE void refresh();
	// A tap on the build number. Returns what to say ("" for nothing).
	Q_INVOKABLE QString tapBuild();

signals:
	void changed();

private:
	SystemInfo() = default;
	QString m_wifiMac, m_btMac;
	QVariantList m_storage;
	int m_taps = 0;
};
