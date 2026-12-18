#include "remap.h"

#include "registry.h"

#include <QUrl>
#include <QtQml>

extern "C" {
#include "src/system/core/respath.h"
#include "src/system/input/keymap.h"
}

SONIX_QML_REGISTER(remap, [] { qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Remap", Remap::instance()); })

Remap *Remap::instance()
{
	static Remap *r = new Remap;
	return r;
}

QStringList Remap::actionNames() const
{
	QStringList out;
	for (int i = 0; i < KEYMAP_ACTION_COUNT; i++)
		out << QString::fromLatin1(keymap_action_name((keymap_action_t)i));
	return out;
}

// The buttons by the names they carry on the case.
QStringList Remap::buttonNames() const
{
	return { QStringLiteral("remap_button_prev"), QStringLiteral("remap_button_play"),
		 QStringLiteral("remap_button_next"), QStringLiteral("remap_button_vol_up"),
		 QStringLiteral("remap_button_vol_down") };
}

int Remap::doubleButton() const { return (int)keymap_double_button(); }
int Remap::doubleAction() const { return keymap_double_enabled() ? (int)keymap_double_action() : 0; }
bool Remap::doubleEnabled() const { return keymap_double_enabled(); }

// The photos live in the resource tree rather than in the binary: a picture
// seen once a year has no business being resident.
QString Remap::photoDark() const
{
	return QUrl::fromLocalFile(QStringLiteral(SONIX_RESOURCE_DIR "/gui/remap-play-dark.png")).toString();
}

QString Remap::photoLight() const
{
	return QUrl::fromLocalFile(QStringLiteral(SONIX_RESOURCE_DIR "/gui/remap-play-light.png")).toString();
}

int Remap::action(int button) const
{
	if (button < 0 || button >= KEYMAP_BTN_COUNT)
		return 0;
	return (int)keymap_get((keymap_button_t)button);
}

void Remap::setAction(int button, int action)
{
	if (button < 0 || button >= KEYMAP_BTN_COUNT || action < 0 || action >= KEYMAP_ACTION_COUNT)
		return;
	keymap_set((keymap_button_t)button, (keymap_action_t)action);
	m_rev++;
	emit changed();
}

void Remap::setDouble(int button, int action)
{
	if (button < 0 || button > KEYMAP_BTN_COUNT || action < 0 || action >= KEYMAP_ACTION_COUNT)
		return;
	keymap_set_double((keymap_button_t)button, (keymap_action_t)action);
	m_rev++;
	emit changed();
}
