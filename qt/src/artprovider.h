#pragma once

// Album art for QML: "image://art/<track path>". The picture is found by the
// backend (embedded in the track, or a cover file beside it), decoded and
// scaled here, on Qt Quick's image threads, and the result kept on the card
// so that a list scrolled a second time decodes nothing.

#include <QMutex>
#include <QQuickImageProvider>
#include <QString>

class ArtProvider : public QQuickImageProvider {
public:
	ArtProvider();
	QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

	// The URL QML gives an Image for a track's art. `rev` only makes a new URL
	// (a fresh request) when the same track is shown again after a change.
	static QString trackUrl(const QString &path, unsigned rev);
	// <card>/.local/qtcovers, or /tmp when there is no card (ui.h).
	static void setCacheRoot(const char *sdRoot);
	static void reopenIfReplaced();

private:
	static QString cacheFile(const QString &path, const QSize &size);
};
