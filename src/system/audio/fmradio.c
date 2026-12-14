#include "fmradio.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "src/system/audio/alsa-controls.h"

#define RADIO_NODE "/dev/radio0"
#define TUNER_SWITCH "Tuner Playback Switch"

// What the Si4708 reports with TUNER_CAP_LOW; replaced by what the tuner says.
static double unit_hz = 62.5;
static int band_low_khz = 76000;
static int band_high_khz = 108000;
static int raster_khz = 50; // the driver's default, until its parameter says otherwise

// The tuner's ioctls can block: a seek for seconds by design, and on the
// NW-A45, where the driver polls for the end of a tune rather than taking an
// interrupt, a plain tune for its whole 3 s timeout as well. So nothing that
// tunes runs on the GUI thread. One worker does it, one command at a time,
// and the GUI only ever posts the latest wish: a tune posted while another is
// running replaces any tune still waiting, so holding "+" ends on the last
// frequency asked for instead of a queue of them.
//
// The descriptor keeps the tuner powered. It is the GUI thread's, but while
// the worker is inside an ioctl on it the worker holds it, and if the radio
// was switched off meanwhile it is the worker that closes it.
typedef enum { CMD_NONE, CMD_TUNE, CMD_SEEK } cmd_t;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
static bool worker_started;
static cmd_t pending = CMD_NONE; // under lock
static int pending_khz;			 // under lock
static bool pending_up;			 // under lock
static bool worker_busy;		 // under lock: inside an ioctl on worker_fd
static int worker_fd = -1;		 // under lock: the descriptor that ioctl is on
static bool close_after;		 // under lock: the radio went off during it

static int radio_fd = -1;
static atomic_bool radio_on;
static atomic_bool seeking; // a seek waiting or running
static atomic_bool busy;	// any command waiting or running
static atomic_int current_khz = 94000;

static int khz_from_units(unsigned units) { return (int)(units * unit_hz / 1000.0 + 0.5); }

static unsigned units_from_khz(int khz) { return (unsigned)(khz * 1000.0 / unit_hz + 0.5); }

static int clamp_khz(int khz) {
	if (khz < band_low_khz) {
		khz = band_low_khz;
	}
	if (khz > band_high_khz) {
		khz = band_high_khz;
	}
	// The raster, from the bottom of the band.
	int steps = (khz - band_low_khz + raster_khz / 2) / raster_khz;
	return band_low_khz + steps * raster_khz;
}

// The band and the unit, from the tuner itself.
static void read_band(int fd) {
	struct v4l2_tuner t;
	memset(&t, 0, sizeof(t));
	if (ioctl(fd, VIDIOC_G_TUNER, &t) < 0) {
		return;
	}
	unit_hz = (t.capability & V4L2_TUNER_CAP_LOW) ? 62.5 : 62500.0;
	if (t.rangehigh > t.rangelow) {
		band_low_khz = khz_from_units(t.rangelow);
		band_high_khz = khz_from_units(t.rangehigh);
	}
}

static int read_khz(int fd) {
	struct v4l2_frequency f;
	memset(&f, 0, sizeof(f));
	if (ioctl(fd, VIDIOC_G_FREQUENCY, &f) < 0) {
		return -1;
	}
	return khz_from_units(f.frequency);
}

static void do_tune(int fd, int khz) {
	struct v4l2_frequency f;
	memset(&f, 0, sizeof(f));
	f.tuner = 0;
	f.type = V4L2_TUNER_RADIO;
	f.frequency = units_from_khz(khz);
	if (ioctl(fd, VIDIOC_S_FREQUENCY, &f) < 0) {
		// The si470x driver says so when the tune-complete bit does not come,
		// with the frequency already written: what is read back is the truth.
		printf("fmradio: tune to %d kHz: %s\n", khz, strerror(errno));
	}
}

static void do_seek(int fd, bool up) {
	struct v4l2_hw_freq_seek s;
	memset(&s, 0, sizeof(s));
	s.tuner = 0;
	s.type = V4L2_TUNER_RADIO;
	s.seek_upward = up ? 1 : 0;
	s.wrap_around = 1;
	int ret = ioctl(fd, VIDIOC_S_HW_FREQ_SEEK, &s);
	if (ret < 0 && errno == EINVAL) {
		// A tuner that cannot wrap: seek to the end of the band instead.
		s.wrap_around = 0;
		ret = ioctl(fd, VIDIOC_S_HW_FREQ_SEEK, &s);
	}
	if (ret < 0) {
		// ENODATA: nothing found, or the driver missed the end of the seek;
		// EAGAIN: the tuner gave up. It is left where the seek stopped.
		printf("fmradio: seek %s: %s\n", up ? "up" : "down", strerror(errno));
	}
}

static void *worker_main(void *arg) {
	(void)arg;
	pthread_mutex_lock(&lock);
	for (;;) {
		while (pending == CMD_NONE) {
			atomic_store(&busy, false);
			pthread_cond_wait(&wake, &lock);
		}
		cmd_t cmd = pending;
		int khz = pending_khz;
		bool up = pending_up;
		pending = CMD_NONE;
		worker_fd = radio_fd;
		worker_busy = true;
		pthread_mutex_unlock(&lock);

		if (cmd == CMD_TUNE) {
			do_tune(worker_fd, khz);
		} else {
			do_seek(worker_fd, up);
		}
		int now = read_khz(worker_fd);
		if (cmd == CMD_SEEK) {
			printf("fmradio: seek %s ended at %d kHz\n", up ? "up" : "down", now);
		}

		pthread_mutex_lock(&lock);
		// A tune posted meanwhile has already put its own frequency up.
		if (now > 0 && pending != CMD_TUNE) {
			atomic_store(&current_khz, now);
		}
		if (cmd == CMD_SEEK) {
			atomic_store(&seeking, pending == CMD_SEEK);
		}
		if (close_after) {
			close(worker_fd);
			close_after = false;
		}
		worker_busy = false;
		worker_fd = -1;
	}
	return NULL;
}

// Under lock.
static bool post(cmd_t cmd, int khz, bool up) {
	if (!worker_started) {
		pthread_t thread;
		if (pthread_create(&thread, NULL, worker_main, NULL) != 0) {
			return false;
		}
		pthread_detach(thread);
		worker_started = true;
	}
	pending = cmd;
	pending_khz = khz;
	pending_up = up;
	atomic_store(&busy, true);
	pthread_cond_signal(&wake);
	return true;
}

// V4L2 has no way to ask for the channel spacing; the si470x driver takes it
// as a module parameter, readable in sysfs: 0 is 200 kHz, 1 is 100, 2 is 50.
static void read_raster(void) {
	FILE *f = fopen("/sys/module/radio_si470x_common/parameters/space", "r");
	if (!f) {
		return;
	}
	int space = -1;
	if (fscanf(f, "%d", &space) == 1) {
		static const int KHZ[] = {200, 100, 50};
		if (space >= 0 && space <= 2) {
			raster_khz = KHZ[space];
		}
	}
	fclose(f);
}

int fmradio_raster_khz(void) { return raster_khz; }

bool fmradio_available(void) {
	static int answer = -1;
	if (answer < 0) {
		answer = 0;
#ifdef HOST_BUILD
		return false; // never the developer's own sound card
#endif
		// A player killed with the radio on (S90sonix stop is a SIGTERM,
		// which nothing catches) leaves the tuner on the headphones and the
		// amplifier up: the next run starts by switching it off.
		alsa_set_control(TUNER_SWITCH, 0);
		int fd = open(RADIO_NODE, O_RDONLY | O_CLOEXEC);
		if (fd >= 0) {
			read_band(fd);
			read_raster();
			close(fd);
			answer = 1;
		} else {
			printf("fmradio: %s: %s\n", RADIO_NODE, strerror(errno));
		}
	}
	return answer != 0;
}

bool fmradio_start(int khz) {
	if (atomic_load(&radio_on)) {
		return true;
	}
	// A descriptor a command of the last session still holds is closed by the
	// worker when that command ends; this one is new, and the tune below waits
	// behind it.
	radio_fd = open(RADIO_NODE, O_RDONLY | O_CLOEXEC);
	if (radio_fd < 0) {
		printf("fmradio: %s: %s\n", RADIO_NODE, strerror(errno));
		return false;
	}
	read_band(radio_fd);
	atomic_store(&radio_on, true);
	fmradio_tune(khz);

	int err = alsa_set_control(TUNER_SWITCH, 1);
	printf("fmradio: on at %d kHz%s\n", atomic_load(&current_khz), err < 0 ? " (no tuner switch on the card)" : "");
	return true;
}

void fmradio_stop(void) {
	if (!atomic_load(&radio_on)) {
		return;
	}
	alsa_set_control(TUNER_SWITCH, 0);
	atomic_store(&radio_on, false);

	pthread_mutex_lock(&lock);
	pending = CMD_NONE; // nothing more for this descriptor
	atomic_store(&seeking, false);
	if (worker_busy && worker_fd == radio_fd) {
		close_after = true; // the worker is in an ioctl on it: it closes it
	} else {
		close(radio_fd);
	}
	pthread_mutex_unlock(&lock);
	radio_fd = -1;
	printf("fmradio: off\n");
}

bool fmradio_is_on(void) { return atomic_load(&radio_on); }

int fmradio_min_khz(void) { return band_low_khz; }

int fmradio_max_khz(void) { return band_high_khz; }

int fmradio_khz(void) { return atomic_load(&current_khz); }

bool fmradio_tune(int khz) {
	if (!atomic_load(&radio_on) || atomic_load(&seeking)) {
		return false;
	}
	khz = clamp_khz(khz);
	pthread_mutex_lock(&lock);
	bool ok = post(CMD_TUNE, khz, false);
	pthread_mutex_unlock(&lock);
	if (ok) {
		atomic_store(&current_khz, khz); // shown at once; corrected when read back
	}
	return ok;
}

bool fmradio_seek(bool up) {
	if (!atomic_load(&radio_on) || atomic_load(&seeking)) {
		return false;
	}
	pthread_mutex_lock(&lock);
	bool ok = post(CMD_SEEK, 0, up);
	if (ok) {
		atomic_store(&seeking, true);
	}
	pthread_mutex_unlock(&lock);
	return ok;
}

bool fmradio_seeking(void) { return atomic_load(&seeking); }

bool fmradio_busy(void) { return atomic_load(&busy); }

bool fmradio_signal(int *percent, bool *stereo) {
	// Not while the worker is in an ioctl: the driver serialises them, and
	// this would wait out the seek or the tune on the GUI thread.
	if (!atomic_load(&radio_on) || atomic_load(&busy)) {
		return false;
	}
	struct v4l2_tuner t;
	memset(&t, 0, sizeof(t));
	if (ioctl(radio_fd, VIDIOC_G_TUNER, &t) < 0) {
		return false;
	}
	// 0..65535, of which the si470x driver uses up to the RSSI's 75 dBuV.
	*percent = (int)((t.signal * 100u + 32767u) / 65535u);
	*stereo = (t.rxsubchans & V4L2_TUNER_SUB_STEREO) != 0;
	return true;
}
