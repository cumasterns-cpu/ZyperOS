CHECKS += check-portlibs
#@ handhelds
#| the libraries PortMaster's ports and their runtimes load from the system (plastron's
#| `board/zyperos/ports-libs.txt`: the LOVE runtime's, Stardew Valley's OpenAL, what the
#| Westonpack runtime takes beyond its own folder, libevdev, libbz2 and libudev among them, and
#| Blupimania's libwebpdemux with the rest of libwebp, Dodgin Diamonds 2D's libmodplug, and what the
#| libraries ports carry from Debian and Ubuntu load: libzstd, libpulse-simple, libsndfile, GLib and
#| libdbus, Yatka's among them) and the commands PortMaster and their scripts run from it
#| (`board/zyperos/ports-cmds.txt`: bash, python3, zip, pgrep, pkill, unzip...) and the Python
#| modules they import from its Python (`board/zyperos/ports-python.txt`: PortMaster's _ctypes,
#| _ssl and zlib, the katanazero port's _bz2...) asked for in the image of each handheld in
#| config/handhelds whose ZyperOS runs ports (`HAS_PORTS=1` in its `sd/<device>/device.sh`: the
#| Pixel 2, the R36S, the Brick, the Smart Pro and the G350; a handheld another's image carries, as
#| config/handhelds says, that image's), its Buildroot config, package list and board's own list read
#| from its image's plastron flavor as its release reads them (one that runs ports and has no flavor
#| fails): each option set in its Buildroot config, each BusyBox applet's set in the BusyBox
#| fragments its defconfig lists (the ports' own, `board/zyperos/ports-busybox.fragment`, last), and
#| each package in its package list, and the Brick's fragments as on 1.1.1-rc.7 fail on pgrep and
#| pkill; the Pixel 2's GPU libraries (`board/px2/ports-libs.txt`, Mesa's and libglvnd's in front of
#| it, OpenGL ES 1.1 for Return to Castle Wolfenstein and libOpenGL.so.0, desktop OpenGL with no GLX
#| for the ports that ask SDL for it, among them) held for every handheld on the Pixel 2's system (the
#| R36S, the G350), each one built by Mesa's meson options (`package/mesa3d-px2`), Mesa built as
#| libglvnd's vendor for libglvnd's, and Mesa as 1.1.1 built it, with no OpenGL ES 1, fails on
#| libGLESv1_CM.so.1, Mesa with no desktop GL on libOpenGL.so.0, Mesa never libglvnd's vendor and the
#| R36S's config with no libglvnd (1.1.2-rc.2's) on each of libglvnd's four; then plastron's
#| `scripts/ports-libs.sh`, which
#| its release runs over the built Pixel 2 image, over made-up roots: all there passes, one missing,
#| a link to nothing or a command that is no program fails and names it, 1.1.0-rc.6's image without
#| libevdev.so.2 and libbz2.so.1.0, 1.1.0's without libudev.so.1 and zip, and the Brick's 1.1.1-rc.7
#| without pgrep and pkill fail on those two, 1.1.1's without Python's _bz2 on it alone, naming the
#| katanazero port, and 1.1.1-rc.11's without libwebp and libmodplug on those five, libwebpdemux.so.2
#| and libmodplug.so.1 among them, and 1.1.1's without what Yatka's libraries load on those eight
#| (the Brick's, with GLib and D-Bus, on the other four), and 1.1.2-rc.1's without ICU (libicuuc, libicui18n and
#| libicudata, for the .NET ports) on those three and with BusyBox's grep, which has neither --line-buffered nor -P,
#| on grep alone, where GNU grep's is asked for; and the 32-bit ARM libraries PortMaster's 32-bit ports load
#| (`board/zyperos/ports-libs-armhf.txt`, plastron's lib32: SDL2, Mesa's OpenGL ES and GBM, OpenAL and the rest
#| box86 and the armhf-only ports ask for), each option set in `configs/lib32_defconfig`, taken by the RK3326
#| handhelds' flavors (`board/zyperos/ports-lib32.config`) and by no A133 or A523 one, and a root with the armhf
#| loader without the 32-bit SDL2 in /usr/lib32 fails on it (no image built)
