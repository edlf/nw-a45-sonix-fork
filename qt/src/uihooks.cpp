// src/system/core/ui.h: what the backend asks of the interface.

#include "app.h"
#include "artprovider.h"
#include "player.h"
#include "status.h"
#include "translator.h"

#include <QCoreApplication>
#include <QMetaObject>

extern "C" {
#include "src/system/core/lang.h"
#include "src/system/core/ui.h"
}

extern "C" {

bool ui_post(void (*cb)(void *), void *user)
{
	return QMetaObject::invokeMethod(App::instance(), [cb, user] { cb(user); }, Qt::QueuedConnection);
}

void ui_notify_key(ui_key_t key)
{
	QMetaObject::invokeMethod(App::instance(), [key] { Player::instance()->key(key); }, Qt::QueuedConnection);
}

void ui_notify_volume(int percent)
{
	QMetaObject::invokeMethod(App::instance(), [percent] { Status::instance()->volumeFromBackend(percent); },
				  Qt::QueuedConnection);
}

void ui_notify_power_menu(void)
{
	QMetaObject::invokeMethod(App::instance(), [] { App::instance()->requestPowerMenu(); }, Qt::QueuedConnection);
}

void ui_notify_popup(const char *text)
{
	const QString key = QString::fromUtf8(text ? text : "");
	QMetaObject::invokeMethod(App::instance(), [key] { App::instance()->showToast(Translator::instance()->t(key)); },
				  Qt::QueuedConnection);
}

void ui_toast(const char *text)
{
	const QString s = QString::fromUtf8(text ? text : "");
	QMetaObject::invokeMethod(App::instance(), [s] { App::instance()->showToast(s); }, Qt::QueuedConnection);
}

void ui_output_unplugged(const char *what)
{
	const QString w = QString::fromUtf8(what ? what : "");
	QMetaObject::invokeMethod(App::instance(), [w] { Player::instance()->outputUnplugged(w); },
				  Qt::QueuedConnection);
}

void ui_language_changed(void)
{
	QMetaObject::invokeMethod(App::instance(), [] { Translator::instance()->languageChanged(); },
				  Qt::QueuedConnection);
}

void ui_art_cache_dir(const char *sd_root)
{
	ArtProvider::setCacheRoot(sd_root);
}

void ui_art_cache_reopen_if_replaced(void)
{
	ArtProvider::reopenIfReplaced();
}

unsigned ui_ticks_ms(void)
{
	return App::instance()->ticks();
}

unsigned ui_inactive_ms(void)
{
	return App::instance()->inactiveMs();
}

void ui_trigger_activity(void)
{
	App::instance()->triggerActivity();
}

void ui_input_enable(bool enable)
{
	App::instance()->setInputEnabled(enable);
}

void ui_rendering_pause(bool paused)
{
	App::instance()->setRenderingPaused(paused);
}

void ui_redraw_now(void)
{
	App::instance()->redrawNow();
}

} // extern "C"
