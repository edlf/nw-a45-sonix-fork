#pragma once

// What the buttons on the side do (`Remap` in QML): src/system/input/keymap.

#include <QObject>
#include <QString>
#include <QStringList>

class Remap : public QObject {
	Q_OBJECT
	// The actions' names (translation keys), by action number.
	Q_PROPERTY(QStringList actionNames READ actionNames CONSTANT)
	// The buttons' names (translation keys), by button number.
	Q_PROPERTY(QStringList buttonNames READ buttonNames CONSTANT)
	Q_PROPERTY(int doubleButton READ doubleButton NOTIFY changed)
	Q_PROPERTY(int doubleAction READ doubleAction NOTIFY changed)
	Q_PROPERTY(bool doubleEnabled READ doubleEnabled NOTIFY changed)
	// The photo of the device's flank, for the theme.
	Q_PROPERTY(QString photoDark READ photoDark CONSTANT)
	Q_PROPERTY(QString photoLight READ photoLight CONSTANT)
	Q_PROPERTY(int rev READ rev NOTIFY changed)

public:
	static Remap *instance();

	QStringList actionNames() const;
	QStringList buttonNames() const;
	int doubleButton() const;
	int doubleAction() const;
	bool doubleEnabled() const;
	QString photoDark() const;
	QString photoLight() const;
	int rev() const { return m_rev; }

	Q_INVOKABLE int action(int button) const;
	Q_INVOKABLE void setAction(int button, int action);
	Q_INVOKABLE void setDouble(int button, int action);

signals:
	void changed();

private:
	Remap() = default;
	int m_rev = 0;
};
