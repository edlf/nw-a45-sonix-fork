# Sonix Player: port from LVGL to Qt Quick

Goal: the UI drawn by the Mali-450 (lima, GLES2) through Qt Quick's scene
graph, instead of LVGL's software renderer.

## Where things stand

- `src/system` (about 81k lines of C: audio, decode, library, Bluetooth,
  Wi-Fi, power) is UI-independent except for a few files. It stays C and
  becomes the backend library.
- `src/gui` (about 50k lines of LVGL code, plus generated `icons.c` and
  fonts) is rewritten. Nothing in it carries over except behaviour and
  layout.
- LVGL calls inside `src/system`, to cut out first:
  - `device/display.c` (57 LVGL symbols): DRM/KMS output. Qt's
    `eglfs_kms` takes this over; what stays is DPMS/screen off and the
    backlight.
  - `device/power.c` (30): idle timer from `lv_display_get_inactive_time`
    and the refresh timer pause. Needs an "activity" hook the UI calls.
  - `core/lang.c` (26): walks LVGL labels to re-translate them. Replaced by
    `QTranslator`, or a C lookup the QML side calls.
  - `main.c` (34): LVGL init and main loop. The new entry point is a Qt
    `main.cpp`.
  - `input/jpdict.c` (the LVGL Japanese IME), `device/system.c`
    (`lv_tick_get`), `net/http.c` (`lv_conf`), `audio/usbaudio.c` (false
    match, `lv_` inside other names): small.
- Buildroot 2026.11 has Qt 6.11.3 (`qt6base`, `qt6declarative`,
  `qt6shadertools`, `qt6svg`); the Bootlin musl toolchain has C++.
- Kernel: the GPU clock was 26 MHz (mfg_sel never set). It is now
  univpll_d3, 416 MHz (`mt8590.dtsi`, gpu node). Re-measure LVGL NanoVG
  with it before the first QML lands, as a baseline.

## Steps

1. **Spike (go/no-go).** Add Qt to `br2-walkman` (qt6base with
   `eglfs` + `eglfs_kms` + evdev/libinput touch, qt6declarative,
   qt6shadertools, qt6svg; no widgets, no X11/Wayland). Build a small QML
   app: a 5000-row `ListView` of title/artist rows with album-art
   thumbnails, the same list as "All tracks". Measure on the device: fps
   while flicking, CPU %, start-up time, resident memory, rootfs size.
   Targets: 60 fps flicking at clearly less CPU than the LVGL software
   path (48 fps at ~50 %), start-up under 2 s.
   - Settings to check: `QSG_RENDER_LOOP=basic` (2 cores), RGB565 vs
     XRGB8888 surface, `QT_QPA_EGLFS_KMS_CONFIG` picking the card with
     connectors (lima has none), distance-field text quality on the
     480x854 panel.
2. **Backend split.** Turn `src/system` into `libsonix` (static library,
   C API, no LVGL). Replace the LVGL hooks above with plain callbacks:
   activity/idle, screen on/off, language change. Keep the LVGL app
   building on top of it until the Qt app replaces it, so the device stays
   usable.
3. **Qt bridge.** C++ `QObject` wrappers that publish the backend to QML:
   playback state (position, track, queue), library models
   (`QAbstractListModel` over the library db: tracks, albums, artists,
   playlists, files), settings, Bluetooth/Wi-Fi state, battery. Backend
   threads post to the Qt thread with queued signals.
4. **Shell.** QML app frame: top bar, tab bar, page stack with back
   gesture, toast, quick panel (pull-down), HOLD switch, screen-off/idle,
   power key, side keys. Theme (colours, sizes) in one QML singleton.
   Icons from `assets/icons/*.svg` through qt6svg (no generated
   `icons.c`).
5. **Pages,** most-used first: now playing (cover, coverflow, waveform,
   track menu), library (browser, media list, search, playlists, files),
   then settings, EQ/PEQ/AutoEQ, Bluetooth, Wi-Fi, DAC page, keyboard
   (Latin and the Japanese IME), the remaining pages.
6. **Translations:** move the 14 languages to Qt `.ts`/`.qm`, or keep the
   current table behind a `tr()`-like call; decide in step 3.
7. **Switch over:** `S90sonix` starts the Qt player; LVGL, `lv_conf.h` and
   `display.c`'s DRM path go away. Check suspend/resume (DRM master and
   EGL surface across DPMS off), and power: idle wake-ups, CPU frequency
   with the screen on but nothing moving (Qt must render nothing when
   nothing changes).

## Risks

- Qt 6 on GLES2: the RHI supports it but some features are off (no MSAA
  render targets, limited non-power-of-2 textures). Plain Qt Quick
  (no Quick 3D, no `MultiEffect` blur) is fine; the spike tells.
- Memory: about 483 MiB RAM; Qt Quick with a QML engine needs roughly
  40-80 MiB resident. Fine, but watch album-art caches.
- Start-up on a dual Cortex-A7: precompile QML (`qt_add_qml_module` with
  the Qt Quick Compiler) and keep the first page light.
- RECOVERY's rescue system must stay under 16 MiB: Qt is not to go into
  it (list it in the rescue exclusions).
