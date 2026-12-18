#pragma once

// The music library as a whole (`Library` in QML): its size, scanning it, and
// the signal every list follows to stay in step with a scan.

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

class Library : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool open READ isOpen NOTIFY changed)
	Q_PROPERTY(int trackCount READ trackCount NOTIFY changed)
	Q_PROPERTY(bool scanning READ scanning NOTIFY scanChanged)
	Q_PROPERTY(int scanFound READ scanFound NOTIFY scanChanged)
	Q_PROPERTY(QString scanFolder READ scanFolder NOTIFY scanChanged)

public:
	static Library *instance();
	void start();

	bool isOpen() const;
	int trackCount() const;
	bool scanning() const;
	int scanFound() const;
	QString scanFolder() const;

	Q_INVOKABLE bool scan();
	Q_INVOKABLE void stopScan();
	Q_INVOKABLE QStringList playlists() const;
	// The search results, `per` of each kind: a list of {type, name, key}.
	Q_INVOKABLE QVariantList search(const QString &query, int per) const;

signals:
	void changed();
	void scanChanged();
	void scanEvent(int event, int added, int removed, int updated);

private:
	Library();
	QTimer m_scanPoll;
};
