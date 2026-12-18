// Qt Quick spike for the Sonix Player port: a long "All tracks" list with
// album-art thumbnails, to measure what the Mali-450 (lima, GLES2) does with
// Qt Quick's scene graph on the NW-A45.
//
//   qt-spike [--rows N] [--auto SECONDS]
//
// Prints a line a second: frames drawn, CPU use of this process and of the
// whole system, resident memory. --auto flicks the list up and down by
// itself for SECONDS, then waits 3 s untouched (nothing should be drawn) and
// exits with a summary.

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QLinearGradient>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickImageProvider>
#include <QQuickWindow>
#include <QTimer>

#include <cstdio>
#include <unistd.h>

static QElapsedTimer g_start;

// Tracks, albums, artists: made up, but with the lengths of real tags.
class TrackModel : public QAbstractListModel {
	Q_OBJECT
public:
	enum Roles { TitleRole = Qt::UserRole + 1, ArtistRole, AlbumRole, DurationRole };

	explicit TrackModel(int rows, QObject *parent = nullptr)
		: QAbstractListModel(parent), m_rows(rows) {}

	int rowCount(const QModelIndex &parent = {}) const override
	{
		return parent.isValid() ? 0 : m_rows;
	}

	QVariant data(const QModelIndex &index, int role) const override
	{
		static const char *const words[] = {
			"Midnight", "Glass", "River", "Echoes", "Static", "Northern",
			"Lights", "Paper", "Satellite", "Golden", "Hours", "Velvet",
			"Signal", "Harbour", "Summer", "Ghosts", "Telephone", "Avenue",
		};
		static const int nwords = sizeof(words) / sizeof(words[0]);
		const int i = index.row();
		const int album = i / 12;
		switch (role) {
		case TitleRole:
			return QStringLiteral("%1 %2 %3").arg(words[i % nwords],
				words[(i * 7 + 3) % nwords], words[(i * 13 + 5) % nwords]);
		case ArtistRole:
			return QStringLiteral("The %1 %2").arg(words[(album * 5) % nwords],
				words[(album * 11 + 1) % nwords]);
		case AlbumRole:
			return album;
		case DurationRole: {
			const int s = 150 + (i * 37) % 240;
			return QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
		}
		}
		return {};
	}

	QHash<int, QByteArray> roleNames() const override
	{
		return { { TitleRole, "title" }, { ArtistRole, "artist" },
			 { AlbumRole, "album" }, { DurationRole, "duration" } };
	}

private:
	int m_rows;
};

// Album art: a gradient per album, drawn on the CPU like a decoded JPEG
// would arrive, so that scrolling uploads new textures as the real list will.
class ArtProvider : public QQuickImageProvider {
public:
	ArtProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

	QImage requestImage(const QString &id, QSize *size, const QSize &requested) override
	{
		const int n = id.toInt();
		const QSize sz = requested.isValid() ? requested : QSize(128, 128);
		QImage img(sz, QImage::Format_RGB32);
		QPainter p(&img);
		QLinearGradient g(0, 0, sz.width(), sz.height());
		g.setColorAt(0, QColor::fromHsv((n * 47) % 360, 160, 220));
		g.setColorAt(1, QColor::fromHsv((n * 47 + 120) % 360, 200, 90));
		p.fillRect(img.rect(), g);
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(255, 255, 255, 60));
		p.drawEllipse(QPointF(sz.width() * 0.65, sz.height() * 0.4), sz.width() * 0.3,
			      sz.height() * 0.3);
		p.end();
		if (size)
			*size = sz;
		return img;
	}
};

struct CpuTimes {
	unsigned long long proc = 0;		// this process, clock ticks
	unsigned long long busy = 0, total = 0;	// whole system
};

static CpuTimes read_cpu()
{
	CpuTimes t;
	QFile f(QStringLiteral("/proc/self/stat"));
	if (f.open(QIODevice::ReadOnly)) {
		const QByteArray s = f.readAll();
		// Fields after the ")" of the command name: 3 = state ... 14 = utime.
		const QList<QByteArray> v = s.mid(s.lastIndexOf(')') + 2).split(' ');
		if (v.size() > 12)
			t.proc = v[11].toULongLong() + v[12].toULongLong();
	}
	QFile st(QStringLiteral("/proc/stat"));
	if (st.open(QIODevice::ReadOnly)) {
		const QList<QByteArray> v = st.readLine().simplified().split(' ');
		for (int i = 1; i < v.size(); i++) {
			const unsigned long long x = v[i].toULongLong();
			t.total += x;
			if (i != 4 && i != 5) // idle, iowait
				t.busy += x;
		}
	}
	return t;
}

static long rss_kib()
{
	QFile f(QStringLiteral("/proc/self/statm"));
	if (!f.open(QIODevice::ReadOnly))
		return 0;
	const QList<QByteArray> v = f.readAll().split(' ');
	return v.size() > 1 ? v[1].toLong() * (sysconf(_SC_PAGESIZE) / 1024) : 0;
}

class Stats : public QObject {
	Q_OBJECT
	Q_PROPERTY(int fps READ fps NOTIFY fpsChanged)
public:
	explicit Stats(int autoSecs) : m_autoSecs(autoSecs)
	{
		m_hz = sysconf(_SC_CLK_TCK);
		m_ncpu = sysconf(_SC_NPROCESSORS_ONLN);
	}

	void attach(QQuickWindow *win)
	{
		connect(win, &QQuickWindow::frameSwapped, this, [this] {
			if (!m_firstFrame) {
				m_firstFrame = true;
				std::printf("first frame %lld ms after start\n",
					    (long long)g_start.elapsed());
			}
			m_frames++;
		});
		m_last = read_cpu();
		connect(&m_timer, &QTimer::timeout, this, &Stats::tick);
		m_timer.start(1000);
	}

	int fps() const { return m_fps; }

signals:
	void fpsChanged();

private:
	void tick()
	{
		const CpuTimes now = read_cpu();
		const double secs = 1.0;
		const double proc = 100.0 * (now.proc - m_last.proc) / m_hz / secs;
		const double sys = now.total > m_last.total
			? 100.0 * (now.busy - m_last.busy) / (now.total - m_last.total) : 0;
		m_last = now;
		m_fps = m_frames;
		m_frames = 0;
		emit fpsChanged();
		std::printf("fps %3d  cpu %5.1f%% (of one core)  system %5.1f%% (of %d)  rss %ld KiB\n",
			    m_fps, proc, sys, m_ncpu, rss_kib());
		std::fflush(stdout);

		if (m_autoSecs <= 0)
			return;
		m_sec++;
		if (m_sec <= m_autoSecs) {
			m_sumFps += m_fps;
			m_sumProc += proc;
			m_sumSys += sys;
			if (m_fps < m_minFps)
				m_minFps = m_fps;
			if (m_sec == m_autoSecs)
				emit autoDone();
		} else {
			m_idleFrames += m_fps;
			if (m_sec == m_autoSecs + 3) {
				std::printf("\nSUMMARY flicking %d s: fps avg %.1f min %d, cpu %.1f%% of one core, "
					    "system %.1f%%; idle 3 s: %d frames drawn; rss %ld KiB\n",
					    m_autoSecs, m_sumFps / m_autoSecs, m_minFps,
					    m_sumProc / m_autoSecs, m_sumSys / m_autoSecs, m_idleFrames,
					    rss_kib());
				std::fflush(stdout);
				QGuiApplication::quit();
			}
		}
	}

signals:
	void autoDone();

private:
	QTimer m_timer;
	CpuTimes m_last;
	long m_hz = 100;
	long m_ncpu = 1;
	int m_frames = 0, m_fps = 0;
	bool m_firstFrame = false;
	int m_autoSecs, m_sec = 0, m_minFps = 1000, m_idleFrames = 0;
	double m_sumFps = 0, m_sumProc = 0, m_sumSys = 0;
};

int main(int argc, char **argv)
{
	g_start.start();
	QGuiApplication app(argc, argv);

	int rows = 5000, autoSecs = 0;
	const QStringList args = app.arguments();
	for (int i = 1; i < args.size(); i++) {
		if (args[i] == QLatin1String("--rows") && i + 1 < args.size())
			rows = args[++i].toInt();
		else if (args[i] == QLatin1String("--auto") && i + 1 < args.size())
			autoSecs = args[++i].toInt();
	}

	TrackModel model(rows);
	QQmlApplicationEngine engine;
	engine.addImageProvider(QStringLiteral("art"), new ArtProvider);
	engine.rootContext()->setContextProperty(QStringLiteral("trackModel"), &model);
	engine.rootContext()->setContextProperty(QStringLiteral("autoFlick"), autoSecs > 0);
	Stats stats(autoSecs);
	engine.rootContext()->setContextProperty(QStringLiteral("stats"), &stats);
	QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
			 [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
	engine.loadFromModule("Spike", "Main");
	if (engine.rootObjects().isEmpty())
		return 1;

	auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
	stats.attach(win);
	QObject::connect(&stats, &Stats::autoDone, win, [win] {
		QMetaObject::invokeMethod(win, "stopFlicking");
	});
	QObject::connect(win, &QQuickWindow::sceneGraphInitialized, win, [win] {
		std::printf("scene graph: %s\n",
			    win->rendererInterface()->graphicsApi() == QSGRendererInterface::OpenGL
				    ? "OpenGL (ES)" : "other");
	}, Qt::DirectConnection);

	return app.exec();
}

#include "main.moc"
