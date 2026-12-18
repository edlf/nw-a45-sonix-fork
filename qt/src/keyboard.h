#pragma once

// The on-screen keyboard's logic (`KeyboardEngine`, one per keyboard): the
// text and its caret, the alphabets (src/system/input/kblayout), shift and caps
// lock, the symbol pages, T9 multitap, romaji to kana (kana.c), the kana pad
// and its flicks, and the kanji candidates (jpdict.c). The keys themselves are
// QML (KeyboardPanel.qml); every key calls one method here.
//
// Also `KeyboardLayouts` (a singleton), the two lists of alphabets the
// Keyboard layout page edits.

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

extern "C" {
#include "src/system/input/jpdict.h"
#include "src/system/input/kana.h"
}

class KeyboardEngine : public QObject {
	Q_OBJECT
	Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
	// The caret, in QString units (what TextInput.cursorPosition counts).
	Q_PROPERTY(int cursor READ cursor WRITE setCursor NOTIFY textChanged)
	Q_PROPERTY(bool password READ password WRITE setPassword NOTIFY changed)
	Q_PROPERTY(int maxLength READ maxLength WRITE setMaxLength NOTIFY changed)

	// 0 QWERTY, 1 T9, 2 the Japanese kana pad.
	Q_PROPERTY(int panel READ panel NOTIFY changed)
	// The three letter rows of the QWERTY panel, as the caps read now.
	Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
	Q_PROPERTY(QString modeLabel READ modeLabel NOTIFY changed)
	Q_PROPERTY(bool shiftLit READ shiftLit NOTIFY changed)
	Q_PROPERTY(bool caps READ caps NOTIFY changed)
	// The Japanese mode key: shown, and what it says (あ, ア, A).
	Q_PROPERTY(bool jpVisible READ jpVisible NOTIFY changed)
	Q_PROPERTY(QString jpCap READ jpCap NOTIFY changed)
	// The T9 panel.
	Q_PROPERTY(QStringList t9Caps READ t9Caps NOTIFY changed)
	Q_PROPERTY(QString t9ModeLabel READ t9ModeLabel NOTIFY changed)
	Q_PROPERTY(bool t9ShiftLit READ t9ShiftLit NOTIFY changed)
	// The kana pad's twelve keys (KANA_KEY_COUNT, as kana.h numbers them).
	Q_PROPERTY(QStringList kanaCaps READ kanaCaps NOTIFY changed)
	// The kanji candidates for the hiragana before the caret: the page shown,
	// and whether there are more pages.
	Q_PROPERTY(QStringList candidates READ candidates NOTIFY changed)
	Q_PROPERTY(bool moreCandidates READ moreCandidates NOTIFY changed)

public:
	explicit KeyboardEngine(QObject *parent = nullptr);

	QString text() const { return m_text; }
	void setText(const QString &text);
	int cursor() const { return m_cursor; }
	void setCursor(int cursor);
	bool password() const { return m_password; }
	void setPassword(bool on);
	int maxLength() const { return m_maxLength; }
	void setMaxLength(int n);

	int panel() const;
	QVariantList rows() const;
	QString modeLabel() const;
	bool shiftLit() const { return m_symbols ? m_symbols2 : m_shift; }
	bool caps() const { return m_caps; }
	bool jpVisible() const;
	QString jpCap() const;
	QStringList t9Caps() const;
	QString t9ModeLabel() const { return QString::fromLatin1(m_t9Numbers ? "abc" : "123"); }
	bool t9ShiftLit() const { return m_t9Numbers ? m_symbols2 : m_shift; }
	QStringList kanaCaps() const;
	QStringList candidates() const { return m_candPage; }
	bool moreCandidates() const { return m_cand.count > CAND_PAGE && m_candChars > 0; }

	// Back to the default alphabet, lower case, letters: a keyboard just opened.
	Q_INVOKABLE void reset();
	// Settles what is still waiting (a lone n becomes its kana): before the
	// text is read.
	Q_INVOKABLE void flush();

	// The QWERTY panel.
	Q_INVOKABLE void letter(int row, int col);
	Q_INVOKABLE void shiftKey();
	Q_INVOKABLE void deleteKey();
	Q_INVOKABLE void modeKey();
	Q_INVOKABLE void spaceKey();
	Q_INVOKABLE void jpModeKey();
	// The accented forms a held letter offers, and one of them written.
	Q_INVOKABLE QStringList variants(int row, int col) const;
	Q_INVOKABLE void typeText(const QString &text);

	// The T9 panel and the kana pad (whose kana keys are T9 keys too).
	Q_INVOKABLE void t9Key(int key);
	Q_INVOKABLE void t9Space();
	Q_INVOKABLE void t9Mode();
	Q_INVOKABLE void t9Shift();
	Q_INVOKABLE void markKey();
	// A flick across a kana key: what letting go would write, and writing it.
	Q_INVOKABLE QString flickText(int key, int dx, int dy) const;
	Q_INVOKABLE bool flick(int key, int dx, int dy);

	Q_INVOKABLE void pickCandidate(int index);
	Q_INVOKABLE void nextCandidates();

	// The alphabets in use, for the "123" key's long press: [ { name, current } ].
	Q_INVOKABLE QVariantList layoutChoices() const;
	Q_INVOKABLE void pickLayout(int index);

	static const int CAND_PAGE = 6;

signals:
	void textChanged();
	void changed();

private:
	// The field, as kana.c and jpdict.c see it.
	void insert(const QString &s);
	void erase(int chars);
	int cursorChars() const;
	static void sinkErase(void *ctx, int count);
	static void sinkInsert(void *ctx, const char *text);
	static const kana_sink_t *sink();

	bool romajiActive() const;
	bool t9Kana() const;
	int jpModeNow() const;
	int rowLen(int row) const;
	QString keyText(int row, int col) const;
	QString keyCap(int row, int col) const;
	int t9Len(int key) const;
	QString t9Step(int key, int tap) const;
	void kanaCheckCaret();
	void kanaFlush();
	void t9Commit();
	void shiftPress();
	void type(const QString &s);
	void refresh();
	void candRefresh();
	void candShowPage();
	void candHide();

	QString m_text;
	int m_cursor = 0;
	bool m_password = false;
	int m_maxLength = 256;

	int m_layout = 0;
	bool m_shift = false, m_caps = false;
	qint64 m_shiftTapMs = 0;
	bool m_symbols = false, m_symbols2 = false;
	bool m_t9Numbers = false;
	int m_t9LastKey = -1, m_t9Tap = 0;
	QTimer m_t9Timer;
	int m_jpMode = 0;
	kana_t m_kana;
	int m_kanaCursor = 0;
	bool m_kanaOverflow = false;

	jpdict_hit_t m_cand {};
	QString m_candReading;
	unsigned m_candChars = 0;
	int m_candPageIndex = 0;
	QStringList m_candPage;
};

class KeyboardLayouts : public QObject {
	Q_OBJECT
	// [ { layout, name } ]: the first in use is the default.
	Q_PROPERTY(QVariantList inUse READ inUse NOTIFY changed)
	Q_PROPERTY(QVariantList others READ others NOTIFY changed)
	// [other] keyboard_t9: the nine-key keypad instead of the QWERTY.
	Q_PROPERTY(bool t9 READ t9 WRITE setT9 NOTIFY changed)

public:
	static KeyboardLayouts *instance();
	QVariantList inUse() const;
	QVariantList others() const;
	bool t9() const;
	void setT9(bool on);
	Q_INVOKABLE void moveInUse(int layout, int position);
	Q_INVOKABLE void moveOthers(int layout, int position);
	// The interface language changed: with nothing chosen yet, the lists follow.
	void languageChanged();

signals:
	void changed();

private:
	KeyboardLayouts() = default;
};
