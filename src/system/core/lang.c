#include "lang.h"

#include "src/system/core/config.h"
#include "src/system/core/ui.h"

#include <dirent.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

// A language is a table: one arena holding all the text, one array of entries
// pointing into it, and a hash index over the keys. Two of these exist for a
// moment during a switch, which is why it is a struct rather than a set of
// globals -- what is on screen is in the language being left and can only be
// read with its table, while the new text has to come from the other.
#define ARENA_STEP (32 * 1024)
#define MAX_ENTRIES 2048
#define BUCKETS 1024

typedef struct {
	uint32_t key_at; // offsets into the arena, not pointers: it moves as it grows
	uint32_t value_at;
	int next;		// index of the next entry in this bucket, -1 at the end
	int value_next; // the same chain for the by-value index below
} entry_t;

typedef struct {
	char *arena;
	size_t used, size;
	entry_t entries[MAX_ENTRIES];
	int count;
	int buckets[BUCKETS];
	// The same index the other way round, keyed on the translation rather than
	// on the tag. The re-labelling below asks nine hundred-odd questions of it
	// for every label on every page at once, and walking the whole table for
	// each of them is the language change taking seconds rather than a moment.
	int value_buckets[BUCKETS];
} table_t;

static table_t live;
static char current[LANG_NAME_MAX_BYTES] = LANG_FIRST_BOOT;
static char dir_path[256] = LANG_DIR;

// ---------------------------------------------------------------------------
// the table
// ---------------------------------------------------------------------------

static unsigned hash_of(const char *s) {
	unsigned h = 2166136261u; // FNV-1a
	while (*s) {
		h ^= (unsigned char)*s++;
		h *= 16777619u;
	}
	return h;
}

static void table_reset(table_t *t) {
	free(t->arena);
	t->arena = NULL;
	t->used = t->size = 0;
	t->count = 0;
	for (int i = 0; i < BUCKETS; i++) {
		t->buckets[i] = -1;
		t->value_buckets[i] = -1;
	}
}

static const char *at(const table_t *t, uint32_t off) { return t->arena + off; }
static const char *entry_key(const table_t *t, int i) { return at(t, t->entries[i].key_at); }
static const char *entry_value(const table_t *t, int i) { return at(t, t->entries[i].value_at); }

// Offsets rather than pointers: realloc moves the arena, and an entry holding
// a pointer into the old block would be left dangling with nothing to say so.
static bool arena_put(table_t *t, const char *s, uint32_t *out) {
	size_t len = strlen(s);
	if (t->used + len + 1 > t->size) {
		size_t want = t->size;
		while (want < t->used + len + 1) {
			want += ARENA_STEP;
		}
		char *grown = realloc(t->arena, want);
		if (!grown) {
			return false;
		}
		t->arena = grown;
		t->size = want;
	}
	*out = (uint32_t)t->used;
	memcpy(t->arena + t->used, s, len + 1);
	t->used += len + 1;
	return true;
}

static void table_add(table_t *t, const char *key, const char *value) {
	// An empty translation means "not done yet", not "show nothing".
	if (t->count >= MAX_ENTRIES) {
		fprintf(stderr, "lang: Number of translation entries above limit (%d), skipping...\n", MAX_ENTRIES);
		return;
	}

	if (!key[0] || !value[0]) {
		fprintf(stderr, "lang: failed to add translation entry because either key or value was empty\n");
		fprintf(stderr, "lang: skipping (\"%s\": \"%s\"), empty %s\n", key, value, key[0] ? "value" : "key");
		return;
	}

	uint32_t k, v;
	if (!arena_put(t, key, &k) || !arena_put(t, value, &v)) {
		fprintf(stderr, "lang: failed to add translation entry (\"%s\": \"%s\")\n", key, value);
		return;
	}

	unsigned b = hash_of(at(t, k)) % BUCKETS;
	unsigned vb = hash_of(at(t, v)) % BUCKETS;
	t->entries[t->count].key_at = k;
	t->entries[t->count].value_at = v;
	t->entries[t->count].next = t->buckets[b];
	t->entries[t->count].value_next = t->value_buckets[vb];
	t->buckets[b] = t->count;
	t->value_buckets[vb] = t->count;
	t->count++;
}

static const char *table_find(const table_t *t, const char *key) {
	if (t->count == 0) {
		return NULL;
	}
	for (int i = t->buckets[hash_of(key) % BUCKETS]; i >= 0; i = t->entries[i].next) {
		if (strcmp(entry_key(t, i), key) == 0) {
			return entry_value(t, i);
		}
	}
	return NULL;
}

// ---------------------------------------------------------------------------
// files
// ---------------------------------------------------------------------------

static char *trim(char *s) {
	while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') {
		s++;
	}
	char *end = s + strlen(s);
	while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) {
		end--;
	}
	*end = '\0';
	return s;
}

// The escapes a one-line INI needs: a translation may want a line break, and
// it has to be able to write a backslash.
static void unescape(char *s) {
	char *w = s;
	for (const char *r = s; *r; r++) {
		if (*r != '\\' || !r[1]) {
			*w++ = *r;
			continue;
		}
		r++;
		switch (*r) {
		case 'n':
			*w++ = '\n';
			break;
		case 't':
			*w++ = '\t';
			break;
		default:
			*w++ = *r; // including a doubled backslash
			break;
		}
	}
	*w = '\0';
}

static bool load_file(table_t *t, const char *path) {
	FILE *f = fopen(path, "r");
	if (!f) {
		return false;
	}
	table_reset(t);

	char line[1024]; // twice the longest sentence in the interface
	while (fgets(line, sizeof(line), f)) {
		char *s = trim(line);
		if (!s[0] || s[0] == '#' || s[0] == ';' || s[0] == '[') {
			continue;
		}
		// The FIRST '=' only: a translation is allowed to contain one, and no
		// key does -- every key here is a C string literal from the source.
		char *eq = strchr(s, '=');
		if (!eq) {
			continue;
		}
		*eq = '\0';
		char *key = trim(s);
		char *value = trim(eq + 1);
		unescape(key);
		unescape(value);
		table_add(t, key, value);
	}

	fclose(f);
	return true;
}

static void path_for(char *out, size_t out_size, const char *name) {
	snprintf(out, out_size, "%s/%s.ini", dir_path, name);
}

// ---------------------------------------------------------------------------
// public
// ---------------------------------------------------------------------------

void lang_init(const char *dir) {
	if (dir && dir[0]) {
		snprintf(dir_path, sizeof(dir_path), "%s", dir);
	}
	table_reset(&live);

	// With no line in the config nobody has chosen yet: this is the first boot,
	// and it starts in English -- not because English is better, but because it
	// is the one language whoever meets the welcome screen has some chance of
	// reading whatever theirs is, and the first thing that screen asks is which
	// language to continue in.
	const char *chosen = config_get("ui", "language", NULL);
	snprintf(current, sizeof(current), "%s", chosen ? chosen : LANG_FIRST_BOOT);

	char path[512];
	path_for(path, sizeof(path), current);
	if (load_file(&live, path)) {
		printf("lang: %s, %d texts from %s\n", current, live.count, path);
	} else {
		// Without the language file, the interface shows bare tags --
		// deliberately ugly, because that is the unmistakable sign the .ini
		// files were not installed
		fprintf(stderr, "lang: no %s.ini in %s: THE TAGS WILL SHOW. Install the language files.\n", current,
				dir_path);
		if (strcmp(current, LANG_FIRST_BOOT) != 0) {
			path_for(path, sizeof(path), LANG_FIRST_BOOT);
			if (load_file(&live, path)) {
				snprintf(current, sizeof(current), LANG_FIRST_BOOT);
				printf("lang: falling back to %s, %d texts\n", LANG_FIRST_BOOT, live.count);
			}
		}
	}
}

const char *tr(const char *text) {
	if (!text) {
		return "";
	}
	const char *found = table_find(&live, text);
	return found ? found : text;
}

const char *lang_current(void) { return current; }

static bool read_declared_name(const char *name, char *out, size_t size);

int lang_list(const char **names) {
	// Whatever .ini files are in the folder, and nothing else. Dropping a new
	// one in is all it takes to add a language: the list is the directory.
	// Nothing is offered that has no file behind it -- the keys in the source
	// are tags, so a language with no file would show those tags rather than
	// any readable text.
	static char found[MAX_LANGUAGES][LANG_NAME_MAX_BYTES];
	int count = 0;

	DIR *d = opendir(dir_path);
	if (!d) {
		return count;
	}
	struct dirent *e;
	while ((e = readdir(d)) != NULL) {
		const char *dot = strrchr(e->d_name, '.');
		if (!dot || strcmp(dot, ".ini") != 0) {
			continue;
		}
		size_t len = (size_t)(dot - e->d_name);
		if (len == 0 || len >= sizeof(found[0])) {
			continue;
		}
		char name[LANG_NAME_MAX_BYTES];
		memcpy(name, e->d_name, len);
		name[len] = '\0';

		// Two files can name the same language -- the shipped set carries both
		// `Francais.ini` and its `#U00e7` spelling -- and the list must not show
		// it twice. They are compared by what they declare, not by file name.
		char label[LANG_NAME_MAX_BYTES];
		if (!read_declared_name(name, label, sizeof(label))) {
			snprintf(label, sizeof(label), "%s", name);
		}

		// TODO: This code below is O(n^2) with file reads, which isn't terrible, but at high numbers of languages it could be improved
		// TODO: just switch this code to store all others' names in an array, so we can loop on that rather than reading files
		bool already = false;
		for (int i = 0; i < count; i++) {
			char other[LANG_NAME_MAX_BYTES];
			if (!read_declared_name(names[i], other, sizeof(other))) {
				snprintf(other, sizeof(other), "%s", names[i]);
			}
			if (strcmp(other, label) == 0) {
				already = true;
				break;
			}
		}
		if (already) {
			continue;
		}

		// log warning and break if there were too many languages
		if (!(count < MAX_LANGUAGES)) {
			fprintf(stderr, "lang: found more than the limit (%d) of language files, skipping the rest...\n", MAX_LANGUAGES);
			break;
		}

		snprintf(found[count], sizeof(found[0]), "%s", name);
		names[count] = found[count];
		count++;
	}
	closedir(d);
	return count;
}

static int hex_digit(char c) {
	if (c >= '0' && c <= '9') {
		return c - '0';
	}
	if (c >= 'a' && c <= 'f') {
		return c - 'a' + 10;
	}
	if (c >= 'A' && c <= 'F') {
		return c - 'A' + 10;
	}
	return -1;
}

// The name a file gives for itself, from its header line:
//
//     [Language: English]
//
// Read straight off the file rather than derived from its name, so the list
// shows what the translator wrote. Returns false when the file has no such
// line, and the caller falls back to the file name.
static bool read_declared_name(const char *name, char *out, size_t size) {
	char path[512];
	if ((size_t)snprintf(path, sizeof(path), "%s/%s.ini", dir_path, name) >= sizeof(path)) {
		return false;
	}
	FILE *f = fopen(path, "r");
	if (!f) {
		return false;
	}

	bool got = false;
	char line[256];
	while (!got && fgets(line, sizeof(line), f)) {
		char *s = trim(line);
		if (s[0] != '[') {
			continue;
		}
		char *close = strchr(s, ']');
		if (!close) {
			continue;
		}
		*close = '\0';
		if (strncasecmp(s + 1, "language", 8) != 0) {
			continue; // some other section
		}
		char *colon = strchr(s + 1, ':');
		if (!colon) {
			continue;
		}
		char *value = trim(colon + 1);
		if (value[0]) {
			snprintf(out, size, "%s", value);
			got = true;
		}
	}

	fclose(f);
	return got;
}

void lang_display_name(const char *name, char *out, size_t size) {
	if (!out || size == 0) {
		return;
	}
	if (!name) {
		out[0] = '\0';
		return;
	}

	if (read_declared_name(name, out, size)) {
		return;
	}

	// No header: fall back to the file name, decoding the Windows-style
	// `#Uxxxx` escapes some of the shipped files use. See lang.h -- basic
	// multilingual plane only, since `#Uxxxx` is four hex digits and no
	// existing language name needs more.

	size_t w = 0;
	for (const char *p = name; *p && w + 1 < size;) {
		int d0, d1, d2, d3;
		if (p[0] == '#' && (p[1] == 'U' || p[1] == 'u') && (d0 = hex_digit(p[2])) >= 0 &&
			(d1 = hex_digit(p[3])) >= 0 && (d2 = hex_digit(p[4])) >= 0 && (d3 = hex_digit(p[5])) >= 0) {
			unsigned cp = (unsigned)((d0 << 12) | (d1 << 8) | (d2 << 4) | d3);

			// Code point to UTF-8, and only if the whole sequence fits: half a
			// sequence would be worse than leaving it undecoded.
			char enc[4];
			size_t n = 0;
			if (cp < 0x80) {
				enc[n++] = (char)cp;
			} else if (cp < 0x800) {
				enc[n++] = (char)(0xC0 | (cp >> 6));
				enc[n++] = (char)(0x80 | (cp & 0x3F));
			} else {
				enc[n++] = (char)(0xE0 | (cp >> 12));
				enc[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
				enc[n++] = (char)(0x80 | (cp & 0x3F));
			}
			if (w + n + 1 > size) {
				break;
			}
			for (size_t i = 0; i < n; i++) {
				out[w++] = enc[i];
			}
			p += 6;
			continue;
		}
		out[w++] = *p++;
	}
	out[w] = '\0';
}

bool lang_set(const char *name) {
	if (!name || !name[0] || strcmp(name, current) == 0) {
		return true;
	}

	// Static rather than on the stack: the table carries two indexes now and is
	// forty kilobytes, which is more than a page's worth of stack to take for
	// the length of one call.
	static table_t next;
	memset(&next, 0, sizeof(next));
	table_reset(&next);

	char path[512];
	path_for(path, sizeof(path), name);
	if (!load_file(&next, path)) {
		// With tags in the source there is no free language: The default is also a
		// .ini file, so final fallback is to just display the raw keys.
		table_reset(&next);
		free(next.arena);
		fprintf(stderr, "lang: %s not readable\n", path);
		return false;
	}

	free(live.arena);
	live = next;

	snprintf(current, sizeof(current), "%s", name);
	config_set("ui", "language", current);
	config_save();
	printf("lang: switched to %s (%d texts)\n", current, live.count);
	// The interface reads every text again through tr().
	ui_language_changed();
	return true;
}
