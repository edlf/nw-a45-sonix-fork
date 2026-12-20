#include "iconprovider.h"

#include <QColor>
#include <QImageReader>
#include <QPainter>

IconProvider::IconProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

QImage IconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
	const int slash = id.lastIndexOf(QLatin1Char('/'));
	const QString name = slash < 0 ? id : id.left(slash);
	const QColor colour(slash < 0 ? QStringLiteral("#ffffff") : QLatin1Char('#') + id.mid(slash + 1));

	QImageReader reader(QStringLiteral(":/icons/") + name + QStringLiteral(".svg"));
	reader.setScaledSize(requestedSize.width() > 0 && requestedSize.height() > 0 ? requestedSize : QSize(24, 24));
	QImage img = reader.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
	if (!img.isNull()) {
		// The shape's own alpha, in the colour.
		QPainter p(&img);
		p.setCompositionMode(QPainter::CompositionMode_SourceIn);
		p.fillRect(img.rect(), colour);
	}
	if (size)
		*size = img.size();
	return img;
}
