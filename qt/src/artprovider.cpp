#include "artprovider.h"

#include <QCryptographicHash>
#include <QDir>
#include <QMutex>
#include <QSet>
#include <QFileInfo>
#include <QImageReader>
#include <QBuffer>
#include <QUrl>

extern "C" {
#include "src/system/core/ui.h"
#include "src/system/library/albumart.h"
}

static QMutex g_cacheLock;
static QString g_cacheDir;

ArtProvider::ArtProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

QString ArtProvider::trackUrl(const QString &path, unsigned rev)
{
	QString url = QStringLiteral("image://art/") + QString::fromLatin1(QUrl::toPercentEncoding(path));
	if (rev)
		url += QStringLiteral("#") + QString::number(rev);
	return url;
}

void ArtProvider::setCacheRoot(const char *sdRoot)
{
	QMutexLocker lock(&g_cacheLock);
	g_cacheDir = QString::fromUtf8(sdRoot && sdRoot[0] ? sdRoot : "/tmp") + QStringLiteral("/.local/qtcovers");
	QDir().mkpath(g_cacheDir);
}

void ArtProvider::reopenIfReplaced()
{
	QMutexLocker lock(&g_cacheLock);
	QDir().mkpath(g_cacheDir);
}

QString ArtProvider::cacheFile(const QString &path, const QSize &size)
{
	QMutexLocker lock(&g_cacheLock);
	if (g_cacheDir.isEmpty())
		return QString();
	QFileInfo fi(path);
	// The file's size and time in the key: a retagged track gets its new art.
	const QByteArray key = path.toUtf8() + '|' + QByteArray::number(fi.size()) + '|' +
			       QByteArray::number(fi.lastModified().toSecsSinceEpoch()) + '|' +
			       QByteArray::number(size.width()) + 'x' + QByteArray::number(size.height());
	const QByteArray hash = QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex();
	return g_cacheDir + QLatin1Char('/') + QString::fromLatin1(hash.left(2)) + QLatin1Char('/') +
	       QString::fromLatin1(hash.mid(2)) + QStringLiteral(".jpg");
}

static QImage decode(const albumart_t &art, const QSize &want)
{
	QByteArray bytes = QByteArray::fromRawData(reinterpret_cast<const char *>(art.data), (qsizetype)art.size);
	QBuffer buf(&bytes);
	buf.open(QIODevice::ReadOnly);
	QImageReader reader(&buf);
	// Scaled while decoding where the format allows (JPEG decodes at 1/2, 1/4,
	// 1/8 for free): a 3000-pixel cover never becomes 36 MB of pixels.
	if (want.isValid()) {
		QSize s = reader.size();
		if (s.isValid()) {
			s.scale(want, Qt::KeepAspectRatioByExpanding);
			reader.setScaledSize(s);
		}
	}
	QImage img = reader.read();
	if (albumart_faulted(&art))
		return QImage();
	return img;
}

// What stands for "no picture": transparent, so the placeholder under the
// image shows. (A null image makes Qt warn for every row without a cover.)
static QImage none()
{
	QImage img(1, 1, QImage::Format_ARGB32_Premultiplied);
	img.fill(Qt::transparent);
	return img;
}

// Tracks and folders that turned out to have no picture, by request id (the
// id carries the library revision, so a rescan asks again): scrolling back
// over them must not read their tags again. Image requests come from Qt's
// loader threads.
static QMutex missLock;
static QSet<QString> misses;

QImage ArtProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
	{
		QMutexLocker l(&missLock);
		if (misses.contains(id)) {
			if (size)
				*size = QSize(1, 1);
			return none();
		}
	}
	QString path = QUrl::fromPercentEncoding(id.section(QLatin1Char('#'), 0, 0).toLatin1());
	const QSize want = requestedSize.isValid() ? requestedSize : QSize(480, 480);

	const QString cached = cacheFile(path, want);
	if (!cached.isEmpty()) {
		QImage img(cached);
		if (!img.isNull()) {
			if (size)
				*size = img.size();
			return img;
		}
	}

	QImage img;
	const QByteArray p = path.toUtf8();
	const bool dir = QFileInfo(path).isDir();
	for (int i = 0; img.isNull() && i < 2; i++) {
		albumart_t art{};
		const bool found = dir ? albumart_load_dir_candidate(p.constData(), i, &art)
				       : albumart_load_candidate(p.constData(), i, &art);
		if (!found)
			continue;
		img = decode(art, want);
		albumart_free(&art);
	}
	if (img.isNull()) {
		QMutexLocker l(&missLock);
		if (misses.size() > 4096)
			misses.clear();
		misses.insert(id);
		if (size)
			*size = QSize(1, 1);
		return none();
	}
	if (img.width() > want.width() || img.height() > want.height())
		img = img.scaled(want, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
	if (!cached.isEmpty()) {
		QDir().mkpath(QFileInfo(cached).path());
		const QString part = cached + QStringLiteral(".part");
		if (img.convertToFormat(QImage::Format_RGB32).save(part, "JPEG", 88))
			QFile::rename(part, cached);
		else
			QFile::remove(part);
	}
	if (size)
		*size = img.size();
	return img;
}
