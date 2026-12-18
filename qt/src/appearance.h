#pragma once

// How the interface looks (`Appearance` in QML): the dark or light theme, the
// accent, the dynamic tint, the text size and the battery percentage. The
// colours are worked out here and the window binds them (Main.qml).
//
// Kept where the LVGL player kept them: [ui] dark_theme, accent,
// dynamic_tint, text_size and [screen] battery_percent.

#include <QColor>
#include <QObject>
#include <QVariantList>

class Appearance : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool dark READ dark WRITE setDark NOTIFY changed)
	Q_PROPERTY(int accentIndex READ accentIndex WRITE setAccentIndex NOTIFY changed)
	// The presets, as colours, in the order the page shows them.
	Q_PROPERTY(QVariantList accents READ accents CONSTANT)
	Q_PROPERTY(bool dynamicTint READ dynamicTint WRITE setDynamicTint NOTIFY changed)
	Q_PROPERTY(bool largeText READ largeText WRITE setLargeText NOTIFY changed)
	Q_PROPERTY(bool batteryPercent READ batteryPercent WRITE setBatteryPercent NOTIFY changed)

	// The palette in force, the tint applied.
	Q_PROPERTY(QColor accent READ accent NOTIFY changed)
	Q_PROPERTY(QColor background READ background NOTIFY changed)
	Q_PROPERTY(QColor bar READ bar NOTIFY changed)
	Q_PROPERTY(QColor surface READ surface NOTIFY changed)
	Q_PROPERTY(QColor surfacePressed READ surfacePressed NOTIFY changed)
	Q_PROPERTY(QColor foreground READ foreground NOTIFY changed)
	Q_PROPERTY(QColor dim READ dim NOTIFY changed)
	// 1, or a little more with large text: for the pages' secondary text.
	Q_PROPERTY(qreal textScale READ textScale NOTIFY changed)

public:
	static Appearance *instance();

	bool dark() const { return m_dark; }
	void setDark(bool on);
	int accentIndex() const { return m_accent; }
	void setAccentIndex(int index);
	QVariantList accents() const;
	bool dynamicTint() const { return m_tint; }
	void setDynamicTint(bool on);
	bool largeText() const { return m_large; }
	void setLargeText(bool on);
	bool batteryPercent() const { return m_percent; }
	void setBatteryPercent(bool on);

	QColor accent() const;
	QColor background() const;
	QColor bar() const;
	QColor surface() const;
	QColor surfacePressed() const;
	QColor foreground() const;
	QColor dim() const;
	qreal textScale() const { return m_large ? 1.15 : 1.0; }

signals:
	void changed();

private:
	Appearance();
	QColor tinted(QColor c) const;

	bool m_dark = true;
	int m_accent = 0;
	bool m_tint = false;
	bool m_large = false;
	bool m_percent = true;
};
