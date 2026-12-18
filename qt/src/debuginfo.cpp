#include "debuginfo.h"

#include "registry.h"

#include <QVariantMap>
#include <QtQml>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <string>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

extern "C" {
#include "src/system/audio/alsa-controls.h"
#include "src/system/audio/fmradio.h"
#include "src/system/audio/usbdac.h"
}

namespace {

#define PSY "/sys/class/power_supply"
#define BATTERY PSY "/battery/"
#define CHARGER PSY "/bq24262-charger/"
#define DEBUGFS "/sys/kernel/debug"
#define REGMAP DEBUGFS "/regmap/"
#define AUXADC "/sys/bus/iio/devices/"
#define PCM_PARAMS "/proc/asound/card0/pcm0p/sub0/hw_params"

const QString DASH = QStringLiteral("—");

// The file's first line, without its newline. False when it cannot be read.
bool readText(const char *path, char *out, size_t size)
{
	out[0] = '\0';
	FILE *f = fopen(path, "re");
	if (!f)
		return false;
	const bool ok = fgets(out, (int)size, f) != nullptr;
	fclose(f);
	out[strcspn(out, "\r\n")] = '\0';
	return ok;
}

bool readLong(const char *path, long *out)
{
	char buf[32];
	if (!readText(path, buf, sizeof(buf)) || !buf[0])
		return false;
	char *end;
	errno = 0;
	*out = strtol(buf, &end, 10);
	return errno == 0 && end != buf;
}

// The chosen value of a "[a] b c" attribute (charge_behaviour).
QString readChoice(const char *path)
{
	char buf[96];
	if (!readText(path, buf, sizeof(buf)))
		return DASH;
	char *open = strchr(buf, '['), *close = open ? strchr(open, ']') : nullptr;
	if (open && close) {
		*close = '\0';
		return QString::fromUtf8(open + 1);
	}
	return QString::fromUtf8(buf);
}

// One register through regmap's debugfs "registers" file. Each line is
// "<addr>: <value>\n", padded to a fixed width, so a register is a pread at its
// line, and only that register is read from the chip -- the PMIC's map has
// 32768 of them. The line read back is checked against the address.
struct RegFile {
	const char *dev;
	bool probed = false;
	bool ok = false;
	int lineLen = 0;
	unsigned stride = 1;
};

void regProbe(RegFile *r)
{
	r->probed = true;
	r->ok = false;
	char path[96], buf[64];
	snprintf(path, sizeof(path), REGMAP "%s/registers", r->dev);
	const int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return;
	const ssize_t n = read(fd, buf, sizeof(buf) - 1);
	close(fd);
	if (n <= 0)
		return;
	buf[n] = '\0';
	char *nl = strchr(buf, '\n');
	if (!nl)
		return;
	r->lineLen = (int)(nl - buf) + 1;
	unsigned a0, a1, v;
	if (sscanf(buf, "%x: %x", &a0, &v) != 2 || sscanf(nl + 1, "%x: %x", &a1, &v) != 2 || a1 <= a0)
		return;
	r->stride = a1 - a0;
	r->ok = true;
}

bool regGet(RegFile *r, unsigned reg, unsigned *val)
{
	if (!r->probed)
		regProbe(r);
	if (!r->ok || reg % r->stride)
		return false;
	char path[96], buf[32];
	snprintf(path, sizeof(path), REGMAP "%s/registers", r->dev);
	const int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return false;
	const ssize_t n = pread(fd, buf, (size_t)r->lineLen, (off_t)(reg / r->stride) * r->lineLen);
	close(fd);
	if (n != r->lineLen || (size_t)n >= sizeof(buf))
		return false;
	buf[n] = '\0';
	unsigned addr;
	return sscanf(buf, "%x: %x", &addr, val) == 2 && addr == reg;
}

RegFile chargerRegs { "2-006b" };
RegFile codecRegs { "0-004e" };
RegFile pmicRegs { "1000d000.pwrap" };

// regmap's files live in debugfs, which the root filesystem does not mount.
void ensureDebugfs()
{
	struct stat st;
	if (stat(REGMAP, &st) == 0)
		return;
	if (mount("debugfs", DEBUGFS, "debugfs", 0, nullptr) != 0 && errno != EBUSY)
		fprintf(stderr, "debugpage: mount debugfs: %s\n", strerror(errno));
	chargerRegs.probed = codecRegs.probed = pmicRegs.probed = false;
}

// The MT6323's AUXADC as iio:deviceN, found by name once.
std::string auxadcDir;

void findAuxadc()
{
	auxadcDir.clear();
	DIR *d = opendir(AUXADC);
	if (!d)
		return;
	while (dirent *e = readdir(d)) {
		char path[160], name[48];
		snprintf(path, sizeof(path), AUXADC "%.60s/name", e->d_name);
		if (readText(path, name, sizeof(name)) && strcmp(name, "mt6323-auxadc") == 0) {
			auxadcDir = std::string(AUXADC) + e->d_name + "/";
			break;
		}
	}
	closedir(d);
}

// A channel in mV: raw x scale.
bool auxadcMv(int channel, double *mv)
{
	if (auxadcDir.empty())
		return false;
	char path[200], buf[32];
	long raw;
	snprintf(path, sizeof(path), "%sin_voltage%d_raw", auxadcDir.c_str(), channel);
	if (!readLong(path, &raw))
		return false;
	snprintf(path, sizeof(path), "%sin_voltage%d_scale", auxadcDir.c_str(), channel);
	if (!readText(path, buf, sizeof(buf)))
		return false;
	*mv = (double)raw * strtod(buf, nullptr);
	return true;
}

// The MT6323 AUXADC channels, by the IIO channel number.
const struct {
	int channel;
	const char *name;
} ADC_CHANNELS[] = {
	{ 7, "BATSNS (battery)" }, { 6, "ISENSE" }, { 4, "VCDT (charger in)" }, { 5, "BATON1 (battery NTC)" },
	{ 2, "BAT_TEMP" }, { 3, "CHIP_TEMP" }, { 0, "BATON2" }, { 1, "CH6" }, { 8, "ACCDET" },
};

// The regulators, found when the page opens: some appear only once their
// module loads. { directory, name }
std::vector<std::pair<std::string, QString>> regulators;

void findRegulators()
{
	regulators.clear();
	std::vector<std::string> dirs;
	if (DIR *d = opendir("/sys/class/regulator")) {
		while (dirent *e = readdir(d))
			if (strncmp(e->d_name, "regulator.", 10) == 0)
				dirs.emplace_back(e->d_name);
		closedir(d);
	}
	std::sort(dirs.begin(), dirs.end(), [](const std::string &a, const std::string &b) {
		return atoi(a.c_str() + 10) < atoi(b.c_str() + 10);
	});
	for (const std::string &dir : dirs) {
		char name[48];
		const std::string path = "/sys/class/regulator/" + dir + "/name";
		if (!readText(path.c_str(), name, sizeof(name)) || strcmp(name, "regulator-dummy") == 0)
			continue;
		regulators.emplace_back(dir, QString::fromUtf8(name));
	}
}

struct Rows {
	QVariantList list;
	void heading(const char *key)
	{
		QVariantMap m;
		m[QStringLiteral("heading")] = QString::fromLatin1(key);
		list << m;
	}
	void row(const QString &name, const QString &value)
	{
		QVariantMap m;
		m[QStringLiteral("heading")] = QString();
		m[QStringLiteral("name")] = name;
		m[QStringLiteral("value")] = value;
		list << m;
	}
	void row(const char *name, const QString &value) { row(QString::fromUtf8(name), value); }
};

QString psyValue(const char *path, long div, const char *unit)
{
	long v;
	return readLong(path, &v) ? QStringLiteral("%1 %2").arg(v / div).arg(QLatin1String(unit)) : DASH;
}

QString psyText(const char *path)
{
	char text[48];
	return readText(path, text, sizeof(text)) && text[0] ? QString::fromUtf8(text) : DASH;
}

void charger(Rows &r)
{
	r.heading("debug_charger");
	r.row("Status", psyText(BATTERY "status"));
	r.row("Health", psyText(BATTERY "health"));
	r.row("Capacity", psyValue(BATTERY "capacity", 1, "%"));
	r.row("Battery voltage", psyValue(BATTERY "voltage_now", 1000, "mV"));
	long v;
	r.row("Input", readLong(CHARGER "online", &v) ? QString::fromLatin1(v ? "USB" : "None") : DASH);
	r.row("Input current limit", psyValue(CHARGER "input_current_limit", 1000, "mA"));
	r.row("Charge current", psyValue(BATTERY "constant_charge_current", 1000, "mA"));
	r.row("Charge voltage", psyValue(BATTERY "constant_charge_voltage", 1000, "mV"));
	r.row("Termination current", psyValue(BATTERY "charge_term_current", 1000, "mA"));
	r.row("Charge limit", psyValue(BATTERY "charge_control_end_threshold", 1, "%"));
	r.row("Charge behaviour", readChoice(BATTERY "charge_behaviour"));

	// The chip's own registers (BQ24262 datasheet; field names as the driver).
	unsigned reg[7];
	bool ok = true;
	for (unsigned i = 0; i < 7 && ok; i++)
		ok = regGet(&chargerRegs, i, &reg[i]);
	if (!ok) {
		r.row("IC status", DASH);
		r.row("IC charging (CE)", DASH);
		r.row("IC VBREG", DASH);
		r.row("IC TS", DASH);
		r.row("IC registers 00-06", QStringLiteral("no regmap"));
		return;
	}
	static const char *const STAT[] = { "Ready", "Charging", "Done", "Fault" };
	const unsigned stat = (reg[0] >> 4) & 3, fault = reg[0] & 7;
	r.row("IC status", fault ? QStringLiteral("%1, fault %2").arg(QLatin1String(STAT[stat])).arg(fault)
				 : QString::fromLatin1(STAT[stat]));
	r.row("IC charging (CE)", QString::fromLatin1((reg[1] & 0x02) ? "Held off" : "Enabled"));
	r.row("IC VBREG", QStringLiteral("%1 mV").arg(3500 + 20 * ((reg[2] >> 2) & 0x3f)));
	static const char *const TS[] = { "Normal", "Hot or cold", "Cool", "Warm" };
	r.row("IC TS", QString::fromLatin1(!(reg[6] & 0x08) ? "Off" : TS[(reg[6] >> 1) & 3]));
	QString regs;
	for (unsigned i = 0; i < 7; i++)
		regs += QStringLiteral("%1%2").arg(i ? QStringLiteral(" ") : QString()).arg(reg[i], 2, 16, QLatin1Char('0'));
	r.row("IC registers 00-06", regs);
}

// The stream as ALSA has it: "S32_LE, 44100 Hz, 2 ch", or Closed.
QString streamText()
{
	FILE *f = fopen(PCM_PARAMS, "re");
	if (!f)
		return DASH;
	char line[96], format[32] = "", rate[32] = "", channels[8] = "";
	bool closed = false;
	while (fgets(line, sizeof(line), f)) {
		line[strcspn(line, "\r\n")] = '\0';
		if (strcmp(line, "closed") == 0) {
			closed = true;
		} else {
			sscanf(line, "format: %31s", format);
			sscanf(line, "rate: %31s", rate);
			sscanf(line, "channels: %7s", channels);
		}
	}
	fclose(f);
	if (closed || !format[0])
		return QStringLiteral("Closed");
	return QStringLiteral("%1, %2 Hz, %3 ch").arg(QLatin1String(format), QLatin1String(rate), QLatin1String(channels));
}

QString hex2(unsigned v) { return QStringLiteral("0x%1").arg(v, 2, 16, QLatin1Char('0')); }

void dac(Rows &r)
{
	r.heading("dac");
	unsigned id, rev, v;
	r.row("CXD3778GF", regGet(&codecRegs, 0x00, &id) && regGet(&codecRegs, 0x01, &rev)
			       ? QStringLiteral("ID %1, rev %2").arg(hex2(id), hex2(rev))
			       : QStringLiteral("no regmap"));
	// HPOUT2_CTRL1: LDO (bits 1:0) and driver (bits 3:2) of the headphone amp.
	r.row("Headphone amp", regGet(&codecRegs, 0x67, &v)
				       ? QStringLiteral("%1 (%2)").arg(QLatin1String((v & 0x0c) ? "On" : "Off"), hex2(v))
				       : DASH);
	// OSC_SEL bit 4: the 48 kHz family's crystal.
	r.row("Clock", regGet(&codecRegs, 0x05, &v) ? QString::fromLatin1((v & 0x10) ? "48 kHz family" : "44.1 kHz family")
						    : DASH);
	r.row("Stream", streamText());
	r.row("Volume", QStringLiteral("%1 %").arg(get_volume_percent()));
	r.row("Gain mode", alsa_gain_mode_count() > 0 ? QString::fromUtf8(alsa_gain_mode_name(alsa_gain_mode())) : DASH);
	r.row("PLAYVOL (0x25)", regGet(&codecRegs, 0x25, &v) ? hex2(v) : DASH);
	r.row("FM tuner path", QString::fromLatin1(fmradio_is_on() ? "On" : "Off"));
	usbdac_state_t st;
	usbdac_get_state(&st);
	r.row("USB DAC", !st.active      ? QStringLiteral("Off")
			 : !st.streaming ? QStringLiteral("On, idle")
					 : QStringLiteral("%1, %2 Hz").arg(QString::fromUtf8(st.mode[0] ? st.mode : "PCM")).arg(st.sample_rate));
}

void pmic(Rows &r)
{
	r.heading("debug_pmic");
	unsigned v;
	r.row("MT6323 CID", regGet(&pmicRegs, 0x0100, &v) ? QStringLiteral("0x%1").arg(v, 4, 16, QLatin1Char('0'))
							  : QStringLiteral("no regmap"));
	for (const auto &c : ADC_CHANNELS) {
		double mv;
		r.row(c.name, auxadcMv(c.channel, &mv) ? QStringLiteral("%1 mV").arg(mv, 0, 'f', 0) : DASH);
	}
	for (const auto &reg : regulators) {
		const std::string base = "/sys/class/regulator/" + reg.first + "/";
		long uv = 0, users = 0;
		const bool hasUv = readLong((base + "microvolts").c_str(), &uv);
		// "on"/"off"; nothing for a regulator that does not report it.
		char state[24];
		QString st;
		if (readText((base + "state").c_str(), state, sizeof(state))) {
			if (strcmp(state, "enabled") == 0)
				st = QStringLiteral("on, ");
			else if (strcmp(state, "disabled") == 0)
				st = QStringLiteral("off, ");
		}
		readLong((base + "num_users").c_str(), &users);
		const QString who = QStringLiteral("%1%2 %3").arg(st).arg(users).arg(QLatin1String(users == 1 ? "user" : "users"));
		r.row(reg.second, hasUv ? QStringLiteral("%1.%2 V, %3")
						  .arg(uv / 1000000)
						  .arg((uv / 1000) % 1000, 3, 10, QLatin1Char('0'))
						  .arg(who)
					: who);
	}
}

} // namespace

SONIX_QML_REGISTER(debuginfo, [] {
	qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "DebugInfo", DebugInfo::instance());
})

DebugInfo *DebugInfo::instance()
{
	static DebugInfo *d = new DebugInfo;
	return d;
}

DebugInfo::DebugInfo()
{
	m_timer.setInterval(1000);
	connect(&m_timer, &QTimer::timeout, this, &DebugInfo::refresh);
}

void DebugInfo::setActive(bool on)
{
	if (on == m_timer.isActive())
		return;
	if (on) {
		ensureDebugfs();
		if (auxadcDir.empty())
			findAuxadc();
		findRegulators();
		refresh();
		m_timer.start();
	} else {
		m_timer.stop();
	}
	emit activeChanged();
}

void DebugInfo::refresh()
{
	Rows r;
	charger(r);
	dac(r);
	pmic(r);
	m_rows = r.list;
	emit changed();
}
