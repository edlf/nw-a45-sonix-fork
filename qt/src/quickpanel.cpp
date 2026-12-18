#include "quickpanel.h"

#include "registry.h"
#include "settings.h"
#include "sound.h"

#include <QVariantMap>
#include <QtQml>

extern "C" {
#include "src/system/audio/audio.h"
#include "src/system/audio/eq.h"
#include "src/system/audio/usbdac.h"
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/bluetooth/btreceiver.h"
#include "src/system/core/config.h"
#include "src/system/net/wifi.h"
#include "src/system/playback/sleeptimer.h"
}

namespace {

const int SLOT_COUNT = 16;
const int SLOT_VISIBLE = 8; // the grid before layout version 4
const int LIST_SPLIT = 8;	// names per config key: a setting holds 127 characters
const int LAYOUT_VERSION = 4;
const int POLL_MS = 700;
const QString EMPTY = QStringLiteral("-");

// The names the config file carries (never to be renamed), and the
// translation keys and glyphs the pages show.
const char *const KEYS[QuickPanel::Count] = { "wifi", "bluetooth", "eq", "fade", "peq", "sleep_music", "gapless" };
const char *const TAGS[QuickPanel::Count] = { "wi_fi", "bluetooth", "equaliser", "fade", "peq",
					      "quickpanel_sleep_music", "musicsettings_gapless_playback" };
const char *const ICONS[QuickPanel::Count] = { "wifi", "bluetooth", "equalizer", "fade-track", "peq",
					       "sleep-timer-music", "gapless-on-quick" };

// One comma-separated list of names into `out`, keeping only names that are
// still buttons and not already taken by an earlier list; "-" is an empty
// place. A mangled setting costs the names it mangled and nothing else.
void parseList(const char *saved, QList<int> &out, int cap, bool *placed)
{
	const QStringList names = QString::fromUtf8(saved ? saved : "").split(QLatin1Char(','));
	for (QString name : names) {
		if ((int)out.size() >= cap)
			return;
		name = name.trimmed();
		if (name.isEmpty())
			continue;
		if (name == EMPTY) {
			out << QuickPanel::Count;
			continue;
		}
		for (int i = 0; i < QuickPanel::Count; i++) {
			if (!placed[i] && name == QLatin1String(KEYS[i])) {
				placed[i] = true;
				out << i;
				break;
			}
		}
	}
}

void writeList(const char *key, const QList<int> &items)
{
	QStringList names;
	for (int b : items)
		names << (b < QuickPanel::Count ? QString::fromLatin1(KEYS[b]) : EMPTY);
	config_set("quickpanel", key, names.join(QLatin1Char(',')).toUtf8().constData());
}

// Lit means it will actually stop the music: the switch on AND a length.
bool sleepArmed() { return sleeptimer_enabled(SLEEPTIMER_MUSIC) && sleeptimer_minutes(SLEEPTIMER_MUSIC) > 0; }

bool fadeOn() { return config_get_bool("audio", "fade", false); }

int fadeSeconds()
{
	const int s = (int)config_get_int("audio", "fade_seconds", 3);
	return s < 1 ? 1 : s > 10 ? 10 : s;
}

} // namespace

SONIX_QML_REGISTER(quickpanel, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "QuickPanel", QuickPanel::instance());
})

QuickPanel *QuickPanel::instance()
{
	static QuickPanel *q = new QuickPanel;
	return q;
}

QuickPanel::QuickPanel()
{
	load();
	m_poll.setInterval(POLL_MS);
	// The buttons can be switched by something other than a tap while the
	// panel is open, so they are repainted on this beat.
	connect(&m_poll, &QTimer::timeout, this, [this] {
		m_rev++;
		emit stateChanged();
	});
}

// The layout the config file is written in:
//   1  no grid and no list of the ones left out; every button was in the panel
//   2  a visible list and a hidden list, crossfade out
//   3  a grid of eight places that can be empty
//   4  a grid of sixteen places, split over two keys each
// An older file is brought forward on the way in; nothing is written until the
// layout is changed.
void QuickPanel::load()
{
	const long version = config_get_int("quickpanel", "layout", 1);
	const int grid = version < 4 ? SLOT_VISIBLE : SLOT_COUNT;
	bool placed[Count] = {};

	QList<int> line;
	parseList(config_get("quickpanel", "order", ""), line, LIST_SPLIT, placed);
	if (version >= 4)
		parseList(config_get("quickpanel", "order_more", ""), line, SLOT_COUNT, placed);
	m_hidden.clear();
	parseList(config_get("quickpanel", "hidden", ""), m_hidden, Count, placed);
	parseList(config_get("quickpanel", "hidden_more", ""), m_hidden, Count, placed);

	// Anything the file did not mention goes into the panel, a control nobody
	// has decided about being better offered than hidden -- except crossfade
	// (taken out by the migration below) and the buttons that arrived into a
	// panel already holding eight, which wait among the unused ones.
	for (int i = 0; i < Count; i++) {
		if (placed[i])
			continue;
		const bool waits = i == SleepMusic || i == Gapless;
		if ((version < 2 && i == Fade) || waits)
			m_hidden << i;
		else
			line << i;
	}
	if (version < 2 && line.removeOne(Fade))
		m_hidden << Fade;

	m_slots.clear();
	for (int i = 0; i < (int)line.size() && (int)m_slots.size() < grid; i++)
		m_slots << line[i];
	while ((int)m_slots.size() < SLOT_COUNT)
		m_slots << Count;
	// Whatever did not fit, which only the buttons appended above can be.
	for (int i = grid; i < (int)line.size(); i++)
		if (line[i] < Count)
			m_hidden << line[i];
}

void QuickPanel::save()
{
	// Up to the last button: the empty places after it are what a short list
	// reads back as anyway.
	int last = SLOT_COUNT;
	while (last > 0 && m_slots[last - 1] >= Count)
		last--;
	const int head = std::min(last, LIST_SPLIT);
	writeList("order", m_slots.mid(0, head));
	writeList("order_more", m_slots.mid(head, last - head));
	const int hhead = std::min((int)m_hidden.size(), LIST_SPLIT);
	writeList("hidden", m_hidden.mid(0, hhead));
	writeList("hidden_more", m_hidden.mid(hhead));
	config_set_int("quickpanel", "layout", LAYOUT_VERSION);
	config_save();
	emit layoutChanged();
}

QVariantList QuickPanel::entries(const QList<int> &buttons) const
{
	QVariantList out;
	for (int b : buttons) {
		if (b >= Count)
			continue;
		QVariantMap m;
		m[QStringLiteral("button")] = b;
		m[QStringLiteral("key")] = QString::fromLatin1(TAGS[b]);
		m[QStringLiteral("icon")] = QString::fromLatin1(ICONS[b]);
		out << m;
	}
	return out;
}

QVariantList QuickPanel::inUse() const { return entries(m_slots); }
QVariantList QuickPanel::hidden() const { return entries(m_hidden); }
int QuickPanel::slotCount() const { return SLOT_COUNT; }

void QuickPanel::moveInUse(int button, int position)
{
	if (button < 0 || button >= Count)
		return;
	QList<int> list;
	for (int b : m_slots)
		if (b < Count && b != button)
			list << b;
	m_hidden.removeAll(button);
	list.insert(std::clamp(position, 0, (int)list.size()), button);
	// One too many: the last goes to the top of the ones left out.
	if ((int)list.size() > SLOT_COUNT)
		m_hidden.prepend(list.takeLast());
	for (int i = 0; i < SLOT_COUNT; i++)
		m_slots[i] = i < (int)list.size() ? list[i] : Count;
	save();
}

void QuickPanel::moveHidden(int button, int position)
{
	if (button < 0 || button >= Count)
		return;
	QList<int> list;
	for (int b : m_slots)
		if (b < Count && b != button)
			list << b;
	for (int i = 0; i < SLOT_COUNT; i++)
		m_slots[i] = i < (int)list.size() ? list[i] : Count;
	m_hidden.removeAll(button);
	m_hidden.insert(std::clamp(position, 0, (int)m_hidden.size()), button);
	save();
}

void QuickPanel::setOpen(bool on)
{
	if (on == m_open)
		return;
	m_open = on;
	if (on)
		m_poll.start();
	else
		m_poll.stop();
	m_rev++;
	emit stateChanged();
}

bool QuickPanel::blocked() const { return usbdac_is_active() || btreceiver_is_active(); }

bool QuickPanel::isOn(int button) const
{
	switch (button) {
	case Wifi:
		return wifi_get_enabled();
	case Bluetooth:
		return bluetooth_get_enabled();
	case Eq:
		return eq_get_enabled();
	case Fade:
		return fadeOn();
	case Peq:
		return peq_get_enabled();
	case SleepMusic:
		return sleepArmed();
	case Gapless:
		return audio_get_gapless();
	default:
		return false;
	}
}

// Bit-perfect holds the effects off: their buttons are greyed out.
bool QuickPanel::isHeld(int button) const
{
	return (button == Eq || button == Peq || button == Fade) && audio_get_bit_perfect();
}

// The gapless glyph shows the state: the two halves closed up while on.
QString QuickPanel::icon(int button) const
{
	if (button == Gapless)
		return QString::fromLatin1(audio_get_gapless() ? "gapless-on-quick" : "gapless-off-quick");
	return button >= 0 && button < Count ? QString::fromLatin1(ICONS[button]) : QString();
}

QString QuickPanel::toggle(int button)
{
	QString why;
	switch (button) {
	case Wifi:
	case Bluetooth:
		return QString(); // the radios go through Wifi and Bluetooth (QML)
	case Eq:
	case Fade:
	case Peq:
		if (audio_get_bit_perfect())
			return QStringLiteral("bit_perfect_holds_off");
		// Through Sound, so its pages and rows hear of the change.
		if (button == Eq)
			Sound::instance()->setEqEnabled(!eq_get_enabled());
		else if (button == Peq)
			Sound::instance()->setPeqEnabled(!peq_get_enabled());
		else
			Sound::instance()->setFade(!fadeOn());
		break;
	case SleepMusic:
		// The switch on with no length chosen arms nothing: say so rather than
		// light up and do nothing.
		if (sleeptimer_enabled(SLEEPTIMER_MUSIC))
			sleeptimer_set_enabled(SLEEPTIMER_MUSIC, false);
		else if (sleeptimer_minutes(SLEEPTIMER_MUSIC) > 0)
			sleeptimer_set_enabled(SLEEPTIMER_MUSIC, true);
		else
			why = QStringLiteral("quickpanel_sleep_no_length");
		break;
	case Gapless:
		Settings::instance()->setGapless(!audio_get_gapless());
		break;
	default:
		return QString();
	}
	m_rev++;
	emit stateChanged();
	return why;
}
