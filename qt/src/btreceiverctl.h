#pragma once

// Bluetooth receiver mode (`BtReceiver` in QML): the player as a pair of
// headphones for a phone or a computer (src/system/bluetooth/btreceiver.h).
//
// The mode belongs to its page: open() when the page comes on screen puts the
// A2DP sink up and starts receiving from whatever sender is connected (and
// from one that connects later); close() when it goes ends it.

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>

class BtReceiver : public QObject {
	Q_OBJECT
	// The mode is on and the capture thread is running.
	Q_PROPERTY(bool active READ active NOTIFY changed)
	// ...and frames are arriving.
	Q_PROPERTY(bool streaming READ streaming NOTIFY changed)
	// A sender is connected (whether or not the mode runs yet).
	Q_PROPERTY(bool hasSource READ hasSource NOTIFY changed)
	// The sender's name: the running mode's, or the connected source's.
	Q_PROPERTY(QString device READ device NOTIFY changed)
	Q_PROPERTY(QString codec READ codec NOTIFY changed)
	// Hz, 0 when not known.
	Q_PROPERTY(int sampleRate READ sampleRate NOTIFY changed)
	Q_PROPERTY(QString error READ error NOTIFY changed)
	// What the sender says it is playing; "" when it says nothing.
	Q_PROPERTY(QString title READ title NOTIFY changed)
	Q_PROPERTY(QString artist READ artist NOTIFY changed)
	Q_PROPERTY(QString album READ album NOTIFY changed)

public:
	static BtReceiver *instance();

	bool active() const { return m_active; }
	bool streaming() const { return m_streaming; }
	bool hasSource() const { return m_hasSource; }
	QString device() const { return m_device; }
	QString codec() const { return m_codec; }
	int sampleRate() const { return m_rate; }
	QString error() const { return m_error; }
	QString title() const { return m_title; }
	QString artist() const { return m_artist; }
	QString album() const { return m_album; }

	Q_INVOKABLE void open();
	Q_INVOKABLE void close();
	// The codecs the sender offered on the link that is up:
	// [{ name, selected }], empty when there is none.
	Q_INVOKABLE QVariantList codecs() const;
	Q_INVOKABLE void setCodec(const QString &codec);

signals:
	void changed();

private:
	BtReceiver();
	void poll(bool force);
	void startIfSender();

	QTimer m_poll;
	bool m_open = false;
	unsigned m_serial = (unsigned)-1;
	// The sender the mode was last started for. A start that ended in an
	// error is not tried again for the same one until it has gone away:
	// otherwise a failing stream would be restarted every half second.
	QString m_startedFor;

	bool m_active = false, m_streaming = false, m_hasSource = false;
	QString m_device, m_codec, m_error, m_title, m_artist, m_album;
	int m_rate = 0;
};
