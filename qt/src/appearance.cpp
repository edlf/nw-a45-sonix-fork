#include "appearance.h"

#include "registry.h"

#include <QtQml>

extern "C" {
#include "src/system/core/config.h"
}

namespace {

// Adwaita's named accents: blue (the default), then warm to cool, and a dark
// red after them.
const QRgb ACCENTS[] = { 0x3584e4, 0xff7800, 0xe5a50a, 0x2ec27e, 0x9141ac, 0xd56199, 0xa51d2d };
const int ACCENT_COUNT = (int)std::size(ACCENTS);

// The neutrals of the two themes. The dark ones are the window's own (Main.qml
// has always drawn on these); the light ones are the LVGL player's: a grey
// window, so white cards stand out on this panel.
struct Palette {
	QRgb background, bar, surface, pressed, foreground, dim;
};
const Palette DARK = { 0x101014, 0x1c1c22, 0x24242c, 0x34343e, 0xffffff, 0x9a9aa4 };
const Palette LIGHT = { 0xecedf0, 0xffffff, 0xffffff, 0xdddfe4, 0x323232, 0x737373 };

// How much of the accent's saturation a neutral borrows with the tint on: the
// dark surfaces take more before the hue reads as a colour of its own.
const float TINT_DARK = 0.30f;
const float TINT_LIGHT = 0.15f;

} // namespace

SONIX_QML_REGISTER(appearance, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Appearance", Appearance::instance());
})

Appearance *Appearance::instance()
{
	static Appearance *a = new Appearance;
	return a;
}

Appearance::Appearance()
{
	m_dark = config_get_bool("ui", "dark_theme", true);
	m_accent = (int)config_get_int("ui", "accent", 0);
	if (m_accent < 0 || m_accent >= ACCENT_COUNT)
		m_accent = 0;
	m_tint = config_get_bool("ui", "dynamic_tint", false);
	m_large = config_get_int("ui", "text_size", 0) == 1;
	m_percent = config_get_int("screen", "battery_percent", 1) != 0;
}

void Appearance::setDark(bool on)
{
	if (on == m_dark)
		return;
	m_dark = on;
	config_set_bool("ui", "dark_theme", on);
	config_save();
	emit changed();
}

void Appearance::setAccentIndex(int index)
{
	if (index < 0 || index >= ACCENT_COUNT || index == m_accent)
		return;
	m_accent = index;
	config_set_int("ui", "accent", index);
	config_save();
	emit changed();
}

QVariantList Appearance::accents() const
{
	QVariantList out;
	for (QRgb c : ACCENTS)
		out << QColor(c);
	return out;
}

void Appearance::setDynamicTint(bool on)
{
	if (on == m_tint)
		return;
	m_tint = on;
	config_set_bool("ui", "dynamic_tint", on);
	config_save();
	emit changed();
}

void Appearance::setLargeText(bool on)
{
	if (on == m_large)
		return;
	m_large = on;
	config_set_int("ui", "text_size", on ? 1 : 0);
	config_save();
	emit changed();
}

void Appearance::setBatteryPercent(bool on)
{
	if (on == m_percent)
		return;
	m_percent = on;
	config_set_int("screen", "battery_percent", on ? 1 : 0);
	config_save();
	emit changed();
}

// The accent's hue on a neutral, keeping exactly how light the neutral is: its
// brightest channel stays, the two below come down by the accent's shape. A
// grey accent has no hue to lend, and black takes none.
QColor Appearance::tinted(QColor c) const
{
	if (!m_tint)
		return c;
	const QColor a(ACCENTS[m_accent]);
	const int amax = std::max({ a.red(), a.green(), a.blue() });
	const int amin = std::min({ a.red(), a.green(), a.blue() });
	const int cmax = std::max({ c.red(), c.green(), c.blue() });
	if (amax == amin || cmax == 0)
		return c;
	const float span = (float)(amax - amin);
	const float sat = span / (float)amax * (m_dark ? TINT_DARK : TINT_LIGHT);
	auto ch = [&](int v) {
		const float shape = ((float)v - (float)amin) / span;
		return (int)((float)cmax * (1.0f - sat * (1.0f - shape)) + 0.5f);
	};
	return QColor(ch(a.red()), ch(a.green()), ch(a.blue()));
}

QColor Appearance::accent() const { return QColor(ACCENTS[m_accent]); }
QColor Appearance::background() const { return tinted(QColor(m_dark ? DARK.background : LIGHT.background)); }
QColor Appearance::bar() const { return tinted(QColor(m_dark ? DARK.bar : LIGHT.bar)); }
QColor Appearance::surface() const { return tinted(QColor(m_dark ? DARK.surface : LIGHT.surface)); }
QColor Appearance::surfacePressed() const { return tinted(QColor(m_dark ? DARK.pressed : LIGHT.pressed)); }
// Text keeps the plain colours: the icons are drawn in it and are meant to come
// through the tint untouched.
QColor Appearance::foreground() const { return QColor(m_dark ? DARK.foreground : LIGHT.foreground); }
QColor Appearance::dim() const { return QColor(m_dark ? DARK.dim : LIGHT.dim); }
