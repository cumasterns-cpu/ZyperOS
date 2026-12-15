#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The container half of tools/j2me3d/probe.sh (read that first): build
# libjavam3g.so, libj2me3dprobe.so and the probe's classes, and run M3GProbe
# on ZyperOS's J2ME runtime with Mesa's surfaceless EGL on llvmpipe.
set -e
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends \
	gcc g++ libc6-dev libegl-dev libgles-dev zlib1g-dev patch \
	openjdk-17-jdk-headless libegl-mesa0 libgl1-mesa-dri > /dev/null

W=/tmp/w
mkdir -p $W /out/lib /out/classes
tar -xzf /src.tar.gz -C $W
S=$W/J2ME-Loader-$PIN
( cd $S && patch -p1 -s < /probe/m3g-linux.patch )

# libjavam3g.so from the files and flags of J2ME Loader's m3g/Android.mk
M=$S/app/src/main/cpp/m3g
JI=$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")/include
DEF="-DM3G_TARGET_ANDROID -DM3G_GL_ES_1_1"
cd $W
gcc -O3 -fPIC $DEF -I$M/inc -c $M/src/m3g_core.c -o m3g_core.o
for f in CSynchronization.cpp m3g_android_java_api.cpp src/m3g_android.cpp src/m3g_android_gl.cpp; do
	g++ -O3 -fPIC $DEF -I$M/inc -I$M -I$JI -I$JI/linux -c $M/$f -o "$(basename $f .cpp).o"
done
g++ -shared -Wl,--no-undefined -o /out/lib/libjavam3g.so m3g_core.o CSynchronization.o \
	m3g_android_java_api.o m3g_android.o m3g_android_gl.o -lEGL -lGLESv1_CM -lz -lpthread
gcc -O2 -fPIC -shared -Wall -Wextra -Werror -Wl,--no-undefined -I$JI -I$JI/linux \
	/probe/glinfo.c -o /out/lib/libj2me3dprobe.so -lEGL -lGLESv1_CM

# Nokia's M3G classes (J2ME Loader's, patched) and the probe's own
mkdir -p $W/java/javax/microedition
cp -r $S/app/src/main/java/javax/microedition/m3g $W/java/javax/microedition/
cp -r /probe/java/. $W/java/
javac --release 8 -Xlint:-options -nowarn -d /out/classes $(find $W/java -name '*.java')

# ZyperOS's J2ME runtime, as the handheld has it
mkdir -p /tmp/rt
tar -xzf /rt.tar.gz -C /tmp/rt
JAVA=$(find /tmp/rt -path '*/bin/java' -type f | head -1)
"$JAVA" -version 2>&1 | head -1 | sed 's/^/runtime: /' | tee /out/probe.log

# Mesa's default EGL display surfaceless, as ZyperOS's Mesa has it, on
# llvmpipe (no GPU here)
EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 \
	"$JAVA" -Djava.awt.headless=true -Djava.library.path=/out/lib \
	-cp /out/classes M3GProbe /out/m3gprobe.png 120 2>&1 | tee -a /out/probe.log
exit $(grep -q '^m3gprobe: PASS' /out/probe.log && echo 0 || echo 1)
