#include "filesops.h"

#include "library.h"
#include "registry.h"

#include <QQmlEngine>
#include <QThread>
#include <QTimer>

#include <cstdio>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <vector>

extern "C" {
#include "src/system/device/system.h"
#include "src/system/library/library.h"
}

SONIX_QML_REGISTER(files, [] { qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Files", FilesOps::instance()); })

// Only the first this-many bytes of a text file are shown.
static const size_t TEXT_MAX_BYTES = 128 * 1024;
static const size_t COPY_CHUNK = 64 * 1024;

FilesOps *FilesOps::instance()
{
	static FilesOps *f = new FilesOps;
	return f;
}

FilesOps::FilesOps()
{
	// The bar is moved from here, reading the worker's counters: a signal
	// per 64 KB chunk of a gigabyte would be sixteen thousand of them.
	auto *poll = new QTimer(this);
	poll->setInterval(250);
	connect(poll, &QTimer::timeout, this, &FilesOps::progressChanged);
	connect(this, &FilesOps::workingChanged, poll, [this, poll] {
		if (m_working)
			poll->start();
		else
			poll->stop();
	});
}

double FilesOps::progress() const
{
	const unsigned long long total = m_total;
	return total > 0 ? std::min(1.0, (double)m_done / (double)total) : -1.0;
}

// A name that would step outside the folder on screen is not a name.
static bool usable(const QString &name)
{
	return !name.isEmpty() && name != QLatin1String(".") && name != QLatin1String("..") &&
	       !name.contains(QLatin1Char('/'));
}

static bool exists(const QByteArray &path)
{
	struct stat st;
	return lstat(path.constData(), &st) == 0;
}

QString FilesOps::makeFolder(const QString &folder, const QString &name)
{
	if (!usable(name))
		return QStringLiteral("files_name_invalid");
	const QByteArray target = (folder + QLatin1Char('/') + name).toUtf8();
	if (exists(target))
		return QStringLiteral("files_name_taken");
	if (mkdir(target.constData(), 0777) != 0)
		return QStringLiteral("files_create_failed");
	return QString();
}

// Neither a rename nor a new folder may quietly take the place of something
// already there, which for a rename would be a file deleted by typing.
QString FilesOps::rename(const QString &folder, const QString &name, const QString &newName)
{
	if (!usable(newName))
		return QStringLiteral("files_name_invalid");
	if (newName == name)
		return QString();
	const QByteArray from = (folder + QLatin1Char('/') + name).toUtf8();
	const QByteArray to = (folder + QLatin1Char('/') + newName).toUtf8();
	if (newName.compare(name, Qt::CaseInsensitive) != 0 && exists(to))
		return QStringLiteral("files_name_taken");
	if (::rename(from.constData(), to.constData()) != 0)
		return QStringLiteral("files_could_not_rename_it");
	storage_card_files_recheck(); // a renamed database is a missing one
	return QString();
}

// Written out rather than shelling out to `rm -rf`: a name with a quote in it
// is just a name.
static bool removeTree(const QByteArray &target)
{
	struct stat st;
	if (lstat(target.constData(), &st) != 0)
		return false;
	if (!S_ISDIR(st.st_mode))
		return unlink(target.constData()) == 0;
	DIR *dir = opendir(target.constData());
	if (!dir)
		return false;
	bool ok = true;
	while (struct dirent *de = readdir(dir)) {
		if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
			continue;
		if (!removeTree(target + '/' + de->d_name))
			ok = false;
	}
	closedir(dir);
	return rmdir(target.constData()) == 0 && ok;
}

QString FilesOps::remove(const QString &path)
{
	const QByteArray p = path.toUtf8();
	const bool ok = removeTree(p);
	// Music that was in the library leaves it with the files, at once. Asked
	// even after a failure: what did go, went.
	const char *const gone[] = { p.constData() };
	library_forget_deleted(gone, 1);
	// If it was one of the player's databases, the open copy lets go of it.
	storage_card_files_recheck();
	emit Library::instance()->changed();
	return ok ? QString() : QStringLiteral("files_could_not_delete_it");
}

// lstat, not stat: a symlink counts as the few bytes of its own name.
static unsigned long long treeBytes(const QByteArray &target)
{
	struct stat st;
	if (lstat(target.constData(), &st) != 0)
		return 0;
	if (!S_ISDIR(st.st_mode))
		return (unsigned long long)st.st_size;
	DIR *dir = opendir(target.constData());
	if (!dir)
		return 0;
	unsigned long long total = 0;
	while (struct dirent *de = readdir(dir))
		if (strcmp(de->d_name, ".") && strcmp(de->d_name, ".."))
			total += treeBytes(target + '/' + de->d_name);
	closedir(dir);
	return total;
}

static bool copyFile(const QByteArray &from, const QByteArray &to, std::atomic<unsigned long long> *done)
{
	FILE *in = fopen(from.constData(), "rb");
	if (!in)
		return false;
	FILE *out = fopen(to.constData(), "wb");
	if (!out) {
		fclose(in);
		return false;
	}
	std::vector<char> buffer(COPY_CHUNK);
	bool ok = true;
	size_t got;
	while ((got = fread(buffer.data(), 1, buffer.size(), in)) > 0) {
		if (fwrite(buffer.data(), 1, got, out) != got) {
			ok = false;
			break;
		}
		*done += got;
	}
	if (ferror(in))
		ok = false;
	fclose(in);
	if (fclose(out) != 0)
		ok = false;
	// A half-written copy is worse than none: it looks like a file and plays
	// like a corrupt one.
	if (!ok)
		unlink(to.constData());
	return ok;
}

static bool copyTree(const QByteArray &from, const QByteArray &to, std::atomic<unsigned long long> *done)
{
	struct stat st;
	if (lstat(from.constData(), &st) != 0)
		return false;
	if (!S_ISDIR(st.st_mode))
		return copyFile(from, to, done);
	if (mkdir(to.constData(), 0777) != 0)
		return false;
	DIR *dir = opendir(from.constData());
	if (!dir)
		return false;
	bool ok = true;
	while (struct dirent *de = readdir(dir)) {
		if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
			continue;
		if (!copyTree(from + '/' + de->d_name, to + '/' + de->d_name, done))
			ok = false;
	}
	closedir(dir);
	return ok;
}

QString FilesOps::transfer(const QString &path, const QString &folder, bool move)
{
	if (m_working)
		return QStringLiteral("files_could_not_copy_it");
	const QString name = path.section(QLatin1Char('/'), -1);
	const QString target = folder + QLatin1Char('/') + name;
	if (path.section(QLatin1Char('/'), 0, -2) == folder)
		return QStringLiteral("files_it_is_already_there");
	// A folder cannot go into itself or one of its own children: a move
	// would make it unreachable, a copy would not end.
	if (folder == path || folder.startsWith(path + QLatin1Char('/')))
		return QStringLiteral("files_move_into_itself");
	if (exists(target.toUtf8()))
		return QStringLiteral("files_name_taken");

	m_working = true;
	m_done = 0;
	m_total = 0;
	emit workingChanged();
	emit progressChanged();
	const QByteArray from = path.toUtf8(), to = target.toUtf8();
	QThread *t = QThread::create([this, from, to, move] {
		bool ok;
		if (move) {
			// Within one card a move is a rename. Across a boundary it becomes
			// a copy and then a delete, so a failure halfway leaves the
			// original where it was.
			ok = ::rename(from.constData(), to.constData()) == 0;
			if (!ok) {
				m_total = treeBytes(from);
				ok = copyTree(from, to, &m_done) && removeTree(from);
			}
		} else {
			m_total = treeBytes(from);
			ok = copyTree(from, to, &m_done);
		}
		QMetaObject::invokeMethod(
			this,
			[this, ok, move] {
				m_working = false;
				emit workingChanged();
				storage_card_files_recheck(); // a database may have been moved away
				Library::instance()->toast(ok ? (move ? QStringLiteral("files_moved") : QStringLiteral("files_copied"))
							      : (move ? QStringLiteral("files_could_not_move_it")
								      : QStringLiteral("files_could_not_copy_it")));
				emit Library::instance()->changed();
				emit finished(move, ok);
			},
			Qt::QueuedConnection);
	});
	connect(t, &QThread::finished, t, &QObject::deleteLater);
	t->start(QThread::LowPriority);
	return QString();
}

// --- Text ---------------------------------------------------------------------

// Windows-1252 from 0x80 to 0x9F; 0 where the code page leaves a hole. From
// 0xA0 up it is Latin-1, the same numbers as Unicode.
static const char16_t CP1252_HIGH[32] = {
	0x20AC, 0,	0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
	0x2039, 0x0152, 0,	0x017D, 0,	0,	0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
	0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0,	0x017E, 0x0178,
};

// The length of the valid UTF-8 sequence at `p`, 0 when there is none; one
// cut by the end of the buffer counts: the file was read up to a limit.
static size_t utf8Len(const unsigned char *p, size_t left)
{
	const size_t need = p[0] < 0x80 ? 1 : (p[0] & 0xE0) == 0xC0 ? 2 : (p[0] & 0xF0) == 0xE0 ? 3 : (p[0] & 0xF8) == 0xF0 ? 4 : 0;
	if (need == 0 || (need == 2 && p[0] < 0xC2))
		return 0;
	for (size_t i = 1; i < need; i++) {
		if (i >= left)
			return left;
		if ((p[i] & 0xC0) != 0x80)
			return 0;
	}
	return need;
}

QVariantMap FilesOps::readText(const QString &path) const
{
	QVariantMap m;
	FILE *f = fopen(path.toUtf8().constData(), "rb");
	if (!f) {
		m[QStringLiteral("failed")] = true;
		return m;
	}
	std::vector<unsigned char> raw(TEXT_MAX_BYTES);
	const size_t len = fread(raw.data(), 1, raw.size(), f);
	const bool more = fgetc(f) != EOF;
	const bool failed = ferror(f) != 0;
	fclose(f);
	if (failed) {
		m[QStringLiteral("failed")] = true;
		return m;
	}
	raw.resize(len);

	QString text;
	const bool le = len >= 2 && raw[0] == 0xFF && raw[1] == 0xFE;
	const bool be = len >= 2 && raw[0] == 0xFE && raw[1] == 0xFF;
	if (le || be) {
		std::vector<char16_t> units;
		for (size_t i = 2; i + 1 < len; i += 2)
			units.push_back(le ? (char16_t)(raw[i] | (raw[i + 1] << 8)) : (char16_t)((raw[i] << 8) | raw[i + 1]));
		text = QString::fromUtf16(units.data(), (qsizetype)units.size());
	} else {
		bool utf8 = true;
		for (size_t i = 0; i < len && utf8;) {
			const size_t n = utf8Len(raw.data() + i, len - i);
			utf8 = n > 0;
			i += n;
		}
		size_t start = len >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF ? 3 : 0;
		if (utf8) {
			text = QString::fromUtf8(reinterpret_cast<const char *>(raw.data() + start), (qsizetype)(len - start));
		} else {
			text.reserve((qsizetype)len);
			for (size_t i = 0; i < len; i++) {
				const unsigned char c = raw[i];
				if (c >= 0x80 && c < 0xA0) {
					if (CP1252_HIGH[c - 0x80])
						text += QChar(CP1252_HIGH[c - 0x80]);
				} else {
					text += QChar(c);
				}
			}
		}
	}
	// Line endings made "\n", tabs four spaces, other control characters out.
	text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
	text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
	text.replace(QLatin1Char('\t'), QStringLiteral("    "));
	QString clean;
	clean.reserve(text.size());
	for (QChar c : std::as_const(text))
		if (c == QLatin1Char('\n') || (c.unicode() >= 0x20 && c.unicode() != 0x7F && c.unicode() != 0xFEFF))
			clean += c;
	m[QStringLiteral("text")] = clean;
	m[QStringLiteral("truncated")] = more;
	return m;
}
