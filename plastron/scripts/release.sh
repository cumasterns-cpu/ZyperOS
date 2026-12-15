#!/bin/sh
# Runs inside the build container (make release), once per device. Builds the
# device's ZyperOS image without the developer's SSH key and puts what a
# release carries in /work/release/v<version>, for the Makefile to copy out:
#
#   ZyperOS-v<version>-<device>.img.xz        the card image, compressed
#   ZyperOS-v<version>-<device>-sources.tar   the licenses and sources of
#                                            everything in it
#   ZyperOS-v<version>-<device>-update.zpk    System Update's pack and its
#   ZyperOS-<device>-update.txt.unsigned     list, for ZyperOS's release.sh
#                                            to sign (the Pixel 2's)
#   ZyperOS-v<version>-<device>-system.zpk    the same for the system (root,
#   ZyperOS-<device>-system.txt.unsigned     kernel, device tree), for a card
#                                            with two system slots
#
# <device> is a handheld whose flavor (buildroot/board/<board>/<flavor>.flavor,
# scripts/flavor.sh) has RELEASE=1: each one ZyperOS's config/devices
# lists. The Makefile writes SHA256SUMS over the devices' files once all are
# built.
#
# Each build starts from an empty output folder of its own, never the
# everyday build's: Buildroot never takes out a file a package stopped
# installing, so an image built on top of older builds can carry dead files
# (the Brick's carried an old /usr/share/zyperos/brick, 2026-10-24).
set -eu

VERSION=$1
DEVICE=$2
# The device's flavor says the system that is its, its board and what the
# release needs of it
. /src/scripts/flavor.sh
flavor=$(flavor_of_device "$DEVICE")
if [ -z "$flavor" ] || [ "$(flavor_get "$flavor" RELEASE)" != 1 ]; then
	echo "release: no release build for $DEVICE (no buildroot/board/*/*.flavor with DEVICE=$DEVICE and RELEASE=1)" >&2
	exit 1
fi
FLAVOR=$(basename "$flavor" .flavor)
BOARD=$(basename "$(dirname "$flavor")")
NAME=ZyperOS-v$VERSION-$DEVICE
# For PROPRIETARY.txt
DEVICE_NAME=$(flavor_get "$flavor" SYSTEM_NAME)
[ -n "$DEVICE_NAME" ] || DEVICE_NAME=$(flavor_get "$flavor" NAME)
OUTPUT=/work/release-output-$DEVICE
# A folder of each version's own: a release of another version, or a test
# card's release build, never empties it or writes its lists over this one's
# (two builds of one device still wait for each other on its output's lock)
RELEASE=/work/release/v$VERSION
SOURCES=$OUTPUT/legal-info/sources

# Its output's lock before emptying it; build.sh finds it held (scripts/lock.sh)
. /src/scripts/lock.sh
plastron_lock "$OUTPUT"
# And the output of its 32-bit libraries' build beside it (package/lib32),
# which build.sh builds first, as empty
rm -rf "$OUTPUT" "$OUTPUT-lib32"
PLASTRON_RELEASE=1 FLAVOR=$FLAVOR PLASTRON_OUTPUT=$OUTPUT sh /src/scripts/build.sh all legal-info
# The 32-bit libraries' packages are in the image too: their manifest,
# licenses and sources go in its legal-info, in lib32/
LIB32_MANIFEST=
if [ -f "$OUTPUT-lib32/legal-info/manifest.csv" ]; then
	cp -a "$OUTPUT-lib32/legal-info" "$OUTPUT/legal-info/lib32"
	LIB32_MANIFEST=$OUTPUT/legal-info/lib32/manifest.csv
fi

# The package list on the card and in the repository is this build's: one
# that no longer matches would credit what the image doesn't carry, or miss
# what it does
python3 /src/scripts/third-party.py "$OUTPUT/legal-info/manifest.csv" "$DEVICE" $LIB32_MANIFEST > /tmp/third-party-$DEVICE.md
if ! cmp -s /tmp/third-party-$DEVICE.md "/src/buildroot/board/$BOARD/third-party-packages.md"; then
	echo "release: buildroot/board/$BOARD/third-party-packages.md doesn't match this build's packages:" >&2
	diff "/src/buildroot/board/$BOARD/third-party-packages.md" /tmp/third-party-$DEVICE.md >&2 || true
	echo "release: run make third-party, check and commit the list, and build again" >&2
	exit 1
fi

# Checked, not trusted: the build has no key of its own to leave behind, but a
# leftover in the output from a development build would ship to everyone
if [ -e "$OUTPUT/target/root/.ssh" ]; then
	echo "release: $OUTPUT/target/root/.ssh is in the image" >&2
	exit 1
fi
if [ -e "$OUTPUT/target/etc/init.d/S50dropbear" ]; then
	echo "release: dropbear's start script is in the image" >&2
	exit 1
fi
# And the programs the device's ZyperOS runs from the image are (its
# flavor's IMAGE_NEEDS, which says why): on the Pixel 2, dropbear itself,
# which USB File Transfer starts for SSH over the cable
for f in $(flavor_get "$flavor" IMAGE_NEEDS); do
	if [ ! -x "$OUTPUT/target/$f" ]; then
		echo "release: /$f is not in the image; $DEVICE's ZyperOS needs it ($flavor, IMAGE_NEEDS)" >&2
		exit 1
	fi
done
# And on a system with the ports' part (board/zyperos/ports.config, which
# brings bash), every library PortMaster's ports and runtimes load from the
# system (board/zyperos/ports-libs.txt, and the board's own list where it
# has one), every command their scripts run from it (ports-cmds.txt) and
# every Python module they import (ports-python.txt): one missing stops each
# port that needs it. The Pixel 2's, the Brick's and the Smart Pro's.
if grep -q '^BR2_PACKAGE_BASH=y' "$OUTPUT/.config"; then
	BOARD_PORTS=/src/buildroot/board/$BOARD/ports-libs.txt
	[ -f "$BOARD_PORTS" ] || BOARD_PORTS=
	if ! sh /src/scripts/ports-libs.sh "$OUTPUT/target" $BOARD_PORTS; then
		echo "release: a library, command or Python module the ports need is not in the image (board/zyperos/ports-libs.txt, ports-cmds.txt, ports-python.txt${BOARD_PORTS:+, $BOARD_PORTS})" >&2
		exit 1
	fi
fi

# What the board builds outside Buildroot, which legal-info has no source
# for: its boot loader, its kernel, and a note on closed parts. Each released
# board says so in its own file, even where that is nothing
board_sources=/src/buildroot/board/$BOARD/release-sources.sh
if [ ! -f "$board_sources" ]; then
	echo "release: no buildroot/board/$BOARD/release-sources.sh: a released board says what of it is built outside Buildroot" >&2
	exit 1
fi
. "$board_sources"
# Copied from a working tree on a Mac, so Finder's files come too
find "$SOURCES" -name .DS_Store -delete

# Buildroot itself is GPL-2.0+, and its makefiles and patches built every
# package in the image, but legal-info never saves it (it says so on every
# run). The release tarball the build started from goes in.
BUILDROOT_VERSION=$(sed -n 's/^BUILDROOT_VERSION=//p' /src/scripts/build.sh)
mkdir -p "$OUTPUT/legal-info/buildroot-source"
cp "/work/dl/buildroot-$BUILDROOT_VERSION.tar.xz" "$OUTPUT/legal-info/buildroot-source/"

# The libretro cores ZyperOS fetches are not Buildroot packages, so
# legal-info has no source for them: their sources are in ZyperOS's cores
# release, each copyleft one at the commit of the binary it ships
# (ZyperOS's mk/release-cores.sh). Said here, where the rest of the sources
# are.
CORES_TAG=$(sed -n 's/^CORES_TAG=//p' /zyperos/mk/fetch-vendor.sh 2>/dev/null || true)
if [ -n "$CORES_TAG" ]; then
	cat > "$OUTPUT/legal-info/CORES-SOURCE.txt" <<-EOF
	The libretro cores in ZyperOS/cores that mk/fetch-vendor.sh fetches are
	not built here, so their sources are not in this archive. They are in
	ZyperOS's cores release, $CORES_TAG:

	  https://github.com/tarikbc/ZyperOS/releases/tag/$CORES_TAG

	with the exact binaries, and for each core under a GPL or an LGPL an
	archive of its source at the commit of that binary,
	<core>-<commit>-source.tar.gz, all in its SHA256SUMS. Each core, its
	license and its source are listed in THIRD-PARTY-LICENSES.md in
	ZyperOS's repository and in the card's Licenses folder.
	EOF
fi

mkdir -p "$RELEASE"
rm -f "$RELEASE/$NAME.img.xz" "$RELEASE/$NAME-sources.tar"
xz -T0 -9 -c "$OUTPUT/images/sdcard.img" > "$RELEASE/$NAME.img.xz"
tar -C "$OUTPUT" -cf "$RELEASE/$NAME-sources.tar" legal-info
ls -l "$RELEASE/$NAME.img.xz" "$RELEASE/$NAME-sources.tar"

# System Update's pack and list (ZyperOS's tools/update-pack.py and
# docs/updates.md): this image's own ZyperOS folder, so an update over the
# air installs exactly what a freshly written card gets. The list comes out
# unsigned: ZyperOS's tools/release.sh signs it on the Mac that holds the
# key, which this container never sees. A ZyperOS from before System Update
# has no packer, and its release has no update.
CARDDIR=$OUTPUT/target/usr/share/zyperos/card
rm -f "$RELEASE/$NAME-update.zpk" "$RELEASE/ZyperOS-$DEVICE-update.txt.unsigned"
if [ -f /zyperos/tools/update-pack.py ] && [ -f "$CARDDIR/ZyperOS/zyperos-update" ]; then
	# What's New on the device: the release notes' first points, signed
	# with the list
	python3 /zyperos/tools/update-pack.py --payload "$CARDDIR/ZyperOS" --card-extra "$CARDDIR" \
		--version "$VERSION" --device "$DEVICE" --out "$RELEASE" \
		--notes "/zyperos/docs/releases/v$VERSION.md"
	ls -l "$RELEASE/$NAME-update.zpk" "$RELEASE/ZyperOS-$DEVICE-update.txt.unsigned"
	# And the system itself, for a card with two system slots: the root, the
	# kernel and the device tree, which zyperos-update writes into the slot
	# that is not running (ZyperOS's docs/updates.md, layer 2). The same
	# key signs it.
	SYS=/tmp/release-system-$DEVICE
	rm -rf "$SYS"
	mkdir -p "$SYS/boot"
	cp "$OUTPUT/images/rootfs.squashfs" "$SYS/root.squashfs"
	cp "$OUTPUT/images/Image" "$SYS/boot/"
	for dtb in "$OUTPUT/images/"*.dtb; do cp "$dtb" "$SYS/boot/"; done
	# And the boot files its boot script reads beside them (its flavor's
	# SYSTEM_BOOT): the Brick's boot.scr boots the LZ4 kernel and its
	# initramfs, rootswitch (board/brick/boot-slot.cmd), and Image stays for
	# U-Boot's own fallback
	for f in $(flavor_get "$flavor" SYSTEM_BOOT); do cp "$OUTPUT/images/$f" "$SYS/boot/"; done
	# And the LZ4 form of the ones its flavor's SYSTEM_BOOT_LZ4 names (the
	# Pixel 2's kernel), in boot/lz4/ under the same name: System
	# Update puts it in the slot in their place where U-Boot unpacks it at
	# speed (ZyperOS's docs/updates.md, "The kernel's form"). A
	# zyperos-update from before skips boot/'s folders
	for f in $(flavor_get "$flavor" SYSTEM_BOOT_LZ4); do
		mkdir -p "$SYS/boot/lz4"
		cp "$OUTPUT/images/$f.lz4" "$SYS/boot/lz4/$f"
	done
	# The closed files the system links to and never carries (the Brick's
	# and the Smart Pro's), as its own lists name them, from
	# board/brick/closed-files.txt: the list names each with its sum and URL,
	# and the device fetches the ones its card lacks before it switches
	CLOSED=$OUTPUT/target/usr/share/zyperos/closed
	rm -f "$RELEASE/$NAME-system.zpk" "$RELEASE/ZyperOS-$DEVICE-system.txt.unsigned"
	python3 /zyperos/tools/update-pack.py --kind system --payload "$SYS" \
		--version "$VERSION" --device "$DEVICE" --out "$RELEASE" \
		--notes "/zyperos/docs/releases/v$VERSION.md" \
		$( [ -d "$CLOSED" ] && echo "--closed $CLOSED" )
	ls -l "$RELEASE/$NAME-system.zpk" "$RELEASE/ZyperOS-$DEVICE-system.txt.unsigned"
fi
