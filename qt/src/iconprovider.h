#pragma once

// Icons in a colour for QML: "image://icon/<name>/<rrggbb>" (Look.tinted()),
// the SVG drawn at the Image's sourceSize and filled with the colour. A plain
// Image of one is some 1-2 ms cheaper to make than an IconImage, which tints
// through a shader of its own: worth it in a list. Qt Quick keeps what it is
// given, so each icon is drawn once per colour and size.

#include <QQuickImageProvider>

class IconProvider : public QQuickImageProvider {
public:
	IconProvider();
	QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
