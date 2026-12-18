#pragma once

// What the file manager does to the card (`Files` in QML, filespage.c): new
// folders, renames, deletes, moves and copies -- the long ones on a thread,
// with their progress -- and reading a text file to show it (textview.c).

#include <QObject>
#include <QString>
#include <QVariantMap>

#include <atomic>

class FilesOps : public QObject {
	Q_OBJECT
	// A move or a copy is under way.
	Q_PROPERTY(bool working READ working NOTIFY workingChanged)
	// 0..1, or -1 while there is no total to measure it by.
	Q_PROPERTY(double progress READ progress NOTIFY progressChanged)

public:
	static FilesOps *instance();

	bool working() const { return m_working; }
	double progress() const;

	// Each returns "" on success, or the translation key of what went wrong.
	Q_INVOKABLE QString makeFolder(const QString &folder, const QString &name);
	Q_INVOKABLE QString rename(const QString &folder, const QString &name, const QString &newName);
	Q_INVOKABLE QString remove(const QString &path);
	// Checks a move or copy of `path` into `folder` and starts it; finished
	// says how it went.
	Q_INVOKABLE QString transfer(const QString &path, const QString &folder, bool move);
	// {text, truncated} of a text file, decoded from UTF-8 or Windows-1252;
	// {failed: true} when it cannot be read.
	Q_INVOKABLE QVariantMap readText(const QString &path) const;

signals:
	void workingChanged();
	void progressChanged();
	void finished(bool move, bool ok);

private:
	FilesOps();
	bool m_working = false;
	std::atomic<unsigned long long> m_done{ 0 }, m_total{ 0 };
};
