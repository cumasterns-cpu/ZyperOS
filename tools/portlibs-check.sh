#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# make check-portlibs: the libraries PortMaster's ports and their runtimes
# load from the system (plastron's buildroot/board/zyperos/ports-libs.txt),
# the commands their scripts run from it (ports-cmds.txt beside it), and the
# Python modules they import from its Python (ports-python.txt), are asked
# for in the image of every device whose ZyperOS runs ports.
#
# A library a port loads from the system and the image lacks stops the port
# at its start: every Westonpack port (PortMaster's Weston and Xwayland
# runtime, weston_pkg_0.2) did, "wp_weston: error while loading shared
# libraries: libevdev.so.2", on 1.1.0-rc.6, and libudev.so.1 on 1.1.0. A
# command missing stops a port where its script runs it: the GameMaker ports
# did at "zip -r -0 game.port ./assets/" on 1.1.0. A Python module missing
# stops whatever imports it: the katanazero port stopped at its start on
# 1.1.1, "No module named '_bz2'", as Python's bz2 module was off while
# libbz2 itself was in the image. So, for each device with
# HAS_PORTS=1 in its sd/<device>/device.sh (every handheld in
# config/handhelds is asked: today the Pixel 2, the R36S, the Brick and the
# Smart Pro all run them), each line's option is set in the device's
# Buildroot config (its defconfig with the fragments plastron's
# scripts/build.sh merges over it, in its flavor's order: today
# board/zyperos/zyperos.config on the Pixel 2 and the R36S,
# board/zyperos/ports.config on all four, and the R36S's own
# board/r36s/r36s.config last), and
# each line's package is in the device's package list
# (board/<board>/third-party-packages.md, which plastron's make release holds
# to the build's own manifest). The board's own list of libraries goes with
# the shared one where it has one (board/px2/ports-libs.txt, the Pixel 2's
# GPU libraries, which hold for the R36S's same Mesa too), and Mesa's own
# meson options must build each of Mesa's there (OpenGL ES 1.1 was off on
# 1.1.1). A line whose
# option is "-" is a library another package brings in; its package must
# still be listed. The same for each command and each Python module (its
# package python3, its option the one that builds it). A busybox applet's
# option is BusyBox's own (CONFIG_PGREP), which no Buildroot config holds:
# it must be
# set in the BusyBox fragments the device's defconfig lists, the last word on
# it in their order "=y", as BusyBox's merge reads them. Buildroot's own
# BusyBox config is not here, so an applet counts only when a fragment asks
# for it: the Brick's image had no pgrep and pkill on 1.1.1-rc.7 (PortMaster
# stopped at its start, "No such file or directory: 'pgrep'"), because the
# Pixel 2's fragment asked for them and the Brick's did not. The Smart Pro's
# defconfig is the Brick's (make check-smartpro-board), and is held the same
# way.
#
# Then plastron's scripts/ports-libs.sh, which scripts/release.sh runs over
# the built image, over roots made here: every library there (files, and
# relative links as Buildroot makes them, in /usr/lib or /lib) passes; one
# missing, or a link to nothing, fails and names it; an empty list or no
# folder is an error, not a pass. The same for the commands: executables in
# /usr/bin, /bin, /usr/sbin or /sbin, files or relative links; the Python
# modules: files in /usr/lib/python3.<minor>/lib-dynload. No image is
# built: plastron's release checks the real one. GNU grep's options are asked
# for the same way (ports-cmds.txt's grep, BR2_PACKAGE_GREP): BusyBox's grep,
# which a link to busybox is, does not count for a command whose package is
# not busybox, and the ports' scripts need --line-buffered and -P.
set -u

P=plastron/buildroot
LIST=$P/board/zyperos/ports-libs.txt
CMDS=$P/board/zyperos/ports-cmds.txt
PY=$P/board/zyperos/ports-python.txt
LIBS=plastron/scripts/ports-libs.sh
D=build-native/portlibs-check
fails=0
fail() { echo "  FAIL $*"; fails=$((fails + 1)); }
ok() { echo "  ok   $*"; }

[ -f "$LIST" ] || { echo "FAIL no $LIST"; exit 1; }
[ -f "$CMDS" ] || { echo "FAIL no $CMDS"; exit 1; }
[ -f "$PY" ] || { echo "FAIL no $PY"; exit 1; }

# The list itself: four fields or more, a soname, an option or "-", once each
lines=$(grep -v '^[[:space:]]*#' "$LIST" | grep -c '[^[:space:]]')
[ "$lines" -gt 0 ] || fail "$LIST lists no library"
mkdir -p build-native
grep -v '^[[:space:]]*#' "$LIST" | while read -r so pkg opt who; do
	[ -n "$so" ] || continue
	case $so in lib*.so | lib*.so.*) ;; *) echo "  FAIL '$so' in $LIST is no soname" ;; esac
	case $opt in - | BR2_PACKAGE_*) ;; *) echo "  FAIL $so: '$opt' is neither an option nor -" ;; esac
	[ -n "$who" ] || echo "  FAIL $so: no word of what loads it"
done > "$D.list"
if [ -s "$D.list" ]; then
	cat "$D.list"
	fails=$((fails + $(wc -l < "$D.list")))
fi
twice=$(grep -v '^[[:space:]]*#' "$LIST" | awk 'NF { print $1 }' | sort | uniq -d)
[ -z "$twice" ] || fail "listed twice in $LIST: $twice"

# The commands' list: a bare name, an option or "-", once each
cmds=$(grep -v '^[[:space:]]*#' "$CMDS" | grep -c '[^[:space:]]')
[ "$cmds" -gt 0 ] || fail "$CMDS lists no command"
grep -v '^[[:space:]]*#' "$CMDS" | while read -r cmd pkg opt who; do
	[ -n "$cmd" ] || continue
	case $cmd in */* | lib*.so*) echo "  FAIL '$cmd' in $CMDS is no command name" ;; esac
	case $opt in - | BR2_PACKAGE_*) ;;
	CONFIG_*) [ "$pkg" = busybox ] || echo "  FAIL $cmd: '$opt' is BusyBox's option, and its package is $pkg" ;;
	*) echo "  FAIL $cmd: '$opt' is neither an option nor -" ;;
	esac
	[ -n "$who" ] || echo "  FAIL $cmd: no word of what runs it"
done > "$D.cmds"
if [ -s "$D.cmds" ]; then
	cat "$D.cmds"
	fails=$((fails + $(wc -l < "$D.cmds")))
fi
twice=$(grep -v '^[[:space:]]*#' "$CMDS" | awk 'NF { print $1 }' | sort | uniq -d)
[ -z "$twice" ] || fail "listed twice in $CMDS: $twice"

# The Python modules' list: a module's name, Python's own package and an
# option of its, once each
mods=$(grep -v '^[[:space:]]*#' "$PY" | grep -c '[^[:space:]]')
[ "$mods" -gt 0 ] || fail "$PY lists no Python module"
grep -v '^[[:space:]]*#' "$PY" | while read -r mod pkg opt who; do
	[ -n "$mod" ] || continue
	case $mod in *[!A-Za-z0-9_]* | [0-9]*) echo "  FAIL '$mod' in $PY is no module name" ;; esac
	[ "$pkg" = python3 ] || echo "  FAIL $mod: its package is $pkg, not python3"
	case $opt in BR2_PACKAGE_PYTHON3 | BR2_PACKAGE_PYTHON3_*) ;; *) echo "  FAIL $mod: '$opt' is not an option of Python's" ;; esac
	[ -n "$who" ] || echo "  FAIL $mod: no word of what imports it"
done > "$D.py"
if [ -s "$D.py" ]; then
	cat "$D.py"
	fails=$((fails + $(wc -l < "$D.py")))
fi
twice=$(grep -v '^[[:space:]]*#' "$PY" | awk 'NF { print $1 }' | sort | uniq -d)
[ -z "$twice" ] || fail "listed twice in $PY: $twice"

# The BusyBox fragments CONFIGS list (the last word on
# BR2_PACKAGE_BUSYBOX_CONFIG_FRAGMENT_FILES), as paths here, one a line
bbfragments() {
	cat "$@" | grep '^BR2_PACKAGE_BUSYBOX_CONFIG_FRAGMENT_FILES=' | tail -n 1 |
		sed -e 's/^[^=]*="//' -e 's/"$//' -e "s#\$(BR2_EXTERNAL_PX2_PATH)#$P#g" | tr ' ' '\n' | grep -v '^$'
}

# applets NAME CONFIGS...: each busybox applet's option in $CMDS is "=y" as
# the last word on it in the fragments CONFIGS list, in their order
applets() {
	name=$1
	shift
	frags=$(bbfragments "$@")
	[ -n "$frags" ] || { echo "  FAIL $name: no BusyBox fragment in$*"; return; }
	for f in $frags; do [ -f "$f" ] || { echo "  FAIL $name: no $f"; return; }; done
	fl=$(printf '%s\n' "$frags" | tr '\n' ' ' | sed 's/ $//')
	grep -v '^[[:space:]]*#' "$CMDS" | while read -r cmd pkg opt who; do
		case $opt in CONFIG_*) ;; *) continue ;; esac
		# shellcheck disable=SC2086
		last=$(cat $frags | grep -E "^($opt=|# $opt is not set)" | tail -n 1)
		[ "$last" = "$opt=y" ] ||
			echo "  FAIL $name: $cmd needs $opt=y in its BusyBox fragments ($fl): $who"
	done
}

# device NAME CONFIGS... -- PACKAGES [BOARD_LIBS]: for a device that runs
# ports, each line's option set, its package listed (PACKAGES "-": an image
# no release builds yet, which has no list), the board's own libraries'
# lines with the rest
device() {
	name=$1
	shift
	configs=
	while [ "$1" != -- ]; do configs="$configs $1"; shift; done
	shift
	pkgs=$1
	board=${2:-}
	for c in $configs; do [ -f "$c" ] || { fail "$name: no $c"; return; }; done
	[ "$pkgs" = - ] || [ -f "$pkgs" ] || { fail "$name: no $pkgs"; return; }
	[ -z "$board" ] || [ -f "$board" ] || { fail "$name: no $board"; return; }
	before=$fails
	all=$lines
	[ -n "$board" ] && all=$((lines + $(grep -v '^[[:space:]]*#' "$board" | grep -c '[^[:space:]]')))
	cat "$LIST" ${board:+"$board"} "$CMDS" "$PY" | while read -r so pkg opt who; do
		case $so in '' | '#'*) continue ;; esac
		case $opt in CONFIG_*) opt=- ;; esac # BusyBox's, below
		if [ "$opt" != - ]; then
			# The last word on it wins, as in the merge: each fragment's
			# over the defconfig's, in build.sh's order
			# shellcheck disable=SC2086
			last=$(cat $configs | grep -E "^($opt=|# $opt is not set)" | tail -n 1)
			[ "$last" = "$opt=y" ] ||
				echo "  FAIL $name: $so needs $opt=y in$configs ($who)"
		fi
		[ "$pkgs" = - ] || grep -q "^| $pkg |" "$pkgs" ||
			echo "  FAIL $name: $so's package $pkg is not in $pkgs"
	done > "$D.dev"
	# shellcheck disable=SC2086
	applets "$name" $configs >> "$D.dev"
	if [ -s "$D.dev" ]; then
		cat "$D.dev"
		fails=$((fails + $(wc -l < "$D.dev")))
	fi
	listed=", and its package listed"
	[ "$pkgs" != - ] || listed=" (no package list: no release builds its image yet, its flavor has no RELEASE=1)"
	[ "$fails" -eq "$before" ] &&
		ok "$name: every library the ports load ($all), command they run ($cmds) and Python module they import ($mods) is asked for$listed"
}

# A board's own list, as the shared one: a soname, an option or "-", once each
# and none the shared list has too
for b in $P/board/*/ports-libs.txt; do
	[ "$b" = "$LIST" ] && continue
	grep -v '^[[:space:]]*#' "$b" | while read -r so pkg opt who; do
		[ -n "$so" ] || continue
		case $so in lib*.so | lib*.so.*) ;; *) echo "  FAIL '$so' in $b is no soname" ;; esac
		case $opt in - | BR2_PACKAGE_*) ;; *) echo "  FAIL $so: '$opt' is neither an option nor -" ;; esac
		[ -n "$who" ] || echo "  FAIL $so: no word of what loads it"
		grep -q "^$so " "$LIST" && echo "  FAIL $so is in both $LIST and $b"
	done > "$D.board"
	if [ -s "$D.board" ]; then
		cat "$D.board"
		fails=$((fails + $(wc -l < "$D.board")))
	fi
done

echo "the image of each device that runs ports asks for every library they load, command they run and Python module they import"
# Every handheld in config/handhelds, each from its plastron flavor as its
# release reads it (plastron/scripts/release.sh): its defconfig with the
# fragments over it in the flavor's order, its board's package list where a
# release builds the image (RELEASE=1 in its flavor: release.sh holds the
# list to the build; an image no release builds yet has none), and its
# board's own list of libraries where the board has one (the Pixel 2's; the
# R36S's board has none, so its release reads none, but its image has the
# Pixel 2's Mesa, so the check holds it to that list too). A handheld another's
# image carries (a line "id image" there) is held to that image's. A
# handheld that runs ports and has no one flavor fails.
PLASTRON_BOARDS=$P/board
. plastron/scripts/flavor.sh
. tools/kernelcfg.sh
for name in $(kernel_handhelds); do
	img=$(handheld_image "$name")
	of=
	[ "$img" = "$name" ] || of=" (the image of $img, config/handhelds)"
	if ! grep -Eq '^HAS_PORTS=1([[:space:]]|$)' "sd/$img/device.sh" 2>/dev/null; then
		ok "$name runs no ports (sd/$img/device.sh), so its image is not held to the list"
		continue
	fi
	fl=$(flavor_of_device "$img")
	if [ "$(printf '%s\n' "$fl" | grep -c .)" != 1 ]; then
		fail "$name runs ports$of, and not one of plastron's flavors says DEVICE=$img: no image to read"
		continue
	fi
	board=${fl%/*}
	configs=$P/configs/$(flavor_get "$fl" DEFCONFIG)
	for f in $(flavor_get "$fl" FRAGMENTS); do configs="$configs $P/board/$f"; done
	pkgs=$board/third-party-packages.md
	# A list with no rows, an image no release has built yet (its list
	# says it is not made yet), is none either
	[ "$(flavor_get "$fl" RELEASE)" = 1 ] || grep -q '^| ' "$pkgs" 2> /dev/null || pkgs=-
	blibs=
	[ -f "$board/ports-libs.txt" ] && blibs=$board/ports-libs.txt
	# A flavor on the Pixel 2's system (its zyperos.config fragment) with no
	# board list of its own, the R36S's and the G350's, is held to the Pixel
	# 2's GPU libraries: the same Mesa is in its image
	case " $(flavor_get "$fl" FRAGMENTS) " in
	*" zyperos/zyperos.config "*) [ -n "$blibs" ] || blibs=$P/board/px2/ports-libs.txt ;;
	esac
	# shellcheck disable=SC2086 # plastron's paths, one a word
	device "$name$of" $configs -- "$pkgs" $blibs
done

# Mesa's libraries among them (package mesa3d-px2, the Pixel 2's, the R36S's,
# the G350's and QEMU's), and libglvnd's in front of it, are only there when
# Mesa's meson options build what they need: libGLESv1_CM gles1, libGLESv2
# gles2, libEGL egl, libgbm gbm, libOpenGL opengl, each "-D<option>=enabled"
# ("-Dopengl=true") in the device's build of it (MESA3D_PX2_CONF_OPTS, not
# the build machine's HOST_ one). libglvnd's libEGL, libGLES* and libOpenGL
# only send each call on to Mesa, so for theirs Mesa is built as libglvnd's
# vendor too (-Dglvnd=enabled where the image has libglvnd: libEGL_mesa and
# its 50_mesa.json). 1.1.1's had -Dgles1=disabled, so no libGLESv1_CM.so.1,
# and Return to Castle Wolfenstein, an OpenGL ES 1.1 port, got no context at
# any mode ("Couldn't get a visual", an R36S). Until 1.1.2 none had libglvnd,
# so no libOpenGL.so.0, and a port that asked SDL for desktop OpenGL got an
# OpenGL ES 2.0 context from SDL2's KMSDRM, which made the window with ES
# when it found no library for desktop GL.
MESA_MK=$P/package/mesa3d-px2/mesa3d-px2.mk
BL=$P/board/px2/ports-libs.txt
# mesa_built MK LIST: each of LIST's mesa3d-px2 and libglvnd libraries built
# by MK's options
mesa_built() {
	opts=$(sed -n '/^MESA3D_PX2_CONF_OPTS = /,/^$/p' "$1")
	[ -n "$opts" ] || { echo "  FAIL $1 has no MESA3D_PX2_CONF_OPTS"; return; }
	grep -v '^[[:space:]]*#' "$2" | while read -r so pkg opt who; do
		case $pkg in mesa3d-px2 | libglvnd) ;; *) continue ;; esac
		case $so in
		libGLESv1_CM.*) m=-Dgles1=enabled ;;
		libGLESv2.*) m=-Dgles2=enabled ;;
		libEGL.*) m=-Degl=enabled ;;
		libgbm.*) m=-Dgbm=enabled ;;
		libOpenGL.*) m=-Dopengl=true ;;
		*) echo "  FAIL $so: no word here of which of Mesa's options builds it"; continue ;;
		esac
		printf '%s\n' "$opts" | grep -q -- "$m" ||
			echo "  FAIL $so needs $m in $1's MESA3D_PX2_CONF_OPTS ($who)"
		[ "$pkg" = libglvnd ] || continue
		# Mesa as libglvnd's vendor, where the image has libglvnd
		sed -n '/^ifeq ($(BR2_PACKAGE_LIBGLVND),y)$/,/^else$/p' "$1" |
			grep -q '^MESA3D_PX2_CONF_OPTS += -Dglvnd=enabled$' ||
			echo "  FAIL $so is libglvnd's, and $1 does not build Mesa as its vendor (-Dglvnd=enabled with BR2_PACKAGE_LIBGLVND) ($who)"
	done
}
out=$(mesa_built "$MESA_MK" "$BL")
nm=$(grep -v '^[[:space:]]*#' "$BL" | awk '$2 == "mesa3d-px2" || $2 == "libglvnd"' | grep -c .)
if [ -z "$out" ] && [ "$nm" -gt 0 ]; then
	ok "Mesa's options build what each of its and libglvnd's $nm libraries the ports load needs ($BL)"
else
	printf '%s\n' "${out:-  FAIL no mesa3d-px2 or libglvnd library in $BL}"
	fails=$((fails + $(printf '%s\n' "${out:-x}" | grep -c .)))
fi
# Mesa as 1.1.1 built it, with no OpenGL ES 1: fails on libGLESv1_CM.so.1 alone
sed 's/-Dgles1=enabled/-Dgles1=disabled/' "$MESA_MK" > "$D.mesa.mk"
out=$(mesa_built "$D.mesa.mk" "$BL")
if printf '%s\n' "$out" | grep -q 'libGLESv1_CM.so.1 needs -Dgles1=enabled' &&
	[ "$(printf '%s\n' "$out" | grep -c FAIL)" -eq 1 ]; then
	ok "Mesa as 1.1.1 built it (-Dgles1=disabled): fails on libGLESv1_CM.so.1 alone"
else
	fail "Mesa with -Dgles1=disabled did not fail on libGLESv1_CM.so.1 alone: $out"
fi
# Mesa with no desktop GL: fails on libOpenGL.so.0 alone
sed 's/-Dopengl=true/-Dopengl=false/' "$MESA_MK" > "$D.mesa.mk"
out=$(mesa_built "$D.mesa.mk" "$BL")
if printf '%s\n' "$out" | grep -q 'libOpenGL.so.0 needs -Dopengl=true' &&
	[ "$(printf '%s\n' "$out" | grep -c FAIL)" -eq 1 ]; then
	ok "Mesa with no desktop GL (-Dopengl=false): fails on libOpenGL.so.0 alone"
else
	fail "Mesa with -Dopengl=false did not fail on libOpenGL.so.0 alone: $out"
fi
# Mesa as 1.1.2-rc.2 built it, never libglvnd's vendor: fails on each of
# libglvnd's libraries the ports load
grep -v -e '^ifeq ($(BR2_PACKAGE_LIBGLVND),y)$' -e '^MESA3D_PX2_CONF_OPTS += -Dglvnd=enabled$' \
	"$MESA_MK" > "$D.mesa.mk"
out=$(mesa_built "$D.mesa.mk" "$BL")
nv=$(grep -v '^[[:space:]]*#' "$BL" | awk '$2 == "libglvnd"' | grep -c .)
if [ "$(printf '%s\n' "$out" | grep -c 'is libglvnd.s, and .* does not build Mesa as its vendor')" -eq "$nv" ] &&
	[ "$(printf '%s\n' "$out" | grep -c FAIL)" -eq "$nv" ] && [ "$nv" -gt 0 ]; then
	ok "Mesa never built as libglvnd's vendor (1.1.2-rc.2's): fails on each of libglvnd's $nv"
else
	fail "Mesa never built as libglvnd's vendor did not fail on each of libglvnd's $nv: $out"
fi
rm -f "$D.mesa.mk"
# The R36S's config as 1.1.2-rc.2 had it, with no libglvnd: fails on each of
# libglvnd's libraries the ports load, libOpenGL.so.0 among them
mkdir -p "$D.rc2"
grep -v '^BR2_PACKAGE_LIBGLVND=y$' "$P/configs/r36s_defconfig" > "$D.rc2/r36s_defconfig"
before=$fails
device "the R36S as on 1.1.2-rc.2" "$D.rc2/r36s_defconfig" "$P/board/zyperos/zyperos.config" \
	"$P/board/zyperos/ports.config" "$P/board/r36s/r36s.config" -- - "$BL" > "$D.rc2/out" 2>&1
fails=$before
if [ "$(grep -c 'needs BR2_PACKAGE_LIBGLVND=y' "$D.rc2/out")" -eq "$nv" ] &&
	grep -q 'libOpenGL.so.0 needs BR2_PACKAGE_LIBGLVND=y' "$D.rc2/out" &&
	[ "$(grep -c FAIL "$D.rc2/out")" -eq "$nv" ]; then
	ok "the R36S's config as 1.1.2-rc.2 had it (no libglvnd): fails on each of libglvnd's $nv, libOpenGL.so.0 among them"
else
	fail "the R36S's config with no libglvnd did not fail on libglvnd's $nv alone: $(cat "$D.rc2/out")"
fi
rm -rf "$D.rc2"

# The fragments as 1.1.1-rc.7 had them: the Brick's alone, with no pgrep or
# pkill, fails on those two and names them; the Pixel 2's had both
mkdir -p "$D.rc7"
grep -v '^BR2_PACKAGE_BUSYBOX_CONFIG_FRAGMENT_FILES=' "$P/configs/brick_defconfig" > "$D.rc7/brick_defconfig"
# shellcheck disable=SC2016 # Buildroot's own $(...), written as it is
echo 'BR2_PACKAGE_BUSYBOX_CONFIG_FRAGMENT_FILES="$(BR2_EXTERNAL_PX2_PATH)/board/brick/busybox.fragment"' >> "$D.rc7/brick_defconfig"
out=$(applets brick "$D.rc7/brick_defconfig")
if printf '%s\n' "$out" | grep -q 'pgrep needs CONFIG_PGREP=y' &&
	printf '%s\n' "$out" | grep -q 'pkill needs CONFIG_PKILL=y'; then
	ok "the Brick's fragments as on 1.1.1-rc.7 (no ports-busybox.fragment): fails on pgrep and pkill"
else
	fail "the Brick's fragments as on 1.1.1-rc.7 did not fail on pgrep and pkill: $out"
fi
# A board's fragment after the ports' one, turning pgrep off: fails
printf '# CONFIG_PGREP is not set\n' > "$D.rc7/off.fragment"
sed 's#^\(BR2_PACKAGE_BUSYBOX_CONFIG_FRAGMENT_FILES=".*\)"$#\1 '"$D.rc7/off.fragment"'"#' \
	"$P/configs/brick_defconfig" > "$D.rc7/off_defconfig"
out=$(applets brick "$D.rc7/off_defconfig")
if printf '%s\n' "$out" | grep -q 'pgrep needs CONFIG_PGREP=y' &&
	[ "$(printf '%s\n' "$out" | grep -c FAIL)" -eq 1 ]; then
	ok "a fragment after the ports' one turning pgrep off: fails on pgrep alone"
else
	fail "a fragment turning pgrep off after the ports' one: $out"
fi
rm -rf "$D.rc7" "$D.sp"

echo "plastron's scripts/ports-libs.sh over made-up roots"
rm -rf "$D"
mkdir -p "$D/full/usr/lib" "$D/full/lib" || exit 1
# Each one a file, and every other one a relative link to a file, as
# Buildroot installs them; the util-linux one in /lib, as the image has it
i=0
grep -v '^[[:space:]]*#' "$LIST" | awk 'NF { print $1, $2 }' > "$D/names"
while read -r so pkg; do
	i=$((i + 1))
	dir=$D/full/usr/lib
	[ "$pkg" = util-linux ] && dir=$D/full/lib
	if [ $((i % 2)) -eq 0 ]; then
		: > "$dir/$so.real"
		ln -s "$so.real" "$dir/$so"
	else
		: > "$dir/$so"
	fi
done < "$D/names"
# The commands, the same way: in each of the four folders in turn, and every
# BusyBox applet a relative link to busybox, as Buildroot installs them
mkdir -p "$D/full/usr/bin" "$D/full/bin" "$D/full/usr/sbin" "$D/full/sbin"
printf '#!/bin/sh\n' > "$D/full/bin/busybox"
chmod 755 "$D/full/bin/busybox"
grep -v '^[[:space:]]*#' "$CMDS" | awk 'NF { print $1 }' > "$D/cmdnames"
grep -v '^[[:space:]]*#' "$CMDS" | awk 'NF { print $1, $2 }' > "$D/cmdpkgs"
i=0
while read -r cmd cpkg; do
	i=$((i + 1))
	case $((i % 4)) in
	0) dir=usr/bin up=../../bin ;;
	1) dir=bin up=. ;;
	2) dir=usr/sbin up=../../bin ;;
	*) dir=sbin up=../bin ;;
	esac
	# a BusyBox applet is a link to busybox; any other package's command a file
	if [ "$cpkg" = busybox ] && [ $((i % 2)) -eq 0 ]; then
		ln -s "$up/busybox" "$D/full/$dir/$cmd"
	else
		printf '#!/bin/sh\n' > "$D/full/$dir/$cmd"
		chmod 755 "$D/full/$dir/$cmd"
	fi
done < "$D/cmdpkgs"
# The Python modules, as Buildroot's python3 installs them in lib-dynload
PYD=usr/lib/python3.14/lib-dynload
mkdir -p "$D/full/$PYD"
grep -v '^[[:space:]]*#' "$PY" | awk 'NF { print $1 }' > "$D/pynames"
while read -r mod; do
	: > "$D/full/$PYD/$mod.cpython-314-aarch64-linux-gnu.so"
done < "$D/pynames"
# Where a made-up root keeps CMD (one folder only)
cmdpath() {
	for d in usr/bin bin usr/sbin sbin; do
		[ -e "$1/$d/$2" ] || [ -L "$1/$d/$2" ] && { echo "$1/$d/$2"; return; }
	done
}
if out=$(sh "$LIBS" "$D/full" 2>&1); then
	ok "all there: passes ($out)"
else
	fail "all there, and it failed: $out"
fi

first=$(awk 'NR == 1 { print $1 }' "$D/names")
last=$(awk 'END { print $1 }' "$D/names")
cp -R "$D/full" "$D/one-gone"
rm -f "$D/one-gone/usr/lib/$first" "$D/one-gone/lib/$first"
out=$(sh "$LIBS" "$D/one-gone" 2>&1)
s=$?
if [ "$s" -eq 1 ] && printf '%s\n' "$out" | grep -q "$first is not in the image"; then
	ok "$first gone: fails and names it"
else
	fail "$first gone: exit $s, $out"
fi

cp -R "$D/full" "$D/dangling"
for d in usr/lib lib; do
	if [ -e "$D/dangling/$d/$last" ]; then
		rm -f "$D/dangling/$d/$last" "$D/dangling/$d/$last.real"
		ln -s "$last.gone" "$D/dangling/$d/$last"
	fi
done
out=$(sh "$LIBS" "$D/dangling" 2>&1)
s=$?
if [ "$s" -eq 1 ] && printf '%s\n' "$out" | grep -q "$last is not in the image"; then
	ok "$last a link to nothing: fails and names it"
else
	fail "$last a link to nothing: exit $s, $out"
fi

# A closed file: a link, through a relative one, to the card's
# /boot/closed/<name>, as the Smart Pro S's GPU library is in its image
# (package/mali-g57). It counts where the image's list of closed files names
# it, as ZyperOS Installer puts each one it names on the card, and is a link
# to nothing where no list does
cp -R "$D/full" "$D/closed"
for d in usr/lib lib; do
	if [ -e "$D/closed/$d/$last" ] || [ -L "$D/closed/$d/$last" ]; then
		rm -f "$D/closed/$d/$last" "$D/closed/$d/$last.real"
		ln -s /boot/closed/0123456789abcdef-libgpu.so.1 "$D/closed/$d/libgpu.so.1"
		ln -s libgpu.so.1 "$D/closed/$d/$last"
	fi
done
out=$(sh "$LIBS" "$D/closed" 2>&1)
s=$?
if [ "$s" -eq 1 ] && printf '%s\n' "$out" | grep -q "$last is not in the image"; then
	ok "$last a link to a closed file no list names: fails and names it"
else
	fail "$last a link to a closed file no list names: exit $s, $out"
fi
mkdir -p "$D/closed/usr/share/zyperos/closed"
printf '1024 0123456789abcdef-libgpu.so.1 %s https://example.org/libgpu.so.1\n' \
	0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef > "$D/closed/usr/share/zyperos/closed/gpu.list"
if out=$(sh "$LIBS" "$D/closed" 2>&1); then
	ok "$last a link to a closed file the image's list names: passes"
else
	fail "$last a link to a closed file the image's list names: $out"
fi
printf '1024 fedcba9876543210-libgpu.so.1 %s https://example.org/libgpu.so.1\n' \
	0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef > "$D/closed/usr/share/zyperos/closed/gpu.list"
out=$(sh "$LIBS" "$D/closed" 2>&1)
s=$?
if [ "$s" -eq 1 ] && printf '%s\n' "$out" | grep -q "$last is not in the image"; then
	ok "$last a link to a closed file the list names otherwise: fails and names it"
else
	fail "$last a link to a closed file the list names otherwise: exit $s, $out"
fi

# A command gone, one that is a link to nothing (busybox gone under an
# applet), and one that is there but no program (not executable)
cfirst=$(awk 'NR == 1 { print $1 }' "$D/cmdnames")
clink=$(awk '$2 == "busybox" && NR % 2 == 0 { print $1; exit }' "$D/cmdpkgs")
clast=$(awk 'END { print $1 }' "$D/cmdnames")
cp -R "$D/full" "$D/cmd-gone"
rm -f "$(cmdpath "$D/cmd-gone" "$cfirst")"
out=$(sh "$LIBS" "$D/cmd-gone" 2>&1)
s=$?
if [ "$s" -eq 1 ] && printf '%s\n' "$out" | grep -q "the command $cfirst is not in the image" &&
	[ "$(printf '%s\n' "$out" | grep -c 'is not in the image')" -eq 1 ]; then
	ok "the command $cfirst gone: fails and names it"
else
	fail "the command $cfirst gone: exit $s, $out"
fi
cp -R "$D/full" "$D/cmd-dangling"
rm -f "$D/cmd-dangling/bin/busybox"
out=$(sh "$LIBS" "$D/cmd-dangling" 2>&1)
s=$?
if [ -L "$(cmdpath "$D/cmd-dangling" "$clink")" ] && [ "$s" -eq 1 ] &&
	printf '%s\n' "$out" | grep -q "the command $clink is not in the image"; then
	ok "$clink a link to a busybox that is gone: fails and names it"
else
	fail "$clink a link to a busybox that is gone: exit $s, $out"
fi
cp -R "$D/full" "$D/cmd-noexec"
f=$(cmdpath "$D/cmd-noexec" "$clast")
rm -f "$f"
: > "$f"
out=$(sh "$LIBS" "$D/cmd-noexec" 2>&1)
s=$?
if [ "$s" -eq 1 ] && printf '%s\n' "$out" | grep -q "the command $clast is not in the image"; then
	ok "$clast there but not a program: fails and names it"
else
	fail "$clast not a program: exit $s, $out"
fi

# A Python module gone: _bz2, which the image lacked on every handheld up to
# 1.1.1 (libbz2 itself was there, for Westonpack's Xwayland), so the
# katanazero port stopped at its start ("No module named '_bz2'")
cp -R "$D/full" "$D/py-gone"
grep -qx _bz2 "$D/pynames" || fail "_bz2 is not in $PY: the katanazero port imports it"
rm -f "$D/py-gone/$PYD/_bz2.cpython-314-aarch64-linux-gnu.so"
out=$(sh "$LIBS" "$D/py-gone" 2>&1)
s=$?
if [ "$s" -eq 1 ] && [ "$(printf '%s\n' "$out" | grep -c 'is not in the image')" -eq 1 ] &&
	printf '%s\n' "$out" | grep -q "the Python module _bz2 is not in the image (python3, BR2_PACKAGE_PYTHON3_BZIP2): the katanazero port"; then
	ok "an image without Python's _bz2 (1.1.1's): fails on it alone, and names the katanazero port"
else
	fail "an image without Python's _bz2: exit $s, $out"
fi

# The two the Westonpack runtime lacked on 1.1.0-rc.6, the image without
# them: both named, nothing else
cp -R "$D/full" "$D/rc6"
for so in libevdev.so.2 libbz2.so.1.0; do
	grep -q "^$so " "$D/names" || fail "$so is not in $LIST: Westonpack's weston and Xwayland load it"
	rm -f "$D/rc6/usr/lib/$so" "$D/rc6/usr/lib/$so.real"
done
out=$(sh "$LIBS" "$D/rc6" 2>&1)
s=$?
if [ "$s" -eq 1 ] && [ "$(printf '%s\n' "$out" | grep -c 'is not in the image')" -eq 2 ] &&
	printf '%s\n' "$out" | grep -q 'libevdev.so.2 is not in the image' &&
	printf '%s\n' "$out" | grep -q 'libbz2.so.1.0 is not in the image'; then
	ok "an image without libevdev.so.2 and libbz2.so.1.0 (1.1.0-rc.6's): fails on those two"
else
	fail "an image without libevdev.so.2 and libbz2.so.1.0: exit $s, $out"
fi

# And what 1.1.0's lacked: libudev.so.1 (Westonpack's weston) and zip (the
# GameMaker ports' patchscripts)
cp -R "$D/full" "$D/v110"
grep -q '^libudev.so.1 ' "$D/names" || fail "libudev.so.1 is not in $LIST: Westonpack's weston loads it"
grep -qx zip "$D/cmdnames" || fail "zip is not in $CMDS: the GameMaker ports pack their assets with it"
rm -f "$D/v110/usr/lib/libudev.so.1" "$D/v110/usr/lib/libudev.so.1.real"
rm -f "$(cmdpath "$D/v110" zip)"
out=$(sh "$LIBS" "$D/v110" 2>&1)
s=$?
if [ "$s" -eq 1 ] && [ "$(printf '%s\n' "$out" | grep -c 'is not in the image')" -eq 2 ] &&
	printf '%s\n' "$out" | grep -q 'libudev.so.1 is not in the image' &&
	printf '%s\n' "$out" | grep -q 'the command zip is not in the image'; then
	ok "an image without libudev.so.1 and zip (1.1.0's): fails on those two"
else
	fail "an image without libudev.so.1 and zip: exit $s, $out"
fi

# And what the Brick's 1.1.1-rc.7 lacked: pgrep and pkill (PortMaster's
# window at its start, and its pm_finish)
cp -R "$D/full" "$D/rc7"
for c in pgrep pkill; do
	grep -qx "$c" "$D/cmdnames" || fail "$c is not in $CMDS: PortMaster runs it"
	rm -f "$(cmdpath "$D/rc7" "$c")"
done
out=$(sh "$LIBS" "$D/rc7" 2>&1)
s=$?
if [ "$s" -eq 1 ] && [ "$(printf '%s\n' "$out" | grep -c 'is not in the image')" -eq 2 ] &&
	printf '%s\n' "$out" | grep -q 'the command pgrep is not in the image' &&
	printf '%s\n' "$out" | grep -q 'the command pkill is not in the image'; then
	ok "an image without pgrep and pkill (the Brick's 1.1.1-rc.7): fails on those two"
else
	fail "an image without pgrep and pkill: exit $s, $out"
fi

# And what 1.1.1-rc.11's lacked on every handheld: libwebp, whose demux
# library Blupimania loads ("bin/blupimania: error while loading shared
# libraries: libwebpdemux.so.2"), and the three that come with it; and
# libmodplug.so.1, which Dodgin Diamonds 2D loads (since 1.1.0)
cp -R "$D/full" "$D/rc11"
for so in libwebpdemux.so.2 libwebp.so.7 libsharpyuv.so.0 libwebpmux.so.3 libmodplug.so.1; do
	grep -q "^$so " "$D/names" || fail "$so is not in $LIST: a port loads it (libwebp's for Blupimania, libmodplug for Dodgin Diamonds 2D)"
	rm -f "$D/rc11/usr/lib/$so" "$D/rc11/usr/lib/$so.real"
done
out=$(sh "$LIBS" "$D/rc11" 2>&1)
s=$?
if [ "$s" -eq 1 ] && [ "$(printf '%s\n' "$out" | grep -c 'is not in the image')" -eq 5 ] &&
	printf '%s\n' "$out" | grep -q 'libwebpdemux.so.2 is not in the image (webp, BR2_PACKAGE_WEBP_DEMUX): Blupimania' &&
	printf '%s\n' "$out" | grep -q 'libmodplug.so.1 is not in the image (libmodplug, BR2_PACKAGE_LIBMODPLUG): Dodgin Diamonds 2D'; then
	ok "an image without libwebp and libmodplug (1.1.1-rc.11's): fails on those five, libwebpdemux.so.2 (Blupimania) and libmodplug.so.1 (Dodgin Diamonds 2D) among them"
else
	fail "an image without libwebp and libmodplug: exit $s, $out"
fi

# And what 1.1.1's lacked: what the libraries ports carry from Debian and
# Ubuntu load from the system. Yatka stopped at its start on the R36S
# ("./yatka: error while loading shared libraries: libzstd.so.1": its
# libtiff.so.5's), and past that the system's loader stops it at
# libpulse-simple.so.0, GLib's three, libsndfile.so.1 and libdbus-1.so.3
# (its FluidSynth's and MikMod's) on the Pixel 2 and the R36S; the Brick
# and the Smart Pro had GLib and D-Bus from their Bluetooth
cp -R "$D/full" "$D/v111"
yatka="libzstd.so.1 libpulse-simple.so.0 libpulse.so.0 libsndfile.so.1 libglib-2.0.so.0 libgobject-2.0.so.0 libgmodule-2.0.so.0 libdbus-1.so.3"
for so in $yatka; do
	grep -q "^$so " "$D/names" || fail "$so is not in $LIST: the libraries Yatka and other ports carry load it"
	rm -f "$D/v111/usr/lib/$so" "$D/v111/usr/lib/$so.real"
done
out=$(sh "$LIBS" "$D/v111" 2>&1)
s=$?
if [ "$s" -eq 1 ] && [ "$(printf '%s\n' "$out" | grep -c 'is not in the image')" -eq 8 ] &&
	printf '%s\n' "$out" | grep -q 'libzstd.so.1 is not in the image (zstd, BR2_PACKAGE_ZSTD): the libtiff.so.5 ports carry' &&
	printf '%s\n' "$out" | grep -q 'libpulse-simple.so.0 is not in the image (libpulse, BR2_PACKAGE_LIBPULSE)' &&
	printf '%s\n' "$out" | grep -q 'libdbus-1.so.3 is not in the image (dbus, BR2_PACKAGE_DBUS)'; then
	ok "an image without what Yatka's libraries load (1.1.1's): fails on those eight, libzstd.so.1 (its libtiff.so.5), libpulse-simple.so.0 and libdbus-1.so.3 among them"
else
	fail "an image without what Yatka's libraries load: exit $s, $out"
fi
# The Brick's and the Smart Pro's 1.1.1: GLib and D-Bus there, the other
# four not
cp -R "$D/full" "$D/v111a133"
for so in libzstd.so.1 libpulse-simple.so.0 libpulse.so.0 libsndfile.so.1; do
	rm -f "$D/v111a133/usr/lib/$so" "$D/v111a133/usr/lib/$so.real"
done
out=$(sh "$LIBS" "$D/v111a133" 2>&1)
s=$?
if [ "$s" -eq 1 ] && [ "$(printf '%s\n' "$out" | grep -c 'is not in the image')" -eq 4 ] &&
	! printf '%s\n' "$out" | grep -q 'libglib-2.0.so.0 is not in the image'; then
	ok "the Brick's 1.1.1 (GLib and D-Bus there): fails on the other four"
else
	fail "the Brick's 1.1.1 without zstd, libpulse and libsndfile: exit $s, $out"
fi

# And what 1.1.2-rc.1 lacked on every handheld: ICU, which PortMaster's .NET
# runtime loads (Stardew Valley Mainline: "Couldn't find a valid ICU package
# installed on the system"), all three libraries of it
cp -R "$D/full" "$D/rc1"
for so in libicuuc.so.78 libicui18n.so.78 libicudata.so.78; do
	grep -q "^$so " "$D/names" || fail "$so is not in $LIST: PortMaster's .NET runtime loads ICU"
	rm -f "$D/rc1/usr/lib/$so" "$D/rc1/usr/lib/$so.real"
done
out=$(sh "$LIBS" "$D/rc1" 2>&1)
s=$?
if [ "$s" -eq 1 ] && [ "$(printf '%s\n' "$out" | grep -c 'is not in the image')" -eq 3 ] &&
	printf '%s\n' "$out" | grep -q 'libicuuc.so.78 is not in the image (icu, BR2_PACKAGE_ICU)'; then
	ok "an image without ICU (1.1.2-rc.1's): fails on its three libraries"
else
	fail "an image without ICU: exit $s, $out"
fi
# And the grep it had: BusyBox's applet, a link to busybox, where the ports
# need GNU grep's options (--line-buffered, -P). It is a program and in the
# right folder, so only its being BusyBox's fails; GNU grep's own file passes
cp -R "$D/full" "$D/bbgrep"
grep -qx 'grep grep' "$D/cmdpkgs" || fail "grep is not in $CMDS as GNU grep's (package grep): LCEReborn's launch script needs --line-buffered"
f=$(cmdpath "$D/bbgrep" grep)
rm -f "$f"
ln -s "$(dirname "$f" | sed -e "s#^$D/bbgrep/##" -e 's#[^/]*#..#g')/bin/busybox" "$f"
out=$(sh "$LIBS" "$D/bbgrep" 2>&1)
s=$?
if [ -L "$f" ] && [ "$s" -eq 1 ] && [ "$(printf '%s\n' "$out" | grep -c 'BusyBox')" -eq 1 ] &&
	printf '%s\n' "$out" | grep -q "the command grep in the image is BusyBox's, not grep's (BR2_PACKAGE_GREP)"; then
	ok "an image whose grep is BusyBox's (1.1.2-rc.1's): fails on grep alone"
else
	fail "an image whose grep is BusyBox's: exit $s, $out"
fi
# A BusyBox applet of BusyBox's own (pgrep) stays a link and passes
if [ -L "$(cmdpath "$D/full" "$clink")" ] && sh "$LIBS" "$D/full" > /dev/null 2>&1; then
	ok "a BusyBox applet ($clink) that is a link to busybox: passes, as BusyBox's own"
else
	fail "a BusyBox applet ($clink) as a link to busybox did not pass"
fi

# A board's own list (the Pixel 2's GPU libraries) read after the shared
# one: all there passes, counting both; one of its own gone fails and names it
BL=$P/board/px2/ports-libs.txt
cp -R "$D/full" "$D/board"
grep -v '^[[:space:]]*#' "$BL" | awk 'NF { print $1 }' > "$D/boardnames"
while read -r so; do : > "$D/board/usr/lib/$so"; done < "$D/boardnames"
nb=$(($(wc -l < "$D/names") + $(wc -l < "$D/boardnames")))
if out=$(sh "$LIBS" "$D/board" "$BL" 2>&1) && printf '%s\n' "$out" | grep -q "all $nb libraries"; then
	ok "with the Pixel 2's own list: all $nb there passes"
else
	fail "with the Pixel 2's own list, all there: $out"
fi
bfirst=$(head -n 1 "$D/boardnames")
rm -f "$D/board/usr/lib/$bfirst"
out=$(sh "$LIBS" "$D/board" "$BL" 2>&1)
s=$?
if [ "$s" -eq 1 ] && printf '%s\n' "$out" | grep -q "$bfirst is not in the image" &&
	[ "$(printf '%s\n' "$out" | grep -c 'is not in the image')" -eq 1 ]; then
	ok "$bfirst, of the Pixel 2's own list, gone: fails and names it"
else
	fail "$bfirst of the board's list gone: exit $s, $out"
fi
out=$(sh "$LIBS" "$D/full" "$D/no-such-list" 2>&1)
s=$?
if [ "$s" -eq 2 ]; then ok "a board list that is not there: an error"; else fail "a board list not there: exit $s, $out"; fi

mkdir -p "$D/empty-list"
printf '# nothing\n' > "$D/empty-list/list.txt"
out=$(PORTS_LIBS=$D/empty-list/list.txt sh "$LIBS" "$D/full" 2>&1)
s=$?
if [ "$s" -eq 2 ]; then ok "a list of no library: an error"; else fail "a list of no library: exit $s, $out"; fi
out=$(PORTS_CMDS=$D/empty-list/list.txt sh "$LIBS" "$D/full" 2>&1)
s=$?
if [ "$s" -eq 2 ]; then ok "a list of no command: an error"; else fail "a list of no command: exit $s, $out"; fi
out=$(PORTS_PYTHON=$D/empty-list/list.txt sh "$LIBS" "$D/full" 2>&1)
s=$?
if [ "$s" -eq 2 ]; then ok "a list of no Python module: an error"; else fail "a list of no Python module: exit $s, $out"; fi
out=$(sh "$LIBS" "$D/no-such-root" 2>&1)
s=$?
if [ "$s" -eq 2 ]; then ok "no root folder: an error"; else fail "no root folder: exit $s, $out"; fi

# The 32-bit ARM libraries (plastron's lib32), for PortMaster's 32-bit
# ports: no image had the armhf loader or any library for it before
# 1.1.2, and every armhf port stopped at its start ("box86: cannot execute:
# required file not found", Shovel Knight on the R36S's 1.1.1). Their list
# (board/zyperos/ports-libs-armhf.txt): each option set in the build that
# makes them (configs/lib32_defconfig); the RK3326 handhelds' systems take
# them (board/zyperos/ports-lib32.config in their flavor, BR2_PACKAGE_LIB32
# set there), the A133 and A523 ones, whose GPU drivers are closed 64-bit
# ones, do not
echo "the 32-bit ARM libraries:"
L32=$P/board/zyperos/ports-libs-armhf.txt
C32=$P/configs/lib32_defconfig
F32=zyperos/ports-lib32.config
[ -f "$L32" ] || fail "no $L32"
[ -f "$C32" ] || fail "no $C32"
n32=0
while read -r so pkg opt who; do
	case $so in '' | '#'*) continue ;; esac
	n32=$((n32 + 1))
	[ -n "$who" ] || fail "$L32: $so says no one who loads it"
	[ "$opt" = - ] || grep -q "^$opt=y" "$C32" || fail "$so: $opt is not set in $C32 ($pkg): $who"
done < "$L32"
[ "$n32" -gt 0 ] && ok "$n32 32-bit libraries, each option set in configs/lib32_defconfig" || fail "$L32 lists no library"
grep -qx 'BR2_PACKAGE_LIB32=y' "$P/board/$F32" || fail "$F32 does not set BR2_PACKAGE_LIB32"
for flavor in "$P"/board/*/*.flavor; do
	frags=$(sed -n 's/^FRAGMENTS=//p' "$flavor")
	dev=$(sed -n 's/^DEVICE=//p' "$flavor")
	defc=$(sed -n 's/^DEFCONFIG=//p' "$flavor")
	[ -n "$dev" ] || continue
	case " $frags " in *" $F32 "*) has=1 ;; *) has= ;; esac
	if grep -q '^BR2_PACKAGE_MESA3D_PX2=y' "$P/configs/$defc" && [ "$dev" != qemu ]; then
		[ -n "$has" ] && ok "$dev (Mesa's Panfrost, an RK3326): the 32-bit libraries" ||
			fail "$dev's flavor ($flavor) has no $F32: its 32-bit ports find no loader"
	else
		[ -z "$has" ] && ok "$dev (no 32-bit build of its GPU driver): none" ||
			fail "$dev's flavor ($flavor) takes $F32, but no 32-bit build of its GPU driver exists"
	fi
done
# And plastron's release check: a root with the armhf loader and every one
# of them in /usr/lib32 passes and counts them; one gone fails and names
# it; a root without the loader is not asked for them
cp -R "$D/full" "$D/armhf"
mkdir -p "$D/armhf/lib" "$D/armhf/usr/lib32/gbm" "$D/armhf/usr/lib32/ladspa"
: > "$D/armhf/lib/ld-linux-armhf.so.3"
grep -v '^[[:space:]]*#' "$L32" | awk 'NF { print $1 }' > "$D/names32"
while read -r so; do : > "$D/armhf/usr/lib32/$so"; done < "$D/names32"
if out=$(sh "$LIBS" "$D/armhf" 2>&1) && printf '%s\n' "$out" | grep -q "all $n32 32-bit libraries"; then
	ok "a root with the armhf loader and all $n32 in /usr/lib32: passes"
else
	fail "a root with the armhf loader and all its libraries: $out"
fi
rm -f "$D/armhf/usr/lib32/libSDL2-2.0.so.0"
out=$(sh "$LIBS" "$D/armhf" 2>&1)
s=$?
if [ "$s" -eq 1 ] && [ "$(printf '%s\n' "$out" | grep -c 'is not in the image')" -eq 1 ] &&
	printf '%s\n' "$out" | grep -q "the 32-bit libSDL2-2.0.so.0 is not in the image's /usr/lib32 (sdl2, BR2_PACKAGE_SDL2"; then
	ok "the 32-bit SDL2 gone: fails and names it"
else
	fail "the 32-bit SDL2 gone: exit $s, $out"
fi
if out=$(sh "$LIBS" "$D/full" 2>&1) && ! printf '%s\n' "$out" | grep -q '32-bit'; then
	ok "a root without the armhf loader (the A133 and A523 handhelds'): not asked for them"
else
	fail "a root without the armhf loader: $out"
fi

rm -rf "$D" "$D.list" "$D.cmds" "$D.py" "$D.dev" "$D.board"
if [ "$fails" -gt 0 ]; then
	echo "check-portlibs: $fails failed"
	exit 1
fi
echo "check-portlibs: ok"
