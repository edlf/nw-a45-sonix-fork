#include "devoptions.h"

#include "registry.h"

#include <QtQml>

extern "C" {
#include "src/system/bluetooth/btlog.h"
#include "src/system/core/logging.h"
#include "src/system/device/adb.h"
#include "src/system/device/power.h"
#include "src/system/library/library.h"
}

namespace {

// Turning ADB on or off happens on its own thread and takes a second or two,
// so the switch is asked again while that is in flight.
const int ADB_POLL_MS = 700;
// How long the switch keeps showing what was asked for before it gives up and
// shows what is there: long enough for the slowest stop, short enough that a
// request which never comes true cannot leave the switch lying.
const qint64 ADB_PENDING_MAX_MS = 8000;

} // namespace

SONIX_QML_REGISTER(devoptions, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "DevOptions", DevOptions::instance());
})

DevOptions *DevOptions::instance()
{
	static DevOptions *d = new DevOptions;
	return d;
}

DevOptions::DevOptions()
{
	m_poll.setInterval(ADB_POLL_MS);
	connect(&m_poll, &QTimer::timeout, this, &DevOptions::changed);
}

// Between the tap and the daemon agreeing with it, the truth is still the old
// state; showing it would pull the switch back under the finger. So the request
// stands until it comes true, or for at most ADB_PENDING_MAX_MS.
bool DevOptions::adb() const
{
	const bool running = adb_is_running();
	if (!m_pending)
		return running;
	if (running == m_wanted || m_asked.elapsed() > ADB_PENDING_MAX_MS) {
		const_cast<DevOptions *>(this)->m_pending = false;
		return running;
	}
	return m_wanted;
}

void DevOptions::setAdb(bool on)
{
	m_wanted = on;
	m_pending = true;
	m_asked.start();
	adb_set_enabled(on);
	emit changed();
}

bool DevOptions::logToCard() const { return logging_to_sd(); }

void DevOptions::setLogToCard(bool on)
{
	logging_set_to_sd(on);
	emit changed();
}

// The path only means something while the log is actually being written.
QString DevOptions::logPath() const { return logging_to_sd() ? QString::fromUtf8(logging_path()) : QString(); }

bool DevOptions::databaseLog() const { return library_log_database(); }

void DevOptions::setDatabaseLog(bool on)
{
	library_set_log_database(on);
	emit changed();
}

bool DevOptions::bluetoothLog() const { return btlog_enabled(); }

void DevOptions::setBluetoothLog(bool on)
{
	btlog_set_enabled(on);
	emit changed();
}

QString DevOptions::bluetoothLogPath() const { return btlog_enabled() ? QString::fromUtf8(btlog_path()) : QString(); }

bool DevOptions::shutdownLog() const { return power_shutdown_log(); }

void DevOptions::setShutdownLog(bool on)
{
	power_set_shutdown_log(on);
	emit changed();
}

void DevOptions::setActive(bool on)
{
	if (on == m_poll.isActive())
		return;
	if (on)
		m_poll.start();
	else
		m_poll.stop();
	emit changed(); // the card may have come or gone since
}
