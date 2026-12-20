#include "app.h"

extern "C" {
#include "src/system/audio/fmradio.h"
}

#include <QCoreApplication>
#include <QEvent>
#include <QQuickWindow>

extern "C" {
#include "src/system/core/ui.h"
#include "src/system/device/power.h"
#include "src/system/device/screenshot.h"
}

App *App::instance()
{
	static App *app = new App;
	return app;
}

App::App()
{
	m_clock.start();
	m_powerTimer.setSingleShot(true);
	connect(&m_powerTimer, &QTimer::timeout, this, [this] {
		m_powerTimer.start((int)power_tick());
	});
}

void App::setWindow(QQuickWindow *window)
{
	m_window = window;
	window->installEventFilter(this);
}

int App::panelWidth() const
{
	int w = 0, h = 0;
	panel_size(&w, &h);
	return w;
}

bool App::fmAvailable() const
{
	return fmradio_available();
}

int App::panelHeight() const
{
	int w = 0, h = 0;
	panel_size(&w, &h);
	return h;
}

static bool isPress(QEvent::Type t)
{
	return t == QEvent::TouchBegin || t == QEvent::MouseButtonPress;
}

static bool isRelease(QEvent::Type t)
{
	return t == QEvent::TouchEnd || t == QEvent::TouchCancel || t == QEvent::MouseButtonRelease;
}

static bool isPointer(QEvent::Type t)
{
	switch (t) {
	case QEvent::TouchBegin:
	case QEvent::TouchUpdate:
	case QEvent::TouchEnd:
	case QEvent::TouchCancel:
	case QEvent::MouseButtonPress:
	case QEvent::MouseButtonRelease:
	case QEvent::MouseButtonDblClick:
	case QEvent::MouseMove:
	case QEvent::Wheel:
		return true;
	default:
		return false;
	}
}

// Touches reach the window here first: they count as activity for the
// screen-off timer, and are dropped while the screen is dark, and after it
// comes back until a finger already on the panel lifts (a press left over from
// before the blank is not a tap on whatever is under it now).
bool App::eventFilter(QObject *obj, QEvent *ev)
{
	const QEvent::Type t = ev->type();
	if (!isPointer(t))
		return QObject::eventFilter(obj, ev);
	if (isPress(t))
		m_pressed = true;
	else if (isRelease(t))
		m_pressed = false;

	if (!m_inputEnabled)
		return true;
	if (m_waitRelease) {
		if (isRelease(t))
			m_waitRelease = false;
		return true;
	}
	triggerActivity();
	return QObject::eventFilter(obj, ev);
}

void App::setInputEnabled(bool on)
{
	m_inputEnabled = on;
	if (on)
		m_waitRelease = m_pressed;
}

void App::setRenderingPaused(bool paused)
{
	if (m_rendering == !paused)
		return;
	m_rendering = !paused;
	emit renderingChanged();
	// The bindings above only stop what watches App.rendering: any other
	// change (the position, the status bar, a new track) still asks for a
	// frame, and with the panel off its page flip fails ("Could not queue
	// DRM page flip") after waking the GPU for nothing. A hidden window
	// gets no frames at all; the scene graph and the GL context stay
	// (persistent by default), and showing it again draws the wake frame.
	if (m_window) {
		if (paused) {
			m_shownAs = m_window->visibility();
			m_window->hide();
		} else if (!m_window->isVisible()) {
			m_window->setVisibility(m_shownAs);
		}
	}
	m_powerTimer.start(0); // its own period follows the screen
}

void App::redrawNow()
{
	if (m_window)
		m_window->update();
}

void App::startPowerTick()
{
	m_powerTimer.start(0);
}

void App::powerOff()
{
	power_shutdown("power menu");
}

void App::reboot()
{
	extern void sonix_reboot(); // main.cpp
	sonix_reboot();
}

void App::screenOff()
{
	power_screen_off();
}

void App::holdScreen(bool hold)
{
	power_hold_screen_on(hold);
}

void App::screenshot()
{
	screenshot_request();
}

// --- The card check and the repair question ---------------------------------
//
// Both come from whichever thread mounts the card: this one at boot (the
// interface is already on screen; events are run while waiting), a card
// thread afterwards (it waits for the answer).

#include <QEventLoop>
#include <QThread>

#include <condition_variable>
#include <mutex>

namespace {
std::mutex g_repairLock;
std::condition_variable g_repairCond;
bool g_repairAsking = false;
bool g_repairAnswer = false;
}

void App::cardCheckNotify(bool checking)
{
	auto set = [checking] {
		App *a = App::instance();
		if (a->m_cardChecking != checking) {
			a->m_cardChecking = checking;
			emit a->cardCheckingChanged();
		}
	};
	if (QThread::currentThread() == App::instance()->thread()) {
		set();
		// The check holds this thread for as long as fsck takes: draw the
		// notice now.
		QCoreApplication::processEvents();
		QCoreApplication::processEvents();
	} else {
		QMetaObject::invokeMethod(App::instance(), set, Qt::QueuedConnection);
	}
}

bool App::cardRepairPrompt(int question)
{
	{
		std::lock_guard<std::mutex> l(g_repairLock);
		if (g_repairAsking)
			return false;
		g_repairAsking = true;
		g_repairAnswer = false;
	}
	App *a = App::instance();
	if (QThread::currentThread() == a->thread()) {
		emit a->repairAsked(question);
		QEventLoop loop;
		QObject::connect(a, &App::repairClosed, &loop, &QEventLoop::quit);
		loop.exec();
	} else {
		QMetaObject::invokeMethod(a, [a, question] {
			power_screen_on();
			emit a->repairAsked(question);
		}, Qt::QueuedConnection);
	}
	std::unique_lock<std::mutex> l(g_repairLock);
	g_repairCond.wait(l, [] { return !g_repairAsking; });
	return g_repairAnswer;
}

void App::cardRepairCancel()
{
	{
		std::lock_guard<std::mutex> l(g_repairLock);
		if (!g_repairAsking)
			return;
		g_repairAsking = false;
		g_repairAnswer = false;
	}
	g_repairCond.notify_all();
	QMetaObject::invokeMethod(App::instance(), [] { emit App::instance()->repairClosed(); }, Qt::QueuedConnection);
}

void App::answerRepair(bool repair)
{
	{
		std::lock_guard<std::mutex> l(g_repairLock);
		g_repairAsking = false;
		g_repairAnswer = repair;
	}
	g_repairCond.notify_all();
	emit repairClosed();
}
