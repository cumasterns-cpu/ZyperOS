#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# tools/j2me3d/probe.sh: J2ME 3D on the GPU, the first piece. J2ME Loader's
# M3G (JSR-184), which is Nokia's own M3G core through JNI, built for Linux
# and run on a desktop JVM with no window, as a J2ME port of J2ME Loader
# would run it beside Diatom: the 3D drawn by OpenGL ES 1.1 into an EGL
# pbuffer on the default display, then read back into the game's canvas.
#
# It fetches J2ME Loader at a pinned commit (Apache-2.0; its M3G is Nokia's,
# EPL-1.0) by sha256, applies m3g-linux.patch (the three Android-only bits of
# its M3G: the canvas Bitmap, the log, an NDK header), and in a Debian arm64
# container builds libjavam3g.so as J2ME Loader's Android.mk builds it
# (-DM3G_TARGET_ANDROID -DM3G_GL_ES_1_1, the same source files, -lEGL
# -lGLESv1_CM -lz) and the probe's Java (java/: M3GProbe and the few lcdui,
# io and util classes Nokia's M3G classes need, which a port gets from J2ME
# Loader's own). It runs M3GProbe on the Java runtime ZyperOS ships for J2ME
# (vendor/freej2me, Temurin 21 made with jlink: java.base and java.desktop)
# with Mesa on the container's default EGL display, surfaceless as ZyperOS's
# own Mesa build is (plastron/buildroot/package/mesa3d-px2: no platforms, so
# its native platform is surfaceless), on llvmpipe since the container has
# no GPU. M3GProbe says what it checks; its exit status is the probe's.
#
#   tools/j2me3d/probe.sh [OUT]      OUT: /tmp/zyperos-j2me3d by default
#
# What it leaves in OUT: probe.log (the GL strings, the checks, the frame
# times at 176x208, 240x320 and 640x360), m3gprobe.png (the 240x320 frame),
# and lib/ (libjavam3g.so and libj2me3dprobe.so for linux-arm64) and
# classes/, which run the same way on a handheld, with the runtime above:
#
#   java -Djava.awt.headless=true -Djava.library.path=lib -cp classes M3GProbe OUT.png
#
# Under heavy-lock.sh, as any container build; a few minutes, most of it
# Debian's packages.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
OUT=${1:-/tmp/zyperos-j2me3d}
NAME=${J2ME3D_CONTAINER:-zy-j2me3d-probe}

PIN=4c6da8438d9226973820b3de902f35efc225d952        # nikita36078/J2ME-Loader, master, 2026-12-13
TAR_SHA=8e871fc988d22aa4b95095db6dca6d11951e1a374f43494d39b6641ba85593bc
RUNTIME=${ZYPEROS_VENDOR:-$ROOT/vendor}/freej2me/freej2me_plus_runtime_linux-arm64.tar.gz

[ -f "$RUNTIME" ] || { echo "probe: no $RUNTIME (mk/build-freej2me.sh, or ZYPEROS_VENDOR)" >&2; exit 1; }
mkdir -p "$OUT/dl"
TAR="$OUT/dl/J2ME-Loader-$PIN.tar.gz"
if [ ! -f "$TAR" ]; then
	curl -fsSL -o "$TAR.part" "https://github.com/nikita36078/J2ME-Loader/archive/$PIN.tar.gz"
	mv "$TAR.part" "$TAR"
fi
GOT=$(shasum -a 256 "$TAR" | cut -d' ' -f1)
[ "$GOT" = "$TAR_SHA" ] || { echo "probe: $TAR sha256 $GOT, expected $TAR_SHA" >&2; exit 1; }

docker run --rm --platform linux/arm64 --name "$NAME" \
	-v "$HERE:/probe:ro" -v "$OUT:/out" -v "$TAR:/src.tar.gz:ro" -v "$RUNTIME:/rt.tar.gz:ro" \
	-e PIN="$PIN" debian:bookworm-slim timeout 900 sh /probe/in-container.sh
