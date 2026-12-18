#pragma once

// The playing track's artwork as Now Playing sees it (`CoverArt` in QML):
// which picture is up, and the sleeve's own colour, the one the Waveform
// arrangement is drawn in.
//
// A track change does not throw the picture away at once. The next track of
// a record carries the record's cover, and so does the next file of a folder
// that keeps its picture beside the music: decoding it again is work for a
// picture that does not change, and the cover blinking out to the
// placeholder and back is the part the user sees. So the worker is first
// asked WHAT the new track's artwork is -- its bytes hashed, never decoded --
// and only an answer that differs from what is on screen changes `source`.
//
// The pictures themselves are drawn through image://art/ (ArtProvider), so
// they share its cache on the card with every list. The colour is worked out
// on a worker from a small copy made by the same provider.

#include <QColor>
#include <QObject>
#include <QString>

class CoverArt : public QObject {
	Q_OBJECT
	// image://art/ URL of the picture on show; "" with none. Changes only
	// when the picture does.
	Q_PROPERTY(QString source READ source NOTIFY changed)
	Q_PROPERTY(bool hasCover READ hasCover NOTIFY changed)
	// The sleeve's colour, taken to full strength for marks drawn over a dark
	// backdrop (cover_page_tone + cover_tone_stretched in the LVGL player).
	Q_PROPERTY(QColor tone READ tone NOTIFY changed)
	Q_PROPERTY(bool hasTone READ hasTone NOTIFY changed)
	// False while the worker has not answered for the track now playing.
	Q_PROPERTY(bool settled READ settled NOTIFY changed)

public:
	static CoverArt *instance();

	QString source() const { return m_source; }
	bool hasCover() const { return !m_source.isEmpty(); }
	QColor tone() const { return m_tone; }
	bool hasTone() const { return m_tone.isValid(); }
	bool settled() const { return m_settled; }

	// What the sleeve and the colour are computed from: the size Now Playing
	// draws its sleeve at, and the size of the copy the colour is read from.
	static const int SLEEVE = 480;
	static const int SAMPLE = 64;

	// The colour Cover Flow throws under the record in the middle
	// (cover_dominant_tone): the sleeve's colours averaged by how far each is
	// from grey, at full strength. Answered with toneFound(), on a worker;
	// an invalid colour for no artwork. `path` is a track or a folder.
	Q_INVOKABLE void requestTone(const QString &path);

signals:
	void changed();
	void toneFound(const QString &path, const QColor &tone);

private:
	CoverArt();
	void trackChanged();
	void prefetchNext();

	QString m_path;
	QString m_source;
	QColor m_tone;
	bool m_settled = true;
	quint64 m_shownId = 0;
	unsigned m_generation = 0;
	unsigned m_rev = 0;
	QString m_prefetched;
};
