#include "settingsrow.h"

#include "appearance.h"
#include "registry.h"

#include <QFontMetricsF>
#include <QGuiApplication>
#include <QHash>
#include <QMouseEvent>
#include <QPainter>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGRectangleNode>
#include <QSGTextNode>
#include <QSGTexture>

#include <cmath>
#include <functional>

SONIX_QML_REGISTER(settingsrow, [] {
	qmlRegisterType<SettingsRow>("Sonix.Backend", 1, 0, "SettingsRow");
	qmlRegisterType<NoteText>("Sonix.Backend", 1, 0, "NoteText");
})

namespace {

// Look.qml's.
const int PAD = 16;
const int ROW = 72;
const int NAME_PX = 21, VALUE_PX = 19, UNDER_PX = 16, NOTE_PX = 14;
const int CHEVRON = 24;
const QSize TRACK(42, 24);
const int KNOB = 16;

// The middle of a length as the items' anchors have it, on a whole pixel.
int middle(qreal length)
{
	const int n = (int)length;
	return n % 2 ? (n + 1) / 2 : n / 2;
}

// The small pictures the rows share -- the switch, its handle, the chevron
// -- drawn once per colour. One window; its textures belong to its scene
// graph and go with it. Used on the render thread only.
class Pictures {
public:
	QSGTexture *get(QQuickWindow *window, const QString &key, const std::function<QImage()> &draw)
	{
		if (!m_watched) {
			m_watched = true;
			QObject::connect(window, &QQuickWindow::sceneGraphInvalidated, window, [this] {
				qDeleteAll(m_textures);
				m_textures.clear();
			}, Qt::DirectConnection);
		}
		QSGTexture *&t = m_textures[key];
		if (!t)
			t = window->createTextureFromImage(draw(), QQuickWindow::TextureCanUseAtlas);
		return t;
	}

private:
	bool m_watched = false;
	QHash<QString, QSGTexture *> m_textures;
};

Pictures &pictures()
{
	static Pictures p;
	return p;
}

QImage canvas(const QSize &size, const std::function<void(QPainter &)> &paint)
{
	QImage img(size, QImage::Format_ARGB32_Premultiplied);
	img.fill(Qt::transparent);
	QPainter p(&img);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	paint(p);
	return img;
}

QImage slab(const QSize &size, qreal radius, const QColor &fill, const QColor &edge)
{
	return canvas(size, [&](QPainter &p) {
		const QRectF r(QPointF(0, 0), size);
		p.setBrush(edge);
		p.drawRoundedRect(r, radius, radius);
		if (fill != edge) {
			p.setCompositionMode(QPainter::CompositionMode_Source);
			p.setBrush(fill);
			p.drawRoundedRect(r.adjusted(1, 1, -1, -1), radius - 1, radius - 1);
		}
	});
}

// ">": two bars turned about the tip.
QImage chevron(const QColor &colour)
{
	return canvas(QSize(CHEVRON, CHEVRON), [&](QPainter &p) {
		p.setBrush(colour);
		p.translate(17, 12);
		for (int angle : { 45, -45 }) {
			p.save();
			p.rotate(angle);
			p.drawRoundedRect(QRectF(-9, -1, 9, 2), 1, 1);
			p.restore();
		}
	});
}

// One paragraph, `width` wide; returns its height as a Text would have it.
qreal lay(QTextLayout &layout, const QString &text, int px, qreal width, QTextOption::WrapMode wrap)
{
	QFont font = QGuiApplication::font();
	font.setPixelSize(px);
	QTextOption option;
	option.setWrapMode(wrap);
	option.setUseDesignMetrics(true);
	const bool rtl = text.isRightToLeft();
	option.setTextDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
	option.setAlignment((rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignAbsolute);
	layout.setFont(font);
	layout.setTextOption(option);
	layout.setText(QString(text).replace(QLatin1Char('\n'), QChar::LineSeparator));
	layout.beginLayout();
	qreal y = 0;
	for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine()) {
		line.setLineWidth(width);
		line.setPosition(QPointF(0, y));
		y += line.height();
	}
	layout.endLayout();
	return std::ceil(y);
}

QString elided(const QString &text, int px, qreal width, qreal *natural)
{
	QFont font = QGuiApplication::font();
	font.setPixelSize(px);
	const QFontMetricsF metrics(font);
	*natural = std::ceil(metrics.horizontalAdvance(text));
	return *natural <= width ? text : metrics.elidedText(text, Qt::ElideRight, width);
}

// The row's drawing; the handle apart, to slide without the rest being made
// again.
class RowNode : public QSGNode {
public:
	QSGImageNode *knob = nullptr;
};

} // namespace

NoteText::NoteText(QQuickItem *parent) : QQuickItem(parent)
{
	setFlag(ItemHasContents);
	setImplicitWidth(200);
	connect(Appearance::instance(), &Appearance::changed, this, [this] {
		m_dirty = true;
		update();
	});
}

void NoteText::setText(const QString &text)
{
	if (text == m_text)
		return;
	m_text = text;
	relayout();
	emit textChanged();
}

void NoteText::geometryChange(const QRectF &now, const QRectF &before)
{
	QQuickItem::geometryChange(now, before);
	if (now.width() != before.width())
		relayout();
}

void NoteText::relayout()
{
	m_dirty = true;
	if (width() > 0)
		setImplicitHeight(m_text.isEmpty() ? 0
			: lay(m_layout, m_text, NOTE_PX, width(), QTextOption::WrapAtWordBoundaryOrAnywhere));
	update();
}

QSGNode *NoteText::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
	if (old && !m_dirty)
		return old;
	m_dirty = false;
	delete old;
	if (m_text.isEmpty() || width() <= 0)
		return nullptr;
	QSGTextNode *n = window()->createTextNode();
	n->setRenderType((QSGTextNode::RenderType)QQuickWindow::textRenderType());
	n->setColor(Appearance::instance()->dim());
	n->addTextLayout(QPointF(0, 0), &m_layout);
	return n;
}

SettingsRow::SettingsRow(QQuickItem *parent) : QQuickItem(parent)
{
	setFlag(ItemHasContents);
	setAcceptedMouseButtons(Qt::LeftButton);
	setImplicitSize(200, ROW);
	connect(Appearance::instance(), &Appearance::changed, this, [this] {
		m_dirty = true;
		update();
		if (!m_chevronColor.isValid())
			emit chevronColorChanged();
	});
}

QColor SettingsRow::chevronColor() const
{
	return m_chevronColor.isValid() ? m_chevronColor : Appearance::instance()->dim();
}

void SettingsRow::relayout()
{
	m_dirty = true;
	if (isComponentComplete())
		polish();
	update();
}

void SettingsRow::componentComplete()
{
	QQuickItem::componentComplete();
	polish();
}

void SettingsRow::geometryChange(const QRectF &now, const QRectF &before)
{
	QQuickItem::geometryChange(now, before);
	if (now.size() != before.size())
		relayout();
}

void SettingsRow::setChecked(bool on)
{
	if (on == m_checked)
		return;
	m_checked = on;
	m_dirty = true;
	const qreal to = on ? 1 : 0;
	if (isComponentComplete() && isVisible() && window()) {
		if (!m_slide) {
			m_slide = new QVariantAnimation(this);
			m_slide->setDuration(120);
			m_slide->setEasingCurve(QEasingCurve::OutCubic);
			connect(m_slide, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
				m_knob = v.toReal();
				update();
			});
		}
		m_slide->stop();
		m_slide->setStartValue(m_knob);
		m_slide->setEndValue(to);
		m_slide->start();
	} else {
		m_knob = to;
	}
	update();
	emit checkedChanged();
}

void SettingsRow::setDown(bool on)
{
	if (on == m_down)
		return;
	m_down = on;
	m_dirty = true;
	update();
	emit downChanged();
}

// Beside a page's Flickable: it takes the finger over once it has moved, and
// the press is off (mouseUngrabEvent).
void SettingsRow::mousePressEvent(QMouseEvent *e)
{
	setDown(true);
	e->accept();
}

void SettingsRow::mouseMoveEvent(QMouseEvent *e)
{
	setDown(contains(e->position()));
}

void SettingsRow::mouseReleaseEvent(QMouseEvent *)
{
	if (!m_down)
		return;
	setDown(false);
	if (m_toggle) {
		setChecked(!m_checked);
		emit toggled();
	} else {
		emit clicked();
	}
}

void SettingsRow::mouseUngrabEvent()
{
	setDown(false);
}

QRectF SettingsRow::knobRect() const
{
	const qreal x = width() - PAD - TRACK.width();
	const qreal y = middle(height()) - middle(TRACK.height());
	return QRectF(x + 4 + m_knob * (TRACK.width() - KNOB - 8), y + 4, KNOB, KNOB);
}

void SettingsRow::updatePolish()
{
	if (width() <= 0)
		return;
	m_dirty = true;
	if (m_toggle) {
		const qreal room = qMax(1.0, width() - 2 * PAD - TRACK.width() - 16);
		const qreal name = lay(m_name, m_text, NAME_PX, room, QTextOption::WrapAtWordBoundaryOrAnywhere);
		const qreal under = m_subtitle.isEmpty() ? 0
			: 2 + lay(m_under, m_subtitle, UNDER_PX, room, QTextOption::WrapAnywhere);
		setImplicitHeight(qMax<qreal>(ROW, name + under + 16));
		const qreal y = middle(height()) - middle(name + under);
		m_namePos = QPointF(PAD, y);
		m_underPos = QPointF(PAD, y + name + 2);
	} else {
		// From the right: the chevron, the value, then the name in what is left.
		qreal right = width() - PAD - (m_info ? 0 : CHEVRON);
		if (!m_value.isEmpty()) {
			const qreal most = width() * 0.55;
			qreal natural;
			const QString shown = elided(m_value, VALUE_PX, most, &natural);
			const qreal w = qMin(natural, most);
			const qreal h = lay(m_shown, shown, VALUE_PX, w + 1, QTextOption::NoWrap);
			right = (m_info ? width() - PAD : right - 8) - w;
			m_shownPos = QPointF(right, middle(height()) - middle(h));
		}
		const qreal room = qMax(1.0, right - 12 - PAD);
		qreal natural;
		const QString name = elided(m_text, NAME_PX, room, &natural);
		const qreal h = lay(m_name, name, NAME_PX, room + 1, QTextOption::NoWrap);
		setImplicitHeight(qMax<qreal>(ROW, h + 16));
		m_namePos = QPointF(PAD, middle(height()) - middle(h));
	}
	update();
}

QSGNode *SettingsRow::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
	auto *node = static_cast<RowNode *>(old);
	if (node && !m_dirty) {
		if (node->knob)
			node->knob->setRect(knobRect());
		return node;
	}
	m_dirty = false;
	delete node;
	node = new RowNode;

	QQuickWindow *w = window();
	const Appearance *look = Appearance::instance();
	auto rect = [&](const QRectF &r, const QColor &colour) {
		QSGRectangleNode *n = w->createRectangleNode();
		n->setRect(r);
		n->setColor(colour);
		node->appendChildNode(n);
	};
	auto picture = [&](const QRectF &r, const QString &key, const std::function<QImage()> &draw) {
		QSGImageNode *n = w->createImageNode();
		n->setOwnsTexture(false);
		n->setTexture(pictures().get(w, key, draw));
		n->setFiltering(QSGTexture::Linear);
		n->setRect(r);
		node->appendChildNode(n);
		return n;
	};
	auto words = [&](const QPointF &at, QTextLayout &layout, const QColor &colour) {
		QSGTextNode *n = w->createTextNode();
		n->setRenderType((QSGTextNode::RenderType)QQuickWindow::textRenderType());
		n->setColor(colour);
		n->addTextLayout(at, &layout);
		node->appendChildNode(n);
	};

	if (m_down)
		rect(QRectF(0, 0, width(), height()), look->surfacePressed());
	if (m_hairline) {
		QColor line = look->foreground();
		line.setAlphaF(0.08f);
		rect(QRectF(PAD, height() - 1, width() - 2 * PAD, 1), line);
	}
	if (!m_text.isEmpty())
		words(m_namePos, m_name, look->foreground());

	if (m_toggle) {
		if (!m_subtitle.isEmpty())
			words(m_underPos, m_under, look->dim());
		const QColor fill = m_checked ? look->accent() : look->surface();
		const QColor edge = m_checked ? fill : look->dim();
		const QColor handle = m_checked ? QColor(Qt::white) : look->dim();
		const qreal y = middle(height()) - middle(TRACK.height());
		picture(QRectF(QPointF(width() - PAD - TRACK.width(), y), TRACK),
			QStringLiteral("track") + fill.name() + edge.name(),
			[&] { return slab(TRACK, 3, fill, edge); });
		node->knob = picture(knobRect(), QStringLiteral("knob") + handle.name(),
			[&] { return slab(QSize(KNOB, KNOB), 2, handle, handle); });
		return node;
	}

	if (!m_value.isEmpty())
		words(m_shownPos, m_shown, m_info ? look->dim() : look->accent());
	if (!m_info) {
		const QColor colour = chevronColor();
		picture(QRectF(width() - PAD - CHEVRON, middle(height()) - middle(CHEVRON), CHEVRON, CHEVRON),
			QStringLiteral("chevron") + colour.name(), [&] { return chevron(colour); });
	}
	return node;
}
