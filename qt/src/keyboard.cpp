#include "keyboard.h"

#include "registry.h"

#include <QDateTime>
#include <QVariantMap>
#include <QtQml>

#include <cstring>

extern "C" {
#include "src/system/core/config.h"
#include "src/system/input/kblayout.h"
}

namespace {

// What the Japanese layout's letter rows type: romaji turned into hiragana or
// into katakana, or the Latin letters as they are. A keyboard opens in
// hiragana; a password is always typed as Latin.
enum { JP_HIRAGANA = 0, JP_KATAKANA, JP_LATIN, JP_MODE_COUNT };

// The symbol pages: the same whatever the alphabet, as on a phone. Three rows,
// so they drop into the rows the letters use.
const char *const SYM_ROWS[KB_LAYOUT_ROWS] = { "1234567890", "-_'!?()&@", ".,:;\"+%" };
// Behind shift: the ASCII punctuation the first has no room for.
const char *const SYM2_ROWS[KB_LAYOUT_ROWS] = { "[]{}#$*=^~", "/\\|<>`_-+", ".,?!'\"%" };

// T9 number mode: the digit first, then the first symbol page shared out at
// the tail of each cycle; with shift, the second symbol page.
const char *const T9_NUM[KB_LAYOUT_T9_KEYS] = { "1.,:;", "2-_", "3'\"", "4!?", "5()", "6&@", "7+", "8%", "90" };
const char *const T9_NUM2[KB_LAYOUT_T9_KEYS] = { "1[]", "2{}", "3#$", "4*=", "5^~", "6/\\", "7|", "8<>", "90`" };

// A pause this long commits the character a T9 key is cycling.
const int T9_COMMIT_MS = 800;
// A second shift tap within this window turns caps lock on.
const qint64 CAPS_DOUBLE_TAP_MS = 350;
// A finger that travels this far across a kana key has flicked it.
const int FLICK_THRESHOLD = 22;
// How many characters back a reading for the kanji may start.
const unsigned CAND_READING_CHARS = 8;


} // namespace

SONIX_QML_REGISTER(keyboard, [] {
	qmlRegisterType<KeyboardEngine>("Sonix.Backend", 1, 0, "KeyboardEngine");
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "KeyboardLayouts", KeyboardLayouts::instance());
})

KeyboardEngine::KeyboardEngine(QObject *parent) : QObject(parent)
{
	m_t9Timer.setSingleShot(true);
	m_t9Timer.setInterval(T9_COMMIT_MS);
	connect(&m_t9Timer, &QTimer::timeout, this, &KeyboardEngine::t9Commit);
	kana_reset(&m_kana);
	reset();
}

// ---------------------------------------------------------------------------
// The field
// ---------------------------------------------------------------------------

void KeyboardEngine::setText(const QString &text)
{
	if (text == m_text)
		return;
	m_text = text;
	m_cursor = std::clamp(m_cursor, 0, (int)m_text.size());
	emit textChanged();
	candRefresh();
	emit changed();
}

void KeyboardEngine::setCursor(int cursor)
{
	cursor = std::clamp(cursor, 0, (int)m_text.size());
	if (cursor == m_cursor)
		return;
	m_cursor = cursor;
	emit textChanged();
	candRefresh();
	emit changed();
}

void KeyboardEngine::setPassword(bool on)
{
	if (on == m_password)
		return;
	m_password = on;
	refresh();
}

void KeyboardEngine::setMaxLength(int n)
{
	m_maxLength = n;
	emit changed();
}

// At the caret, as far as the maximum length allows; a letter cut short is
// noted, for the romaji that was being written.
void KeyboardEngine::insert(const QString &s)
{
	QString add = s;
	if (m_maxLength > 0 && m_text.size() + add.size() > m_maxLength) {
		int room = std::max(0, m_maxLength - (int)m_text.size());
		if (room > 0 && add.at(room - 1).isHighSurrogate())
			room--;
		add.truncate(room);
		m_kanaOverflow = true;
	}
	if (add.isEmpty())
		return;
	m_text.insert(m_cursor, add);
	m_cursor += (int)add.size();
	emit textChanged();
}

// `chars` characters (not UTF-16 units) before the caret.
void KeyboardEngine::erase(int chars)
{
	bool any = false;
	for (int i = 0; i < chars && m_cursor > 0; i++) {
		int n = 1;
		if (m_cursor >= 2 && m_text.at(m_cursor - 1).isLowSurrogate() && m_text.at(m_cursor - 2).isHighSurrogate())
			n = 2;
		m_text.remove(m_cursor - n, n);
		m_cursor -= n;
		any = true;
	}
	if (any)
		emit textChanged();
}

int KeyboardEngine::cursorChars() const { return (int)m_text.left(m_cursor).toUcs4().size(); }

void KeyboardEngine::sinkErase(void *ctx, int count) { static_cast<KeyboardEngine *>(ctx)->erase(count); }

void KeyboardEngine::sinkInsert(void *ctx, const char *text)
{
	static_cast<KeyboardEngine *>(ctx)->insert(QString::fromUtf8(text));
}

const kana_sink_t *KeyboardEngine::sink()
{
	static const kana_sink_t s = { &KeyboardEngine::sinkErase, &KeyboardEngine::sinkInsert };
	return &s;
}

// ---------------------------------------------------------------------------
// What the keys read
// ---------------------------------------------------------------------------

// Romaji becomes kana on the letter rows of the Japanese layout, except in a
// password, where what is typed has to be what is stored.
bool KeyboardEngine::romajiActive() const
{
	return m_layout == KB_LAYOUT_JAPANESE && !m_symbols && m_jpMode != JP_LATIN && !m_password;
}

// The keypad shows kana: the Japanese layout, in hiragana or katakana, on the
// letters page.
bool KeyboardEngine::t9Kana() const { return m_layout == KB_LAYOUT_JAPANESE && m_jpMode != JP_LATIN && !m_t9Numbers; }

int KeyboardEngine::jpModeNow() const { return m_password ? JP_LATIN : m_jpMode; }

// The QWERTY is the default and the T9 panel is for [other] keyboard_t9. On
// the Japanese layout the T9 setting shows the kana pad; Latin letters are
// typed on the QWERTY, since "abc" on ten keys is of no use for romaji. A
// password is always typed on the QWERTY.
int KeyboardEngine::panel() const
{
	const bool t9 = config_get_int("other", "keyboard_t9", 0) != 0;
	const bool japanese = m_layout == KB_LAYOUT_JAPANESE && !m_t9Numbers;
	const bool kanaPad = t9 && japanese && m_jpMode != JP_LATIN && !m_password;
	const bool qwerty = !t9 || (japanese && (m_jpMode == JP_LATIN || m_password));
	return kanaPad ? 2 : qwerty ? 0 : 1;
}

int KeyboardEngine::rowLen(int row) const
{
	if (row < 0 || row >= KB_LAYOUT_ROWS)
		return 0;
	if (m_symbols)
		return (int)strlen((m_symbols2 ? SYM2_ROWS : SYM_ROWS)[row]);
	int len = kblayout_row_len((kblayout_t)m_layout, row);
	// The "-" closing the Japanese third row types the long-vowel mark; in
	// Latin mode it would be a key the English layout does not have.
	if (m_layout == KB_LAYOUT_JAPANESE && jpModeNow() == JP_LATIN && row == 2)
		len--;
	return len;
}

QString KeyboardEngine::keyText(int row, int col) const
{
	if (col < 0 || col >= rowLen(row))
		return QString();
	if (m_symbols)
		return QString(QLatin1Char((m_symbols2 ? SYM2_ROWS : SYM_ROWS)[row][col]));
	return QString::fromUtf8(kblayout_letter((kblayout_t)m_layout, row, col, m_shift));
}

// The "-" of the Japanese layout types the long-vowel mark while romaji is
// turned into kana, and says so.
QString KeyboardEngine::keyCap(int row, int col) const
{
	const QString text = keyText(row, col);
	if (text == QLatin1String("-") && !m_shift && romajiActive())
		return QStringLiteral("ー");
	return text;
}

QVariantList KeyboardEngine::rows() const
{
	QVariantList out;
	for (int row = 0; row < KB_LAYOUT_ROWS; row++) {
		QStringList caps;
		for (int col = 0; col < rowLen(row); col++)
			caps << keyCap(row, col);
		out << caps;
	}
	return out;
}

QString KeyboardEngine::modeLabel() const { return QString::fromLatin1(m_symbols ? "abc" : "123"); }

bool KeyboardEngine::jpVisible() const { return m_layout == KB_LAYOUT_JAPANESE && !m_symbols && !m_password; }

QString KeyboardEngine::jpCap() const
{
	return m_jpMode == JP_KATAKANA ? QStringLiteral("ア") : m_jpMode == JP_LATIN ? QStringLiteral("A") : QStringLiteral("あ");
}

int KeyboardEngine::t9Len(int key) const
{
	if (t9Kana())
		return kana_key_len(key);
	if (key < 0 || key >= KB_LAYOUT_T9_KEYS)
		return 0;
	return m_t9Numbers ? (int)strlen((m_symbols2 ? T9_NUM2 : T9_NUM)[key]) : kblayout_t9_len((kblayout_t)m_layout, key);
}

QString KeyboardEngine::t9Step(int key, int tap) const
{
	if (t9Kana())
		return QString::fromUtf8(kana_key_step(key, tap, m_jpMode == JP_KATAKANA));
	if (m_t9Numbers)
		return QString(QLatin1Char((m_symbols2 ? T9_NUM2 : T9_NUM)[key][tap]));
	return QString::fromUtf8(kblayout_t9_letter((kblayout_t)m_layout, key, tap, m_shift));
}

// In letter mode the case follows shift; in number mode the digit sits above
// its share of symbols.
QStringList KeyboardEngine::t9Caps() const
{
	QStringList out;
	for (int i = 0; i < KB_LAYOUT_T9_KEYS; i++) {
		if (m_t9Numbers) {
			const QString cycle = QString::fromLatin1((m_symbols2 ? T9_NUM2 : T9_NUM)[i]);
			out << (cycle.size() > 1 ? cycle.left(1) + QLatin1Char('\n') + cycle.mid(1) : cycle);
		} else {
			QString cap;
			const bool kana = t9Kana();
			// The kana pad has caps of its own (kanaCaps): this is the Latin pad.
			const int steps = kana ? 0 : t9Len(i);
			for (int c = 0; c < steps; c++)
				cap += t9Step(i, c);
			out << cap;
		}
	}
	return out;
}

// The first kana of each row; the marks key has a drawing of its own.
QStringList KeyboardEngine::kanaCaps() const
{
	QStringList out;
	for (int i = 0; i < KANA_KEY_COUNT; i++)
		out << (i == KANA_KEY_MARK ? QString() : QString::fromUtf8(kana_key_cap(i, m_jpMode == JP_KATAKANA)));
	return out;
}

// ---------------------------------------------------------------------------
// Japanese: the romaji waiting, and the kanji candidates
// ---------------------------------------------------------------------------

// The waiting letters are in the field, before the caret. If the caret has
// moved since, they are ordinary text now and are left alone.
void KeyboardEngine::kanaCheckCaret()
{
	if (kana_pending(&m_kana)[0] && m_cursor != m_kanaCursor)
		kana_reset(&m_kana);
}

void KeyboardEngine::kanaFlush()
{
	kanaCheckCaret();
	if (kana_pending(&m_kana)[0])
		kana_edit_flush(&m_kana, m_jpMode == JP_KATAKANA, sink(), this);
}

void KeyboardEngine::candHide()
{
	m_candChars = 0;
	m_candPageIndex = 0;
	m_candReading.clear();
	m_cand.count = 0;
	m_candPage.clear();
}

void KeyboardEngine::candShowPage()
{
	m_candPage.clear();
	char text[JPDICT_CAND_MAX];
	for (int i = 0; i < CAND_PAGE; i++) {
		const int index = m_candPageIndex * CAND_PAGE + i;
		if (index < m_cand.count && jpdict_candidate(&m_cand, index, text, sizeof(text)) > 0)
			m_candPage << QString::fromUtf8(text);
	}
}

// There is no pre-edit string: the kana are already in the field, so the
// candidates are offered for the hiragana just before the caret, the longest
// run the dictionary knows, after every edit.
void KeyboardEngine::candRefresh()
{
	const bool active = m_layout == KB_LAYOUT_JAPANESE && m_jpMode == JP_HIRAGANA && !m_symbols && !m_t9Numbers && !m_password;
	if (!active || kana_pending(&m_kana)[0]) {
		candHide(); // a romaji letter still waiting is not a reading yet
		return;
	}
	jpdict_hit_t hit;
	char reading[3 * CAND_READING_CHARS + 1];
	unsigned chars = 0;
	const QByteArray utf8 = m_text.toUtf8();
	if (!jpdict_lookup_before(utf8.constData(), (unsigned)cursorChars(), CAND_READING_CHARS, &hit, reading, sizeof(reading), &chars)) {
		candHide();
		return;
	}
	// The same reading as a moment ago keeps the page the finger turned to.
	const QString r = QString::fromUtf8(reading);
	const bool same = chars == m_candChars && r == m_candReading;
	m_cand = hit;
	m_candChars = chars;
	m_candReading = r;
	if (!same)
		m_candPageIndex = 0;
	candShowPage();
}

void KeyboardEngine::nextCandidates()
{
	if (!m_candChars)
		return;
	const int pages = (m_cand.count + CAND_PAGE - 1) / CAND_PAGE;
	m_candPageIndex = (m_candPageIndex + 1) % pages; // after the last, the first again
	candShowPage();
	emit changed();
}

void KeyboardEngine::pickCandidate(int index)
{
	// The caret may have moved, or the text changed, since the strip was
	// built: pick only if the reading is still the same one.
	jpdict_hit_t now;
	char reading[3 * CAND_READING_CHARS + 1];
	unsigned chars = 0;
	const QByteArray utf8 = m_text.toUtf8();
	if (!m_candChars || !jpdict_lookup_before(utf8.constData(), (unsigned)cursorChars(), CAND_READING_CHARS, &now, reading, sizeof(reading), &chars)
	    || chars != m_candChars || QString::fromUtf8(reading) != m_candReading) {
		candRefresh();
		emit changed();
		return;
	}
	char cand[JPDICT_CAND_MAX];
	if (jpdict_candidate(&m_cand, m_candPageIndex * CAND_PAGE + index, cand, sizeof(cand)) == 0)
		return;
	// A kana still cycling on the keypad is finished.
	m_t9LastKey = -1;
	m_t9Tap = 0;
	m_t9Timer.stop();
	erase((int)m_candChars);
	insert(QString::fromUtf8(cand));
	candHide(); // not offered again until the next key
	emit changed();
}

// ---------------------------------------------------------------------------
// Keys
// ---------------------------------------------------------------------------

void KeyboardEngine::refresh()
{
	candRefresh();
	emit changed();
}

void KeyboardEngine::reset()
{
	kana_reset(&m_kana);
	m_layout = (int)kblayout_default();
	m_jpMode = JP_HIRAGANA;
	m_shift = m_caps = false;
	m_symbols = m_symbols2 = false;
	m_t9Numbers = false;
	m_t9LastKey = -1;
	m_t9Tap = 0;
	m_t9Timer.stop();
	candHide();
	refresh();
}

void KeyboardEngine::flush()
{
	kanaFlush();
	refresh();
}

// One letter, and a one-shot shift spent (on the symbol pages shift picks the
// page and stays).
void KeyboardEngine::type(const QString &s)
{
	kanaFlush(); // a capital or an accented letter ends the romaji before it
	insert(s);
	if (!m_symbols && m_shift && !m_caps)
		m_shift = false;
	refresh();
}

void KeyboardEngine::typeText(const QString &text) { type(text); }

void KeyboardEngine::letter(int row, int col)
{
	const QString text = keyText(row, col);
	if (text.isEmpty())
		return;
	// A lower case letter on the Japanese layout is romaji; with shift it is
	// the Latin capital, so a word in English can be spelled out.
	if (romajiActive() && !m_shift && text.size() == 1 && text.at(0).unicode() < 128) {
		kanaCheckCaret();
		m_kanaOverflow = false;
		kana_edit_key(&m_kana, m_jpMode == JP_KATAKANA, text.at(0).unicode(), sink(), this);
		// A waiting letter that did not fit is not in the field: the next
		// letter must not take back a character that is.
		if (m_kanaOverflow)
			kana_reset(&m_kana);
		m_kanaCursor = m_cursor;
		refresh();
		return;
	}
	type(text);
}

QStringList KeyboardEngine::variants(int row, int col) const
{
	QStringList out;
	if (m_symbols)
		return out;
	const QByteArray cap = keyCap(row, col).toUtf8();
	const int n = std::min(kblayout_variant_count(cap.constData()), KB_LAYOUT_MAX_VARIANTS);
	for (int i = 0; i < n; i++)
		out << QString::fromUtf8(kblayout_variant(cap.constData(), i));
	return out;
}

// As on iOS: one tap arms a one-shot capital (another disarms it); two fast
// taps turn caps lock on, until shift is pressed again.
void KeyboardEngine::shiftPress()
{
	const qint64 now = QDateTime::currentMSecsSinceEpoch();
	if (m_caps) {
		m_caps = false;
		m_shift = false;
	} else if (m_shift && now - m_shiftTapMs <= CAPS_DOUBLE_TAP_MS) {
		m_caps = true;
	} else {
		m_shift = !m_shift;
	}
	m_shiftTapMs = now;
	refresh();
}

void KeyboardEngine::shiftKey()
{
	if (m_symbols) {
		m_symbols2 = !m_symbols2;
		refresh();
		return;
	}
	shiftPress();
}

void KeyboardEngine::deleteKey()
{
	// A romaji letter still waiting goes first, one at a time.
	kanaCheckCaret();
	if (kana_edit_backspace(&m_kana, sink(), this)) {
		m_kanaCursor = m_cursor;
		refresh();
		return;
	}
	// A pending T9 character is exactly the one deleted: the cycle resets
	// without spending shift.
	m_t9LastKey = -1;
	m_t9Tap = 0;
	m_t9Timer.stop();
	erase(1);
	refresh();
}

void KeyboardEngine::modeKey()
{
	kanaFlush(); // the symbol pages are typed as they are
	m_symbols = !m_symbols;
	m_symbols2 = false;
	m_shift = false;
	refresh();
}

void KeyboardEngine::spaceKey()
{
	kanaFlush(); // a waiting n becomes its kana before the space
	insert(QStringLiteral(" "));
	refresh();
}

// Hiragana -> katakana -> Latin.
void KeyboardEngine::jpModeKey()
{
	kanaFlush(); // what was typed is settled in the mode it was typed in
	t9Commit();
	m_t9LastKey = -1;
	m_jpMode = (m_jpMode + 1) % JP_MODE_COUNT;
	refresh();
}

// ---------------------------------------------------------------------------
// T9 multitap, and the kana pad
// ---------------------------------------------------------------------------

// The character stops being replaced; shift (one-shot, unless caps lock) is
// spent on it. With nothing pending shift stays armed for the next one.
void KeyboardEngine::t9Commit()
{
	const bool pending = m_t9LastKey >= 0;
	m_t9LastKey = -1;
	m_t9Tap = 0;
	m_t9Timer.stop();
	if (pending && m_shift && !m_caps) {
		m_shift = false;
		refresh();
	}
}

void KeyboardEngine::t9Key(int key)
{
	const int len = t9Len(key);
	if (len == 0)
		return;
	if (m_t9LastKey == key) {
		// The same key within the pause: the cycle moves on, replacing the
		// last character written.
		m_t9Tap = (m_t9Tap + 1) % len;
		erase(1);
	} else {
		t9Commit();
		m_t9LastKey = key;
		m_t9Tap = 0;
	}
	insert(t9Step(key, m_t9Tap));
	m_t9Timer.start();
	refresh();
}

void KeyboardEngine::t9Space()
{
	t9Commit();
	insert(QStringLiteral(" "));
	refresh();
}

void KeyboardEngine::t9Mode()
{
	t9Commit();
	m_t9LastKey = -1; // a cycle does not carry across a table change
	m_t9Numbers = !m_t9Numbers;
	m_symbols2 = false;
	refresh();
}

// Shift and caps in letter mode, the second symbol set in number mode.
void KeyboardEngine::t9Shift()
{
	t9Commit();
	if (m_t9Numbers) {
		m_t9LastKey = -1;
		m_symbols2 = !m_symbols2;
		refresh();
		return;
	}
	shiftPress();
}

// The kana before the caret takes its next form (ka -> ga -> ka, ha -> ba ->
// pa -> ha), the way the * key of a Japanese phone does.
void KeyboardEngine::markKey()
{
	t9Commit();
	char prev[8], next[8];
	const QByteArray utf8 = m_text.toUtf8();
	if (!kana_prev_char(utf8.constData(), (unsigned)cursorChars(), prev, sizeof(prev)) || !kana_cycle_mark(prev, next, sizeof(next)))
		return;
	erase(1);
	insert(QString::fromUtf8(next));
	refresh();
}

QString KeyboardEngine::flickText(int key, int dx, int dy) const
{
	const kana_dir_t dir = kana_flick_dir(dx, dy, FLICK_THRESHOLD);
	if (dir == KANA_DIR_CENTER)
		return QString();
	return QString::fromUtf8(kana_flick_step(key, dir, m_jpMode == JP_KATAKANA));
}

// False for a tap, which is the T9 key's own.
bool KeyboardEngine::flick(int key, int dx, int dy)
{
	const kana_dir_t dir = kana_flick_dir(dx, dy, FLICK_THRESHOLD);
	if (dir == KANA_DIR_CENTER)
		return false;
	const char *kana = kana_flick_step(key, dir, m_jpMode == JP_KATAKANA);
	if (kana[0]) {
		t9Commit();
		insert(QString::fromUtf8(kana));
		refresh();
	}
	return true;
}

// ---------------------------------------------------------------------------
// The alphabet, from the "123" key's long press: this keyboard's alone, until
// it is reset.
// ---------------------------------------------------------------------------

QVariantList KeyboardEngine::layoutChoices() const
{
	QVariantList out;
	for (int i = 0; i < kblayout_in_use_count(); i++) {
		const kblayout_t l = kblayout_in_use_at(i);
		QVariantMap m;
		m[QStringLiteral("name")] = QString::fromUtf8(kblayout_name(l));
		m[QStringLiteral("current")] = (int)l == m_layout;
		out << m;
	}
	return out;
}

void KeyboardEngine::pickLayout(int index)
{
	if (index < 0 || index >= kblayout_in_use_count())
		return;
	kanaFlush(); // the romaji typed so far belongs to the layout being left
	m_layout = (int)kblayout_in_use_at(index);
	m_symbols = m_symbols2 = false; // the letters are the point of the choice
	m_t9Numbers = false;
	m_t9LastKey = -1;
	refresh();
}

// ---------------------------------------------------------------------------
// The lists of alphabets
// ---------------------------------------------------------------------------

KeyboardLayouts *KeyboardLayouts::instance()
{
	static KeyboardLayouts *k = new KeyboardLayouts;
	return k;
}

static QVariantMap layoutEntry(kblayout_t l)
{
	QVariantMap m;
	m[QStringLiteral("layout")] = (int)l;
	// Named in its own language, the way the language list names languages.
	m[QStringLiteral("name")] = QString::fromUtf8(kblayout_name(l));
	return m;
}

QVariantList KeyboardLayouts::inUse() const
{
	QVariantList out;
	for (int i = 0; i < kblayout_in_use_count(); i++)
		out << layoutEntry(kblayout_in_use_at(i));
	return out;
}

QVariantList KeyboardLayouts::others() const
{
	QVariantList out;
	for (int i = 0; i < kblayout_others_count(); i++)
		out << layoutEntry(kblayout_others_at(i));
	return out;
}

bool KeyboardLayouts::t9() const { return config_get_int("other", "keyboard_t9", 0) != 0; }

void KeyboardLayouts::setT9(bool on)
{
	config_set_int("other", "keyboard_t9", on ? 1 : 0);
	config_save();
	emit changed();
}

void KeyboardLayouts::moveInUse(int layout, int position)
{
	kblayout_move_in_use((kblayout_t)layout, position);
	emit changed();
}

// Taking the last layout out of use is refused in kblayout.c.
void KeyboardLayouts::moveOthers(int layout, int position)
{
	kblayout_move_others((kblayout_t)layout, position);
	emit changed();
}

void KeyboardLayouts::languageChanged()
{
	kblayout_language_changed();
	emit changed();
}
