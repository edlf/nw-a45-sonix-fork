#pragma once

// The words of the file playing (`Lyrics` in QML), read on a worker as soon
// as it starts: the tags of a FLAC are read whole, pictures included, and that
// is not the interface's to wait for. Asked again only when the file changes,
// so they are known before any swipe pulls them in. See lyrics.h for where
// they are looked for.

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

class LyricsText : public QObject {
	Q_OBJECT
	// The file the words are for.
	Q_PROPERTY(QString path READ path NOTIFY changed)
	// The answer for `path` is in, words or none.
	Q_PROPERTY(bool loaded READ loaded NOTIFY changed)
	Q_PROPERTY(bool synced READ synced NOTIFY changed)
	Q_PROPERTY(QStringList lines READ lines NOTIFY changed)
	// When each line is sung, in ms; -1 for untimed lyrics.
	Q_PROPERTY(QList<int> times READ times NOTIFY changed)
	Q_PROPERTY(bool hasWords READ hasWords NOTIFY changed)

public:
	static LyricsText *instance();

	QString path() const { return m_path; }
	bool loaded() const { return m_loaded; }
	bool synced() const { return m_synced; }
	QStringList lines() const { return m_lines; }
	QList<int> times() const { return m_times; }
	bool hasWords() const { return m_loaded && !m_lines.isEmpty(); }

	// The line being sung `seconds` into the track: the last one whose time
	// has come. -1 before the first line, and for untimed lyrics.
	Q_INVOKABLE int lineAt(double seconds) const;

signals:
	void changed();

private:
	LyricsText();
	void trackChanged();

	QString m_path;
	bool m_loaded = false;
	bool m_synced = false;
	QStringList m_lines;
	QList<int> m_times;
	unsigned m_generation = 0;
};
