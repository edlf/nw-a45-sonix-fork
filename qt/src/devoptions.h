#pragma once

// Developer options (`DevOptions` in QML): ADB, the logs on the card, the
// database trace.

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

class DevOptions : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool adb READ adb WRITE setAdb NOTIFY changed)
	Q_PROPERTY(bool logToCard READ logToCard WRITE setLogToCard NOTIFY changed)
	// The file being written, "" while it is not.
	Q_PROPERTY(QString logPath READ logPath NOTIFY changed)
	Q_PROPERTY(bool databaseLog READ databaseLog WRITE setDatabaseLog NOTIFY changed)
	Q_PROPERTY(bool bluetoothLog READ bluetoothLog WRITE setBluetoothLog NOTIFY changed)
	Q_PROPERTY(QString bluetoothLogPath READ bluetoothLogPath NOTIFY changed)
	// One line per start, stop, reboot and power off, kept on the device.
	Q_PROPERTY(bool shutdownLog READ shutdownLog WRITE setShutdownLog NOTIFY changed)
	// The page is up: ADB's state is followed.
	Q_PROPERTY(bool active READ active WRITE setActive NOTIFY changed)

public:
	static DevOptions *instance();

	bool adb() const;
	void setAdb(bool on);
	bool logToCard() const;
	void setLogToCard(bool on);
	QString logPath() const;
	bool databaseLog() const;
	void setDatabaseLog(bool on);
	bool bluetoothLog() const;
	void setBluetoothLog(bool on);
	QString bluetoothLogPath() const;
	bool shutdownLog() const;
	void setShutdownLog(bool on);
	bool active() const { return m_poll.isActive(); }
	void setActive(bool on);

signals:
	void changed();

private:
	DevOptions();
	QTimer m_poll;
	bool m_pending = false; // a tap is still being carried out
	bool m_wanted = false;	// what that tap asked for
	QElapsedTimer m_asked;
};
