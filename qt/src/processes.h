#pragma once

// Developer options > Processes (`Processes` in QML): the RAM, and the
// processes by resident memory, largest first.

#include <QObject>
#include <QString>
#include <QVariantList>

class Processes : public QObject {
	Q_OBJECT
	// Three lines: used / total, available, the player's own heap.
	Q_PROPERTY(QString ram READ ram NOTIFY changed)
	// [ { name, memory } ], at most 60.
	Q_PROPERTY(QVariantList list READ list NOTIFY changed)

public:
	static Processes *instance();
	QString ram() const { return m_ram; }
	QVariantList list() const { return m_list; }
	// Reads /proc again.
	Q_INVOKABLE void refresh();

signals:
	void changed();

private:
	Processes() = default;
	QString m_ram;
	QVariantList m_list;
};
