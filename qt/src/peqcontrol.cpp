#include "peqcontrol.h"

#include "registry.h"
#include "sound.h"

#include <QQmlEngine>

#include <cmath>

extern "C" {
#include "src/system/audio/eq.h"
}

namespace {

const int FREQ_STEPS = 121;  // 20 Hz to 20 kHz: three decades, 40 per decade
const int GAIN_STEPS = 61;   // -15.0 to +15.0 dB in half-decibel steps
const int Q_STEPS = 61;	     // 0.10 to 10.00: two decades
const int PREAMP_STEPS = 43; // -15.0 to +6.0 dB in half-decibel steps

// Sixty-one points over three decades; the plot rate is fixed at 48 kHz, the
// rate most material plays at: a curve that reshaped itself per track would
// describe the file, not the filter.
const int GRAPH_POINTS = 61;
const int GRAPH_RATE = 48000;
const int GRAPH_RANGE_TENTHS = 180;

int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// Tenths or hundredths out of "12,5" or "-3": the number times 10^decimals,
// rounded on the last place kept.
int parseScaled(const QString &text, int decimals)
{
	const QByteArray s = text.toUtf8();
	const char *p = s.constData();
	const bool negative = *p == '-';
	if (negative)
		p++;
	long whole = 0, frac = 0;
	int fracDigits = 0, roundDigit = 0;
	bool afterComma = false;
	for (; *p; p++) {
		if (*p == ',' || *p == '.') {
			afterComma = true;
		} else if (*p < '0' || *p > '9') {
			continue;
		} else if (!afterComma) {
			whole = whole * 10 + (*p - '0');
			if (whole > 100000)
				whole = 100000;
		} else if (fracDigits < decimals) {
			frac = frac * 10 + (*p - '0');
			fracDigits++;
		} else if (fracDigits == decimals && roundDigit == 0) {
			roundDigit = *p - '0';
			fracDigits++;
		}
	}
	for (int i = fracDigits < decimals ? fracDigits : decimals; i < decimals; i++)
		frac *= 10;
	long scale = 1;
	for (int i = 0; i < decimals; i++)
		scale *= 10;
	long value = whole * scale + frac + (roundDigit >= 5 ? 1 : 0);
	if (value > 1000000)
		value = 1000000;
	return (int)(negative ? -value : value);
}

bool addName(const char *name, void *user)
{
	static_cast<QStringList *>(user)->append(QString::fromUtf8(name));
	return true;
}

} // namespace

SONIX_QML_REGISTER(peq, [] { qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Peq", PeqControl::instance()); })

PeqControl *PeqControl::instance()
{
	static PeqControl *p = new PeqControl;
	return p;
}

PeqControl::PeqControl()
{
	// The switch moves the curve and the automatic headroom.
	connect(Sound::instance(), &Sound::changed, this, &PeqControl::changed);
}

QVariantList PeqControl::bands() const
{
	QVariantList out;
	for (int i = 0; i < PEQ_BANDS; i++) {
		peq_band_t b;
		peq_get_band(i, &b);
		out << QVariantMap{ { "on", b.on }, { "type", b.type }, { "freq", b.freq }, { "gain", b.gain_tenths }, { "q", b.q_cent } };
	}
	return out;
}

int PeqControl::preamp() const { return peq_get_preamp(); }

void PeqControl::setPreamp(int tenths)
{
	tenths = clampi(tenths, PEQ_PREAMP_MIN_TENTHS, PEQ_PREAMP_MAX_TENTHS);
	if (tenths == peq_get_preamp())
		return;
	peq_set_preamp(tenths);
	emit changed();
}

int PeqControl::headroom() const { return eq_auto_headroom_tenths(); }

QVariantList PeqControl::curve() const
{
	QVariantList out;
	for (int i = 0; i < GRAPH_POINTS; i++) {
		const int hz = (int)(PEQ_FREQ_MIN * pow(10.0, 3.0 * i / (GRAPH_POINTS - 1)) + 0.5);
		out << clampi(peq_response_tenths(hz, GRAPH_RATE), -GRAPH_RANGE_TENTHS, GRAPH_RANGE_TENTHS);
	}
	return out;
}

int PeqControl::count() const { return PEQ_BANDS; }
int PeqControl::freqSteps() const { return FREQ_STEPS; }
int PeqControl::gainSteps() const { return GAIN_STEPS; }
int PeqControl::qSteps() const { return Q_STEPS; }
int PeqControl::preampSteps() const { return PREAMP_STEPS; }

// Every edit reads the band, changes one field and writes it back whole: the
// engine sees one validated state at a time.
void PeqControl::setBand(int band, const QString &field, int value)
{
	if (band < 0 || band >= PEQ_BANDS)
		return;
	peq_band_t b;
	peq_get_band(band, &b);
	if (field == QLatin1String("on"))
		b.on = value != 0;
	else if (field == QLatin1String("type"))
		b.type = clampi(value, 0, PEQ_TYPE_COUNT - 1);
	else if (field == QLatin1String("freq"))
		b.freq = value;
	else if (field == QLatin1String("gain"))
		b.gain_tenths = clampi(value, PEQ_GAIN_MIN_TENTHS, PEQ_GAIN_MAX_TENTHS);
	else if (field == QLatin1String("q"))
		b.q_cent = clampi(value, PEQ_Q_MIN, PEQ_Q_MAX);
	else
		return;
	peq_band_t before;
	peq_get_band(band, &before);
	if (before.on == b.on && before.type == b.type && before.freq == b.freq && before.gain_tenths == b.gain_tenths &&
	    before.q_cent == b.q_cent)
		return;
	peq_set_band(band, &b);
	emit changed();
}

void PeqControl::resetBand(int band)
{
	if (band < 0 || band >= PEQ_BANDS)
		return;
	peq_reset_band(band);
	emit changed();
}

void PeqControl::reset()
{
	peq_reset();
	emit changed();
}

int PeqControl::freqFromIndex(int index) const
{
	const double hz = (double)PEQ_FREQ_MIN * pow(10.0, 3.0 * index / (double)(FREQ_STEPS - 1));
	return clampi((int)(hz + 0.5), PEQ_FREQ_MIN, PEQ_FREQ_MAX);
}

int PeqControl::indexFromFreq(int hz) const
{
	if (hz <= PEQ_FREQ_MIN)
		return 0;
	const double index = (double)(FREQ_STEPS - 1) * log10((double)hz / PEQ_FREQ_MIN) / 3.0;
	return clampi((int)(index + 0.5), 0, FREQ_STEPS - 1);
}

int PeqControl::gainFromIndex(int index) const { return PEQ_GAIN_MIN_TENTHS + index * 5; }
int PeqControl::indexFromGain(int tenths) const { return (tenths - PEQ_GAIN_MIN_TENTHS) / 5; }

int PeqControl::qFromIndex(int index) const
{
	const double q = (double)PEQ_Q_MIN * pow(10.0, 2.0 * index / (double)(Q_STEPS - 1));
	return clampi((int)(q + 0.5), PEQ_Q_MIN, PEQ_Q_MAX);
}

int PeqControl::indexFromQ(int cent) const
{
	if (cent <= PEQ_Q_MIN)
		return 0;
	const double index = (double)(Q_STEPS - 1) * log10((double)cent / PEQ_Q_MIN) / 2.0;
	return clampi((int)(index + 0.5), 0, Q_STEPS - 1);
}

int PeqControl::preampFromIndex(int index) const { return PEQ_PREAMP_MIN_TENTHS + index * 5; }
int PeqControl::indexFromPreamp(int tenths) const { return (tenths - PEQ_PREAMP_MIN_TENTHS) / 5; }

void PeqControl::enter(int kind, int band, const QString &text)
{
	if (text.isEmpty() || text == QLatin1String("-"))
		return;
	if (kind == 0)
		setBand(band, QStringLiteral("gain"), parseScaled(text, 1));
	else if (kind == 1)
		setBand(band, QStringLiteral("q"), parseScaled(text, 2));
	else
		setPreamp(parseScaled(text, 1));
}

QStringList PeqControl::presets() const
{
	QStringList names;
	peq_preset_for_each(addName, &names);
	return names;
}

int PeqControl::loadPreset(const QString &name)
{
	int ignored = 0;
	if (!peq_preset_load(name.toUtf8().constData(), &ignored))
		return -1;
	emit changed();
	return ignored;
}

bool PeqControl::savePreset(const QString &name) { return peq_preset_save(name.toUtf8().constData()); }

bool PeqControl::deletePreset(const QString &name) { return peq_preset_delete(name.toUtf8().constData()); }
