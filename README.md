# Sonix Player for the Sony NW-A45

The music player interface of a mainline Linux port to the **Sony Walkman
NW-A45** (MediaTek MT8590): an LVGL player that runs full screen on the
Walkman's 480x800 panel, on its own DRM display, ALSA card, Bluetooth and
Wi-Fi.

It is based on [Sonix Player](https://github.com/Tartarus6/sonix-player) by
Tartarus6, M4ttiA and contributors, GPL-3.0.

Everything it can do is in **[FEATURES.md](FEATURES.md)**.

---

## Building for the Walkman

The player is built by Buildroot, in
[br2-walkman](https://github.com/edlf/nw-a45-buildroot) (a `BR2_EXTERNAL` tree),
which expects this checkout next to it as `../sonix-walkman`. Its
`sonix-player` package builds whatever is in this checkout, committed or not,
and installs `assets/sonix/` as `/usr/resource/sonix`:

```bash
make -C build/buildroot sonix-player-rebuild all
```

br2-walkman's README covers the kernel, the root filesystem and flashing.

On the device the player is started by `/etc/init.d/S90sonix`, keeps its
settings in `/usr/data/device_config.ini` and logs to `/var/log/sonix.log`.

There are two builds from one tree:

| | binary | runs on |
|---|---|---|
| **host** | `sonix_player_host` | your PC, in an SDL window |
| **target** | `sonix_player` | the Walkman |

---

## Building for the host

The simulator draws the real interface in an SDL window, using the same source
as the device. Most work happens here.

### What you need

Compiler, make, git, and these libraries.

**Fedora**

```bash
sudo dnf install gcc gcc-c++ make git pkgconf-pkg-config \
                 SDL2-devel freetype-devel opusfile-devel \
                 wavpack-devel alsa-lib-devel openssl-devel \
                 fdk-aac-devel libsndfile-devel zlib-devel sqlite-devel
```

**Debian / Ubuntu**

```bash
sudo apt install build-essential git pkg-config \
                 libsdl2-dev libfreetype-dev libopusfile-dev \
                 libwavpack-dev libasound2-dev libssl-dev \
                 libfdk-aac-dev libsndfile1-dev zlib1g-dev libsqlite3-dev
```

`libfdk-aac-dev` is in Debian's `non-free` component (Ubuntu: `multiverse`).

**Arch**

```bash
sudo pacman -S base-devel git sdl2 freetype2 opusfile wavpack alsa-lib openssl \
                libfdk-aac libsndfile zlib sqlite
```

### Build

```bash
make host -j$(nproc)
```

### Resources

The player reads its language files, fonts and some of its images from
`usr/resource/sonix` next to the binary. `make host` makes that a link to
`assets/sonix/` (the same tree the Walkman installs), so the
simulator runs as built. If the folder is already there, it is left alone.

Without the language files the interface shows raw keys instead of words, and
says so on the first line of the log.

### Run

```bash
./sonix_player_host
```

The window is 480x800, like the Walkman's panel. The mouse is the finger, and
dragging scrolls.

The folder that stands in for the microSD card is the **documents folder**,
found from the desktop's own XDG setting. Point it elsewhere with:

```bash
SONIX_SD_ROOT=/path/to/a/card ./sonix_player_host
```

Music goes in there, and so does everything the player writes: the index, the
cover cache, the playlists.

### Keyboard

The Walkman's buttons are on the keyboard:

| key | button |
|---|---|
| `p` | power: a tap toggles the screen, held opens the power menu |
| `u` | volume up |
| `i` | volume down |
| `b` | next track |
| `n` | play / pause |
| `m` | previous track |

### Environment variables

| variable | what it does |
|---|---|
| `SONIX_SD_ROOT` | the folder standing in for the card |
| `SONIX_PANEL` | the window size, e.g. `480x800` |
| `SONIX_CONFIG` | where the settings file lives |
| `SONIX_LANG_DIR` | the language directory, instead of the resource tree |
| `SONIX_LOG` | write the log to a file |
| `SONIX_BATTERY_CAPACITY`, `SONIX_BATTERY_STATUS` | two files to fake a battery |
| `SONIX_NO_MOUNT` | leave the host's own system alone |
| `SONIX_AIRPODS_FAKE` | a pair of AirPods to show without any Bluetooth: model, three battery levels and the noise mode |
| `SONIX_GL` | on the Walkman, `1` draws with the GPU (OpenGL ES on lima) instead of the CPU; slower on the Mali-450 MP1, so off by default |

---

## Generated files

A few files in the tree are produced by a script and committed, so an ordinary
build needs no Python at all. Re-run the script only when its input changes.

| generated | from | script |
|---|---|---|
| `src/gui/shell/icons.c`, `icons.h` | `assets/icons/*.svg`, `*.png` | `tools/svg_to_lvgl.py` |
| `src/system/device/tzrules.c` | the system's tzdata (`/usr/share/zoneinfo`) | `tools/tz_rules.py` |
| `src/system/input/jpdict_data.c`, `jpdict_data.h` | the default dictionary of `lv_ime_jp_lite.c` | `tools/gen_jpdict.py` |
| `assets/sonix/fonts/fallback.otf`, `fallback-bold.otf` | MiSans Regular and Bold | `tools/subset_fallback.py` keeps the common Chinese and Japanese characters (needs fontTools) |

```bash
pip install cairosvg pillow
python3 tools/svg_to_lvgl.py

python3 tools/tz_rules.py > src/system/device/tzrules.c

python3 tools/gen_jpdict.py path/to/lv_ime_jp_lite.c
```

The Japanese dictionary is the default one of `lv_ime_jp_lite.c`
(https://github.com/fukuen/lvgl, a fork of LVGL with the Japanese IME added),
which includes SKK-JISYO.S (https://github.com/skk-dev). The notices at the
top of `lv_ime_jp_lite.c`, which give both under the GNU General Public
License version 3, are copied into `jpdict_data.c` as they are, and the script
records the exact upstream there.

Every language file must have exactly the keys `English.ini` has:
`python3 scripts/check_languages.py` checks it.

---

## Source code tree

```
sonix-walkman/
├── assets/
│   ├── sonix/                       installed as /usr/resource/sonix: components, fonts,
│   │                                runtime images, language files
│   └── icons/                       the SVGs and PNGs baked into src/gui/shell/icons.c
├── scripts/check_languages.py       every language file has the keys English.ini has
├── src/
│   ├── gui/
│   │   ├── audio/                   EQ, PEQ and AutoEq, FM radio
│   │   ├── bluetooth/               pairing, codecs, AirPods, receiver mode
│   │   ├── library/                 browser, media lists, playlists, search, library scan,
│   │   │                            file manager, picture and text viewer
│   │   ├── nowplaying/              player screen, cover art, cover flow, track menu
│   │   ├── settings/                one page each
│   │   ├── shell/                   theme, screen switcher, status bar, control centre,
│   │   │                            keyboard, popups, toasts, settings rows, first start, icons.c
│   │   └── wireless/                Wi-Fi
│   ├── system/
│   │   ├── audio/                   ALSA, gain modes, codec EQ, filter chain, FM tuner, USB audio
│   │   ├── bluetooth/               the whole stack, run by the player
│   │   ├── core/                    config, language, logging, paths, utils, crash guard
│   │   ├── decode/                  one file per format, the dispatcher and CUE handling
│   │   ├── device/                  power and standby, display (DRM, optional GPU), clock and
│   │   │                            time zones, USB, ADB, screenshots
│   │   ├── image/                   JPEG and PNG decoders
│   │   ├── input/                   key mapping, keyboard layouts, Japanese input
│   │   ├── library/                 index, tags, cover art, playlists, lyrics
│   │   ├── net/                     HTTP, TLS, Wi-Fi
│   │   └── playback/                queue, play history, device state, sleep timer
│   └── main.c                       entry point: the startup order and the main loop
├── tools/                           the generators above
├── generate_compile_commands.py
├── lv_conf.h
├── Makefile
├── FEATURES.md
├── LICENSE
└── README.md
```

---

## Thanks

To [@Tartarus6](https://github.com/Tartarus6), Jepl4r/M4ttiA, who started
Sonix Player, [@noisetta](https://github.com/noisetta),
[@endgame47](https://github.com/endgame47),
[@hkhrithik007](https://github.com/hkhrithik007), and everyone who contributed
to it.
