#!/bin/sh
# Render one page of the device build on a PC, under qemu-arm, to a PNG.
#
#   qt/tools/qemu-shot.sh <page> <out.png> [VAR=value ...]
#
# <page>: "" (home), MusicPage, SettingsPage, nowplaying, power, scan,
# list:<kind>, play:x (shuffle all, Now Playing), play:mini (shuffle all,
# Music page with the mini player). Extra variables go to the player, e.g.
# SONIX_SD_ROOT=<folder> (a folder as the card) SONIX_SHOT_DELAY=<ms>.
#
# Needs qemu-user, the Buildroot output (BR_OUT, default ../build/buildroot)
# and the device build in build-target/ (BUILD).
set -e
here=$(cd "$(dirname "$0")/../.." && pwd)
BR_OUT=${BR_OUT:-$here/../build/buildroot}
BUILD=${BUILD:-$here/build-target}
T=$BR_OUT/target
page=$1; out=$2; shift 2
work=$(mktemp -d)
env -i HOME=$work PATH=/usr/bin:/bin \
	QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
	QML_IMPORT_PATH=$T/usr/lib/qt6/qml QT_PLUGIN_PATH=$T/usr/lib/qt6/plugins \
	QT_QPA_FONTDIR=$here/assets/sonix/fonts \
	SONIX_CONFIG=$work/sonix.ini SONIX_LOG=$work/sonix.log \
	SONIX_SHOT="$out" SONIX_SHOT_PAGE="$page" "$@" \
	timeout 180 qemu-arm -L "$T" "$BUILD/sonix-qt" >> "$work/sonix.log" 2>&1 || true
grep -i "qml\|shot:" "$work/sonix.log" | grep -v "Dialog" || true
rm -rf "$work"
