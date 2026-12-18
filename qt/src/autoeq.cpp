#include "autoeq.h"

#include "app.h"
#include "peqcontrol.h"
#include "registry.h"
#include "sound.h"
#include "translator.h"

#include <QQmlEngine>

#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <pthread.h>
#include <strings.h>
#include <sys/stat.h>

extern "C" {
#include "src/system/audio/eq.h"
#include "src/system/core/lang.h"
#include "src/system/core/utils.h"
#include "src/system/net/http.h"
#include "src/system/net/wifi.h"
}

// The work as the LVGL page did it (peqautoeq.c): the index parsed by hand,
// the profile staged through the PEQ parser before it replaces anything.

namespace {

const int RESULT_MAX = 20;
const size_t INDEX_MAX = 4u * 1024u * 1024u;
const size_t PROFILE_MAX = 128u * 1024u;

const char *const INDEX_URL = "https://raw.githubusercontent.com/jaakkopasanen/AutoEq/refs/heads/master/results/INDEX.md";
const char *const RESULTS_URL = "https://raw.githubusercontent.com/jaakkopasanen/AutoEq/refs/heads/master/results/";

struct Profile {
	char name[128];
	char path[512];
	char source[128];
	char display[300];
	bool duplicate_name;
};

enum JobAction { JOB_SEARCH, JOB_UPDATE_DATABASE, JOB_DOWNLOAD_PROFILE };

char local_dir[512];
char autoeq_dir[512];
char profiles_dir[512];
char index_file[512];
char card_root[512];

Profile result_items[RESULT_MAX];
int result_count;

} // namespace

struct AutoEqJob {
	JobAction action;
	char query[128];
	char error[192];
	Profile selected;
	Profile results[RESULT_MAX];
	int result_count;
	char preset[101];
	char cache[768];
	char *profile_text;
	size_t profile_size;
};

namespace {

bool path_join(char *out, size_t size, const char *parent, const char *name)
{
	int n = snprintf(out, size, "%s/%s", parent, name);
	return n > 0 && (size_t)n < size;
}

bool make_dir(const char *path)
{
	struct stat st;
	if (mkdir(path, 0777) == 0)
		return true;
	return errno == EEXIST && stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

bool set_paths()
{
	if (!card_root[0])
		return false;
	return path_join(local_dir, sizeof(local_dir), card_root, ".local") &&
	       path_join(autoeq_dir, sizeof(autoeq_dir), local_dir, "autoeq") &&
	       path_join(profiles_dir, sizeof(profiles_dir), autoeq_dir, "profiles") &&
	       path_join(index_file, sizeof(index_file), autoeq_dir, "INDEX.md");
}

bool ensure_dirs() { return set_paths() && make_dir(local_dir) && make_dir(autoeq_dir) && make_dir(profiles_dir); }

bool write_file(const char *path, const char *data, size_t size)
{
	char temp[800];
	int n = snprintf(temp, sizeof(temp), "%s.tmp", path);
	if (n < 0 || (size_t)n >= sizeof(temp))
		return false;
	FILE *file = fopen(temp, "wb");
	if (!file)
		return false;
	bool ok = fwrite(data, 1, size, file) == size;
	if (fclose(file) != 0)
		ok = false;
	if (!ok || rename(temp, path) != 0) {
		remove(temp);
		return false;
	}
	return true;
}

char *read_file(const char *path, size_t max_size, size_t *size_out)
{
	FILE *file = fopen(path, "rb");
	if (!file)
		return nullptr;
	if (fseek(file, 0, SEEK_END) != 0) {
		fclose(file);
		return nullptr;
	}
	long size = ftell(file);
	if (size < 0 || (size_t)size > max_size || fseek(file, 0, SEEK_SET) != 0) {
		fclose(file);
		return nullptr;
	}
	char *data = (char *)malloc((size_t)size + 1);
	if (!data) {
		fclose(file);
		return nullptr;
	}
	size_t got = fread(data, 1, (size_t)size, file);
	fclose(file);
	if (got != (size_t)size) {
		free(data);
		return nullptr;
	}
	data[got] = '\0';
	if (size_out)
		*size_out = got;
	return data;
}

uint32_t hash_text(const char *text)
{
	uint32_t hash = 2166136261u;
	for (const unsigned char *p = (const unsigned char *)text; *p; p++)
		hash = (hash ^ *p) * 16777619u;
	return hash;
}

bool has_text(const char *text, const char *query)
{
	if (!query[0])
		return true;
	for (const char *p = text; *p; p++) {
		const char *a = p;
		const char *b = query;
		while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b)) {
			a++;
			b++;
		}
		if (!*b)
			return true;
	}
	return false;
}

void copy_trimmed(char *out, size_t size, const char *text, size_t length)
{
	while (length && isspace((unsigned char)text[length - 1]))
		length--;
	if (length >= size)
		length = size - 1;
	memcpy(out, text, length);
	out[length] = '\0';
}

void profile_source(Profile *item, const char *meta, const char *path)
{
	while (*meta == ' ' || *meta == '\t')
		meta++;
	if (strncmp(meta, "by ", 3) == 0)
		meta += 3;
	if (*meta == '[') {
		const char *end = strchr(meta + 1, ']');
		if (end)
			copy_trimmed(item->source, sizeof(item->source), meta + 1, (size_t)(end - meta - 1));
	} else {
		copy_trimmed(item->source, sizeof(item->source), meta, strlen(meta));
	}

	if (!item->source[0]) {
		const char *last = strrchr(path, '/');
		if (last && last > path) {
			const char *parent_end = last;
			const char *parent_start = parent_end;
			while (parent_start > path && parent_start[-1] != '/')
				parent_start--;
			copy_trimmed(item->source, sizeof(item->source), parent_start, (size_t)(parent_end - parent_start));
		}
	}
	if (!item->source[0])
		snprintf(item->source, sizeof(item->source), "%s", "AutoEq");
}

void finish_result_names(AutoEqJob *job)
{
	for (int i = 0; i < job->result_count; i++) {
		int matches = 0;
		for (int j = 0; j < job->result_count; j++) {
			if (strcasecmp(job->results[i].name, job->results[j].name) == 0)
				matches++;
		}
		Profile &r = job->results[i];
		r.duplicate_name = r.duplicate_name || matches > 1;
		if (r.duplicate_name)
			snprintf(r.display, sizeof(r.display), "%.127s [%.127s]", r.name, r.source);
		else
			snprintf(r.display, sizeof(r.display), "%s", r.name);
	}
}

// INDEX.md is Markdown; parentheses are balanced so that profile paths with
// them stay whole while the link target is parsed.
void parse_index(const char *text, const char *query, AutoEqJob *job)
{
	for (const char *line = text; *line;) {
		const char *end = strchr(line, '\n');
		size_t length = end ? (size_t)(end - line) : strlen(line);
		if (length < 2048) {
			char row[2048];
			memcpy(row, line, length);
			row[length] = '\0';
			while (length && isspace((unsigned char)row[length - 1]))
				row[--length] = '\0';

			char *start = strstr(row, "- [");
			char *name_end = start ? strstr(start + 3, "](") : nullptr;
			char *path_end = nullptr;
			if (name_end) {
				int depth = 1;
				for (char *p = name_end + 2; *p; p++) {
					if (*p == '(') {
						depth++;
					} else if (*p == ')' && --depth == 0) {
						path_end = p;
						break;
					}
				}
			}

			if (start && name_end && path_end && has_text(start + 3, query)) {
				size_t name_len = (size_t)(name_end - start - 3);
				size_t path_len = (size_t)(path_end - name_end - 2);
				if (name_len && name_len < sizeof(job->results[0].name) && path_len &&
				    path_len < sizeof(job->results[0].path)) {
					Profile item = {};
					memcpy(item.name, start + 3, name_len);
					memcpy(item.path, name_end + 2, path_len);
					profile_source(&item, path_end + 1, item.path);

					bool duplicate = false;
					for (int i = 0; i < job->result_count; i++) {
						if (!strcasecmp(job->results[i].name, item.name) &&
						    !strcmp(job->results[i].path, item.path)) {
							duplicate = true;
							break;
						}
						if (!strcasecmp(job->results[i].name, item.name)) {
							job->results[i].duplicate_name = true;
							item.duplicate_name = true;
						}
					}
					if (!duplicate && job->result_count < RESULT_MAX)
						job->results[job->result_count++] = item;
				}
			}
		}
		if (!end)
			break;
		line = end + 1;
	}
	finish_result_names(job);
}

bool encode_path(const char *input, char *output, size_t capacity)
{
	static const char hex[] = "0123456789ABCDEF";
	size_t used = 0;
	for (const unsigned char *p = (const unsigned char *)input; *p; p++) {
		unsigned char c = *p;
		if (c == '/' || isalnum(c) || strchr("-_.~", c)) {
			if (used + 1 >= capacity)
				return false;
			output[used++] = (char)c;
		} else if (c == '%' && isxdigit(p[1]) && isxdigit(p[2])) {
			if (used + 3 >= capacity)
				return false;
			output[used++] = '%';
			output[used++] = (char)p[1];
			output[used++] = (char)p[2];
			p += 2;
		} else {
			if (used + 3 >= capacity || c == '?' || c == '#' || c == '\\')
				return false;
			output[used++] = '%';
			output[used++] = hex[c >> 4];
			output[used++] = hex[c & 15];
		}
	}
	output[used] = '\0';
	return true;
}

bool make_profile_url(const Profile *item, char *url, size_t capacity)
{
	const char *path = item->path;
	if (!strncmp(path, "./", 2))
		path += 2;
	char encoded_path[1600];
	char file[768];
	char name[180];
	if (!encode_path(path, encoded_path, sizeof(encoded_path)))
		return false;
	snprintf(name, sizeof(name), "%.127s ParametricEQ.txt", item->name);
	http_url_encode(name, file, sizeof(file));
	int n = snprintf(url, capacity, "%s%s/%s", RESULTS_URL, encoded_path, file);
	return n > 0 && (size_t)n < capacity;
}

size_t copy_name_part(char *out, size_t capacity, const char *source, size_t limit)
{
	size_t used = 0;
	while (*source && used < limit && used + 1 < capacity) {
		unsigned char c = (unsigned char)*source;
		size_t width = 1;
		if ((c & 0xe0) == 0xc0)
			width = 2;
		else if ((c & 0xf0) == 0xe0)
			width = 3;
		else if ((c & 0xf8) == 0xf0)
			width = 4;
		if (used + width > limit || used + width >= capacity)
			break;
		if (width == 1 && strchr("/\\:*?\"<>|", c)) {
			out[used++] = '-';
			source++;
			continue;
		}
		memcpy(out + used, source, width);
		used += width;
		source += width;
	}
	out[used] = '\0';
	return used;
}

void preset_name(const Profile *item, char *out, size_t size)
{
	if (!item->duplicate_name) {
		char model[101];
		copy_name_part(model, sizeof(model), item->name, 100);
		snprintf(out, size, "%s", model);
		return;
	}
	char model[67];
	char source[25];
	copy_name_part(model, sizeof(model), item->name, 66);
	copy_name_part(source, sizeof(source), item->source, 24);
	if (!source[0])
		snprintf(source, sizeof(source), "%s", "AutoEq");
	snprintf(out, size, "%s [%s]", model, source);
}

void cache_path(const Profile *item, char *out, size_t size)
{
	// The profile's name and path hashed: same-name profiles stay apart.
	uint32_t hash = hash_text(item->name) ^ hash_text(item->path);
	snprintf(out, size, "%s/%08x.txt", profiles_dir, (unsigned)hash);
}

bool download_index(AutoEqJob *job)
{
	char temp[600];
	if (!path_join(temp, sizeof(temp), autoeq_dir, "INDEX.md.tmp")) {
		snprintf(job->error, sizeof(job->error), "%s", ::tr("peq_autoeq_error_database_save"));
		return false;
	}

	http_stream_t stream;
	if (!http_stream_open(&stream, INDEX_URL, 35)) {
		const char *error = http_last_error();
		snprintf(job->error, sizeof(job->error), "%s", error && error[0] ? error : ::tr("peq_autoeq_error_index_download"));
		return false;
	}
	if (stream.content_length > (long)INDEX_MAX) {
		http_stream_close(&stream);
		snprintf(job->error, sizeof(job->error), "%s", ::tr("peq_autoeq_error_index_download"));
		return false;
	}
	long expected_size = stream.content_length;

	FILE *file = fopen(temp, "wb");
	if (!file) {
		http_stream_close(&stream);
		snprintf(job->error, sizeof(job->error), "%s", ::tr("peq_autoeq_error_database_save"));
		return false;
	}

	char buffer[8192];
	size_t total = 0;
	bool too_large = false, read_failed = false, write_failed = false;
	for (;;) {
		int count = http_stream_read(&stream, buffer, (int)sizeof(buffer));
		if (count < 0) {
			read_failed = true;
			break;
		}
		if (count == 0)
			break;
		if (total + (size_t)count > INDEX_MAX) {
			too_large = true;
			break;
		}
		if (fwrite(buffer, 1, (size_t)count, file) != (size_t)count) {
			write_failed = true;
			break;
		}
		total += (size_t)count;
	}
	http_stream_close(&stream);
	if (fclose(file) != 0)
		write_failed = true;
	if (!write_failed && expected_size > 0 && total != (size_t)expected_size)
		read_failed = true;
	if (total == 0)
		read_failed = true;
	if (!too_large && !read_failed && !write_failed && rename(temp, index_file) == 0)
		return true;

	remove(temp);
	snprintf(job->error, sizeof(job->error), "%s",
		 ::tr(too_large || read_failed ? "peq_autoeq_error_index_download" : "peq_autoeq_error_database_save"));
	return false;
}

bool load_search_results(AutoEqJob *job)
{
	struct stat st;
	bool cached = stat(index_file, &st) == 0 && st.st_size > 0 && (size_t)st.st_size <= INDEX_MAX;
	if (!cached && !download_index(job))
		return false;

	char *index = read_file(index_file, INDEX_MAX, nullptr);
	if (!index) {
		snprintf(job->error, sizeof(job->error), "%s", ::tr("peq_autoeq_error_database_save"));
		return false;
	}
	parse_index(index, job->query, job);
	free(index);
	return true;
}

bool clear_profile_cache()
{
	DIR *dir = opendir(profiles_dir);
	if (!dir)
		return false;
	bool ok = true;
	struct dirent *entry;
	while ((entry = readdir(dir)) != nullptr) {
		if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
			continue;
		char path[768];
		int n = snprintf(path, sizeof(path), "%s/%s", profiles_dir, entry->d_name);
		if (n < 0 || (size_t)n >= sizeof(path) || remove(path) != 0)
			ok = false;
	}
	if (closedir(dir) != 0)
		ok = false;
	return ok;
}

bool download_profile(AutoEqJob *job)
{
	size_t size = 0;
	char *text = read_file(job->cache, PROFILE_MAX, &size);
	if (text) {
		job->profile_text = text;
		job->profile_size = size;
		return true;
	}

	char url[3072];
	if (!make_profile_url(&job->selected, url, sizeof(url))) {
		snprintf(job->error, sizeof(job->error), "%s", ::tr("peq_autoeq_error_profile_url"));
		return false;
	}
	if (!http_get(url, &text, &size, PROFILE_MAX, 30)) {
		const char *error = http_last_error();
		snprintf(job->error, sizeof(job->error), "%s", error && error[0] ? error : ::tr("peq_autoeq_error_profile_download"));
		free(text);
		return false;
	}
	write_file(job->cache, text, size);
	job->profile_text = text;
	job->profile_size = size;
	return true;
}

void *worker(void *user)
{
	AutoEqJob *job = static_cast<AutoEqJob *>(user);
	thread_be_background("autoeq");

	if (!ensure_dirs())
		snprintf(job->error, sizeof(job->error), "%s", ::tr("peq_autoeq_need_card"));
	else if (job->action == JOB_SEARCH)
		load_search_results(job);
	else if (job->action == JOB_UPDATE_DATABASE) {
		if (download_index(job) && !clear_profile_cache())
			snprintf(job->error, sizeof(job->error), "%s", ::tr("peq_autoeq_error_clear_profile_cache"));
	} else
		download_profile(job);

	QMetaObject::invokeMethod(AutoEq::instance(), [job] { AutoEq::instance()->finished(job); }, Qt::QueuedConnection);
	return nullptr;
}

void toastText(const QString &text) { App::instance()->showToast(text); }
void toastKey(const char *key) { toastText(QString::fromUtf8(::tr(key))); }

} // namespace

SONIX_QML_REGISTER(autoeq, [] { qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "AutoEq", AutoEq::instance()); })

AutoEq *AutoEq::instance()
{
	static AutoEq *a = new AutoEq;
	return a;
}

bool AutoEq::networkReady() const
{
#ifdef HOST_BUILD
	return true;
#else
	wifi_status_t status;
	wifi_get_status(&status);
	return status.state == WIFI_STATE_CONNECTED && status.ip[0] != '\0';
#endif
}

bool AutoEq::networkNeeded()
{
	if (networkReady())
		return false;
	toastKey("peq_autoeq_only_works_over_wi_fi");
	return true;
}

void AutoEq::clear()
{
	m_results.clear();
	m_searched = false;
	emit resultsChanged();
}

bool AutoEq::start(AutoEqJob *job, const QString &busyText)
{
	if (m_busy) {
		free(job);
		return false;
	}
	snprintf(card_root, sizeof(card_root), "%s", App::instance()->cardRoot().toUtf8().constData());
	m_busy = true;
	m_busyText = busyText;
	emit busyChanged();

	pthread_t thread;
	if (pthread_create(&thread, nullptr, worker, job) != 0) {
		free(job);
		m_busy = false;
		emit busyChanged();
		toastKey("peq_autoeq_error_start");
		return false;
	}
	pthread_detach(thread);
	return true;
}

void AutoEq::search(const QString &query)
{
	const QString q = query.trimmed();
	if (q.isEmpty()) {
		toastKey("peq_autoeq_enter_name");
		return;
	}
	auto *job = static_cast<AutoEqJob *>(calloc(1, sizeof(AutoEqJob)));
	if (!job) {
		toastKey("out_of_memory");
		return;
	}
	job->action = JOB_SEARCH;
	snprintf(job->query, sizeof(job->query), "%s", q.toUtf8().constData());
	start(job, QString::fromUtf8(::tr("peq_autoeq_downloading_database")));
}

void AutoEq::updateDatabase()
{
	if (m_busy || networkNeeded())
		return;
	auto *job = static_cast<AutoEqJob *>(calloc(1, sizeof(AutoEqJob)));
	if (!job) {
		toastKey("out_of_memory");
		return;
	}
	job->action = JOB_UPDATE_DATABASE;
	start(job, QString::fromUtf8(::tr("peq_autoeq_downloading_database")));
}

void AutoEq::pick(int index)
{
	if (m_busy || index < 0 || index >= result_count)
		return;
	auto *job = static_cast<AutoEqJob *>(calloc(1, sizeof(AutoEqJob)));
	if (!job) {
		toastKey("out_of_memory");
		return;
	}
	job->action = JOB_DOWNLOAD_PROFILE;
	job->selected = result_items[index];
	preset_name(&job->selected, job->preset, sizeof(job->preset));
	cache_path(&job->selected, job->cache, sizeof(job->cache));
	start(job, QString::fromUtf8(::tr("peq_autoeq_downloading_profile")));
}

void AutoEq::finished(AutoEqJob *job)
{
	m_busy = false;
	emit busyChanged();

	if (job->error[0]) {
		toastText(QString::fromUtf8(job->error));
	} else if (job->action == JOB_SEARCH) {
		result_count = job->result_count;
		memcpy(result_items, job->results, sizeof(result_items));
		m_results.clear();
		for (int i = 0; i < result_count; i++)
			m_results << QVariantMap{ { "display", QString::fromUtf8(result_items[i].display) } };
		m_searched = true;
		emit resultsChanged();
	} else if (job->action == JOB_UPDATE_DATABASE) {
		toastKey("peq_autoeq_database_updated");
	} else {
		saveAndApply(job);
	}
	free(job->profile_text);
	free(job);
}

void AutoEq::saveAndApply(AutoEqJob *job)
{
	char peq_dir[600];
	char stage_name[40];
	char stage_path[700];
	char preset_path[700];
	if (!card_root[0] || !path_join(peq_dir, sizeof(peq_dir), card_root, "PEQ") || !make_dir(peq_dir)) {
		toastKey("peq_autoeq_error_peq_folder");
		return;
	}

	uint32_t id = hash_text(job->preset) ^ hash_text(job->profile_text);
	snprintf(stage_name, sizeof(stage_name), "AutoEq Stage %08x", (unsigned)id);
	int n = snprintf(stage_path, sizeof(stage_path), "%s/%s.txt", peq_dir, stage_name);
	int p = snprintf(preset_path, sizeof(preset_path), "%s/%s.txt", peq_dir, job->preset);
	if (n < 0 || (size_t)n >= sizeof(stage_path) || p < 0 || (size_t)p >= sizeof(preset_path) ||
	    !write_file(stage_path, job->profile_text, job->profile_size)) {
		toastKey("peq_autoeq_error_save_profile");
		return;
	}

	// The stage file through the PEQ parser before it is renamed: a download
	// with no supported filter cannot replace a preset that exists.
	int ignored = 0;
	if (!peq_preset_load(stage_name, &ignored)) {
		remove(stage_path);
		toastKey("peq_autoeq_error_unsupported_profile");
		return;
	}
	struct stat existing;
	bool replaced = stat(preset_path, &existing) == 0;
	if ((!replaced && errno != ENOENT) || rename(stage_path, preset_path) != 0) {
		remove(stage_path);
		toastKey("peq_autoeq_error_save_preset");
		return;
	}

	Sound::instance()->setPeqEnabled(true);
	PeqControl::instance()->reload();
	if (replaced && ignored)
		toastText(QString::fromUtf8(::tr("peq_autoeq_unsupported_filters")) + QLatin1Char(' ') +
			  QString::fromUtf8(::tr("peq_autoeq_profile_applied_replaced")));
	else if (replaced)
		toastKey("peq_autoeq_profile_applied_replaced");
	else if (ignored)
		toastKey("peq_autoeq_unsupported_filters");
	else
		toastKey("peq_autoeq_profile_applied");
	emit applied();
}
