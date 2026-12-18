#pragma once

// Developer options > Debug (`DebugInfo` in QML): what the charger, the DAC and
// the PMIC report, read again every second while the page is up.

#include <QObject>
#include <QTimer>
#include <QVariantList>

class DebugInfo : public QObject {
	Q_OBJECT
	// [ { heading (a key, or ""), name, value } ]: a heading row has no name.
	Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
	Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)

public:
	static DebugInfo *instance();
	QVariantList rows() const { return m_rows; }
	bool active() const { return m_timer.isActive(); }
	// The page is on screen (and the screen lit): refresh once a second.
	void setActive(bool on);

signals:
	void changed();
	void activeChanged();

private:
	DebugInfo();
	void refresh();
	QTimer m_timer;
	QVariantList m_rows;
};
