# Makefile for sonix_player

# Target executables
HOST_BIN = sonix_player_host
TARGET_BIN = sonix_player

# The unstripped copy of the target binary, kept beside the stripped one.
#
# It is what a backtrace, addr2line or gdb need: the stripped binary that goes
# on the device carries no symbol table and no DWARF, so an address out of a
# crash log means nothing without this file. The two are the same build, so an
# address from one resolves in the other.
TARGET_DEBUG_BIN = sonix_player_debug

LVGL_DIR = $(CURDIR)/lvgl

CC = gcc

# The target build is Buildroot's: br2-walkman's package/sonix-player runs it
# (`make sonix-player-rebuild` in the Buildroot output) with its own cross
# compiler and the root fs's libraries, found through PKG_CONFIG_TARGET. Run by
# hand, these have to point at a Buildroot output's host/bin.
CROSS_CC ?=
CROSS_STRIP ?=
PKG_CONFIG_TARGET ?= pkg-config

ifneq ($(filter target $(TARGET_BIN),$(MAKECMDGOALS)),)
ifeq ($(CROSS_CC),)
$(error the target is built by Buildroot: make sonix-player-rebuild with br2-walkman (or give CROSS_CC, CROSS_STRIP and PKG_CONFIG_TARGET))
endif
endif

# The interface uses the per-flag object API (lv_obj_set_hidden() and the
# rest) and lv_text_ap_strlen(), neither of which exists before 9.6. It also
# includes some of LVGL's private headers (lv_timer_private.h,
# lv_event_private.h, lv_roller_private.h and others) from src/.
LVGL_VER = 9.6.0

# Which LVGL: with br2-walkman beside this checkout, the one its Buildroot
# package builds the player with (SONIX_LVGL_VERSION, a commit or a tag), so the
# host build and the device's are the same LVGL and the version is set in one
# place. On its own, this repository takes the v$(LVGL_VER) tag.
LVGL_TREE_MK = $(CURDIR)/../br2-walkman/package/sonix-lvgl/sonix-lvgl.mk
ifneq ($(wildcard $(LVGL_TREE_MK)),)
LVGL_REF := $(strip $(shell sed -n 's/^SONIX_LVGL_VERSION *= *//p' $(LVGL_TREE_MK)))
ifeq ($(LVGL_REF),)
$(error no SONIX_LVGL_VERSION in $(LVGL_TREE_MK))
endif
else
LVGL_REF := v$(LVGL_VER)
endif
LVGL_URL = https://github.com/lvgl/lvgl.git
# A commit is fetched alone (it has no name to clone by); a tag is fetched
# with its name, so the check below can find it.
LVGL_REFSPEC := $(if $(shell echo '$(LVGL_REF)' | grep -Ex '[0-9a-f]{40}'),$(LVGL_REF),refs/tags/$(LVGL_REF):refs/tags/$(LVGL_REF))

# Self-bootstrap: fetch LVGL if it doesn't exist yet before evaluating variables
ifeq ($(wildcard $(LVGL_DIR)),)
$(info Fetching LVGL $(LVGL_REF)...)
$(shell git init -q $(LVGL_DIR) && git -C $(LVGL_DIR) fetch -q --depth 1 $(LVGL_URL) $(LVGL_REFSPEC) && \
	git -C $(LVGL_DIR) checkout -q FETCH_HEAD >&2)
endif

# Read out of the headers, so a checkout with no git history still answers.
# All three places are tried: the macros sit in lvgl.h up to 9.1, in
# lv_version.h from 9.2 and in include/lvgl/lv_version.h from 9.6.
LVGL_VER_FOUND := $(shell sed -n 's/^\#define LVGL_VERSION_\(MAJOR\|MINOR\|PATCH\) *\([0-9]*\).*/\2/p' \
					$(LVGL_DIR)/include/lvgl/lv_version.h $(LVGL_DIR)/lv_version.h $(LVGL_DIR)/lvgl.h \
					2>/dev/null | head -3 | paste -sd. -)
ifneq ($(LVGL_VER_FOUND),)
ifneq ($(firstword $(shell printf '%s\n' $(LVGL_VER) $(LVGL_VER_FOUND) | sort -V)),$(LVGL_VER))
$(warning lvgl/ holds $(LVGL_VER_FOUND) and this player needs $(LVGL_VER) or later.)
$(warning Remove the lvgl directory and run make again to fetch the right one.)
$(error wrong LVGL version)
endif
endif

# A git checkout also has to be LVGL_REF itself. Buildroot's copy (the target
# build's lvgl/ link) has no .git and was checked by its hash instead.
ifneq ($(wildcard $(LVGL_DIR)/.git),)
LVGL_HAVE := $(shell git -C $(LVGL_DIR) rev-parse HEAD 2>/dev/null)
LVGL_WANT := $(shell git -C $(LVGL_DIR) rev-parse -q --verify '$(LVGL_REF)^{commit}' 2>/dev/null)
ifneq ($(LVGL_HAVE),$(LVGL_WANT))
$(warning lvgl/ is at '$(LVGL_HAVE)' and this player needs $(LVGL_REF).)
$(warning In lvgl/: git fetch --depth 1 $(LVGL_URL) $(LVGL_REFSPEC) && git checkout FETCH_HEAD)
$(warning (or remove the lvgl directory and run make again).)
$(error wrong LVGL commit)
endif
endif

# Compile flags.
#
#   -DLV_CONF_INCLUDE_SIMPLE=1  lets lv_conf.h be included as "lv_conf.h".
#   -MMD -MP                    write a .d per object, pulled back in at the
#                               bottom of this file so a header edit rebuilds.
#   -D_FILE_OFFSET_BITS=64      required on the 32-bit target: without it
#                               readdir()/stat() fail with EOVERFLOW on an inode
#                               or offset wider than 32 bits, which an exFAT
#                               card produces routinely.
CFLAGS = -O3 -g -Wall -MMD -MP -D_FILE_OFFSET_BITS=64 -I. -I$(LVGL_DIR) -DLV_CONF_INCLUDE_SIMPLE=1

# Warnings on top of -Wall, for the player's own C (src/, not LVGL). Each one either found nothing in this code or found
# something that was fixed; none is there for show.
#
#   -Wextra                     less -Wmissing-field-initializers: a partly
#                               filled initializer is ordinary C
#   -Wstrict-prototypes         f() is "any arguments" in C; f(void) is none
#   -Wold-style-definition
#   -Wmissing-prototypes        an exported function with no declaration in a
#                               header, or a local one missing its `static`
#   -Wredundant-decls
#   -Wwrite-strings             string literals are const
#   -Wshadow
#   -Wdouble-promotion          float maths silently done in double
#   -Wnull-dereference -Wundef -Wpointer-arith -Wvla
#   -Wduplicated-cond -Wnested-externs -Wformat-security
#
# Left out, measured: -Wconversion and -Wsign-conversion (over 1300, nearly
# all deliberate sample and size conversions), -Wswitch-enum (the default:
# cases mean it), -Wformat-nonliteral (translated strings are format strings
# on purpose), -Wcast-qual, -Wbad-function-cast, -Wfloat-equal,
# -Wlogical-op / -Wduplicated-branches, whose every hit was a false positive,
# and -Wjump-misses-init: a C++ rule, and in this code every goto it names lands
# on an exit that reads none of what it skipped (-Wmaybe-uninitialized, in
# -Wall, is what catches one that does). And -Wcast-align: silent on x86 and,
# on stricter targets, about 60 casts of byte buffers to wider types (sample buffers,
# LVGL draw buffers, socket addresses), aligned in fact; it cannot tell those
# from one that is not.
#
# `make warn` builds the host binary with these as errors.
APP_WARN = -Wextra -Wno-missing-field-initializers -Wstrict-prototypes -Wold-style-definition \
		   -Wmissing-prototypes -Wredundant-decls -Wwrite-strings -Wshadow \
		   -Wdouble-promotion -Wnull-dereference -Wundef -Wpointer-arith -Wvla \
		   -Wduplicated-cond -Wnested-externs -Wformat-security
# Vendored decoders stay as upstream wrote them.
VENDORED_WARN_OFF = -Wno-shadow -Wno-missing-prototypes -Wno-double-promotion
VENDORED_OBJS = build_host/system/decode/stb_vorbis.o build_target/system/decode/stb_vorbis.o \
				build_host/system/image/stb_image_impl.o build_target/system/image/stb_image_impl.o \
				build_host/system/decode/alac/%.o build_target/system/decode/alac/%.o
$(VENDORED_OBJS): APP_WARN += $(VENDORED_WARN_OFF)
# The libraries the player links, found through pkg-config: on the host the
# system's (libfreetype-dev, libopusfile-dev, libwavpack-dev, libssl-dev,
# libfdk-aac-dev, libsndfile1-dev, zlib1g-dev, libsqlite3-dev), on the target the root fs's
# (Buildroot's).
PLAYER_PKGS = freetype2 opusfile wavpack openssl fdk-aac sndfile zlib sqlite3

# opusfile.h includes <opus_multistream.h> unprefixed, so the opus/ directory
# has to be among the -I in both cases.
HOST_CFLAGS = $(CFLAGS) -DHOST_BUILD=1 $(shell sdl2-config --cflags) $(shell pkg-config --cflags $(PLAYER_PKGS))
# -fno-pie/-no-pie: the player is an executable at a fixed address, so its
# code need not be position-independent, and Buildroot's compiler makes every
# program position-independent unless told otherwise.
#
# -ffunction-sections -fdata-sections: every function and every object in a
# section of its own, so that --gc-sections (TARGET_LDFLAGS) can leave out the
# ones nothing calls -- the LVGL widgets the interface never creates, for one.
# The player locks its code into RAM at startup
# (lock_code_pages in src/system/core/guard.c), so code that is never run is memory that is
# never given back. What stays is compiled exactly as before.
# speexdsp's resampler is for Bluetooth only (src/system/audio/resample.c),
# which the host build does not have: the device build alone links it.
TARGET_PKGS = $(PLAYER_PKGS) speexdsp
# The Walkman's root fs has libdrm: the player draws through DRM/KMS
# (src/system/device/display.c), and through /dev/fb0 only without it.
ifeq ($(shell $(PKG_CONFIG_TARGET) --exists libdrm && echo yes),yes)
TARGET_PKGS += libdrm
TARGET_DRM_CFLAGS = -DSONIX_DRM=1
# And with a GPU's EGL, OpenGL ES and GBM too, LVGL draws with OpenGL ES
# (lv_conf.h, SONIX_GL).
ifeq ($(shell $(PKG_CONFIG_TARGET) --exists egl glesv2 gbm && echo yes),yes)
TARGET_PKGS += egl glesv2 gbm
TARGET_DRM_CFLAGS += -DSONIX_GL=1
endif
endif
TARGET_LIB_CFLAGS = $(shell $(PKG_CONFIG_TARGET) --cflags $(TARGET_PKGS)) $(TARGET_DRM_CFLAGS)
TARGET_LIB_LIBS = $(shell $(PKG_CONFIG_TARGET) --libs $(TARGET_PKGS))
NOPIE_CFLAGS = -fno-pie
NOPIE_LDFLAGS = -no-pie
# The CPU flags: none by default, so the cross compiler's own (Buildroot's,
# Cortex-A7 with NEON for the Walkman). Give TARGET_ARCH_CFLAGS to change them.
TARGET_ARCH_CFLAGS ?=
TARGET_CFLAGS = $(CFLAGS) $(TARGET_ARCH_CFLAGS) -ffunction-sections -fdata-sections \
				-I$(LVGL_DIR)/src $(TARGET_LIB_CFLAGS) $(NOPIE_CFLAGS)

# How hard each target object is optimised, on top of TARGET_CFLAGS (the last
# -O on the command line is the one that counts).
#
# -O3 inlines and unrolls, and the code grows with it: worth it where the
# player spends its time with music playing, and nowhere
# else. Locked into RAM as all the code is (see above), the rest at -O2 is
# about half a megabyte given back, and on a core with a small instruction
# cache, smaller code is seldom slower code.
#
# The hot paths: the audio chain and its effects, the decoders, and LVGL's
# software renderer and colour mixing.
#
# TARGET_OPT is per object: the default level everywhere, the hot one on the
# objects matching TARGET_HOT_PATTERNS.
TARGET_DEFAULT_OPT = -O2
TARGET_HOT_OPT = -O3
TARGET_HOT_PATTERNS = build_target/system/audio/% build_target/system/decode/% \
					  build_target/lvgl/src/draw/sw/% build_target/lvgl/src/misc/lv_color%
TARGET_OPT = $(TARGET_DEFAULT_OPT)
$(TARGET_HOT_PATTERNS): TARGET_OPT = $(TARGET_HOT_OPT)

# Link flags

HOST_LDFLAGS = $(shell sdl2-config --libs) -lpthread -lm -ldl -lasound $(shell pkg-config --libs $(PLAYER_PKGS))
#
# --gc-sections: the other half of -ffunction-sections (see TARGET_CFLAGS).
TARGET_LDFLAGS = $(TARGET_LIB_LIBS) -lpthread -lm -ldl -lasound \
				 -Wl,--gc-sections $(NOPIE_LDFLAGS)

# Source files
APP_SRCS := $(shell find src -name '*.c')
LVGL_SRCS = $(shell find $(LVGL_DIR)/src -type f -name '*.c')
HOST_LD = $(CC)
TARGET_LD = $(CROSS_CC)

# Object files
HOST_OBJS = $(APP_SRCS:src/%.c=build_host/%.o) \
			$(LVGL_SRCS:$(LVGL_DIR)/%.c=build_host/lvgl/%.o)
TARGET_OBJS = $(APP_SRCS:src/%.c=build_target/%.o) \
			  $(LVGL_SRCS:$(LVGL_DIR)/%.c=build_target/lvgl/%.o)

.PHONY: all host target clean compile_commands.json warn

all: host compile_commands.json

host: $(HOST_BIN) compile_commands.json

# The player's C, compiled for the host with its warnings as errors (see
# APP_WARN). Everything is recompiled: an object already built would otherwise
# keep its warnings to itself. Not part of the firmware build, where a newer
# compiler's new warnings must not stop a release.
warn:
	rm -rf build_host
	$(MAKE) host WARN_ERROR=-Werror

# The simulator reads its resources from usr/resource/sonix next to itself: a
# link to assets/sonix, made once, unless that folder is
# already there (a copy, or another tree).
$(HOST_BIN): $(HOST_OBJS)
	$(HOST_LD) -o $@ $(HOST_OBJS) $(HOST_LDFLAGS)
	@[ -e usr/resource/sonix ] || { mkdir -p usr/resource && ln -s ../../assets/sonix usr/resource/sonix; }
	@echo "Host build complete: Run './$(HOST_BIN)' to start the simulator."

build_host/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(HOST_CFLAGS) $(APP_WARN) $(WARN_ERROR) -c $< -o $@

build_host/lvgl/%.o: $(LVGL_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(HOST_CFLAGS) -c $< -o $@

target: $(TARGET_BIN) compile_commands.json

$(TARGET_BIN): $(TARGET_OBJS)
	$(TARGET_LD) -o $@ $(TARGET_OBJS) $(TARGET_LDFLAGS)
	@$(MAKE) --no-print-directory strip-target
	@echo "Target build complete: File ready at '$(TARGET_BIN)'"

# ---------------------------------------------------------------------------
# Splitting the link output in two
#
# The cross strip and not the host one. /usr/bin/strip is built for x86-64 and
# answers "file format not recognized" on an ARM binary -- and it says so on
# stderr while exiting non-zero, which would take the whole build down.
# ---------------------------------------------------------------------------

.PHONY: strip-target
strip-target:
	@if [ ! -f "$(TARGET_BIN)" ]; then \
		exit 0; \
	fi; \
	cp -f $(TARGET_BIN) $(TARGET_DEBUG_BIN); \
	$(CROSS_STRIP) $(TARGET_BIN); \
	echo "strip-target: symbols in '$(TARGET_DEBUG_BIN)' ($$(du -h $(TARGET_DEBUG_BIN) | cut -f1)), stripped '$(TARGET_BIN)' ($$(du -h $(TARGET_BIN) | cut -f1))"


# The flags every target object was compiled with, the optimisation levels
# included. Rewritten only when they differ, so a change of flags rebuilds
# everything and nothing else does.
TARGET_FLAGS_STAMP = build_target/.flags
TARGET_FLAGS_LINE = $(TARGET_CFLAGS) $(APP_WARN) | $(TARGET_DEFAULT_OPT) $(TARGET_HOT_OPT) $(TARGET_HOT_PATTERNS)
$(TARGET_FLAGS_STAMP): FORCE
	@mkdir -p $(dir $@)
	@echo '$(TARGET_FLAGS_LINE)' | cmp -s - $@ || \
		echo '$(TARGET_FLAGS_LINE)' > $@
FORCE:

build_target/%.o: src/%.c $(TARGET_FLAGS_STAMP)
	@mkdir -p $(dir $@)
	$(CROSS_CC) $(TARGET_CFLAGS) $(APP_WARN) $(TARGET_OPT) -c $< -o $@

build_target/lvgl/%.o: $(LVGL_DIR)/%.c $(TARGET_FLAGS_STAMP)
	@mkdir -p $(dir $@)
	$(CROSS_CC) $(TARGET_CFLAGS) $(TARGET_OPT) -c $< -o $@

# For the Zed/clangd LSP: autofill and hover popups.
compile_commands.json:
	@python3 generate_compile_commands.py

clean:
	rm -rf build_host build_target build_gen $(HOST_BIN) $(TARGET_BIN) $(TARGET_DEBUG_BIN) compile_commands.json compile_flags.txt

# Header dependencies recorded by -MMD (see CFLAGS). The dashes keep make quiet
# on the first build, when no .d files exist yet.
-include $(HOST_OBJS:%.o=%.d)
-include $(TARGET_OBJS:%.o=%.d)
