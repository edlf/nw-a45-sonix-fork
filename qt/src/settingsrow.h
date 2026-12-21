#pragma once

// A row of a settings page as one item (`SettingsRow` in QML): a name with a
// switch at its end (SettingsToggle.qml), or a name that opens something, with
// an optional value and the chevron (SettingsLink.qml).
//
// Drawn here rather than put together from QML items: a page is a column of
// these, and on the device a row of a dozen small items takes some 6 ms to
// make against 1 for this. The look is the style's (style/SwitchIndicator.qml)
// and the sizes are Look.qml's: a change there has its twin here.

#include <QColor>
#include <QQuickItem>
#include <QTextLayout>
#include <QVariantAnimation>

// A paragraph in the dim colour under the settings it explains, wrapped to its
// width (`NoteText`: SettingsNote.qml, AudioNote.qml). A Text of two lines
// takes some 4 ms to make on the device.
class NoteText : public QQuickItem {
	Q_OBJECT
	Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)

public:
	explicit NoteText(QQuickItem *parent = nullptr);
	QString text() const { return m_text; }
	void setText(const QString &text);

signals:
	void textChanged();

protected:
	void geometryChange(const QRectF &now, const QRectF &before) override;
	QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
	// At once, not at the next polish: the column the note is in needs its
	// height to place what is under it.
	void relayout();

	QString m_text;
	QTextLayout m_layout;
	bool m_dirty = true;
};

class SettingsRow : public QQuickItem {
	Q_OBJECT
	Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
	// A switch (true) or a door.
	Q_PROPERTY(bool toggle READ toggle WRITE setToggle NOTIFY toggleChanged)
	// The switch: on or off, and a line under the name.
	Q_PROPERTY(bool checked READ checked WRITE setChecked NOTIFY checkedChanged)
	Q_PROPERTY(QString subtitle READ subtitle WRITE setSubtitle NOTIFY subtitleChanged)
	// The door: the value now, no chevron (`info`), and the chevron's colour
	// (the dim one unless given).
	Q_PROPERTY(QString value READ value WRITE setValue NOTIFY valueChanged)
	Q_PROPERTY(bool info READ info WRITE setInfo NOTIFY infoChanged)
	Q_PROPERTY(QColor chevronColor READ chevronColor WRITE setChevronColor NOTIFY chevronColorChanged)
	// The line under it: off where it heads a page of other things.
	Q_PROPERTY(bool hairline READ hairline WRITE setHairline NOTIFY hairlineChanged)
	Q_PROPERTY(bool down READ down NOTIFY downChanged)

public:
	explicit SettingsRow(QQuickItem *parent = nullptr);

	QString text() const { return m_text; }
	void setText(const QString &v) { set(m_text, v, &SettingsRow::textChanged); }
	bool toggle() const { return m_toggle; }
	void setToggle(bool v) { set(m_toggle, v, &SettingsRow::toggleChanged); }
	bool checked() const { return m_checked; }
	void setChecked(bool v);
	QString subtitle() const { return m_subtitle; }
	void setSubtitle(const QString &v) { set(m_subtitle, v, &SettingsRow::subtitleChanged); }
	QString value() const { return m_value; }
	void setValue(const QString &v) { set(m_value, v, &SettingsRow::valueChanged); }
	bool info() const { return m_info; }
	void setInfo(bool v) { set(m_info, v, &SettingsRow::infoChanged); }
	QColor chevronColor() const;
	void setChevronColor(const QColor &v) { set(m_chevronColor, v, &SettingsRow::chevronColorChanged); }
	bool hairline() const { return m_hairline; }
	void setHairline(bool v) { set(m_hairline, v, &SettingsRow::hairlineChanged); }
	bool down() const { return m_down; }

signals:
	void textChanged();
	void toggleChanged();
	void checkedChanged();
	void subtitleChanged();
	void valueChanged();
	void infoChanged();
	void chevronColorChanged();
	void hairlineChanged();
	void downChanged();
	void clicked();
	// A tap has flipped `checked`.
	void toggled();

protected:
	void componentComplete() override;
	void geometryChange(const QRectF &now, const QRectF &before) override;
	void updatePolish() override;
	QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void mouseUngrabEvent() override;

private:
	template <typename T> void set(T &member, const T &v, void (SettingsRow::*changed)())
	{
		if (member == v)
			return;
		member = v;
		relayout();
		emit (this->*changed)();
	}
	void relayout();
	void setDown(bool on);
	QRectF knobRect() const;

	QString m_text, m_subtitle, m_value;
	QColor m_chevronColor;
	bool m_toggle = false, m_checked = false, m_info = false, m_hairline = true, m_down = false;

	// Laid out in updatePolish(), drawn by updatePaintNode().
	QTextLayout m_name, m_under, m_shown;
	QPointF m_namePos, m_underPos, m_shownPos;
	bool m_dirty = true;
	// Where the switch's handle is, 0 (off) to 1; it slides when flipped.
	qreal m_knob = 0;
	QVariantAnimation *m_slide = nullptr;
};
