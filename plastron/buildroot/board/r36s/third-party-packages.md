# Packages in plastron's R36S image

Made from Buildroot's manifest of a release build by
`scripts/third-party.py`. A release's sources tar carries each one's
license text and source; `THIRD-PARTY.md` says more about the kernel,
the boot loader and the closed parts.

| Package | Version | License | From |
|---|---|---|---|
| aic8800 | 139780f220e8d9b3fe59d453996f208fc77ab9da | GPL-2.0-only (driver), PROPRIETARY (firmware) | https://github.com/shenmintao/aic8800d80/archive/139780f220e8d9b3fe59d453996f208fc77ab9da |
| alsa-lib | 1.2.15.3 | LGPL-2.1+ (library), GPL-2.0+ (aserver) | https://www.alsa-project.org/files/pub/lib |
| bash | 5.2.37 | GPL-3.0+ | https://ftpmirror.gnu.org/bash |
| busybox | 1.37.0 | GPL-2.0, bzip2-1.0.4 | https://www.busybox.net/downloads |
| bzip2 | 1.0.8 | bzip2 license | https://sourceware.org/pub/bzip2 |
| ca-certificates | 20260223 | GPL-2.0+ (script), MPL-2.0 (data) | https://snapshot.debian.org/archive/debian/20260223T202245Z/pool/main/c/ca-certificates |
| cardslot | 1.0 | GPL-3.0+ | plastron, https://github.com/ericreinsmidt/plastron |
| dav1d | 1.5.3 | BSD-2-Clause | https://download.videolan.org/pub/videolan/dav1d/1.5.3 |
| dbus | 1.14.10 | AFL-2.1 or GPL-2.0+ (library, tools), GPL-2.0+ (tools) | https://dbus.freedesktop.org/releases/dbus |
| diatom | from its repository | MPL-2.0 | Diatom, https://github.com/tarikbc/ZyperOS (diatom/) |
| dosfstools | 4.2 | GPL-3.0+ | https://github.com/dosfstools/dosfstools/releases/download/v4.2 |
| dropbear | 2026.91 | MIT, BSD-2-Clause, Public domain, Unlicense, WTFPL | https://matt.ucc.asn.au/dropbear/releases |
| e2fsprogs | 1.47.3 | GPL-2.0, MIT-like with advertising clause (libss and libet) | https://cdn.kernel.org/pub/linux/kernel/people/tytso/e2fsprogs/v1.47.3 |
| exfatprogs | 1.2.9 | GPL-2.0+ | https://github.com/exfatprogs/exfatprogs/releases/download/1.2.9 |
| expat | 2.8.1 | MIT | https://github.com/libexpat/libexpat/releases/download/R_2_8_1 |
| ffmpeg | 6.1.5 | LGPL-2.1+, libjpeg license | https://ffmpeg.org/releases |
| freetype | 2.14.3 | FTL or GPL-2.0+ | https://download.savannah.gnu.org/releases/freetype |
| gauge | 1.0 | GPL-3.0+ | plastron, https://github.com/ericreinsmidt/plastron |
| gcc-final | 15.2.0 | GPL-3.0-with-GCC-exception | https://ftpmirror.gnu.org/gcc/gcc-15.2.0 |
| glibc | 2.42-67-g4ebd33dd77eabe8d4c45232bed4b42a31d2f9edc | GPL-2.0+ (programs), LGPL-2.1+, BSD-3-Clause, MIT (library) | https://sourceware.org/git/glibc.git |
| grep | 3.12 | GPL-3.0+ | https://ftpmirror.gnu.org/grep |
| hostapd | 2.11 | BSD-3-Clause | http://w1.fi/releases |
| hwdog | 1.0 | GPL-3.0+ | plastron, https://github.com/ericreinsmidt/plastron |
| icu | 78.2 | ICU License | https://github.com/unicode-org/icu/releases/download/release-78.2 |
| jackswitch | 1.0 | GPL-3.0+ | plastron, https://github.com/ericreinsmidt/plastron |
| jimtcl | 0.83 | BSD-2-Clause | https://github.com/msteveb/jimtcl/archive/0.83 |
| jpeg-turbo | 3.1.2 | IJG (libjpeg), BSD-3-Clause (TurboJPEG), Zlib (SIMD) | https://github.com/libjpeg-turbo/libjpeg-turbo/releases/download/3.1.2 |
| libcurl | 8.20.0 | curl | https://curl.se/download |
| libdrm | 2.4.131 | MIT | https://dri.freedesktop.org/libdrm |
| libevdev | 1.13.5 | MIT | http://www.freedesktop.org/software/libevdev |
| libffi | 3.4.8 | MIT | https://github.com/libffi/libffi/releases/download/v3.4.8 |
| libglib2 | 2.86.5 | LGPL-2.1+ | https://download.gnome.org/sources/glib/2.86 |
| libglvnd | 1.7.0 | libglvnd license, Apache-2.0 (Khronos headers), MIT (Xorg; mesa; cJSON), BSD-1=Clause (uthash) | https://gitlab.freedesktop.org/glvnd/libglvnd/uploads/c24806c283070dc70700234ca8ffacf8 |
| libmodplug | d1b97ed0020bc620a059d3675d1854b40bd2608d | Public Domain | https://github.com/Konstanty/libmodplug/archive/d1b97ed0020bc620a059d3675d1854b40bd2608d |
| libnl | 3.11.0 | LGPL-2.1+ | https://github.com/thom311/libnl/releases/download/libnl3_11_0 |
| libogg | 1.3.6 | BSD-3-Clause | http://downloads.xiph.org/releases/ogg |
| libopenssl | 3.6.2 | Apache-2.0 | https://github.com/openssl/openssl/releases/download/openssl-3.6.2 |
| libpng | 1.6.58 | Libpng-2.0 | https://downloads.sourceforge.net/project/libpng/libpng16/1.6.58 |
| libpthread-stubs | 0.5 | MIT | http://xcb.freedesktop.org/dist |
| libpulse | 17.0 | LGPL-2.1+ | https://freedesktop.org/software/pulseaudio/releases |
| libsndfile | 1.2.2 | LGPL-2.1+ | https://github.com/libsndfile/libsndfile/releases/download/1.2.2 |
| libtheora | 1.2.0 | BSD-3-Clause | http://downloads.xiph.org/releases/theora |
| libudev-zero | 1.0.5 | ISC | https://github.com/illiliti/libudev-zero/archive/1.0.5 |
| libusb | 1.0.30 | LGPL-2.1+ | https://github.com/libusb/libusb/releases/download/v1.0.30 |
| libvorbis | 1.3.7 | BSD-3-Clause | https://downloads.xiph.org/releases/vorbis |
| libxcrypt | 4.5.2 | LGPL-2.1+ | https://github.com/besser82/libxcrypt/releases/download/v4.5.2 |
| libzlib | 1.3.2 | Zlib | https://www.zlib.net |
| linux | 7.1.2 | GPL-2.0 | https://cdn.kernel.org/pub/linux/kernel/v7.x |
| linux-firmware | 20251011 | Proprietary | https://cdn.kernel.org/pub/linux/kernel/firmware |
| linux-headers | 6.19.14 | GPL-2.0 | https://cdn.kernel.org/pub/linux/kernel/v6.x |
| mesa3d-px2 | 26.2.6 | MIT, SGI, Khronos | https://archive.mesa3d.org |
| mpg123 | 1.33.4 | LGPL-2.1 | https://downloads.sourceforge.net/project/mpg123/mpg123/1.33.4 |
| ncurses | 6.6-20251231 | MIT with advertising clause | https://github.com/ThomasDickey/ncurses-snapshots/archive/v6_6_20251231 |
| openal | 1.24.3 | LGPL-2.0+ | https://github.com/kcat/openal-soft/archive/1.24.3 |
| pcre2 | 10.47 | BSD-3-Clause | https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.47 |
| powerkey | 1.0 | GPL-3.0+ | plastron, https://github.com/ericreinsmidt/plastron |
| python3 | 3.14.5 | Python-2.0, others | https://python.org/ftp/python/3.14.5 |
| readline | 8.3 | GPL-3.0+ | https://ftpmirror.gnu.org/readline |
| rk915 | bf237144d8fde7dffaef1777350b23d5d40d0920 | GPL-2.0-only (driver), PROPRIETARY (rk915_fw.bin, rk915_patch.bin) | https://github.com/ImanolBarba/rk915/archive/bf237144d8fde7dffaef1777350b23d5d40d0920 |
| rtl8188eu | 2ef2819d2d3ef7701a739c66525bca4731c6abbf | GPL-2.0, proprietary (rtl8188eufw.bin firmware blob) | https://github.com/benetti-engineering/rtl8188eu/archive/2ef2819d2d3ef7701a739c66525bca4731c6abbf |
| sdl2 | 2.32.10 | Zlib | http://www.libsdl.org/release |
| sdl2_image | 2.8.12 | Zlib | http://www.libsdl.org/projects/SDL_image/release |
| sdl2_mixer | 2.6.3 | Zlib | http://www.libsdl.org/projects/SDL_mixer/release |
| sdl2_ttf | 2.24.0 | Zlib | http://www.libsdl.org/projects/SDL_ttf/release |
| splash | 1.0 | GPL-3.0+ | plastron, https://github.com/ericreinsmidt/plastron |
| sqlite | 3.51.3 | blessing | https://www.sqlite.org/2026 |
| syncthing | 2.2.0 | MPL-2.0, vendored dependencies licenses probably not listed | https://github.com/syncthing/syncthing/releases/download/v2.2.0 |
| tzdata | 2026b | Public domain | https://www.iana.org/time-zones/repository/releases |
| usb_modeswitch | 2.6.2 | GPL-2.0+, BSD-2-Clause | http://www.draisberghof.de/usb_modeswitch |
| usb_modeswitch_data | 20251207 | GPL-2.0+ | http://www.draisberghof.de/usb_modeswitch |
| usbdrive | 1.0 | GPL-3.0+ | plastron, https://github.com/ericreinsmidt/plastron |
| usbrole | 1.0 | GPL-3.0+ | plastron, https://github.com/ericreinsmidt/plastron |
| util-linux | 2.41.4 | GPL-2.0+, BSD-4-Clause, LGPL-2.1+ (libblkid, libfdisk, libmount), BSD-3-Clause (libuuid), BSD-2-Clause (xxhash), ISC (rfkill), MIT (hardlink, flock) | https://cdn.kernel.org/pub/linux/utils/util-linux/v2.41 |
| webp | 1.6.0 | BSD-3-Clause | http://downloads.webmproject.org/releases/webp |
| wireless-regdb | 2026.05.30 | ISC | https://cdn.kernel.org/pub/software/network/wireless-regdb |
| wpa_supplicant | 2.11 | BSD-3-Clause | http://w1.fi/releases |
| xz | 5.8.3 | Public Domain, BSD-0-Clause, GPL-2.0+, GPL-3.0+, LGPL-2.1+ | https://github.com/tukaani-project/xz/releases/download/v5.8.3 |
| zip | 3.0 | Info-ZIP | https://sourceforge.net/projects/infozip/files/Zip%203.x%20%28latest%29/3.0 |
| zstd | 1.5.7 | BSD-3-Clause or GPL-2.0 | https://github.com/facebook/zstd/releases/download/v1.5.7 |
| zyperos | from its repository | GPL-3.0+ | ZyperOS, https://github.com/tarikbc/ZyperOS |
| zyperos-eq | 1.0 | GPL-3.0 (plugin), LGPL-2.1+ (ladspa.h) | plastron, https://github.com/ericreinsmidt/plastron |
