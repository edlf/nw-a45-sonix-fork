#include "btreceiverctl.h"

#include "app.h"
#include "registry.h"

#include <QQmlEngine>
#include <QVariantMap>

extern "C" {
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/bluetooth/btreceiver.h"
}

#include <strings.h>

SONIX_QML_REGISTER(btreceiver,
		   [] { qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "BtReceiver", BtReceiver::instance()); })

namespace {
const int POLL_MS = 500;
const int POLL_DARK_MS = 2000;
}

BtReceiver *BtReceiver::instance()
{
	static BtReceiver *r = new BtReceiver;
	return r;
}

BtReceiver::BtReceiver()
{
	m_poll.setInterval(POLL_MS);
	connect(&m_poll, &QTimer::timeout, this, [this] { poll(false); });
	// With the screen dark nothing is drawn, but a sender that connects still
	// has to be received from: slowed, not stopped.
	connect(App::instance(), &App::renderingChanged, this,
		[this] { m_poll.setInterval(App::instance()->rendering() ? POLL_MS : POLL_DARK_MS); });
}

void BtReceiver::open()
{
	if (m_open)
		return;
	m_open = true;
	// The A2DP sink exists only while the page is open: a phone connects to
	// it from here on.
	bluetooth_set_receiver_profile(true);
	// Arriving is the switch: there is nothing else the page does.
	m_startedFor.clear();
	startIfSender();
	poll(true);
	m_poll.start();
}

void BtReceiver::close()
{
	if (!m_open)
		return;
	m_open = false;
	m_poll.stop();
	// Every way out ends the mode: the device is never left holding a stream
	// nobody can see.
	btreceiver_stop();
	bluetooth_set_receiver_profile(false);
	poll(true);
}

// Starts the mode when a sender is connected and the mode is not running --
// on arrival, and for a sender that connects while the page is open.
void BtReceiver::startIfSender()
{
	if (!m_open || btreceiver_is_active())
		return;
	char mac[24];
	if (!bluetooth_receiver_device(mac, sizeof(mac), nullptr, 0)) {
		m_startedFor.clear();
		return;
	}
	btreceiver_state_t st;
	btreceiver_get_state(&st);
	const QString sender = QString::fromUtf8(mac);
	if (st.error[0] && sender == m_startedFor)
		return;
	m_startedFor = sender;
	btreceiver_start();
}

void BtReceiver::poll(bool force)
{
	startIfSender();

	btreceiver_state_t st;
	btreceiver_get_state(&st);
	// The codec can be renegotiated mid-stream, the sender's metadata has its
	// own counter, and the stream falling silent has none (nothing runs when
	// frames stop): all of them count.
	const unsigned now = btreceiver_serial() + bluetooth_devices_serial() + bluetooth_receiver_stream_serial() +
			     (st.streaming ? 1u : 0u);
	if (!force && now == m_serial)
		return;
	m_serial = now;

	char name[BT_NAME_MAX] = "";
	m_hasSource = bluetooth_receiver_device(nullptr, 0, name, sizeof(name));
	m_active = st.active;
	m_streaming = st.streaming;
	m_error = QString::fromUtf8(st.error);
	// Not active: the source asked now, not the name the mode last ran with
	// -- that is a phone that has gone.
	m_device = (st.active || st.error[0]) ? QString::fromUtf8(st.device)
					      : (m_hasSource ? QString::fromUtf8(name) : QString());
	m_codec = QString::fromUtf8(st.codec);
	m_rate = (int)st.sample_rate;

	bt_track_t track;
	if (st.active && st.streaming && bluetooth_receiver_track(&track) && track.title[0]) {
		m_title = QString::fromUtf8(track.title);
		m_artist = QString::fromUtf8(track.artist);
		m_album = QString::fromUtf8(track.album);
	} else {
		m_title.clear();
		m_artist.clear();
		m_album.clear();
	}
	emit changed();
}

QVariantList BtReceiver::codecs() const
{
	char offered[BT_MAX_CODECS][BT_CODEC_MAX];
	char selected[BT_CODEC_MAX] = "";
	const int count = bluetooth_receiver_codecs(offered, BT_MAX_CODECS, selected, sizeof(selected));
	QVariantList list;
	for (int i = 0; i < count; i++) {
		offered[i][BT_CODEC_MAX - 1] = '\0';
		list.append(QVariantMap {
			{ QStringLiteral("name"), QString::fromUtf8(offered[i]) },
			{ QStringLiteral("selected"), selected[0] && strcasecmp(selected, offered[i]) == 0 },
		});
	}
	return list;
}

void BtReceiver::setCodec(const QString &codec)
{
	if (!codec.isEmpty())
		bluetooth_receiver_set_codec(codec.toUtf8().constData());
}
