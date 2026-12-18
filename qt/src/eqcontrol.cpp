#include "eqcontrol.h"

#include "registry.h"
#include "sound.h"

#include <QQmlEngine>

#include <vector>

extern "C" {
#include "src/system/audio/eq.h"
}

namespace {
// The curve as a 96 kHz stream has it. Nearer the rates of CD and 48 kHz the
// top band is squeezed against half the rate and the curve drops to 0 dB past
// 20 kHz, which nobody hears and which would only look like a fault.
const int CURVE_RATE = 96000;

bool addName(const char *name, void *user)
{
	static_cast<QStringList *>(user)->append(QString::fromUtf8(name));
	return true;
}
} // namespace

SONIX_QML_REGISTER(eq, [] { qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Eq", EqControl::instance()); })

EqControl *EqControl::instance()
{
	static EqControl *e = new EqControl;
	return e;
}

EqControl::EqControl()
{
	// The automatic headroom follows the switches too.
	connect(Sound::instance(), &Sound::changed, this, &EqControl::changed);
}

QVariantList EqControl::bands() const
{
	QVariantList out;
	for (int i = 0; i < EQ_BANDS; i++)
		out << eq_get_band_tenths(i);
	return out;
}

int EqControl::width() const { return eq_get_width(); }

void EqControl::setWidth(int width)
{
	if (width < 0 || width >= EQ_WIDTHS || width == eq_get_width())
		return;
	eq_set_width(width);
	emit changed();
}

int EqControl::headroom() const { return eq_get_enabled() ? eq_auto_headroom_tenths() : 0; }

QVariantList EqControl::freqs() const
{
	QVariantList out;
	for (int i = 0; i < EQ_BANDS; i++)
		out << eq_band_freq[i];
	return out;
}

int EqControl::maxDb() const { return EQ_GAIN_MAX_DB; }
int EqControl::stepTenths() const { return EQ_STEP_TENTHS; }

QStringList EqControl::defaultPresets() const
{
	QStringList out;
	for (int i = 0; i < EQ_DEFAULT_PRESET_COUNT; i++)
		out << QString::fromUtf8(EQ_DEFAULT_PRESETS[i].name);
	return out;
}

void EqControl::setBand(int band, int tenths)
{
	if (band < 0 || band >= EQ_BANDS)
		return;
	const int before = eq_get_band_tenths(band);
	eq_set_band_tenths(band, tenths);
	if (eq_get_band_tenths(band) != before)
		emit changed();
}

void EqControl::save()
{
	eq_save();
	emit changed();
}

void EqControl::reset()
{
	eq_reset();
	emit changed();
}

QVariantList EqControl::response(const QVariantList &freqs) const
{
	std::vector<int> in, out(freqs.size());
	in.reserve(freqs.size());
	for (const QVariant &f : freqs)
		in.push_back(f.toInt());
	if (!in.empty())
		eq_response_curve(in.data(), (int)in.size(), CURVE_RATE, out.data());
	QVariantList list;
	for (int v : out)
		list << v;
	return list;
}

void EqControl::applyDefault(int index)
{
	if (index < 0 || index >= EQ_DEFAULT_PRESET_COUNT)
		return;
	eq_apply_preset(&EQ_DEFAULT_PRESETS[index]);
	emit changed();
}

QStringList EqControl::savedPresets() const
{
	QStringList names;
	eq_preset_for_each(addName, &names);
	return names;
}

bool EqControl::loadPreset(const QString &name)
{
	const bool ok = eq_preset_load(name.toUtf8().constData());
	emit changed();
	return ok;
}

bool EqControl::savePreset(const QString &name)
{
	return eq_preset_save(name.toUtf8().constData());
}

bool EqControl::deletePreset(const QString &name)
{
	return eq_preset_delete(name.toUtf8().constData());
}
