#pragma once

// The interface's text (`Tr` in QML), from the player's own language files
// (lang.c). QML calls Tr.t(key) inside a binding that also reads Tr.rev, so
// every text follows a change of language (see Theme.t()).

#include <QObject>
#include <QString>

class Translator : public QObject {
	Q_OBJECT
	Q_PROPERTY(int rev READ rev NOTIFY revChanged)

public:
	static Translator *instance();
	int rev() const { return m_rev; }
	Q_INVOKABLE QString t(const QString &key) const;
	void languageChanged();

signals:
	void revChanged();

private:
	Translator() = default;
	int m_rev = 0;
};
