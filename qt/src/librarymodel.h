#pragma once

// One library list (all tracks, albums, an artist's tracks, a playlist, the
// hits of a search ...) as a list model. The backend's library_index is a
// sorted snapshot of the query; rows are read from it in windows of 64 as the
// view scrolls, so a list of thirty thousand tracks costs a few windows of
// memory, not thirty thousand rows.
//
// It also does what the LVGL medialist did with a list as a whole: start it
// as the queue (in order, shuffled, a track at random, records at random),
// gather the tracks behind chosen rows, take rows out of a playlist or the
// favourites, and move a playlist's rows by hand.

#include <QAbstractListModel>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

struct library_index;

class LibraryModel : public QAbstractListModel {
	Q_OBJECT
	// library_list_t: 0 tracks, 1 albums, 2 artists, 3 album artists,
	// 4 genres, 5 favourites, 6 playlist, 7 years.
	Q_PROPERTY(int kind READ kind WRITE setKind NOTIFY queryChanged)
	// library_filter_t: 0 none, 1 album, 2 artist, 3 album artist, 4 genre,
	// 5 search, 6 year.
	Q_PROPERTY(int filter READ filter WRITE setFilter NOTIFY queryChanged)
	// The filter's value: an album value, an artist, a playlist's name ...
	Q_PROPERTY(QString value READ value WRITE setValue NOTIFY queryChanged)
	// library_order_t: 0 default, 1 album, 2 added, 3 year, 4 year desc.
	Q_PROPERTY(int order READ order WRITE setOrder NOTIFY queryChanged)
	// Read backwards: Z-A, newest first, favourites newest first.
	Q_PROPERTY(bool desc READ desc WRITE setDesc NOTIFY queryChanged)
	// False until the first query has run: an empty list is only "empty" then.
	Q_PROPERTY(bool loaded READ loaded NOTIFY countChanged)
	Q_PROPERTY(int count READ count NOTIFY countChanged)
	// Inside one album of more than one disc: the rows carry a disc heading.
	Q_PROPERTY(bool multiDisc READ multiDisc NOTIFY countChanged)

public:
	enum Roles {
		NameRole = Qt::UserRole + 1,
		PathRole,
		ArtistRole,
		ArtRole,
		SubtitleRole,
		LetterRole,
		FileRole,
		TrackNoRole,
		DiscRole,
		DurationRole,
		QualityRole,
		PlayingRole,
	};

	explicit LibraryModel(QObject *parent = nullptr);
	~LibraryModel() override;

	int kind() const { return m_kind; }
	int filter() const { return m_filter; }
	QString value() const { return m_value; }
	int order() const { return m_order; }
	bool desc() const { return m_desc; }
	bool loaded() const { return m_loaded; }
	int count() const { return m_count; }
	bool multiDisc() const { return m_multiDisc; }
	void setKind(int k);
	void setFilter(int f);
	void setValue(const QString &v);
	void setOrder(int o);
	void setDesc(bool d);

	int rowCount(const QModelIndex &parent = {}) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	// A copy of the snapshot, for the play queue (device_state takes it).
	library_index *cloneIndex() const;
	// The row a letter's run starts at, for the index bar; -1 when none.
	Q_INVOKABLE int rowForLetter(const QString &letter) const;
	Q_INVOKABLE int rowForPath(const QString &path) const;
	// The row of what is playing, for "Go to the current track": the track in
	// All tracks, what it belongs to in the name lists; -1 when none.
	Q_INVOKABLE int currentRow() const;
	// What the row is called when it is opened as a page (an album's key holds
	// its artist after a separator; this is the album's own title).
	Q_INVOKABLE QString titleOf(const QString &name) const;
	// One row's {name, key, file, artist}, read even when it is off screen.
	Q_INVOKABLE QVariantMap rowAt(int row) const;
	Q_INVOKABLE void reload();
	Q_INVOKABLE void emptyRows();
	Q_INVOKABLE void fillRows();

	// Plays row `row` with the list as the queue. False when nothing started.
	Q_INVOKABLE bool playRow(int row);
	// The whole list as the queue: in order, or shuffled from a random track
	// (the shuffle "Continuous shuffle" picks). On a list of records, their
	// tracks gathered by record.
	Q_INVOKABLE bool playAll(bool shuffled);
	// One of the list's tracks, at random, into the queue.
	Q_INVOKABLE bool queueRandomTrack();
	// One of the records listed, at random, and the records after it at random
	// too. Only on a list of records, with album chaining on.
	Q_INVOKABLE bool playRandomAlbums();
	// The tracks behind the chosen rows, in list order, without repeats: the
	// rows themselves on a track list; each record's tracks in order, each
	// artist's gathered by record, on the others.
	Q_INVOKABLE QStringList gather(const QVariantList &rows) const;
	// Takes rows out of the playlist or the favourites this list shows.
	// Returns how many went.
	Q_INVOKABLE int removeRows(const QVariantList &rows);
	// A playlist's row moved by hand.
	Q_INVOKABLE bool moveRow(int from, int to);

signals:
	void queryChanged();
	void countChanged();

private:
	struct Row {
		QString name, path, artist;
		bool hasPath;
	};
	static const int WINDOW = 64;
	void scheduleReload();
	int openIndex();
	const Row *row(int i) const;
	void loadAlbumPlaces();
	void refreshNowPlaying();
	bool isPlaying(const Row &r) const;
	library_index *tracksIndex() const;
	void stampLastAlbum();

	int m_kind = 0, m_filter = 0, m_order = 0;
	bool m_desc = false;
	QString m_value;
	int m_count = 0;
	bool m_loaded = false;
	library_index *m_ix = nullptr;
	mutable QHash<int, QVector<Row>> m_windows;
	mutable QList<int> m_windowAge;
	bool m_reloadPending = false;
	unsigned m_revision = 0;
	bool m_multiDisc = false;
	QVector<quint16> m_disc, m_track;

	// What is playing, as each kind of name list names it.
	QString m_npPath, m_npAlbum, m_npAlbumValue, m_npArtist, m_npAlbumArtist, m_npGenre, m_npYear;
};
