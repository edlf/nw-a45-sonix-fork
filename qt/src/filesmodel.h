#pragma once

// One folder of the card as a list model, read on a thread of its own: opendir
// on a slow exFAT card takes seconds for a folder of a few hundred tracks.
//
// Two ways to list it. `music` is the Music page's folder browser
// (browser.c): hidden files out, only folders and what can be played, a cue
// sheet's tracks in place of the big file it cuts, and tracks in the order of
// their record. Otherwise it is the file manager (filespage.c): everything but
// the junk a desktop leaves behind, folders first, then by name.

#include <QAbstractListModel>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

class FilesModel : public QAbstractListModel {
	Q_OBJECT
	Q_PROPERTY(bool music READ music WRITE setMusic NOTIFY musicChanged)
	// The folder on show; set it to open another.
	Q_PROPERTY(QString path READ path WRITE setPath NOTIFY pathChanged)
	// As far up as this goes: the card.
	Q_PROPERTY(QString root READ root CONSTANT)
	Q_PROPERTY(bool atRoot READ atRoot NOTIFY pathChanged)
	Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
	// The folder could not be read.
	Q_PROPERTY(bool failed READ failed NOTIFY loadingChanged)
	Q_PROPERTY(int count READ count NOTIFY loadingChanged)
	// The folder has a track in it (music: everything not a folder is one).
	Q_PROPERTY(bool hasTracks READ hasTracks NOTIFY loadingChanged)
	// Only folders: a place to move or copy to.
	Q_PROPERTY(bool foldersOnly READ foldersOnly WRITE setFoldersOnly NOTIFY musicChanged)
	// Chosen tracks are being gathered from under folders, on a thread.
	Q_PROPERTY(bool gathering READ gathering NOTIFY gatheringChanged)

public:
	enum Roles { NameRole = Qt::UserRole + 1, FileRole, DirRole, KindRole, SizeRole, ArtRole, PlayingRole };

	struct Entry {
		QString name; // what the row says
		QString file; // what is joined to the folder: differs for a cue track
		bool dir;
		quint16 album = 0, disc = 1, track = 0;
	};

	explicit FilesModel(QObject *parent = nullptr);
	~FilesModel() override;

	bool music() const { return m_music; }
	void setMusic(bool on);
	bool foldersOnly() const { return m_foldersOnly; }
	void setFoldersOnly(bool on);
	QString path() const { return m_path; }
	void setPath(const QString &path);
	QString root() const;
	bool atRoot() const;
	bool loading() const { return m_loading; }
	bool failed() const { return m_failed; }
	int count() const { return m_entries.size(); }
	bool hasTracks() const;
	bool gathering() const { return m_gathering; }

	int rowCount(const QModelIndex &parent = {}) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	// One folder up; false at the root (the page is left instead).
	Q_INVOKABLE bool up();
	Q_INVOKABLE void refresh();
	// The full path of a row.
	Q_INVOKABLE QString fileAt(int row) const;
	Q_INVOKABLE bool isDirAt(int row) const;
	// music: plays the row's track with its folder as the queue (so that
	// "Play by folder" can walk on to the next folder).
	Q_INVOKABLE void play(int row);
	// music: this folder, in a random order, through the folder queue.
	Q_INVOKABLE bool shuffle();
	// music: everything playable under the chosen rows, in the order the
	// browser lists it; `gathered` brings it, with `purpose` handed back.
	Q_INVOKABLE void gather(const QVariantList &rows, const QString &purpose);

	// Lists a folder the way the model does. Off the interface thread.
	static bool listDirectory(const QString &path, bool music, bool foldersOnly, QVector<Entry> *out);
	// The glyph of a file by its extension: folder, music, audiobook,
	// playlist, image, text, firmware or file.
	static QString kindOf(const QString &name, bool dir);

signals:
	void musicChanged();
	void pathChanged();
	void loadingChanged();
	void gatheringChanged();
	void gathered(const QString &purpose, const QStringList &paths);

private:
	void read();
	void refreshPlaying();

	bool m_music = false, m_foldersOnly = false;
	QString m_path;
	QVector<Entry> m_entries;
	mutable QHash<int, QString> m_sizes;
	bool m_loading = false, m_failed = false, m_gathering = false;
	unsigned m_seq = 0;
	QString m_playing;
};
