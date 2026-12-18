#include "systeminfo.h"

#include "registry.h"
#include "translator.h"

#include <QtQml>

extern "C" {
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/core/config.h"
#include "src/system/device/sysinfo.h"
}

namespace {

const QString DASH = QStringLiteral("—");

// As on Android: the developer options stay hidden until the build number is
// tapped five times. The count is announced from the third tap on.
const int DEVOPTIONS_TAPS = 5;
const int DEVOPTIONS_HINT_FROM = 3;

// Below this share of free space the bar turns red.
const int STORAGE_LOW_PERCENT = 10;

QString orDash(const char *s) { return s && s[0] ? QString::fromUtf8(s) : DASH; }

QVariantMap storageRow(sysinfo_storage_kind_t kind, const char *name)
{
	QVariantMap m;
	m[QStringLiteral("name")] = QString::fromLatin1(name);
	sysinfo_storage_t usage;
	if (!sysinfo_storage_usage(kind, &usage)) {
		m[QStringLiteral("present")] = false;
		m[QStringLiteral("percent")] = 0;
		m[QStringLiteral("low")] = false;
		// No internal storage means the partition is missing or shared over
		// USB: a dash, there being nothing to say that fits every case.
		m[QStringLiteral("text")] = kind == SYSINFO_STORAGE_CARD ? Translator::instance()->t(QStringLiteral("system_no_card")) : DASH;
		return m;
	}
	char used[32], total[32];
	sysinfo_format_size(usage.used, used, sizeof(used));
	sysinfo_format_size(usage.total, total, sizeof(total));
	QString text = QStringLiteral("%1 / %2").arg(QString::fromUtf8(used), QString::fromUtf8(total));
	// A read-only volume is worth saying here rather than leaving the user to
	// discover it as five features that quietly do nothing.
	if (usage.read_only)
		text += QStringLiteral("  (%1)").arg(Translator::instance()->t(QStringLiteral("system_read_only")));
	m[QStringLiteral("present")] = true;
	m[QStringLiteral("text")] = text;
	m[QStringLiteral("percent")] = usage.used_percent;
	// Multiplied, not divided: a percentage computed first loses exactly the
	// borderline cases.
	m[QStringLiteral("low")] = usage.free * 100 <= usage.total * STORAGE_LOW_PERCENT;
	return m;
}

} // namespace

SONIX_QML_REGISTER(systeminfo, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "SystemInfo", SystemInfo::instance());
})

SystemInfo *SystemInfo::instance()
{
	static SystemInfo *s = new SystemInfo;
	return s;
}

// From system-info.json: a device name and a part number are the same in
// every language, so neither is translated.
QString SystemInfo::device() const { return orDash(sysinfo_device_name()); }
QString SystemInfo::dac() const { return orDash(sysinfo_dac_info()); }
QString SystemInfo::osVersion() const { return orDash(sysinfo_os_version()); }
QString SystemInfo::kernelVersion() const { return orDash(sysinfo_kernel_version()); }
QString SystemInfo::buildNumber() const { return orDash(sysinfo_build_version()); }

bool SystemInfo::devOptionsUnlocked() const { return config_get_int("system", "devoptions_unlocked", 0) != 0; }

void SystemInfo::refresh()
{
	// The address in use while a radio is on, else the one it will be given.
	char mac[24];
	m_wifiMac = sysinfo_wifi_mac(mac, sizeof(mac)) ? QString::fromLatin1(mac) : DASH;
	m_btMac = bluetooth_local_address(mac, sizeof(mac)) ? QString::fromLatin1(mac) : DASH;
	m_storage = { storageRow(SYSINFO_STORAGE_INTERNAL, "system_internal_storage"),
		      storageRow(SYSINFO_STORAGE_CARD, "system_sd_card") };
	m_taps = 0;
	emit changed();
}

QString SystemInfo::tapBuild()
{
	Translator *tr = Translator::instance();
	if (devOptionsUnlocked())
		return tr->t(QStringLiteral("system_devoptions_already_on"));
	m_taps++;
	const int missing = DEVOPTIONS_TAPS - m_taps;
	if (missing > 0) {
		if (m_taps >= DEVOPTIONS_HINT_FROM)
			return tr->t(QStringLiteral("system_devoptions_countdown")).replace(QStringLiteral("%d"), QString::number(missing));
		return QString();
	}
	config_set_int("system", "devoptions_unlocked", 1);
	config_save();
	m_taps = 0;
	emit changed();
	return tr->t(QStringLiteral("system_devoptions_on"));
}
