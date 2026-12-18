#pragma once

// The pull-down control centre's round buttons (`QuickPanel` in QML): which
// ones it carries and in what order, what they switch, and the radios.
//
// The layout is kept as the LVGL player kept it, in [quickpanel] as lists of
// names: `order` and `order_more` (a grid of sixteen places, "-" for an empty
// one), `hidden` and `hidden_more` (the buttons left out), and `layout`, the
// version of that format.

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>

class QuickPanel : public QObject {
	Q_OBJECT
	// [ { button, key (translation), icon } ]: the buttons in the panel, in
	// order with the empty places left out, and the ones left out of it.
	Q_PROPERTY(QVariantList inUse READ inUse NOTIFY layoutChanged)
	Q_PROPERTY(QVariantList hidden READ hidden NOTIFY layoutChanged)
	Q_PROPERTY(int slotCount READ slotCount CONSTANT)
	// Bumped whenever a button's state may have changed.
	Q_PROPERTY(int rev READ rev NOTIFY stateChanged)
	// The panel is up: the buttons follow what they switch.
	Q_PROPERTY(bool open READ open WRITE setOpen NOTIFY stateChanged)
	// Something else owns the device (USB DAC mode, the Bluetooth receiver):
	// the control centre stays shut.
	Q_PROPERTY(bool blocked READ blocked NOTIFY stateChanged)

public:
	enum Button { Wifi = 0, Bluetooth, Eq, Fade, Peq, SleepMusic, Gapless, Count };
	Q_ENUM(Button)

	static QuickPanel *instance();

	QVariantList inUse() const;
	QVariantList hidden() const;
	int slotCount() const;
	int rev() const { return m_rev; }
	bool open() const { return m_open; }
	void setOpen(bool on);
	bool blocked() const;

	Q_INVOKABLE void moveInUse(int button, int position);
	Q_INVOKABLE void moveHidden(int button, int position);

	// What a button shows: lit, greyed out (bit-perfect holds the effects
	// off), and its glyph.
	Q_INVOKABLE bool isOn(int button) const;
	Q_INVOKABLE bool isHeld(int button) const;
	Q_INVOKABLE QString icon(int button) const;
	// A tap: switches what the button switches. Returns a translation key to
	// say why nothing happened, or "".
	Q_INVOKABLE QString toggle(int button);

signals:
	void layoutChanged();
	void stateChanged();

private:
	QuickPanel();
	void load();
	void save();
	QVariantList entries(const QList<int> &buttons) const;

	QList<int> m_slots;  // sixteen places, Count where empty
	QList<int> m_hidden; // the buttons not in the grid
	QTimer m_poll;
	int m_rev = 0;
	bool m_open = false;
};
