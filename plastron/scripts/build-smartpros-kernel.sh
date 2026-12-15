#!/bin/sh
# The TrimUI Smart Pro S's kernel: Allwinner's Linux 5.15 BSP for the A523,
# as Radxa publishes it, plus board/smartpros/linux/patches, its
# smartpros_defconfig and its device tree (board/smartpros/dts). Arm's
# Mali kbase is built in (patch 0001); the AIC8800's Wi-Fi and Bluetooth
# drivers, cfg80211 and Bluetooth are modules, loaded after the first
# frame. Runs in plastron-brick-kernel (docker/brick-kernel) for its GCC 10,
# the major version TrimUI built its own 5.15 with (GCC 10.3). Output in
# /work/smartpros-kernel/images: Image, smartpros.dtb and the modules
# stripped of debug info.
#
# Or another board on the A523's kernel (its argument, smartpros when
# none): one whose flavor says SOC=a523 (buildroot/board/<board>/*.flavor,
# scripts/flavor.sh), with its own linux/<board>_defconfig, linux/patches
# and dts/sun55iw3p1-trimui-*.dts.
#
#   sh build-smartpros-kernel.sh [board]
set -eu
DEV=${1:-smartpros}
. /src/scripts/flavor.sh
soc=
for f in "$PLASTRON_BOARDS/$DEV"/*.flavor; do
	[ -f "$f" ] && soc=$(flavor_get "$f" SOC)
done
if [ "$soc" != a523 ]; then
	echo "build-smartpros-kernel: no board $DEV on the A523's kernel (no buildroot/board/$DEV/*.flavor with SOC=a523)" >&2
	exit 2
fi

# The kernel and the BSP as Radxa pairs them in its own package of this
# kernel (radxa-pkg/linux-aw2501 5.15.147-20, its src and bsp submodules):
# radxa/kernel, branch allwinner-aiot-linux-5.15 (5.15.147, the version
# TrimUI's own kernel says), and radxa/allwinner-bsp, branch
# cubie-aiot-v1.4.6, which goes in as bsp/. GitHub's archives of the two
# commits, checked by SHA-256.
LINUX_COMMIT=e41499895c17074874f4c48ff04041c57d8dfd99
LINUX_SHA256=d2abbefe5e342077e823dabcccbb1b2afe6c48bb922c26b7cd97467738d61b21
BSP_COMMIT=2045a3ca2a01f088c0314dc924bda59d154e363e
BSP_SHA256=237af614d0556a820ec7b9fc0e52414644155c922f3d26054b2d16ba5208463f

# Where it builds, and what it says about itself, fixed so the same sources
# always build the same bytes (the Brick's kernel's choices)
KDIR=${KERNEL_DIR:-/work/$DEV-kernel}
SRC=${KERNEL_SRC:-$KDIR/linux}
OUT=${KERNEL_OUT:-$KDIR/out}
export KBUILD_BUILD_VERSION=${KBUILD_BUILD_VERSION:-1}
export KBUILD_BUILD_TIMESTAMP=${KBUILD_BUILD_TIMESTAMP:-Wed Oct 14 00:00:00 UTC 2026}
export KBUILD_BUILD_USER=${KBUILD_BUILD_USER:-plastron}
export KBUILD_BUILD_HOST=${KBUILD_BUILD_HOST:-plastron}
export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-1791936000}

BOARD=/src/buildroot/board/$DEV
IMAGES=$KDIR/images
# One kernel build in a folder at a time (scripts/lock.sh)
. /src/scripts/lock.sh
plastron_lock "$KDIR"
mkdir -p /work/dl "$IMAGES"

fetch() {
	[ -f "/work/dl/$1" ] || wget -q -O "/work/dl/$1" "$2"
	echo "$3  /work/dl/$1" | sha256sum -c - >/dev/null
}
fetch "linux-radxa-$LINUX_COMMIT.tar.gz" \
	"https://github.com/radxa/kernel/archive/$LINUX_COMMIT.tar.gz" "$LINUX_SHA256"
fetch "allwinner-bsp-$BSP_COMMIT.tar.gz" \
	"https://github.com/radxa/allwinner-bsp/archive/$BSP_COMMIT.tar.gz" "$BSP_SHA256"

rm -rf "$SRC" "$OUT"
mkdir -p "$SRC/bsp" "$OUT"
tar -C "$SRC" --strip-components=1 -xzf "/work/dl/linux-radxa-$LINUX_COMMIT.tar.gz"
tar -C "$SRC/bsp" --strip-components=1 -xzf "/work/dl/allwinner-bsp-$BSP_COMMIT.tar.gz"
cd "$SRC"
# The two trees joined as Radxa's package joins them (its Makefile.local):
# the BSP's device tree includes and bindings where the kernel's device
# trees find them, and the header Allwinner's SDK writes with the BSP's
# version, which the clock driver prints once
cp bsp/configs/linux-5.15/*.dtsi arch/arm64/boot/dts/allwinner/
cp -R bsp/include/dt-bindings/. include/dt-bindings/
printf '#define AW_BSP_VERSION "%s"\n' "$(echo $BSP_COMMIT | cut -c1-10)" > bsp/include/sunxi-autogen.h
for p in "$BOARD"/linux/patches/*.patch; do patch -p1 -F0 -s --batch < "$p"; done
cp "$BOARD/linux/${DEV}_defconfig" arch/arm64/configs/

# The same compiler name on any computer, Arm or x86 (docker/brick-kernel),
# and the cross compiler's header folder recorded as the native one's, as
# the Brick's kernel does
CROSS_COMPILE=aarch64-linux-gnu-
export KCFLAGS=-fdebug-prefix-map=/usr/lib/gcc-cross/=/usr/lib/gcc/
# BSP_TOP: where the BSP's Kconfig files find each other (Radxa's package
# passes the same); LICHEE_KERN_DIR keeps the BSP's out-of-tree GPU
# Makefile, which Kbuild reads in bsp/, quiet
k() {
	make -s -C "$SRC" O="$OUT" ARCH=arm64 CROSS_COMPILE=$CROSS_COMPILE BSP_TOP=bsp/ \
		LICHEE_KERN_DIR=./ LOCALVERSION= -j"$(nproc)" "$@"
}
k ${DEV}_defconfig
k Image modules

cp "$OUT/arch/arm64/boot/Image" "$IMAGES/"
# The modules, loaded after the first frame: the AIC8800's three (its
# platform part, its Wi-Fi and its Bluetooth sleep control), cfg80211, which
# the Wi-Fi driver needs, and Bluetooth with its UART transport and RFCOMM,
# as the Brick's
W=$OUT/bsp/drivers/net/wireless/aic8800/sdio
for m in "$W/aic8800_bsp/aic8800_bsp.ko" "$W/aic8800_fdrv/aic8800_fdrv.ko" \
	"$W/aic8800_btlpm/aic8800_btlpm.ko" "$OUT/net/wireless/cfg80211.ko" \
	"$OUT/net/bluetooth/bluetooth.ko" "$OUT/net/bluetooth/rfcomm/rfcomm.ko" \
	"$OUT/drivers/bluetooth/hci_uart.ko"; do
	${CROSS_COMPILE}strip --strip-debug -o "$IMAGES/$(basename "$m")" "$m"
done

# Its device tree, from board/<board>/dts/sun55iw3p1-trimui-<id>.dts on the
# BSP's sun55iw3p1.dtsi, through the C preprocessor as the kernel's own
# device trees are built, and the kernel's dtc with its default warnings
for dts in "$BOARD"/dts/sun55iw3p1-trimui-*.dts; do
	id=${dts##*/sun55iw3p1-trimui-}
	id=${id%.dts}
	gcc -E -nostdinc -I "$BOARD/dts" -I "$SRC/arch/arm64/boot/dts/allwinner" -I "$SRC/include" \
		-I "$SRC/scripts/dtc/include-prefixes" -undef -D__DTS__ -x assembler-with-cpp \
		-o "$OUT/$id.dts.tmp" "$dts"
	"$OUT/scripts/dtc/dtc" -O dtb -o "$IMAGES/$id.dtb" -b 0 -i "$BOARD/dts" \
		-Wno-interrupt_provider -Wno-unit_address_vs_reg -Wno-avoid_unnecessary_addr_size \
		-Wno-alias_paths -Wno-graph_child_address -Wno-simple_bus_reg -Wno-unique_unit_address \
		"$OUT/$id.dts.tmp"
done
[ -f "$IMAGES/$DEV.dtb" ] || { echo "build-smartpros-kernel: no $DEV.dtb (board/$DEV/dts/sun55iw3p1-trimui-$DEV.dts)" >&2; exit 1; }
# The Smart Pro S's motor: its power, PH12, the vibrator's supply and
# nothing else's, in the tree just built (make check-smartpros-motor holds
# the source)
if [ "$DEV" = smartpros ]; then
	python3 -I /src/scripts/smartpros-motor-check.py --dtb "$IMAGES/$DEV.dtb" --dtc "$OUT/scripts/dtc/dtc"
fi
strings "$IMAGES/Image" | grep -m1 "^Linux version"
