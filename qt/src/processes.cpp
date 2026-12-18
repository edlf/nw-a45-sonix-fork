#include "processes.h"

#include "registry.h"
#include "translator.h"

#include <QVariantMap>
#include <QtQml>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <unistd.h>
#include <vector>

extern "C" {
#include "src/system/core/utils.h"
}

namespace {

const int PROC_MAX = 200; // how many are collected
const int PROC_SHOWN = 60; // how many are shown (the largest)

// One line of /proc/meminfo, in kB. -1 when absent.
long meminfoKb(const char *key)
{
	FILE *f = fopen("/proc/meminfo", "re");
	if (!f)
		return -1;
	char line[160];
	const size_t klen = strlen(key);
	long val = -1;
	while (fgets(line, sizeof(line), f)) {
		if (strncmp(line, key, klen) == 0 && line[klen] == ':') {
			val = atol(line + klen + 1);
			break;
		}
	}
	fclose(f);
	return val;
}

// "12,3 MB" above a megabyte, "820 kB" below: a small process must not read
// as "0 MB".
QString formatKb(long kb)
{
	if (kb < 0)
		return QStringLiteral("-");
	if (kb >= 1024)
		return QStringLiteral("%1,%2 MB").arg(kb / 1024).arg((kb % 1024) * 10 / 1024);
	return QStringLiteral("%1 kB").arg(kb);
}

struct Proc {
	long rssKb;
	QString name;
};

} // namespace

SONIX_QML_REGISTER(processes, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Processes", Processes::instance());
})

Processes *Processes::instance()
{
	static Processes *p = new Processes;
	return p;
}

void Processes::refresh()
{
	Translator *tr = Translator::instance();
	const long total = meminfoKb("MemTotal");
	long avail = meminfoKb("MemAvailable");
	if (avail < 0) {
		// Older kernels may not have MemAvailable: free + buffers + cached.
		const long freek = meminfoKb("MemFree"), buffers = meminfoKb("Buffers"), cached = meminfoKb("Cached");
		avail = std::max(0L, freek) + std::max(0L, buffers) + std::max(0L, cached);
	}
	if (total > 0) {
		const long used = std::max(0L, total - avail);
		// The player's own heap: watching it while walking the pages is what
		// tells a growth from a level.
		size_t heap = 0;
		heap_usage(&heap, nullptr);
		m_ram = QStringLiteral("%1: %2 / %3 (%4%)\n%5: %6\n%7: %8")
				.arg(tr->t(QStringLiteral("processes_ram_used")), formatKb(used), formatKb(total))
				.arg(used * 100 / total)
				.arg(tr->t(QStringLiteral("processes_ram_free")), formatKb(avail),
				     tr->t(QStringLiteral("processes_player_heap")), formatKb((long)(heap / 1024)));
	} else {
		m_ram = QStringLiteral("/proc/meminfo?");
	}

	long pageKb = sysconf(_SC_PAGESIZE) / 1024;
	if (pageKb < 1)
		pageKb = 4;
	std::vector<Proc> rows;
	if (DIR *d = opendir("/proc")) {
		while (dirent *e = readdir(d)) {
			if ((int)rows.size() >= PROC_MAX)
				break;
			const char *p = e->d_name;
			bool numeric = p[0] != '\0';
			for (const char *c = p; *c; c++)
				numeric = numeric && *c >= '0' && *c <= '9';
			if (!numeric)
				continue;
			char path[300], name[24] = "";
			snprintf(path, sizeof(path), "/proc/%s/comm", p);
			FILE *f = fopen(path, "re");
			if (!f)
				continue; // already gone
			const bool got = fgets(name, sizeof(name), f) != nullptr;
			fclose(f);
			name[strcspn(name, "\n")] = '\0';
			if (!got || !name[0])
				continue;
			long rss = -1;
			snprintf(path, sizeof(path), "/proc/%s/statm", p);
			if ((f = fopen(path, "re"))) {
				long size = 0, pages = 0;
				if (fscanf(f, "%ld %ld", &size, &pages) == 2)
					rss = pages * pageKb;
				fclose(f);
			}
			rows.push_back({ rss, QString::fromUtf8(name) });
		}
		closedir(d);
	}
	std::sort(rows.begin(), rows.end(), [](const Proc &a, const Proc &b) { return a.rssKb > b.rssKb; });
	m_list.clear();
	for (int i = 0; i < (int)rows.size() && i < PROC_SHOWN; i++) {
		QVariantMap m;
		m[QStringLiteral("name")] = rows[i].name;
		m[QStringLiteral("memory")] = formatKb(rows[i].rssKb);
		m_list << m;
	}
	emit changed();
}
