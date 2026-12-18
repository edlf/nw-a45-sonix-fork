#include "coverart.h"

#include "app.h"
#include "artprovider.h"
#include "player.h"
#include "registry.h"

#include <QImage>
#include <QQmlEngine>
#include <QThreadPool>
#include <QUrl>

#include <cstring>

extern "C" {
#include "src/system/library/albumart.h"
#include "src/system/playback/playlist.h"
}

// ---------------------------------------------------------------------------
// The sleeve's colour, as the LVGL cover code works it out (cover.c).
//
// A page painted in a sleeve's colour cannot take the plain average: a
// yellow and blue sleeve averages to a grey-olive that is neither. So the
// colours are sorted into families of hue (three neighbouring bins of 15
// degrees), each pixel voting with its saturation, and the darkest of the
// strong families is taken (the player is a dark page). A sleeve with no
// colour worth sorting falls back to the average weighted by distance from
// grey. The result is then stretched to full strength, for marks drawn over
// a dark backdrop; a near-grey answer comes back a warm white.
// ---------------------------------------------------------------------------

namespace {

const int TONE_BINS = 24;
const int TONE_FAMILY_SAT = 64;
const int TONE_FAMILY_DARK = 24;
const int TONE_FAMILY_SPREAD = 10;
const int TONE_FAMILIES = TONE_BINS / 3;
const unsigned TONE_CHROMA_FLOOR = 14;
const quint32 TONE_MONO = 0xF2EEE8; // barely warm white: light, not paint

struct Bin {
	quint64 r = 0, g = 0, b = 0, weight = 0, score = 0;
	unsigned count = 0;
};

unsigned hi3(unsigned r, unsigned g, unsigned b) { return r > g ? (r > b ? r : b) : (g > b ? g : b); }
unsigned lo3(unsigned r, unsigned g, unsigned b) { return r < g ? (r < b ? r : b) : (g < b ? g : b); }

int hueOf(unsigned r, unsigned g, unsigned b)
{
	const unsigned hi = hi3(r, g, b), lo = lo3(r, g, b);
	const int d = (int)(hi - lo);
	if (d == 0)
		return -1;
	int h;
	if (hi == r)
		h = ((int)g - (int)b) * 60 / d;
	else if (hi == g)
		h = 120 + ((int)b - (int)r) * 60 / d;
	else
		h = 240 + ((int)r - (int)g) * 60 / d;
	return (h % 360 + 360) % 360;
}

int lumaOf(unsigned r, unsigned g, unsigned b) { return (int)((r * 299 + g * 587 + b * 114) / 1000); }

int binDistance(int a, int b)
{
	const int d = a > b ? a - b : b - a;
	return d < TONE_BINS - d ? d : TONE_BINS - d;
}

bool weightedAverage(const QImage &img, unsigned *ro, unsigned *go, unsigned *bo)
{
	quint64 ar = 0, ag = 0, ab = 0, weight = 0;
	for (int y = 0; y < img.height(); y++) {
		const QRgb *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
		for (int x = 0; x < img.width(); x++) {
			const unsigned r = qRed(row[x]), g = qGreen(row[x]), b = qBlue(row[x]);
			// Distance from grey, and a little for being bright at all: a
			// sleeve that really is black and white still has to light
			// something.
			const unsigned k = (hi3(r, g, b) - lo3(r, g, b)) * 4 + hi3(r, g, b) / 8 + 1;
			ar += (quint64)r * k;
			ag += (quint64)g * k;
			ab += (quint64)b * k;
			weight += k;
		}
	}
	if (!weight)
		return false;
	*ro = (unsigned)(ar / weight);
	*go = (unsigned)(ag / weight);
	*bo = (unsigned)(ab / weight);
	return true;
}

// The family's colour for a dark page (COVER_PAGE_LIGHT_FROM does not come
// into it: the player is always on a dark backdrop).
bool pageTone(const QImage &img, unsigned *ro, unsigned *go, unsigned *bo)
{
	Bin bins[TONE_BINS];
	unsigned samples = 0;
	quint64 colour = 0;
	for (int y = 0; y < img.height(); y++) {
		const QRgb *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
		for (int x = 0; x < img.width(); x++) {
			const unsigned r = qRed(row[x]), g = qGreen(row[x]), b = qBlue(row[x]);
			const unsigned hi = hi3(r, g, b), lo = lo3(r, g, b);
			samples++;
			if (hi < (unsigned)TONE_FAMILY_DARK || hi - lo < (unsigned)TONE_FAMILY_SPREAD)
				continue;
			const unsigned sat = (hi - lo) * 256 / hi;
			if (sat < (unsigned)TONE_FAMILY_SAT)
				continue;
			Bin &bin = bins[hueOf(r, g, b) * TONE_BINS / 360];
			const unsigned k = (hi - lo) * 4 + hi / 8 + 1;
			bin.r += (quint64)r * k;
			bin.g += (quint64)g * k;
			bin.b += (quint64)b * k;
			bin.weight += k;
			bin.score += sat;
			bin.count++;
			colour += sat;
		}
	}
	if (!samples)
		return false;
	// A grey sleeve with a few coloured specks: the plain average describes
	// it better than any one family.
	if (colour * 8 < (quint64)samples * TONE_FAMILY_SAT)
		return weightedAverage(img, ro, go, bo);

	quint64 score[TONE_BINS];
	int best = 0;
	for (int i = 0; i < TONE_BINS; i++) {
		score[i] = bins[(i + TONE_BINS - 1) % TONE_BINS].score + bins[i].score + bins[(i + 1) % TONE_BINS].score;
		if (score[i] > score[best])
			best = i;
	}
	int picks[TONE_FAMILIES];
	int picked = 0;
	picks[picked++] = best;
	for (;;) {
		int next = -1;
		for (int i = 0; i < TONE_BINS; i++) {
			if (score[i] * 2 < score[best])
				continue;
			bool apart = true;
			for (int j = 0; j < picked; j++)
				if (binDistance(i, picks[j]) < 3)
					apart = false;
			if (apart && (next < 0 || score[i] > score[next]))
				next = i;
		}
		if (next < 0 || picked == TONE_FAMILIES)
			break;
		picks[picked++] = next;
	}
	int chosen = -1;
	for (int j = 0; j < picked; j++) {
		quint64 ar = 0, ag = 0, ab = 0, weight = 0;
		for (int d = -1; d <= 1; d++) {
			const Bin &bin = bins[(picks[j] + d + TONE_BINS) % TONE_BINS];
			ar += bin.r;
			ag += bin.g;
			ab += bin.b;
			weight += bin.weight;
		}
		if (!weight)
			continue;
		const unsigned fr = (unsigned)(ar / weight), fg = (unsigned)(ag / weight), fb = (unsigned)(ab / weight);
		const int fl = lumaOf(fr, fg, fb);
		if (chosen < 0 || fl < chosen) {
			*ro = fr;
			*go = fg;
			*bo = fb;
			chosen = fl;
		}
	}
	return chosen >= 0;
}

// Pulls a colour away from grey, keeping its hue (cover.c's tone_stretch).
quint32 stretch(unsigned r, unsigned g, unsigned b)
{
	unsigned hi = hi3(r, g, b), lo = lo3(r, g, b);
	if (hi - lo < TONE_CHROMA_FLOOR)
		return TONE_MONO;
	const unsigned reach = hi > 200 ? 200 : hi; // a dark average is not stretched to full
	r = lo + (r - lo) * 255 / (hi - lo) * reach / 200;
	g = lo + (g - lo) * 255 / (hi - lo) * reach / 200;
	b = lo + (b - lo) * 255 / (hi - lo) * reach / 200;
	r = qMin(r, 255u);
	g = qMin(g, 255u);
	b = qMin(b, 255u);
	// Lifted if it is still dark, so a black sleeve throws a faint light of
	// its own colour instead of a shadow.
	hi = hi3(r, g, b);
	if (hi > 0 && hi < 180) {
		r = r * 180 / hi;
		g = g * 180 / hi;
		b = b * 180 / hi;
	}
	return (r << 16) | (g << 8) | b;
}

// What the artwork IS, as one number, without decoding it: the size of the
// picture's bytes and a slice of each end. 0 for no artwork. Two tracks of
// a record carrying the same picture (embedded alike, or one cover.jpg) get
// the same number, a compilation with different pictures does not.
quint64 artId(const QString &path)
{
	albumart_t art{};
	const QByteArray p = path.toUtf8();
	// Whichever source would answer for the artwork: the embedded picture,
	// else a cover file in the folder.
	bool found = false;
	for (int i = 0; !found && i < ALBUMART_CANDIDATES; i++)
		found = albumart_load_candidate(p.constData(), i, &art);
	if (!found)
		return 0;
	quint64 h = 1469598103934665603ULL;
	auto mix = [&h](const uint8_t *d, size_t n) {
		for (size_t i = 0; i < n; i++) {
			h ^= d[i];
			h *= 1099511628211ULL;
		}
	};
	const size_t slice = 4096;
	const uint64_t size = art.size;
	mix(reinterpret_cast<const uint8_t *>(&size), sizeof(size));
	if (art.data && art.size) {
		mix(art.data, qMin(slice, art.size));
		if (art.size > slice)
			mix(art.data + art.size - slice, slice);
	}
	albumart_free(&art);
	return h ? h : 1;
}

QString providerId(const QString &path)
{
	return QString::fromLatin1(QUrl::toPercentEncoding(path));
}

} // namespace

CoverArt *CoverArt::instance()
{
	static CoverArt *c = new CoverArt;
	return c;
}

CoverArt::CoverArt()
{
	connect(Player::instance(), &Player::trackChanged, this, &CoverArt::trackChanged);
	// With the screen off nobody sees the next cover arrive: the decode
	// would be battery spent on a guess. Made when the screen comes back.
	connect(App::instance(), &App::renderingChanged, this, &CoverArt::prefetchNext);
	trackChanged();
}

void CoverArt::trackChanged()
{
	const QString path = Player::instance()->path();
	if (path == m_path)
		return; // the same track's text again (the artist line)
	m_path = path;
	const unsigned generation = ++m_generation;

	if (path.isEmpty()) {
		m_source.clear();
		m_tone = QColor();
		m_shownId = 0;
		m_settled = true;
		emit changed();
		return;
	}
	m_settled = false;
	emit changed();

	const quint64 shown = m_shownId;
	QThreadPool::globalInstance()->start([this, path, generation, shown] {
		const quint64 id = artId(path);
		QColor tone;
		bool cover = id != 0;
		if (cover && id != shown) {
			// A small copy through the provider, which keeps it on the card:
			// the next time this sleeve comes up its colour costs a read.
			ArtProvider provider;
			QSize size;
			const QImage img = provider.requestImage(providerId(path), &size, QSize(SAMPLE, SAMPLE))
						   .convertToFormat(QImage::Format_RGB32);
			cover = img.width() > 1;
			unsigned r, g, b;
			if (cover && pageTone(img, &r, &g, &b))
				tone = QColor::fromRgb(stretch(r, g, b));
		}
		QMetaObject::invokeMethod(
			this,
			[this, path, generation, id, cover, tone] {
				if (generation != m_generation)
					return; // a later track has been asked for
				m_settled = true;
				if (!cover) {
					m_source.clear();
					m_tone = QColor();
					m_shownId = 0;
				} else if (id != m_shownId) {
					// Different, or the first: up it goes, under a new URL.
					m_shownId = id;
					m_source = ArtProvider::trackUrl(path, ++m_rev);
					m_tone = tone;
				}
				// The same picture: the cover, the colour and everything
				// painted in it stay exactly as they are.
				emit changed();
				prefetchNext();
			},
			Qt::QueuedConnection);
	});
}

void CoverArt::requestTone(const QString &path)
{
	if (path.isEmpty())
		return;
	QThreadPool::globalInstance()->start([this, path] {
		ArtProvider provider;
		QSize size;
		const QImage img = provider.requestImage(providerId(path), &size, QSize(SAMPLE, SAMPLE))
					   .convertToFormat(QImage::Format_RGB32);
		QColor tone;
		unsigned r, g, b;
		if (img.width() > 1 && weightedAverage(img, &r, &g, &b))
			tone = QColor::fromRgb(stretch(r, g, b));
		QMetaObject::invokeMethod(this, [this, path, tone] { emit toneFound(path, tone); }, Qt::QueuedConnection);
	});
}

// The next track's sleeve, made and kept in the provider's cache while this
// one plays, so that skipping to it finds it ready.
void CoverArt::prefetchNext()
{
	if (!App::instance()->rendering() || m_path.isEmpty())
		return;
	char next[1024];
	if (!playlist_peek_auto(next, sizeof(next)))
		return;
	const QString path = QString::fromUtf8(next);
	if (path == m_path || path == m_prefetched)
		return;
	m_prefetched = path;
	QThreadPool::globalInstance()->start([path] {
		ArtProvider provider;
		QSize size;
		provider.requestImage(providerId(path), &size, QSize(SLEEVE, SLEEVE));
	});
}

SONIX_QML_REGISTER(coverart, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "CoverArt", CoverArt::instance());
})
