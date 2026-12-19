#pragma once

// The application object QML sees as `App`: the backend's requests of the
// interface (src/system/core/ui.h) land here, and so do the things every page
// shares -- notices, the power menu, the screen going dark.

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

#include <QQuickWindow>

class App : public QObject {
	Q_OBJECT
	// False while the screen is dark: the pages stop their timers and nothing
	// moves, so nothing is drawn.
	Q_PROPERTY(bool rendering READ rendering NOTIFY renderingChanged)
	Q_PROPERTY(int panelWidth READ panelWidth CONSTANT)
	Q_PROPERTY(int panelHeight READ panelHeight CONSTANT)
	Q_PROPERTY(QString cardRoot READ cardRoot CONSTANT)
	// The FM tuner: its tile is on the main menu only when there is one.
	Q_PROPERTY(bool fmAvailable READ fmAvailable CONSTANT)
	// The card is being checked (fsck): a notice covers the screen.
	Q_PROPERTY(bool cardChecking READ cardChecking NOTIFY cardCheckingChanged)

public:
	static App *instance();

	void setWindow(QQuickWindow *window);
	QQuickWindow *window() const { return m_window; }
	void setCardRoot(const QString &root) { m_cardRoot = root; }

	bool rendering() const { return m_rendering; }
	int panelWidth() const;
	int panelHeight() const;
	bool fmAvailable() const;
	QString cardRoot() const { return m_cardRoot; }

	// ui.h
	unsigned ticks() const { return (unsigned)m_clock.elapsed(); }
	unsigned inactiveMs() const { return ticks() - m_lastActivity; }
	void triggerActivity() { m_lastActivity = ticks(); }
	void setInputEnabled(bool on);
	void setRenderingPaused(bool paused);
	void redrawNow();

	// The power state machine's tick, from now on.
	void startPowerTick();

	Q_INVOKABLE void powerOff();
	Q_INVOKABLE void reboot();
	Q_INVOKABLE void screenOff();
	// Held while a view must keep the screen lit (the power menu).
	Q_INVOKABLE void holdScreen(bool hold);
	Q_INVOKABLE void screenshot();

	bool cardChecking() const { return m_cardChecking; }
	// storage_set_check_callback / storage_set_repair_prompt: any thread.
	static void cardCheckNotify(bool checking);
	static bool cardRepairPrompt(int question);
	static void cardRepairCancel();
	// The answer to repairAsked.
	Q_INVOKABLE void answerRepair(bool repair);

	// From the backend (already on this thread).
	void showToast(const QString &text) { emit toast(text); }
	void requestPowerMenu() { emit powerMenuRequested(); }

signals:
	void renderingChanged();
	void toast(const QString &text);
	void powerMenuRequested();
	void volumeShown(int percent);
	void screenshotTaken();
	void cardCheckingChanged();
	// 0: repair the card? 1: the battery is too low to repair it (a notice).
	void repairAsked(int question);
	void repairClosed();
	// "Show Now Playing at startup".
	void openNowPlaying();

protected:
	bool eventFilter(QObject *obj, QEvent *ev) override;

private:
	App();

	QPointer<QQuickWindow> m_window;
	QElapsedTimer m_clock;
	unsigned m_lastActivity = 0;
	bool m_inputEnabled = true;
	bool m_waitRelease = false;
	bool m_pressed = false;
	bool m_rendering = true;
	QWindow::Visibility m_shownAs = QWindow::FullScreen; // restored when drawing resumes
	QTimer m_powerTimer;
	QString m_cardRoot;
	bool m_cardChecking = false;
};
