#pragma once

// The queue page's list (trackmenu.c, "Queue"): the history of what was
// played, then the track playing and the ones after it. What came before the
// track playing in the queue is not shown: in order it is what was skipped
// over, and what was played of it is in the history.
//
// Titles are looked up as rows are shown (one indexed lookup each), so a
// queue of a whole library opens as fast as one of an album.

#include <QAbstractListModel>
#include <QHash>
#include <QTimer>
#include <QVector>

class QueueModel : public QAbstractListModel {
	Q_OBJECT
	Q_PROPERTY(int historyCount READ historyCount NOTIFY layoutReset)
	Q_PROPERTY(int queueCount READ queueCount NOTIFY layoutReset)
	// Off while choosing or reordering: only what is to play can be acted on.
	Q_PROPERTY(bool showHistory READ showHistory WRITE setShowHistory NOTIFY layoutReset)

public:
	enum Roles { TitleRole = Qt::UserRole + 1, PathRole, IndexRole, HistoryRole, SectionRole, PlayingRole };

	explicit QueueModel(QObject *parent = nullptr);
	~QueueModel() override;

	int historyCount() const { return m_hist.size(); }
	int queueCount() const { return m_total > m_current && m_current >= 0 ? m_total - m_current : 0; }
	bool showHistory() const { return m_showHistory; }
	void setShowHistory(bool on);

	int rowCount(const QModelIndex &parent = {}) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	Q_INVOKABLE void refresh();
	// Plays the row: a queued one where it is, an entry of the history put in
	// right after the track playing first. False when nothing started.
	Q_INVOKABLE bool play(int row);
	// Takes queued rows out (not the one playing). Returns whether any went.
	Q_INVOKABLE bool remove(const QVariantList &rows);
	// Puts row `from` in front of row `before` (both rows of the page; only
	// after the track playing). A queued row moves; an entry of the history is
	// added there and stays in the history.
	Q_INVOKABLE bool drop(int from, int before);

signals:
	void layoutReset();

private:
	struct Hist {
		long long id;
		long long playedAt;
	};
	QString dayOf(long long playedAt) const;
	QString pathOfRow(int row) const;

	QVector<Hist> m_hist;
	int m_total = 0, m_current = -1;
	unsigned m_revision = 0;
	bool m_showHistory = true;
	mutable QHash<int, QPair<QString, QString>> m_titles; // row -> {path, title}
	QTimer m_watch;
};
