#pragma once

// The music library as a whole (`Library` in QML): its size, the card it lives
// on, scanning it and the scan options, how its lists are drawn and sorted
// (library.c and the LVGL medialist.c / musicsettings.c), and the signal every
// list follows to stay in step with a scan.

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <initializer_list>

// A printf-style translation with its %d's filled in, in order.
QString fillNumbers(QString text, std::initializer_list<long long> numbers);

class Library : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool open READ isOpen NOTIFY changed)
	Q_PROPERTY(int trackCount READ trackCount NOTIFY changed)
	Q_PROPERTY(bool scanning READ scanning NOTIFY scanChanged)
	Q_PROPERTY(int scanFound READ scanFound NOTIFY scanChanged)
	Q_PROPERTY(QString scanFolder READ scanFolder NOTIFY scanChanged)
	// The card is in and not handed to a computer over USB: the index lives
	// on it, so without it every list would be empty.
	Q_PROPERTY(bool cardAvailable READ cardAvailable NOTIFY cardChanged)

	// [library] in the config: how the lists look and open.
	Q_PROPERTY(bool albumView READ albumView WRITE setAlbumView NOTIFY viewChanged)
	Q_PROPERTY(bool albumHead READ albumHead WRITE setAlbumHead NOTIFY viewChanged)
	Q_PROPERTY(bool qualityBadges READ qualityBadges WRITE setQualityBadges NOTIFY viewChanged)
	Q_PROPERTY(bool showArtist READ showArtist WRITE setShowArtist NOTIFY viewChanged)
	// MEDIALIST_ARTIST_*: 1 all tracks, 2 albums, 4 genres, 8 favourites,
	// 16 playlists.
	Q_PROPERTY(int artistLists READ artistLists WRITE setArtistLists NOTIFY viewChanged)
	Q_PROPERTY(bool goToCurrent READ goToCurrent WRITE setGoToCurrent NOTIFY viewChanged)
	Q_PROPERTY(bool allowDelete READ allowDelete WRITE setAllowDelete NOTIFY viewChanged)
	// An artist opened as a track list opens as their records instead.
	Q_PROPERTY(bool artistRecords READ artistRecords WRITE setArtistRecords NOTIFY viewChanged)
	Q_PROPERTY(bool favReversed READ favReversed WRITE setFavReversed NOTIFY viewChanged)
	Q_PROPERTY(bool pullToCheck READ pullToCheck WRITE setPullToCheck NOTIFY viewChanged)
	Q_PROPERTY(bool coverFlow READ coverFlow WRITE setCoverFlow NOTIFY viewChanged)

	// The scan options (library.h).
	Q_PROPERTY(bool detectChanges READ detectChanges WRITE setDetectChanges NOTIFY optionsChanged)
	Q_PROPERTY(bool detectRetagged READ detectRetagged WRITE setDetectRetagged NOTIFY optionsChanged)
	Q_PROPERTY(bool keepArticles READ keepArticles WRITE setKeepArticles NOTIFY optionsChanged)
	Q_PROPERTY(bool splitArtists READ splitArtists WRITE setSplitArtists NOTIFY optionsChanged)
	Q_PROPERTY(int artistSeparators READ artistSeparators WRITE setArtistSeparators NOTIFY optionsChanged)
	Q_PROPERTY(bool splitAlbumArtists READ splitAlbumArtists WRITE setSplitAlbumArtists NOTIFY optionsChanged)
	Q_PROPERTY(bool splitGenres READ splitGenres WRITE setSplitGenres NOTIFY optionsChanged)
	Q_PROPERTY(int genreSeparators READ genreSeparators WRITE setGenreSeparators NOTIFY optionsChanged)
	Q_PROPERTY(bool joinAlbums READ joinAlbums WRITE setJoinAlbums NOTIFY optionsChanged)
	Q_PROPERTY(QStringList artistExceptions READ artistExceptions WRITE setArtistExceptions NOTIFY optionsChanged)

	// Playback around a track (musicsettings.c, Playback and queue).
	Q_PROPERTY(bool enqueueAtEnd READ enqueueAtEnd WRITE setEnqueueAtEnd NOTIFY optionsChanged)
	Q_PROPERTY(bool albumChaining READ albumChaining WRITE setAlbumChaining NOTIFY optionsChanged)
	Q_PROPERTY(bool folderChaining READ folderChaining WRITE setFolderChaining NOTIFY optionsChanged)
	Q_PROPERTY(bool sleepTimer READ sleepTimer WRITE setSleepTimer NOTIFY optionsChanged)
	Q_PROPERTY(int sleepMinutes READ sleepMinutes WRITE setSleepMinutes NOTIFY optionsChanged)
	// What survives the power switch: [player] remember_track, remember_volume.
	Q_PROPERTY(bool rememberTrack READ rememberTrack WRITE setRememberTrack NOTIFY optionsChanged)
	Q_PROPERTY(bool rememberVolume READ rememberVolume WRITE setRememberVolume NOTIFY optionsChanged)
	// "Continuous shuffle": which shuffle "Play in random order" starts.
	Q_PROPERTY(bool endlessShuffle READ endlessShuffle WRITE setEndlessShuffle NOTIFY optionsChanged)

public:
	static Library *instance();
	void start();

	bool isOpen() const;
	int trackCount() const;
	bool scanning() const;
	int scanFound() const;
	QString scanFolder() const;
	bool cardAvailable() const { return m_card; }

	bool albumView() const { return m_albumView; }
	void setAlbumView(bool on);
	bool albumHead() const { return m_albumHead; }
	void setAlbumHead(bool on);
	bool qualityBadges() const { return m_qualityBadges; }
	void setQualityBadges(bool on);
	bool showArtist() const { return m_showArtist; }
	void setShowArtist(bool on);
	int artistLists() const { return m_artistLists; }
	void setArtistLists(int lists);
	bool goToCurrent() const { return m_goToCurrent; }
	void setGoToCurrent(bool on);
	bool allowDelete() const { return m_allowDelete; }
	void setAllowDelete(bool on);
	bool artistRecords() const { return m_artistRecords; }
	void setArtistRecords(bool on);
	bool favReversed() const { return m_favReversed; }
	void setFavReversed(bool on);
	bool pullToCheck() const;
	void setPullToCheck(bool on);
	bool coverFlow() const;
	void setCoverFlow(bool on);

	bool detectChanges() const;
	void setDetectChanges(bool on);
	bool detectRetagged() const;
	void setDetectRetagged(bool on);
	bool keepArticles() const;
	void setKeepArticles(bool on);
	bool splitArtists() const;
	void setSplitArtists(bool on);
	int artistSeparators() const;
	void setArtistSeparators(int bits);
	bool splitAlbumArtists() const;
	void setSplitAlbumArtists(bool on);
	bool splitGenres() const;
	void setSplitGenres(bool on);
	int genreSeparators() const;
	void setGenreSeparators(int bits);
	bool joinAlbums() const;
	void setJoinAlbums(bool on);
	QStringList artistExceptions() const;
	void setArtistExceptions(const QStringList &names);

	bool enqueueAtEnd() const;
	void setEnqueueAtEnd(bool on);
	bool albumChaining() const;
	void setAlbumChaining(bool on);
	bool folderChaining() const;
	void setFolderChaining(bool on);
	bool sleepTimer() const;
	void setSleepTimer(bool on);
	int sleepMinutes() const;
	void setSleepMinutes(int minutes);
	bool rememberTrack() const;
	void setRememberTrack(bool on);
	bool rememberVolume() const;
	void setRememberVolume(bool on);
	bool endlessShuffle() const;
	void setEndlessShuffle(bool on);

	// The order a list kind is opened with: library_order_t, and whether the
	// handle reads it backwards (sort_order_for in medialist.c).
	Q_INVOKABLE int sortOrder(int kind, int filter) const;
	Q_INVOKABLE bool sortReversed(int kind, int filter) const;
	// 0 name A-Z, 1 Z-A, 2 newest added, 3 oldest added, 4 year up, 5 year down.
	Q_INVOKABLE int sortChoice(int kind, int filter) const;
	Q_INVOKABLE void setSortChoice(int kind, int choice);
	Q_INVOKABLE bool sortCanDate(int kind, int filter) const;
	Q_INVOKABLE bool sortCanYear(int kind, int filter) const;

	// The scan: the card's root folders [{name, on}] to choose from, the
	// choice written down, and the scan started.
	Q_INVOKABLE QVariantList rootFolders() const;
	Q_INVOKABLE void setScanFolders(const QStringList &names, bool all);
	Q_INVOKABLE bool scan();
	Q_INVOKABLE void stopScan();
	// "Check for new music": what is wrong with asking now (a translation
	// key), or "" when the question can be asked; "scan" when there is
	// nothing indexed yet and a scan is what is needed.
	Q_INVOKABLE QString checkBlocked() const;
	Q_INVOKABLE void checkNow();
	// Files the index again under the scan options, if they changed since
	// markOrganize() was last called with true.
	Q_INVOKABLE void markOrganize() { m_organizeChanged = true; }
	Q_INVOKABLE void reorganizeIfChanged();

	Q_INVOKABLE QStringList playlists() const;
	// The search results, `per` of each kind: a list of {type, name, key}.
	Q_INVOKABLE QVariantList search(const QString &query, int per) const;
	// What a row of an album list is called (its key holds the artist too).
	Q_INVOKABLE QString albumTitle(const QString &value) const;
	// {artist, genre, year} of an album value, for the album head.
	Q_INVOKABLE QVariantMap albumInfo(const QString &value) const;
	// A translated notice.
	Q_INVOKABLE void toast(const QString &key) const;
	Q_INVOKABLE void toastText(const QString &text) const;
	// Keeps the screen lit while a scan runs.
	Q_INVOKABLE void holdScreen(bool hold);

signals:
	void changed();
	void scanChanged();
	void cardChanged();
	void viewChanged();
	void optionsChanged();
	void scanEvent(int event, int added, int removed, int updated);

private:
	Library();
	void loadView();
	void onUpdate(int event, int added, int removed, int updated);
	void setLibraryInt(const char *key, int value);

	QTimer m_scanPoll;
	QTimer m_cardPoll;
	bool m_card = false;
	bool m_albumView = true, m_albumHead = false, m_qualityBadges = false, m_showArtist = false;
	int m_artistLists = 31;
	bool m_goToCurrent = false, m_allowDelete = false, m_artistRecords = false, m_favReversed = false;
	unsigned m_sortDesc = 0, m_sortAdded = 0, m_sortYear = 0;
	bool m_organizeChanged = false;
	bool m_checking = false, m_manualCheck = false, m_reorganizing = false;
	bool m_screenHeld = false;
};
