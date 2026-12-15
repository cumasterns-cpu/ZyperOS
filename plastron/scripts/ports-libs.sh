#!/bin/sh
# Whether a built root file system has every library PortMaster's ports and
# their runtimes load from the system (buildroot/board/zyperos/ports-libs.txt),
# every command their scripts run from it (ports-cmds.txt beside it) and
# every Python module they import from its Python (ports-python.txt), for
# scripts/release.sh, before it packs the image of a system with ports:
#
#   sh ports-libs.sh TARGET_DIR [BOARD_LIST]
#
# BOARD_LIST, the board's own part of the libraries, where it has one
# (board/<board>/ports-libs.txt: the Pixel 2's GPU libraries), read after
# the shared list.
#
# Each soname must be in TARGET_DIR's /usr/lib or /lib, as a file or a link
# that leads to one there (Buildroot's links are relative, so they resolve
# inside TARGET_DIR); a link to nothing is missing. A link that leads to a
# closed file, /boot/closed/<name> on the card (board/brick/closed-files.sh
# link), counts where the image's own list of closed files names it
# (usr/share/zyperos/closed/*.list): ZyperOS Installer puts each file that
# list names on the card, and a card without them does not start ZyperOS.
# The Smart Pro S's GPU library is one (package/mali-g57). Each command must be an
# executable in its /usr/bin, /bin, /usr/sbin or /sbin, the same way (a
# busybox applet is a relative link to busybox, which counts only for a
# command whose package is busybox: grep's is GNU grep's). Each Python module must be
# a file in its /usr/lib/python3.<minor>/lib-dynload, <name>.<suffix>.so, as
# Buildroot's python3 installs them. Says each one missing, what it is for,
# and exits 1 if any is. A port missing a library stops at its
# start with "error while loading shared libraries", as every Westonpack port
# did for libevdev.so.2 (1.1.0-rc.6) and then libudev.so.1 (1.1.0); one
# missing a command stops where its script runs it, as the GameMaker ports
# did at "zip -r -0 game.port ./assets/" (1.1.0); one missing a Python
# module stops where it imports it, as the katanazero port did at its start
# ("No module named '_bz2'", 1.1.1). ZyperOS's make check-portlibs runs this
# over roots of its own making.
#
# A root with the 32-bit ARM loader (/lib/ld-linux-armhf.so.3, plastron's
# lib32) must have every armhf library its 32-bit ports load
# (board/zyperos/ports-libs-armhf.txt) in its /usr/lib32, the same way.
set -u
TARGET=${1:?usage: ports-libs.sh TARGET_DIR [BOARD_LIST]}
BOARD_LIST=${2:-}
LIST=${PORTS_LIBS:-$(dirname "$0")/../buildroot/board/zyperos/ports-libs.txt}
CMDS=${PORTS_CMDS:-$(dirname "$0")/../buildroot/board/zyperos/ports-cmds.txt}
PY=${PORTS_PYTHON:-$(dirname "$0")/../buildroot/board/zyperos/ports-python.txt}
LIST32=${PORTS_LIBS_ARMHF:-$(dirname "$0")/../buildroot/board/zyperos/ports-libs-armhf.txt}
[ -d "$TARGET" ] || { echo "ports-libs: no folder $TARGET" >&2; exit 2; }
[ -f "$LIST" ] || { echo "ports-libs: no list $LIST" >&2; exit 2; }
[ -f "$CMDS" ] || { echo "ports-libs: no list $CMDS" >&2; exit 2; }
[ -f "$PY" ] || { echo "ports-libs: no list $PY" >&2; exit 2; }
[ -z "$BOARD_LIST" ] || [ -f "$BOARD_LIST" ] || { echo "ports-libs: no list $BOARD_LIST" >&2; exit 2; }

# Whether the link at $1 (in TARGET) leads, by links inside TARGET, to a
# closed file the image's list names
closed() {
	p=$1 hops=0
	while [ -L "$p" ] && [ "$hops" -lt 16 ]; do
		l=$(readlink "$p")
		case $l in
		/boot/closed/*)
			name=${l#/boot/closed/}
			for f in "$TARGET"/usr/share/zyperos/closed/*.list; do
				[ -f "$f" ] && awk -v n="$name" '$2 == n { found = 1 } END { exit !found }' "$f" && return 0
			done
			return 1
			;;
		/*) p=$TARGET$l ;;
		*) p=$(dirname "$p")/$l ;;
		esac
		hops=$((hops + 1))
	done
	return 1
}
missing=0 n=0
for list in "$LIST" ${BOARD_LIST:+"$BOARD_LIST"}; do
	while read -r so pkg opt who; do
		case $so in '' | '#'*) continue ;; esac
		n=$((n + 1))
		if [ ! -e "$TARGET/usr/lib/$so" ] && [ ! -e "$TARGET/lib/$so" ] &&
			! closed "$TARGET/usr/lib/$so" && ! closed "$TARGET/lib/$so"; then
			echo "ports-libs: $so is not in the image ($pkg, $opt): $who" >&2
			missing=$((missing + 1))
		fi
	done < "$list"
done
if [ "$n" -eq 0 ]; then
	echo "ports-libs: $LIST lists no library" >&2
	exit 2
fi

c=0
while read -r cmd pkg opt who; do
	case $cmd in '' | '#'*) continue ;; esac
	c=$((c + 1))
	found=
	bb=
	for d in usr/bin bin usr/sbin sbin; do
		if [ -f "$TARGET/$d/$cmd" ] && [ -x "$TARGET/$d/$cmd" ]; then
			# A command another package provides is not BusyBox's applet
			# (GNU grep's options, which BusyBox's grep lacks)
			if [ "$pkg" != busybox ] && [ -L "$TARGET/$d/$cmd" ] &&
				[ "$(basename "$(readlink "$TARGET/$d/$cmd")")" = busybox ]; then
				bb=1
				continue
			fi
			found=1
			break
		fi
	done
	if [ -z "$found" ] && [ -n "$bb" ]; then
		echo "ports-libs: the command $cmd in the image is BusyBox's, not $pkg's ($opt): $who" >&2
		missing=$((missing + 1))
	elif [ -z "$found" ]; then
		echo "ports-libs: the command $cmd is not in the image ($pkg, $opt): $who" >&2
		missing=$((missing + 1))
	fi
done < "$CMDS"
if [ "$c" -eq 0 ]; then
	echo "ports-libs: $CMDS lists no command" >&2
	exit 2
fi

m=0
while read -r mod pkg opt who; do
	case $mod in '' | '#'*) continue ;; esac
	m=$((m + 1))
	found=
	for f in "$TARGET"/usr/lib/python3*/lib-dynload/"$mod".*so; do
		if [ -f "$f" ]; then
			found=1
			break
		fi
	done
	if [ -z "$found" ]; then
		echo "ports-libs: the Python module $mod is not in the image ($pkg, $opt): $who" >&2
		missing=$((missing + 1))
	fi
done < "$PY"
if [ "$m" -eq 0 ]; then
	echo "ports-libs: $PY lists no Python module" >&2
	exit 2
fi
a=0
if [ -e "$TARGET/lib/ld-linux-armhf.so.3" ]; then
	[ -f "$LIST32" ] || { echo "ports-libs: no list $LIST32" >&2; exit 2; }
	while read -r so pkg opt who; do
		case $so in '' | '#'*) continue ;; esac
		a=$((a + 1))
		if [ ! -e "$TARGET/usr/lib32/$so" ]; then
			echo "ports-libs: the 32-bit $so is not in the image's /usr/lib32 ($pkg, $opt in lib32_defconfig): $who" >&2
			missing=$((missing + 1))
		fi
	done < "$LIST32"
	if [ "$a" -eq 0 ]; then
		echo "ports-libs: $LIST32 lists no library" >&2
		exit 2
	fi
fi
[ "$missing" -eq 0 ] || exit 1
more=
[ "$a" -eq 0 ] || more=", and all $a 32-bit libraries its 32-bit ports load"
echo "ports-libs: all $n libraries the ports load, all $c commands they run and all $m Python modules they import are in the image$more"
