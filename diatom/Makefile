# Diatom.
#
# Port selection is COMPILE-TIME: one binary per device, the port linked in.
# No plugin mechanism -- nobody swaps a device backend at runtime on a handheld,
# and an abstraction with no consumer is a tax.
#
#   make                 desktop build (SDL2), the development target
#   make PORT=brick      device build for the TrimUI Brick
#   make PORT=pixel2     device build for the GKD Pixel 2
#   make PORT=r36s       device build for the R36S (the Pixel 2's, its keys)
#                        Both built by plastron's Buildroot, which supplies CC
#                        and the libraries

PORT ?= desktop

CC      ?= cc
CFLAGS  += -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2
CFLAGS  += -Iinclude -Isrc -Ivendor/rcheevos/include -Ivendor/lz4
# Header dependency tracking. Without it, changing a struct in diatom.h leaves
# stale objects calling through old member offsets - which on 2026-08-26 turned
# serialize_size() into a call to a different function entirely and made state
# saving report "no state" while every freshly built file was correct.
CFLAGS  += -MMD -MP
# The first thread's name is kept (src/thname.c): its prctl and
# pthread_setname_np must be what a core's calls reach, so they are exported
ifneq ($(shell uname -s),Darwin)
LDFLAGS += -Wl,--dynamic-list=src/thname.dynlist
endif
# zlib for zipped ROMs (src/zip.c), on every port
LDFLAGS += -lz
# liblzma, for a zip's LZMA entries (src/zip.c): the system's own, which
# plastron has for the CHD reader; pkg-config answers for the device's
# sysroot in a device build, for Homebrew's xz on a Mac
LZMA_CFLAGS := $(shell $(or $(PKG_CONFIG),pkg-config) --cflags liblzma 2>/dev/null)
LZMA_LIBS   := $(or $(shell $(or $(PKG_CONFIG),pkg-config) --libs liblzma 2>/dev/null),-llzma)
CFLAGS  += $(LZMA_CFLAGS)
LDFLAGS += $(LZMA_LIBS)

# Objects live under build/$(PORT)/ so host and cross builds cannot collide:
# a leftover x86 main.o in a device link fails late and confusingly.
BUILD := build/$(PORT)
SRC   := src/main.c src/cheevos.c src/cheats.c src/core.c src/env.c src/scale.c src/audio.c src/save.c src/proto.c src/options.c src/zip.c src/levels.c src/screens.c src/chord.c src/stick.c src/hw.c src/now.c src/emumeter.c src/corefail.c src/player2.c src/statefile.c src/pace.c src/flipwatch.c src/fdsdisk.c src/sgb.c src/border.c src/loadpic.c src/loading.c src/thname.c src/mic.c port/$(PORT).c
# Expanded where it is used, not here: a port's block below adds its own files
# to SRC (the Pixel 2's bar, port/osdbar.c), and := took the list before they
# were in it, so they were never built and the link failed.
OBJ    = $(SRC:%.c=$(BUILD)/%.o)
BIN   := $(BUILD)/diatom
CONFORM := $(BUILD)/diatom-conform

# rcheevos, vendored as the achievement evaluator. Listed rather than
# wildcarded: a file appearing in vendor/ should be a decision recorded in its
# README, not something the build picks up because it happens to be on disk.
RC_DIR := vendor/rcheevos
RC_SRC := \
  $(RC_DIR)/src/rc_compat.c $(RC_DIR)/src/rc_util.c $(RC_DIR)/src/rc_version.c \
  $(RC_DIR)/src/rhash/md5.c \
  $(RC_DIR)/src/rcheevos/alloc.c $(RC_DIR)/src/rcheevos/condition.c \
  $(RC_DIR)/src/rcheevos/condset.c $(RC_DIR)/src/rcheevos/consoleinfo.c \
  $(RC_DIR)/src/rcheevos/format.c $(RC_DIR)/src/rcheevos/lboard.c \
  $(RC_DIR)/src/rcheevos/memref.c $(RC_DIR)/src/rcheevos/operand.c \
  $(RC_DIR)/src/rcheevos/rc_validate.c $(RC_DIR)/src/rcheevos/richpresence.c \
  $(RC_DIR)/src/rcheevos/runtime.c $(RC_DIR)/src/rcheevos/runtime_progress.c \
  $(RC_DIR)/src/rcheevos/trigger.c $(RC_DIR)/src/rcheevos/value.c
RC_OBJ := $(RC_SRC:%.c=$(BUILD)/%.o)

# Someone else's code, compiled on its own terms. -Wall -Wextra is a rule this
# project holds itself to; applying it to a dependency only produces noise that
# cannot be fixed here, because vendor/rcheevos/README.md forbids patching -
# a local fix there goes invisible at the next update.
#
# -DRC_DISABLE_LUA is not a preference: rich presence is the only thing that
# wants Lua, Diatom has no Lua, and upstream's own package sets the same define.
RC_CFLAGS := -std=gnu11 -O2 -MMD -MP -DRC_DISABLE_LUA \
             -I$(RC_DIR)/include -I$(RC_DIR)/src
$(RC_OBJ): CFLAGS := $(RC_CFLAGS)

# LZ4, vendored to pack save states (src/statefile.h says why LZ4). Its two
# files, built as its own Makefile builds them, at -O3: the block compressor
# is the whole of a state's packing time. See vendor/lz4/README.md.
LZ4_DIR := vendor/lz4
LZ4_OBJ := $(BUILD)/$(LZ4_DIR)/lz4.o
$(LZ4_OBJ): CFLAGS := -std=gnu11 -O3 -MMD -MP

# The port's own libraries and the files it links beside port/$(PORT).c, in
# port/$(PORT).mk: a new handheld's port brings its own, and nothing here
# names one. A port on another's hardware includes that one's (port/r36s.mk).
include port/$(PORT).mk
# The stub's dlsym, in libdl on an older glibc
ifeq ($(shell uname -s),Linux)
  STUB_LIBS := -ldl
endif

.PHONY: all clean check check-seam check-proto check-port check-power \
        check-corefacts check-cheevos check-screens check-chord check-stick check-bounds check-copies \
        check-rumble check-rumble-e2e check-statefile check-cpuborder check-fbrefresh stub run-stub

all: $(BIN)


# The port's own files (port/$(PORT).c and those its port/$(PORT).mk adds)
# as its device build compiles them, syntax only: ZyperOS's
# check-device-compile runs it for each handheld's port (ZYDEV_DIATOM_PORT),
# on Linux with the port's libraries' headers, so the files compiled are
# the ones the port's build names, never a list kept beside it
.PHONY: port-syntax
port-syntax:
	$(CC) $(filter-out -MMD -MP,$(CFLAGS)) -fsyntax-only $(filter port/%,$(SRC))


# A libretro core that is not an emulator, so Diatom can be exercised end to end
# with no third-party binary present. See test/stubcore.c.
STUB := $(BUILD)/stubcore.so

stub: $(STUB)

$(STUB): test/stubcore.c
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 -Isrc \
	      -shared -fPIC -o $@ $< -lm $(STUB_LIBS)

run-stub: $(BIN) $(STUB)
	./$(BIN) --core $(STUB)

$(BIN): $(OBJ) $(RC_OBJ) $(LZ4_OBJ)
	@mkdir -p $(BUILD)
	$(CC) -o $@ $(OBJ) $(RC_OBJ) $(LZ4_OBJ) $(LDFLAGS)

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

# The port interface's seam test, mechanized. A port that includes libretro.h
# can no longer be built without a core, which destroys the reason the desktop
# backend exists. Cheap to check, so check it.
# Mechanical checks, each guarding a rule that decays the moment nothing fails
# when it is broken: check-seam has held since day one for exactly that reason.
check: check-seam check-options check-copies check-corefacts check-rates check-cheevos check-screens check-chord check-fdsdisk check-sgb check-fdssgb check-border check-cpuborder check-fbrefresh check-border-e2e check-pace check-emumeter check-corefail check-corefail-e2e check-flipwatch check-stick check-bounds check-zipmethods check-rumble check-statefile check-proto check-port check-power check-power-e2e check-flipwatch-e2e check-fastforward check-lateskip check-stateplane check-resident check-premap check-hotkeys check-idlesticks check-coreend check-thname check-heaptrim check-rtc check-savesdir check-cardframe check-now check-hudspeed check-displaylock check-rumble-e2e check-player2 check-samebuttons check-states check-statereads check-cheats check-shotfeel check-loadpic check-loading check-mic

# A game's loading picture (src/loadpic.h): the launcher's file read, one the
# wrong size or for another request refused, and its frames - the load-in
# from what the panel showed, the bar filled by a zip's progress and its
# sweep's ends, the sprite's frame and the stage's words - read back pixel by
# pixel; files cut short anywhere refused, nothing read past them, under
# ASan and UBSan. Offline: src/loadpic.c alone.
LOADPIC_TEST := $(BUILD)/loadpic-test

check-loadpic: $(LOADPIC_TEST)
	@./$(LOADPIC_TEST)

$(LOADPIC_TEST): test/loadpic_test.c src/loadpic.c src/loadpic.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all \
	      -fno-omit-frame-pointer -Isrc -o $@ test/loadpic_test.c src/loadpic.c -lm

# The loading picture end to end (test/loading.py): a stub core whose load
# takes longer than the hold asks for the picture, a stand-in launcher writes
# it, the frames reach the desk's frame file, and the game's first frame
# follows; a load inside the hold has its LOADING before its RUNNING and no
# picture work past it (the log says none was done, counted, not timed). And
# a resume's, RESUMING before a LOAD.
check-loading: all stub
	@python3 test/loading.py $(BIN) $(STUB)

# Does a RetroAchievements address reach the byte it names? Offline, needs no
# core and no ROM, and links only cheevos.c plus the vendored runtime - so it
# belongs in `check` rather than beside the conformance suite. It is also the
# only thing that fails if the vendored library is updated and the mapping
# stops agreeing with it.
CHEEVOS_TEST := $(BUILD)/cheevos-test

check-cheevos: $(CHEEVOS_TEST)
	@./$(CHEEVOS_TEST)

$(CHEEVOS_TEST): test/cheevos_test.c src/cheevos.c $(RC_OBJ)
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 \
	      -Iinclude -Isrc -I$(RC_DIR)/include -DRC_DISABLE_LUA \
	      -o $@ test/cheevos_test.c src/cheevos.c $(RC_OBJ) -lm

# Two screens in one frame (src/screens.h): the DS layouts' rects on the GKD
# Pixel 2's 640x480, the preview they compose, and the stylus - every one of
# the bottom screen's 256x192 pixels read back through dsperate-lr's own
# arithmetic, and the cursor drawn in and taken out without a trace. Offline,
# like check-cheevos: src/screens.c and src/scale.c, no core, no display.
SCREENS_TEST := $(BUILD)/screens-test

check-screens: $(SCREENS_TEST)
	@./$(SCREENS_TEST)

$(SCREENS_TEST): test/screens_test.c src/screens.c src/scale.c src/screens.h src/diatom.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 \
	      -Iinclude -Isrc -o $@ test/screens_test.c src/screens.c src/scale.c

# SELECT as the hotkeys' chord key (src/chord.h): every case of the rule, turn
# by turn, as a game reads the pad - a tap given back as it is let go, a chord
# hidden whole, SELECT with another button the game's at once, the soft reset,
# a core with no states. Offline, like check-screens: src/chord.c alone.
CHORD_TEST := $(BUILD)/chord-test

check-chord: $(CHORD_TEST)
	@./$(CHORD_TEST)

$(CHORD_TEST): test/chord_test.c src/chord.c src/chord.h include/diatom_port.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 \
	      -Iinclude -Isrc -o $@ test/chord_test.c src/chord.c

# OPTIONS lines (src/options.c): a list longer than a line carries on in
# OPTMORE lines, whole values only (Gambatte's Internal Palette ended in "Sp",
# half a value, before), libretro's 128 values with their labels all arrive,
# and a value SETOPT could not take back is not offered. Offline:
# src/options.c alone.
OPTIONS_TEST := $(BUILD)/options-test

check-options: $(OPTIONS_TEST)
	@./$(OPTIONS_TEST)

$(OPTIONS_TEST): test/options_test.c src/options.c src/diatom.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O1 -g $(BOUNDS_SAN) \
	      -Iinclude -Isrc -o $@ test/options_test.c src/options.c

# A Famicom Disk System disk, as FCEUmm says what L1 and R1 did
# (src/fdsdisk.h): the core's own words, each side of a two-disk game, read
# into what the pop-up says, and every other text left alone. Offline:
# src/fdsdisk.c alone.
FDSDISK_TEST := $(BUILD)/fdsdisk-test

check-fdsdisk: $(FDSDISK_TEST)
	@./$(FDSDISK_TEST)

$(FDSDISK_TEST): test/fdsdisk_test.c src/fdsdisk.c src/fdsdisk.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 \
	      -Isrc -o $@ test/fdsdisk_test.c src/fdsdisk.c

# The Super Game Boy per game (src/sgb.h): which cartridge headers start as
# one under RUN sgb=games (mGBA's own test of the header), a Color only
# cartridge never, and the two options set for that game alone.
# Offline: src/sgb.c alone.
SGB_TEST := $(BUILD)/sgb-test

check-sgb: $(SGB_TEST)
	@./$(SGB_TEST)

$(SGB_TEST): test/sgb_test.c src/sgb.c src/sgb.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 \
	      -Iinclude -Isrc -o $@ test/sgb_test.c src/sgb.c

# The Border's two makings (src/border.h): the blurred picture from frames of
# each format, cut to the surface's shape, darkened, opaque; the DTOV file
# read whole, its alpha opaque, anything else refused. Offline: src/border.c
# alone. Its drawing, end to end, is check-border-e2e.
BORDER_TEST := $(BUILD)/border-test

check-border: $(BORDER_TEST)
	@./$(BORDER_TEST)

$(BORDER_TEST): test/border_test.c src/border.c src/border.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-unused-result -O2 \
	      -Isrc -o $@ test/border_test.c src/border.c

# The Border on the Brick's CPU path (port/cpuborder.h): the host's picture
# kept as handed and the panel-size copy made only when a CPU frame paints,
# once a picture, never at each of the Blur's (every sixth frame); a frame
# with a Border and room around it the GPU's. Then port/brick.c itself, which
# needs the device to build: gl_wanted sends such a frame to the GPU, and
# cpu_border makes no panel-size copy. Offline: the header alone.
CPUBORDER_TEST := $(BUILD)/cpuborder-test

check-cpuborder: $(CPUBORDER_TEST)
	@./$(CPUBORDER_TEST)
	@awk '/^static bool gl_wanted\(/,/^}/' port/brick.c | grep -q 'cpuborder_gpu(' || \
		{ echo "  FAIL port/brick.c: gl_wanted keeps a bordered frame on the CPU (no cpuborder_gpu)"; exit 1; }
	@awk '/^static void cpu_border\(/,/^}/' port/brick.c > $(BUILD)/cpu_border.c; \
	grep -q 'cpuborder_keep(' $(BUILD)/cpu_border.c && ! grep -q 'cpuborder_panel(' $(BUILD)/cpu_border.c || \
		{ echo "  FAIL port/brick.c: cpu_border makes more than a kept copy of each picture handed"; exit 1; }
	@echo "cpuborder: port/brick.c routes a bordered frame to the GPU and keeps the host's picture only"

$(CPUBORDER_TEST): test/cpuborder_test.c port/cpuborder.h include/diatom_port.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 \
	      -Iinclude -Iport -o $@ test/cpuborder_test.c

# The panel's refresh rate from fb0's timings (port/fbrefresh.h), for
# Timing's Smooth on the Brick's port: the TrimUI Smart Pro's fb0 is turned
# onto its panel, and its porches are the panel's, so the frame is the
# panel's 880x1320 at 59.40 Hz, which a Game Boy locks to, not fb0's way
# round at 63.05 Hz; the Brick's stays 60.235 Hz. Then port/brick.c itself,
# which needs the device to build: panel_refresh_hz takes the header's rate.
# Offline: the header, test/fakeinc's <linux/fb.h> and src/pace.c.
FBREFRESH_TEST := $(BUILD)/fbrefresh-test

check-fbrefresh: $(FBREFRESH_TEST)
	@./$(FBREFRESH_TEST)
	@awk '/^static double panel_refresh_hz\(/,/^}/' port/brick.c | grep -q 'fbrefresh_hz(&g_vinfo' || \
		{ echo "  FAIL port/brick.c: panel_refresh_hz reads fb0's timings without port/fbrefresh.h (its turn)"; exit 1; }
	@echo "fbrefresh: port/brick.c takes the panel's rate from port/fbrefresh.h"

$(FBREFRESH_TEST): test/fbrefresh_test.c port/fbrefresh.h test/fakeinc/linux/fb.h src/pace.c src/pace.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 \
	      -Itest/fakeinc -Iport -Isrc -o $@ test/fbrefresh_test.c src/pace.c -lm

# The frame loop's rule for a late turn at 1x (src/pace.h): a debt kept, a
# stall's dropped, and the rest of one dropped once the sound queue is back at
# its target. Then a minute of a game against a model of the port's queue (a
# device playing 48 kHz out of 85 ms, padding silence when it is empty,
# refusing what does not fit): a frame of 50 to 78 ms dropped sound before
# the rule and drops none with it, and the game's speed is the same.
# Offline: src/pace.c alone.
PACE_TEST := $(BUILD)/pace-test

check-pace: $(PACE_TEST)
	@./$(PACE_TEST)

$(PACE_TEST): test/pace_test.c src/pace.c src/pace.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 \
	      -Isrc -o $@ test/pace_test.c src/pace.c -lm

# The frames a game emulated, and the pictures it drew, from the calls to
# retro_run and the sound the core made (src/emumeter.h): Speed is the
# emulation's, not the pictures'. Offline: src/emumeter.c alone. The frame
# loop's side, end to end, is check-hudspeed.
EMUMETER_TEST := $(BUILD)/emumeter-test

check-emumeter: $(EMUMETER_TEST)
	@./$(EMUMETER_TEST)

$(EMUMETER_TEST): test/emumeter_test.c src/emumeter.c src/emumeter.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 \
	      -Isrc -o $@ test/emumeter_test.c src/emumeter.c -lm

# Why a core would not load, in words the launcher can say (src/corefail.h):
# the file's ELF header and dlerror's text as glibc, musl and macOS write it.
# Offline: src/corefail.c alone. The real dlopen, end to end, is
# check-corefail-e2e.
COREFAIL_TEST := $(BUILD)/corefail-test

check-corefail: $(COREFAIL_TEST)
	@./$(COREFAIL_TEST)

$(COREFAIL_TEST): test/corefail_test.c src/corefail.c src/corefail.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 \
	      -Isrc -o $@ test/corefail_test.c src/corefail.c

# A core that would not load says why, end to end: cores built here (another
# machine's ELF header, a library that is gone, a function nothing has) refused
# by the real dlopen, each with its ERROR line's why= and name= (src/corefail.h).
# On check-stateplane's terms: the stub core, a few seconds, skipped unbuilt.
check-corefail-e2e:
	$(FRESH_IF_BUILT)
	@python3 test/corefail.py
.PHONY: check-corefail-e2e

# Refreshes missed with the frame ready (src/flipwatch.h): each climbs the
# clocks one step, the power level, then the CPU and the GPU held at their
# tops, a second apart at least and never in a game's first two. Offline: the rule
# alone. The frame loop's side, end to end, is check-flipwatch-e2e.
FLIPWATCH_TEST := $(BUILD)/flipwatch-test

check-flipwatch: $(FLIPWATCH_TEST)
	@./$(FLIPWATCH_TEST)

$(FLIPWATCH_TEST): test/flipwatch_test.c src/flipwatch.c src/flipwatch.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 \
	      -Isrc -o $@ test/flipwatch_test.c src/flipwatch.c

# The d-pad as the left analog stick (src/stick.h), for the N64: each
# direction's axes, a diagonal as long as a straight push, and the SELECT rule
# that keeps the N64's own D-pad in reach. Offline: src/stick.c alone.
STICK_TEST := $(BUILD)/stick-test

check-stick: $(STICK_TEST)
	@./$(STICK_TEST)

$(STICK_TEST): test/stick_test.c src/stick.c src/stick.h include/diatom_port.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 \
	      -Iinclude -Isrc -o $@ test/stick_test.c src/stick.c -lm

# The GKD Pixel 2's rumble motor (port/rumble_evdev.c), built unchanged on a
# model of the kernel's ff-memless under it: every stop a game asks for
# reaches the motor (an N64 Rumble Pak's never did on 1.0.4), a close stops
# it, and a game's call never waits on the device. Offline: the device's
# calls go to the model (test/rumble_fake.h) and <linux/input.h> is
# test/fakeinc's, so it runs on macOS too.
RUMBLE_TEST := $(BUILD)/rumble-test

check-rumble: $(RUMBLE_TEST)
	@./$(RUMBLE_TEST)

$(RUMBLE_TEST): test/rumble_test.c test/rumble_fake.h test/fakeinc/linux/input.h \
                port/rumble_evdev.c port/rumble_evdev.h include/diatom_port.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O1 -g \
	      -Itest/fakeinc -Iinclude -Iport -include test/rumble_fake.h \
	      -c -o $(BUILD)/rumble_evdev_model.o port/rumble_evdev.c
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O1 -g \
	      -Itest/fakeinc -Iinclude -Iport -o $@ test/rumble_test.c \
	      $(BUILD)/rumble_evdev_model.o -lpthread

# Input that does not fit what reads it: zips too short or too sure of
# themselves (src/zip.c), and a protocol line longer than its buffer
# (src/proto.c). Offline, like check-cheevos. Under AddressSanitizer where the
# compiler has it, since a read past a buffer that lands on mapped memory
# passes unseen otherwise; probed when this runs, not when make starts, so a
# device build never asks its cross compiler. Leaks are not what it looks for.
BOUNDS_TEST := $(BUILD)/bounds-test
BOUNDS_SAN   = $(shell printf 'int main(void){return 0;}' | \
                 $(CC) -fsanitize=address -x c -o /dev/null - 2>/dev/null && \
                 echo -fsanitize=address -fno-omit-frame-pointer)

check-bounds: $(BOUNDS_TEST)
	@ASAN_OPTIONS=detect_leaks=0 ./$(BOUNDS_TEST)

$(BOUNDS_TEST): test/bounds_test.c src/zip.c src/proto.c src/diatom.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O1 -g $(BOUNDS_SAN) \
	      -Iinclude -Isrc $(LZMA_CFLAGS) -o $@ test/bounds_test.c src/zip.c src/proto.c -lz $(LZMA_LIBS) -lpthread

# Zipped games by each method a zip tool offers (src/zip.c): stored, Deflate
# and LZMA read whole, bzip2 refused rather than its readme handed over.
# Python's zipfile writes the zips, so it needs no file from anywhere.
ZIPLOAD := $(BUILD)/zipload

check-zipmethods: $(ZIPLOAD)
	@python3 test/zipmethods.py $(ZIPLOAD)
.PHONY: check-zipmethods

$(ZIPLOAD): test/zipload.c src/zip.c src/diatom.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O1 -g -Iinclude -Isrc $(LZMA_CFLAGS) \
	      -o $@ test/zipload.c src/zip.c -lz $(LZMA_LIBS)

# A save state's file (src/statefile.h): packed and read back byte for byte,
# with its achievement trailer; a version 1 state, unpacked, as every Diatom
# before 2026-11-12 wrote it, still read; and files cut short, damaged or
# foreign refused rather than handed to a core - under AddressSanitizer where
# the compiler has it, as check-bounds is, since a packed block is input that
# says how long it is. Real states when there are any: STATEFILE_SAMPLES, a
# folder of .state files, packed and unpacked with their sizes and times.
STATEFILE_TEST := $(BUILD)/statefile-test

check-statefile: $(STATEFILE_TEST)
	@ASAN_OPTIONS=detect_leaks=0 ./$(STATEFILE_TEST) $(STATEFILE_SAMPLES)

$(STATEFILE_TEST): test/statefile_test.c src/statefile.c src/statefile.h $(LZ4_DIR)/lz4.c $(LZ4_DIR)/lz4.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O2 -g $(BOUNDS_SAN) \
	      -Isrc -I$(LZ4_DIR) -o $@ test/statefile_test.c src/statefile.c $(LZ4_DIR)/lz4.c

# Deliberately NOT part of `check`. It needs a build and it runs in real time -
# Diatom paces to the core's frame rate, so 300 frames costs five seconds of
# wall clock and the suite costs about twenty. `check` is what runs before every
# commit and it stays instant and offline; this is what runs before a release or
# after touching the frame loop, and it is named in README so it does not
# quietly stop being run.
conform-check: $(BIN)
	@python3 test/conform.py
.PHONY: conform-check check-stateplane

# The state plane is a promise to a launcher in ANOTHER repository, and no
# compiler here can see it: a verb can be in the enum, parsed and dispatched and
# still never reach a socket. So this one speaks the protocol.
#
# It is in `check` despite starting a process, because it costs about a second
# and needs no core, no ROM and no network - and it SKIPS rather than builds
# when build/desktop/diatom is absent, so `check` keeps its promise of being
# instant and offline for someone who has not built yet.
#
# But a build that IS there is brought up to date first. These run the binary
# as it sits in build/desktop, and nothing else rebuilt it: on 2026-10-07
# check-stateplane failed on a DISPLAY field added five days earlier, against a
# binary from the day before that.
FRESH_IF_BUILT = @if [ -e $(BIN) ]; then $(MAKE) --no-print-directory $(BIN) $(STUB); fi

check-proto:
	$(FRESH_IF_BUILT)
	@python3 test/proto.py

# The Famicom Disk System's disk messages (a core's SET_MESSAGE in FCEUmm's
# words reaches the launcher as a DISK line, any other none) and the Super
# Game Boy per game (RUN sgb=games sets mGBA's model and border for the games
# made for it, and the next game loads with the launcher's values), end to
# end against the stub core.
check-fdssgb:
	$(FRESH_IF_BUILT)
	@python3 test/fdssgb.py
.PHONY: check-fdssgb

# The Border drawn, end to end on the desktop port: a picture under the game
# where the picture is not (Sharp Pixels on a 640x480 surface), the game on
# top, the blur from the game's own colors, black with none, and SETBORDER's
# answers to a launcher (a good file, a bad one, blur, black).
check-border-e2e:
	$(FRESH_IF_BUILT)
	@python3 test/border.py
.PHONY: check-border-e2e

# The state plane, end to end against the stub core. On the same terms as
# check-proto: a second of wall time, no core, no ROM, no network.
#
# IT WAS NOT IN `check` UNTIL 2026-09-17, and the cost of that showed the day it
# was added: it had been asserting `proto=3` since the audio state bumped the
# number to 4, and nothing noticed because nothing ran it. A test outside the
# suite is a test that rots while looking like coverage.
check-stateplane:
	$(FRESH_IF_BUILT)
	@python3 test/stateplane.py

# Ten resident cores, each with its options, and a zipped game described to a
# core that takes the bytes as RetroArch describes it (GET_GAME_INFO_EXT): the
# two bugs moving ROGUE OS's library onto ZyperOS found in QEMU, 2026-11-06.
# On check-stateplane's terms: the stub core, a few seconds, skipped unbuilt.
check-resident:
	$(FRESH_IF_BUILT)
	@python3 test/resident.py
.PHONY: check-resident

# The cores mapped ahead are the ones PREMAP names (core.c's
# diatom_core_premap): the launcher's home's, not the folder's every core;
# one it did not name opens at its RUN, and a later PREMAP maps what its list
# adds in the same Diatom. On check-stateplane's terms: the stub core, a few
# seconds, skipped unbuilt.
check-premap:
	$(FRESH_IF_BUILT)
	@python3 test/premap.py
.PHONY: check-premap

# What Diatom runs now (src/now.h): the file there exactly while a game is
# loaded, and its counters written again only while a tool asks. On
# check-stateplane's terms: the stub core, a few seconds, skipped unbuilt.
check-now:
	$(FRESH_IF_BUILT)
	@python3 test/now.py
.PHONY: check-now

# On-Screen Stats' FPS and Speed end to end (src/emumeter.h): the stub core that
# repeats every second picture, or whose call is two frames long, is at 1.00x
# and 30 fps; a slow one is under 1x, and fast forward at its step. On
# check-stateplane's terms: the stub core, about a minute, skipped unbuilt.
check-hudspeed:
	$(FRESH_IF_BUILT)
	@python3 test/hudspeed.py
.PHONY: check-hudspeed

# The display lock end to end (src/pace.h): the stub at a GBA's 59.7275 fps
# with a 60 Hz display runs at 60 and says so; pace=core, no display rate or
# a 50 Hz one keep the core's own rate. The rates on the desktop port's test
# clock (DIATOM_TEST_CLOCK), its sleeps running over by a fixed sequence, so
# they are the same under any load; on the wall clock only that both are
# paced, never faster than their targets.
check-displaylock:
	$(FRESH_IF_BUILT)
	@python3 test/displaylock.py
.PHONY: check-displaylock

# The motor end to end, against the stub core asking as an N64 Rumble Pak
# game does (STUBCORE_RUMBLE) and a pretend motor in the desktop port
# (DIATOM_RUMBLE_LOG): it stops when the game stops it, under MENU, at a
# reset, a state load, a STOP and a QUIT. On check-stateplane's terms: a
# few seconds, skipped unbuilt.
check-rumble-e2e:
	$(FRESH_IF_BUILT)
	@python3 test/rumble.py

# Save states packed, end to end (src/statefile.h): the stub core with a
# state big enough to pack, resumed and quick-loaded whole, a version 1 state
# still resumed, a broken one refused. On check-stateplane's terms: a few
# seconds, skipped unbuilt.
check-states:
	$(FRESH_IF_BUILT)
	@python3 test/states.py
.PHONY: check-states

# States a newer build of a core reads from an older one (src/save.c,
# STATE_READS), end to end: the stub core as DSperate v3.4.1 resumes a
# v3.0.5 state and refuses another version's, v3.0.5 refuses a v3.4.1 state,
# and another core with the same versions refuses it; Snes9x 2010 and Genesis
# Plus GX the same for their builds before 2026-11-16. On check-stateplane's
# terms: a few seconds, skipped unbuilt.
check-statereads:
	$(FRESH_IF_BUILT)
	@python3 test/statereads.py
.PHONY: check-statereads

# SELECT's hotkeys end to end (src/chord.h): the pad by script, what the stub
# core read written down, the quick slot's SAVE and LOAD answered while the
# game runs. On check-stateplane's terms: about eight seconds, skipped unbuilt.
# Cheats, end to end against the stub core (test/cheats.py): what the core is
# handed and when, never in a frame, and achievements paused while one is on.
# Needs build/desktop, as check-proto does, and skips without it.
check-cheats:
	@python3 test/cheats.py

check-hotkeys:
	$(FRESH_IF_BUILT)
	@python3 test/hotkeys.py
.PHONY: check-hotkeys

# The Microphone hotkey (src/mic.h, test/mic.py): the stub core asks for a
# microphone as dsperate-lr asks for the DS's and opens it at a frame; before
# that SELECT+Y is the game's, after it SELECT+Y held reads a frame of loud,
# moving noise every frame until Y is let go and silence every other frame,
# the game never seeing that SELECT or Y; RUN hotkeys= mic:x moves it, and a
# core with no microphone keeps SELECT+Y. Skipped unbuilt.
check-mic:
	$(FRESH_IF_BUILT)
	@python3 test/mic.py
.PHONY: check-mic

# Auto Off in a game played with the sticks alone (test/idlesticks.py): a
# stick off its dead middle, the left or the right, whatever the core does
# with it, is somebody there, and IDLE comes only once they rest. Skipped
# unbuilt.
check-idlesticks:
	$(FRESH_IF_BUILT)
	@python3 test/idlesticks.py
.PHONY: check-idlesticks

# A screenshot felt and heard as it is taken (test/shotfeel.py): one buzz a
# shot at RUN rumble='s level and none at 0, HOTKEY key=shot as it is taken
# and before its SHOT path=, the file the core's frame pixel for pixel, and the
# game's sound written all through as it was. Skipped unbuilt.
check-shotfeel:
	$(FRESH_IF_BUILT)
	@python3 test/shotfeel.py
.PHONY: check-shotfeel

# How a core's life ends, end to end (test/coreend.py): PrBoom opened afresh
# for each game (core.c, one_game_per_load), and so is every core ZyperOS did
# not ship, by the card's index (core_is_shipped), while a shipped one stays
# open: no extra dlopen or retro_init. And a core's own quit
# (RETRO_ENVIRONMENT_SHUTDOWN) ending its game as the player's would. On
# check-stateplane's terms: a few seconds, skipped unbuilt.
check-coreend:
	$(FRESH_IF_BUILT)
	@python3 test/coreend.py
.PHONY: check-coreend

# Diatom's first thread keeps its name when a core renames the thread it runs
# on (test/thname.py): /proc/<pid>/comm says "diatom" through a game's start,
# frames and reset. Linux only, skipped unbuilt.
check-thname:
	$(FRESH_IF_BUILT)
	@python3 test/thname.py
.PHONY: check-thname

# A game's freed memory back to the system when it ends (test/heaptrim.py):
# the stub takes 96 MB in small blocks and frees them; the resident set after
# must be near what it was before. Linux only (glibc's heap), skipped unbuilt.
check-heaptrim:
	$(FRESH_IF_BUILT)
	@python3 test/heaptrim.py
.PHONY: check-heaptrim

# A cartridge's clock kept apart from its battery (RETRO_MEMORY_RTC, Gambatte's
# MBC3): <rom>.rtc written on the way out and read in at the next start
check-rtc:
	$(FRESH_IF_BUILT)
	@python3 test/rtc.py
.PHONY: check-rtc

# A game's battery save (.srm, .rtc) in the folder RUN's saves= names, not
# --save's, read back from there; without it, --save's as before
check-savesdir:
	$(FRESH_IF_BUILT)
	@python3 test/savesdir.py
.PHONY: check-savesdir

# The save mark (src/statefile.h), end to end against the stub core with
# battery RAM in its states: every state ends with the battery save as the
# card has it after the way out (the save written first, the state after
# it), so ZyperOS's launcher can tell a save put in since from its own.
# Part of check, as every check above.
check: check-savemark
check-savemark:
	$(FRESH_IF_BUILT)
	@python3 test/savemark.py
.PHONY: check-savemark

# The frame for the launcher's card of a game with no art: written once, a
# minute into play, never over one already there, and not before the minute
check-cardframe:
	$(FRESH_IF_BUILT)
	@python3 test/cardframe.py
.PHONY: check-cardframe

# NES player 2 end to end (src/player2.h): the frames in the shared file,
# ports 1 to 3 from the pads p2d writes, within the system's buttons and
# players as SETPLAYER2 says them, the pads let go when the beat stops, the
# file gone at every end. On check-stateplane's terms: a few seconds, the
# stub core, skipped unbuilt.
check-player2:
	$(FRESH_IF_BUILT)
	@python3 test/player2.py
.PHONY: check-player2

# Same Buttons end to end (diatom.h's diatom_input_set_same): port 1 reads
# port 0's buttons and stick, through the same map, from SETSAME on=1 to
# on=0; port 1 given port 0's device once; refused between games, while a
# guest of player 2 has port 1 and on a core with one port; player 2's on
# turns it off; off at every RUN. On check-player2's terms: a few seconds,
# the stub core, skipped unbuilt.
check-samebuttons:
	$(FRESH_IF_BUILT)
	@python3 test/samebuttons.py
.PHONY: check-samebuttons

# The port's audio contract: falls back, is idempotent, and ALWAYS returns.
# The last one is the reason this exists - a close that joins a stuck audio
# thread is a hang, not a wrong answer, so the test arms an alarm and lets the
# timeout be the failure. Driven against port/desktop.c with SDL's dummy
# drivers: no device, no display, no sound. Also the clock arithmetic both
# ports share, which is the one piece of the Brick's port this can reach.
PORT_TEST := $(BUILD)/port-test

check-port: $(PORT_TEST)
	@./$(PORT_TEST)

$(PORT_TEST): test/port_test.c port/desktop.c port/port_clock.h include/diatom_port.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O1 -g \
	      -Iinclude -Isrc -Iport -o $@ test/port_test.c port/desktop.c \
	      $(SDL_CFLAGS) $(SDL_LIBS) -lm

# A port's power steps as data (port/port_power.h), written into a scratch
# folder: no device, no SDL.
POWER_TEST := $(BUILD)/power-test

check-power: $(POWER_TEST)
	@./$(POWER_TEST)

$(POWER_TEST): test/power_test.c port/port_power.h port/port_cpufreq.h include/diatom_port.h
	@mkdir -p $(BUILD)
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -O1 -g \
	      -Iinclude -Isrc -Iport -o $@ test/power_test.c

# The same ceilings in a resident Diatom, end to end: the desktop port writes
# them into a scratch folder (DIATOM_POWER_DIR), and the test plays the
# launcher, which puts the DDR's down between games and in its menu. Each
# game's start and each RESUME must lift it. On check-stateplane's terms: the
# stub core, a few seconds, skipped unbuilt.
check-power-e2e:
	$(FRESH_IF_BUILT)
	@python3 test/power.py
.PHONY: check-power-e2e

# Refreshes missed with the frame ready, end to end: the desktop port counts
# every frame after the N-th as a miss (DIATOM_TEST_MISSED) and writes the
# clock holds into a scratch folder, as the Pixel 2 writes its CPU's and GPU's
# lowest clocks. At full power the CPU and the GPU are held, said once, the
# summary counts the misses and the holds let go at the end; without misses,
# nothing. On check-stateplane's terms: the stub core, seconds, skipped unbuilt.
check-flipwatch-e2e:
	$(FRESH_IF_BUILT)
	@python3 test/flipwatch.py
.PHONY: check-flipwatch-e2e

# Fast forward's speed, end to end: the stub core as slow as a DS game on the
# Pixel 2 (STUBCORE_FRAME_US) runs flat out at a step it cannot reach, and a
# fast one at its step, never over it. On check-stateplane's terms: the stub
# core, about half a minute, skipped unbuilt.
check-fastforward:
	$(FRESH_IF_BUILT)
	@python3 test/fastforward.py
.PHONY: check-fastforward

# frameskip=late and frameskip=steady at 1x, end to end: the stub core slow
# for a stretch (STUBCORE_FRAME_US_AT) writes which frames Diatom had drawn
# (STUBCORE_SHOWN_LOG); late leaves out up to two in a row, steady exactly
# every second one, and both draw every frame on time, every frame judged on
# the desktop port's test clock (DIATOM_TEST_CLOCK), so the same under any
# load. On check-stateplane's terms: the stub core, about ten seconds,
# skipped unbuilt.
check-lateskip:
	$(FRESH_IF_BUILT)
	@python3 test/lateskip.py
.PHONY: check-lateskip

# Does core-facts.md still describe the cores we ship? It was measured on the
# device, which needs the hardware and the user's ROMs; this is the half that
# runs on every build.
check-corefacts:
	@python3 tools/check-corefacts.py

# core-facts.md is generated so rates are not recalled from memory. This is what
# makes that true of the rest of the tree: a spike table once had Game Boy at
# 32768 Hz, a rate no pinned core produces, and the hardest ratio in the matrix
# went untested because of it.
check-rates:
	@python3 tools/check-rates.py

# The volume bar's drawing, the theme file and the design tokens are the
# launcher's src/ files, copied into port/ because plastron builds Diatom from
# diatom/ alone. Each copy must be its source past its SPDX line and its note;
# src/design.h's copy had drifted 35 lines by 2026-11-06 with nothing failing.
# Offline and instant, and skipped where there is no ../src.
check-copies:
	@python3 tools/check-copies.py

check-seam:
	@if grep -nE '^[[:space:]]*#[[:space:]]*include.*libretro\.h' \
	        port/*.c include/*.h 2>/dev/null; then \
		echo "FAIL: a port or the port header includes libretro.h"; \
		exit 1; \
	else \
		echo "ok: no port includes libretro.h"; \
	fi
	@# Keeping achievements in the frontend made rcheevos a second thing on
	@# the frontend's side of the seam, and this is the check that guards
	@# it. A port reaching for it would be reaching past the frontend for
	@# the core's memory.
	@if grep -nE '^[[:space:]]*#[[:space:]]*include.*(rc_|rcheevos|rhash)' \
	        port/*.c include/*.h 2>/dev/null; then \
		echo "FAIL: a port or the port header includes rcheevos"; \
		exit 1; \
	else \
		echo "ok: no port includes rcheevos"; \
	fi

clean:
	rm -rf build

# The conformance build: identical to $(BIN) but with its own allocations
# counted. Separate target rather than a flag, so nothing test-shaped is linked
# into what ships. --wrap is a GNU ld feature; Apple's ld64 has no equivalent,
# which makes this a Linux and device check. That is the platform the memory
# thesis is actually about.
TOOLS_DIR := $(BUILD)/tools
$(TOOLS_DIR)/allocwatch.o: tools/allocwatch.c
	@mkdir -p $(TOOLS_DIR)
	$(CC) $(CFLAGS) -c -o $@ $<

$(CONFORM): $(OBJ) $(RC_OBJ) $(LZ4_OBJ) $(TOOLS_DIR)/allocwatch.o
	$(CC) -o $@ $^ $(LDFLAGS) \
	  -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=free

conform: $(CONFORM)
.PHONY: conform

# At the END, after `all:` is established: an included .d file's first rule
# would otherwise become the default goal, and `make` would silently build one
# object and stop - which it did, on 2026-08-26, and looked exactly like the
# docker mtime staleness it was added to prevent.
-include $(OBJ:.o=.d) $(RC_OBJ:.o=.d) $(LZ4_OBJ:.o=.d)
