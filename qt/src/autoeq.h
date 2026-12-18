#pragma once

// AutoEq (`AutoEq` in QML): finds a headphone in AutoEq's published index and
// brings its ParametricEQ.txt in as a PEQ preset, applied at once. The index
// is kept on the card (<card>/.local/autoeq/INDEX.md) and fetched only when
// missing or when asked; downloaded profiles are cached beside it. The
// network work runs on a thread of its own, one job at a time.

#include <QObject>
#include <QString>
#include <QVariantList>

struct AutoEqJob;

class AutoEq : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
	// What the job running is doing, translated.
	Q_PROPERTY(QString busyText READ busyText NOTIFY busyChanged)
	// The last search's matches: [{ display }, ...]
	Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
	// Whether a search has finished since the page opened.
	Q_PROPERTY(bool searched READ searched NOTIFY resultsChanged)
	// Wi-Fi connected with an address.
	Q_PROPERTY(bool networkReady READ networkReady NOTIFY networkChanged)

public:
	static AutoEq *instance();

	bool busy() const { return m_busy; }
	QString busyText() const { return m_busyText; }
	QVariantList results() const { return m_results; }
	bool searched() const { return m_searched; }
	bool networkReady() const;

	// False when it can reach the network; otherwise says why it cannot.
	Q_INVOKABLE bool networkNeeded();
	// Asks again whether the network is there (the PEQ page, once a second).
	Q_INVOKABLE void checkNetwork() { emit networkChanged(); }
	Q_INVOKABLE void clear();
	Q_INVOKABLE void search(const QString &query);
	Q_INVOKABLE void updateDatabase();
	// Downloads result `index`, saves it as a preset and applies it.
	Q_INVOKABLE void pick(int index);

	// A job is over: on this thread, from its worker.
	void finished(AutoEqJob *job);

signals:
	void busyChanged();
	void resultsChanged();
	void networkChanged();
	// A profile became the PEQ chain: the page goes back to the PEQ.
	void applied();

private:
	AutoEq() = default;
	bool start(AutoEqJob *job, const QString &busyText);
	void saveAndApply(AutoEqJob *job);

	bool m_busy = false;
	QString m_busyText;
	QVariantList m_results;
	bool m_searched = false;
};
