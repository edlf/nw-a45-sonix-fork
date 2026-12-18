#include "radiotuner.h"

#include "app.h"
#include "registry.h"
#include "translator.h"

#include <QQmlEngine>

#include <cstdio>

extern "C" {
#include "src/system/audio/audio.h"
#include "src/system/audio/fmradio.h"
#include "src/system/core/config.h"
}

namespace {
const char *const SECTION = "radio";
const int PRESET_COUNT = 6;
const int DEFAULT_KHZ = 94000;

int presetKhz(int slot)
{
	char key[24];
	snprintf(key, sizeof(key), "preset%d", slot + 1);
	return (int)config_get_int(SECTION, key, 0);
}

void notify(const char *key) { App::instance()->showToast(Translator::instance()->t(QString::fromUtf8(key))); }
} // namespace

SONIX_QML_REGISTER(radio, [] { qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Radio", RadioTuner::instance()); })

RadioTuner *RadioTuner::instance()
{
	static RadioTuner *r = new RadioTuner;
	return r;
}

RadioTuner::RadioTuner()
{
	m_step = config_get_int(SECTION, "step", 100) == 50 ? 50 : 100;
	if (fmradio_available() && m_step < fmradio_raster_khz())
		m_step = fmradio_raster_khz();
	m_timer.setInterval(500);
	connect(&m_timer, &QTimer::timeout, this, &RadioTuner::poll);
	auto follow = [this] {
		if (fmradio_is_on() && App::instance()->rendering())
			m_timer.start();
		else
			m_timer.stop();
	};
	connect(this, &RadioTuner::changed, this, follow);
	connect(App::instance(), &App::renderingChanged, this, follow);
}

bool RadioTuner::on() const { return fmradio_is_on(); }
bool RadioTuner::seeking() const { return fmradio_seeking(); }
int RadioTuner::khz() const
{
	const int k = fmradio_khz();
	return k > 0 ? k : (int)config_get_int(SECTION, "frequency", DEFAULT_KHZ);
}

bool RadioTuner::stepChoice() const { return fmradio_available() && fmradio_raster_khz() <= 50; }

QList<int> RadioTuner::presets() const
{
	QList<int> out;
	for (int i = 0; i < PRESET_COUNT; i++)
		out << presetKhz(i);
	return out;
}

// "94.0", "94.05": the second decimal only when the station needs it, as
// frequencies are written on a dial.
QString RadioTuner::format(int khz)
{
	char text[24];
	if (khz % 100 == 0)
		snprintf(text, sizeof(text), "%d.%d", khz / 1000, (khz % 1000) / 100);
	else
		snprintf(text, sizeof(text), "%d.%02d", khz / 1000, (khz % 1000) / 10);
	return QString::fromUtf8(text);
}

void RadioTuner::remember()
{
	config_set_int(SECTION, "frequency", fmradio_khz());
	config_save();
}

void RadioTuner::powerOn()
{
	if (fmradio_is_on())
		return;
	// One thing on the headphones at a time: the music waits where it was.
	if (audio_get_status() == AUDIO_STATUS_PLAYING)
		audio_pause();
	if (!fmradio_start((int)config_get_int(SECTION, "frequency", DEFAULT_KHZ)))
		notify("fm_radio_unavailable");
	m_wasBusy = fmradio_busy(); // the first tune
	m_signal = -1;
	emit changed();
}

void RadioTuner::powerOff()
{
	if (fmradio_is_on())
		remember();
	fmradio_stop();
	m_signal = -1;
	m_stereo = false;
	emit changed();
}

void RadioTuner::poll()
{
	// Music started over the radio, from the player or the play key, wins:
	// the radio goes off rather than playing on top of it.
	if (fmradio_is_on() && audio_get_status() == AUDIO_STATUS_PLAYING) {
		printf("radio: music started; radio off\n");
		powerOff();
		return;
	}
	// A tune or a seek just ended: the tuner has said where it really is.
	const bool busy = fmradio_busy();
	if (m_wasBusy && !busy)
		remember();
	m_wasBusy = busy;
	int percent = 0;
	bool stereo = false;
	if (!fmradio_seeking() && fmradio_signal(&percent, &stereo)) {
		m_signal = percent;
		m_stereo = stereo;
	}
	emit changed();
}

bool RadioTuner::ready()
{
	if (!fmradio_is_on()) {
		notify("fm_radio_turn_on_first");
		return false;
	}
	return !fmradio_seeking();
}

void RadioTuner::tuneTo(int khz)
{
	if (!ready())
		return;
	if (fmradio_tune(khz))
		m_wasBusy = true;
	emit changed();
}

void RadioTuner::tune(int what)
{
	if (!ready())
		return;
	if (what == -2 || what == 2) {
		if (fmradio_seek(what > 0))
			m_wasBusy = true;
		emit changed();
	} else if (what == -1) {
		const int khz = fmradio_khz() - m_step;
		// Past the bottom of the band to its top, as a seek does: holding one
		// button goes all the way round.
		tuneTo(khz < fmradio_min_khz() ? fmradio_max_khz() : khz);
	} else if (what == 1) {
		const int khz = fmradio_khz() + m_step;
		tuneTo(khz > fmradio_max_khz() ? fmradio_min_khz() : khz);
	}
}

void RadioTuner::setStep(int khz)
{
	m_step = khz == 50 ? 50 : 100;
	config_set_int(SECTION, "step", m_step);
	config_save();
	emit changed();
}

void RadioTuner::preset(int slot, bool store)
{
	if (slot < 0 || slot >= PRESET_COUNT || !ready())
		return;
	const int khz = presetKhz(slot);
	if (store || khz <= 0) {
		char key[24];
		snprintf(key, sizeof(key), "preset%d", slot + 1);
		config_set_int(SECTION, key, fmradio_khz());
		config_save();
		notify("fm_radio_preset_saved");
		emit changed();
		return;
	}
	tuneTo(khz);
}
