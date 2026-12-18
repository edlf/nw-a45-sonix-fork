#pragma once

// One library list (all tracks, albums, an artist's tracks, ...) as a list
// model. The backend's library_index is a sorted snapshot of the query; rows
// are read from it in windows as the view scrolls, so a list of thirty
// thousand tracks costs a few windows of memory, not thirty thousand rows.

#include <QAbstractListModel>
#include <QHash>
#include <QString>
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
	Q_PROPERTY(QString value READ value WRITE setValue NOTIFY queryChanged)
	// library_order_t: 0 default, 1 album, 2 added, 3 year, 4 year desc.
	Q_PROPERTY(int order READ order WRITE setOrder NOTIFY queryChanged)
	Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
	enum Roles { NameRole = Qt::UserRole + 1, PathRole, ArtistRole, ArtRole, SubtitleRole, LetterRole };

	explicit LibraryModel(QObject *parent = nullptr);
	~LibraryModel() override;

	int kind() const { return m_kind; }
	int filter() const { return m_filter; }
	QString value() const { return m_value; }
	int order() const { return m_order; }
	int count() const { return m_count; }
	void setKind(int k);
	void setFilter(int f);
	void setValue(const QString &v);
	void setOrder(int o);

	int rowCount(const QModelIndex &parent = {}) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	// A copy of the snapshot, for the play queue (device_state takes it).
	library_index *cloneIndex() const;
	// The row a letter's run starts at, for the index bar; -1 when none.
	Q_INVOKABLE int rowForLetter(const QString &letter) const;
	Q_INVOKABLE int rowForPath(const QString &path) const;
	// What the row is called when it is opened as a page (an album's key holds
	// its artist after a separator; this is the album's own title).
	Q_INVOKABLE QString titleOf(const QString &name) const;
	Q_INVOKABLE void reload();

signals:
	void queryChanged();
	void countChanged();

private:
	struct Row {
		QString name, path, artist;
	};
	static const int WINDOW = 64;
	void scheduleReload();
	const Row *row(int i) const;

	int m_kind = 0, m_filter = 0, m_order = 0;
	QString m_value;
	int m_count = 0;
	library_index *m_ix = nullptr;
	mutable QHash<int, QVector<Row>> m_windows;
	mutable QList<int> m_windowAge;
	bool m_reloadPending = false;
	unsigned m_revision = 0;
};
