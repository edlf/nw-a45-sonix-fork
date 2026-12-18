#!/bin/sh
# Start the Qt Quick spike on the panel. Sonix Player must be stopped first
# (only one program can hold the display):
#   /etc/init.d/S90sonix stop
#   qt-spike.sh --auto 30          # flick benchmark, prints a summary
#   qt-spike.sh                    # by hand (touch), Ctrl-C to quit
#   /etc/init.d/S90sonix start     # afterwards (from adb: setsid ... start)
# Environment to try: SPIKE_FORMAT=rgb565 (default xrgb8888),
# QSG_RENDER_LOOP=basic (default: Qt's choice, threaded).

if pidof sonix_player >/dev/null; then
	echo "sonix_player is running: /etc/init.d/S90sonix stop first" >&2
	exit 1
fi

# The display card is the one with connectors; lima's card has none.
card=
conn=
for c in /sys/class/drm/card*-*; do
	[ -e "$c/status" ] || continue
	n=${c##*/}
	card=/dev/dri/${n%%-*}
	conn=${n#*-}
	break
done
if [ -z "$card" ]; then
	echo "no DRM card with a connector" >&2
	exit 1
fi
# Qt names connectors without the dash before the number (DSI-1 -> DSI1).
qtname=$(echo "$conn" | sed 's/-\([0-9]*\)$/\1/')

cfg=/tmp/qt-spike-kms.json
cat > "$cfg" <<JSON
{
  "device": "$card",
  "hwcursor": false,
  "outputs": [ { "name": "$qtname", "format": "${SPIKE_FORMAT:-xrgb8888}" } ]
}
JSON

export QT_QPA_PLATFORM=eglfs
export QT_QPA_EGLFS_INTEGRATION=eglfs_kms
export QT_QPA_EGLFS_KMS_CONFIG=$cfg
export QT_QPA_EGLFS_HIDECURSOR=1
export QT_QPA_EVDEV_TOUCHSCREEN_PARAMETERS=/dev/input/event0
export QT_QPA_FONTDIR=/usr/resource/sonix/fonts
export QSG_INFO=1

echo "card $card, output $qtname, format ${SPIKE_FORMAT:-xrgb8888}, render loop ${QSG_RENDER_LOOP:-default}"
exec /usr/bin/qt-spike "$@"
