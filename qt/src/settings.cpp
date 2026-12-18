#include "settings.h"

#include "keyboard.h"
#include "services.h"

#include <QVariantMap>

extern "C" {
#include "src/system/audio/audio.h"
#include "src/system/core/config.h"
#include "src/system/core/lang.h"
#include "src/system/device/power.h"
#include "src/system/device/screenshot.h"
#include "src/system/device/system.h"
#include "src/system/library/library.h"
}

namespace {

struct Choice {
	int value;
	const char *label; // a translation key
};

const Choice SCREEN_OFF[] = { { 0, "power_never" },	{ 15, "power_15_seconds" }, { 30, "power_30_seconds" },
			      { 60, "power_1_minute" }, { 120, "power_2_minutes" }, { 300, "power_5_minutes" } };
const Choice AUTO_OFF[] = { { 15, "power_15_minutes" }, { 30, "power_30_minutes" }, { 60, "power_1_hour" },
			    { 120, "power_2_hours" },	{ 180, "power_3_hours" },   { 360, "power_6_hours" } };
const Choice STANDBY[] = { { 60, "power_1_minute" }, { 180, "power_3_minutes" }, { 300, "power_5_minutes" },
			   { 600, "power_10_minutes" } };

template <size_t N> QVariantList choices(const Choice (&table)[N])
{
	QVariantList out;
	for (const Choice &c : table) {
		QVariantMap m;
		m[QStringLiteral("value")] = c.value;
		m[QStringLiteral("label")] = QString::fromLatin1(c.label);
		out << m;
	}
	return out;
}

template <size_t N> int indexOf(const Choice (&table)[N], int value, int fallback)
{
	for (size_t i = 0; i < N; i++)
		if (table[i].value == value)
			return (int)i;
	return fallback;
}

void save()
{
	config_save();
}

} // namespace

Settings *Settings::instance()
{
	static Settings *s = new Settings;
	return s;
}

bool Settings::getBool(const QString &section, const QString &key, bool fallback) const
{
	return config_get_bool(section.toUtf8().constData(), key.toUtf8().constData(), fallback);
}

int Settings::getInt(const QString &section, const QString &key, int fallback) const
{
	return (int)config_get_int(section.toUtf8().constData(), key.toUtf8().constData(), fallback);
}

QString Settings::get(const QString &section, const QString &key, const QString &fallback) const
{
	const QByteArray f = fallback.toUtf8();
	return QString::fromUtf8(config_get(section.toUtf8().constData(), key.toUtf8().constData(), f.constData()));
}

void Settings::setBool(const QString &section, const QString &key, bool value)
{
	config_set_bool(section.toUtf8().constData(), key.toUtf8().constData(), value);
	save();
	emit changed();
}

void Settings::setInt(const QString &section, const QString &key, int value)
{
	config_set_int(section.toUtf8().constData(), key.toUtf8().constData(), value);
	save();
	emit changed();
}

void Settings::set(const QString &section, const QString &key, const QString &value)
{
	config_set(section.toUtf8().constData(), key.toUtf8().constData(), value.toUtf8().constData());
	save();
	emit changed();
}

bool Settings::gapless() const { return audio_get_gapless(); }

void Settings::setGapless(bool on)
{
	audio_set_gapless(on);
	config_set_int("audio", "gapless", on ? 1 : 0);
	save();
	emit changed();
}

int Settings::brightness() const { return (int)power_get_brightness(); }
int Settings::maxBrightness() const { return (int)power_get_max_brightness(); }

// Live while the slider moves; kept when it is let go (QML calls
// setInt("screen", "brightness", ...) then).
void Settings::setBrightness(int value)
{
	power_set_brightness(value);
	emit changed();
}

int Settings::screenOff() const
{
	return indexOf(SCREEN_OFF, (int)config_get_int("power", "screen_off_seconds", 30), 2);
}

void Settings::setScreenOff(int index)
{
	if (index < 0 || index >= (int)std::size(SCREEN_OFF))
		return;
	config_set_int("power", "screen_off_seconds", SCREEN_OFF[index].value);
	save();
	services_apply_screen_off();
	emit changed();
}

QVariantList Settings::screenOffChoices() const { return choices(SCREEN_OFF); }

bool Settings::autoOff() const { return config_get_bool("power", "auto_off", true); }

void Settings::setAutoOff(bool on)
{
	config_set_bool("power", "auto_off", on);
	save();
	power_set_auto_off(on, (uint32_t)AUTO_OFF[autoOffTime()].value);
	emit changed();
}

int Settings::autoOffTime() const
{
	return indexOf(AUTO_OFF, (int)config_get_int("power", "auto_off_minutes", 360), (int)std::size(AUTO_OFF) - 1);
}

void Settings::setAutoOffTime(int index)
{
	if (index < 0 || index >= (int)std::size(AUTO_OFF))
		return;
	config_set_int("power", "auto_off_minutes", AUTO_OFF[index].value);
	save();
	power_set_auto_off(autoOff(), (uint32_t)AUTO_OFF[index].value);
	emit changed();
}

QVariantList Settings::autoOffChoices() const { return choices(AUTO_OFF); }

bool Settings::standby() const { return config_get_bool("power", "standby_mem", true); }

void Settings::setStandby(bool on)
{
	config_set_bool("power", "standby_mem", on);
	save();
	power_set_standby_enabled(on);
	emit changed();
}

int Settings::standbyTime() const
{
	const int seconds = (int)config_get_int("power", "standby_mem_seconds", STANDBY[0].value);
	for (size_t i = 0; i < std::size(STANDBY); i++)
		if (seconds <= STANDBY[i].value)
			return (int)i;
	return (int)std::size(STANDBY) - 1;
}

void Settings::setStandbyTime(int index)
{
	if (index < 0 || index >= (int)std::size(STANDBY))
		return;
	config_set_int("power", "standby_mem_seconds", STANDBY[index].value);
	save();
	power_set_standby_after((uint32_t)STANDBY[index].value);
	emit changed();
}

QVariantList Settings::standbyChoices() const { return choices(STANDBY); }

int Settings::chargeLimit() const
{
	const int percent = (int)config_get_int("power", "charge_limit", 100);
	const int i = (percent - 80) / 5;
	return i < 0 ? 0 : i > 4 ? 4 : i;
}

void Settings::setChargeLimit(int index)
{
	index = index < 0 ? 0 : index > 4 ? 4 : index;
	config_set_int("power", "charge_limit", 80 + index * 5);
	save();
	power_set_charge_limit(80 + index * 5);
	emit changed();
}

bool Settings::chargeLimitSupported() const { return power_charge_limit_supported(); }

bool Settings::keyLock() const { return config_get_bool("power", "lock_keys_screen_off", false); }

void Settings::setKeyLock(bool on)
{
	config_set_bool("power", "lock_keys_screen_off", on);
	save();
	input_set_key_lock(on);
	emit changed();
}

bool Settings::skipArticles() const { return library_skip_articles(); }

void Settings::setSkipArticles(bool on)
{
	config_set_int("player", "skip_articles", on ? 1 : 0);
	save();
	library_set_skip_articles(on);
	emit changed();
}

int Settings::volumeStep() const
{
	const int step = (int)config_get_int("other", "volume_step", VOLUME_STEP_MIN);
	return step < VOLUME_STEP_MIN ? VOLUME_STEP_MIN : step > VOLUME_STEP_MAX ? VOLUME_STEP_MAX : step;
}

void Settings::setVolumeStep(int step)
{
	step = step < VOLUME_STEP_MIN ? VOLUME_STEP_MIN : step > VOLUME_STEP_MAX ? VOLUME_STEP_MAX : step;
	config_set_int("other", "volume_step", step);
	save();
	input_set_volume_step(step);
	emit changed();
}

bool Settings::screenshots() const { return screenshot_enabled(); }

void Settings::setScreenshots(bool on)
{
	screenshot_set_enabled(on);
	emit changed();
}

QString Settings::language() const { return QString::fromUtf8(lang_current()); }

QVariantList Settings::languages() const
{
	const char *names[MAX_LANGUAGES];
	const int n = lang_list(names);
	QVariantList out;
	for (int i = 0; i < n; i++) {
		char shown[LANG_NAME_MAX_BYTES * 2];
		lang_display_name(names[i], shown, sizeof(shown));
		QVariantMap m;
		m[QStringLiteral("name")] = QString::fromUtf8(names[i]);
		m[QStringLiteral("label")] = QString::fromUtf8(shown);
		out << m;
	}
	return out;
}

bool Settings::setLanguage(const QString &name)
{
	const bool ok = lang_set(name.toUtf8().constData());
	// While no layout has been chosen, the keyboard's alphabets follow the
	// interface language.
	if (ok)
		KeyboardLayouts::instance()->languageChanged();
	emit changed();
	return ok;
}
