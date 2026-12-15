# The handheld this system is for (Config.in's BR2_PLASTRON_DEVICE) and its
# build as ZyperOS states it, ZYDEV_*: its Diatom port, the helpers its
# payload carries (ZyperOS's config/device/<id>.mk, from
# src/device/<id>_build.c). Read once, here, before the packages that use it.
PLASTRON_DEVICE = $(call qstrip,$(BR2_PLASTRON_DEVICE))
-include /zyperos/config/device/$(PLASTRON_DEVICE).mk

include $(sort $(wildcard $(BR2_EXTERNAL_PX2_PATH)/package/*/*.mk))

# The RTL8188GU / RTL8710BU's firmware (rtl8xxxu, 0bda:b711): linux-firmware
# has rtlwifi/rtl8710bufw_SMIC.bin and rtl8710bufw_UMC.bin (the chip's two
# foundry versions, the driver loads the one it reads from the chip), but
# Buildroot's RTL_81XX option names neither. Added to its file list here, under
# that option, with the same licence (LICENCE.rtlwifi_firmware.txt, already in
# the list). The list is read when the package builds, so after its own .mk.
ifeq ($(BR2_PACKAGE_LINUX_FIRMWARE_RTL_81XX),y)
LINUX_FIRMWARE_FILES += rtlwifi/rtl8710bufw_SMIC.bin rtlwifi/rtl8710bufw_UMC.bin
endif

# The Pixel 2 device tree comes from ROCKNIX (board/px2/dts), including its
# own rk3326.dtsi, which replaces mainline's the same way ROCKNIX's build does.
# Copied in before every kernel build, not once after the source is patched:
# as a post-patch hook an edit here never reached a rebuilt kernel (the LED
# polarity fix, 2026-10-08), only one built from a fresh source tree.
define PX2_LINUX_ADD_DTS
	cp $(BR2_EXTERNAL_PX2_PATH)/board/px2/dts/* $(@D)/arch/arm64/boot/dts/rockchip/
	grep -q rk3326s-gkd-pixel2 $(@D)/arch/arm64/boot/dts/rockchip/Makefile || \
		echo 'dtb-$$(CONFIG_ARCH_ROCKCHIP) += rk3326s-gkd-pixel2.dtb' >> $(@D)/arch/arm64/boot/dts/rockchip/Makefile
endef
# Only for the Pixel 2's kernel: QEMU's builds none
ifneq ($(findstring pixel2,$(BR2_LINUX_KERNEL_INTREE_DTS_NAME)),)
LINUX_PRE_BUILD_HOOKS += PX2_LINUX_ADD_DTS
endif

# The R36S's device trees (board/r36s/dts: ROCKNIX's and ZyperOS's over it),
# on the Pixel 2's rk3326.dtsi, as the Pixel 2's are added, and built with
# their symbols (-@), so the boot script can lay a panel's overlay on them
# (board/r36s/boot-prelude.cmd)
define R36S_LINUX_ADD_DTS
	cp $(BR2_EXTERNAL_PX2_PATH)/board/px2/dts/rk3326.dtsi $(BR2_EXTERNAL_PX2_PATH)/board/r36s/dts/* \
		$(@D)/arch/arm64/boot/dts/rockchip/
	grep -q rk3326-gameconsole-r36s-clone-zyperos $(@D)/arch/arm64/boot/dts/rockchip/Makefile || \
		printf '%s\n' 'dtb-$$(CONFIG_ARCH_ROCKCHIP) += rk3326-gameconsole-r36s.dtb rk3326-gameconsole-r36s-zyperos.dtb' \
		'dtb-$$(CONFIG_ARCH_ROCKCHIP) += rk3326-gameconsole-r36s-clone-zyperos.dtb' \
		'DTC_FLAGS_rk3326-gameconsole-r36s := -@' 'DTC_FLAGS_rk3326-gameconsole-r36s-zyperos := -@' \
		'DTC_FLAGS_rk3326-gameconsole-r36s-clone-zyperos := -@' \
		>> $(@D)/arch/arm64/boot/dts/rockchip/Makefile
endef
ifneq ($(findstring r36s,$(BR2_LINUX_KERNEL_INTREE_DTS_NAME)),)
LINUX_PRE_BUILD_HOOKS += R36S_LINUX_ADD_DTS
endif

# The BatleXP G350's device trees (board/g350/dts: ROCKNIX's and ZyperOS's
# over it), on the Pixel 2's rk3326.dtsi and the R36S's copy of ROCKNIX's
# rk3326-gameconsole-r3xs.dtsi (the same file in ROCKNIX for both), built
# with symbols (-@) so boot.scr can apply panel-0.dtbo / panel-1.dtbo /
# mipi-panel.dtbo overlays.
define G350_LINUX_ADD_DTS
	cp $(BR2_EXTERNAL_PX2_PATH)/board/px2/dts/rk3326.dtsi \
		$(BR2_EXTERNAL_PX2_PATH)/board/r36s/dts/rk3326-gameconsole-r3xs.dtsi \
		$(BR2_EXTERNAL_PX2_PATH)/board/g350/dts/* \
		$(@D)/arch/arm64/boot/dts/rockchip/
	grep -q rk3326-batlexp-g350-zyperos $(@D)/arch/arm64/boot/dts/rockchip/Makefile || \
		printf '%s\n' 'dtb-$$(CONFIG_ARCH_ROCKCHIP) += rk3326-batlexp-g350.dtb rk3326-batlexp-g350-zyperos.dtb' \
		'DTC_FLAGS_rk3326-batlexp-g350 := -@' 'DTC_FLAGS_rk3326-batlexp-g350-zyperos := -@' \
		>> $(@D)/arch/arm64/boot/dts/rockchip/Makefile
endef
ifneq ($(findstring batlexp-g350,$(BR2_LINUX_KERNEL_INTREE_DTS_NAME)),)
LINUX_PRE_BUILD_HOOKS += G350_LINUX_ADD_DTS
endif

# The Brick's SDL2 draws through Imagination's EGL on the framebuffer, with
# the video driver board/brick/patches/sdl2 adds (it is off unless asked for)
ifeq ($(BR2_PACKAGE_PVR_GE8300),y)
SDL2_CONF_OPTS += --enable-video-pvrfb
endif

# The squashfs root with the boot's files first, in the order it reads them,
# packed together at the image's front so they come off the card in a few
# large reads. Here, as Buildroot's squashfs options have no sort list (its
# compression options follow the compressor and can't be set), and this file
# is read after fs/*.mk. The Brick is told apart by its rootswitch, and its
# list is written out (board/brick/squashfs-sort.txt). The GKD Pixel 2, the
# R36S and the BatleXP G350, told apart by their usbrole, have theirs made as
# the image is packed, from the image itself: board/px2/boot-order.txt with
# the libraries each program loads (board/zyperos/boot-sort.sh), so a
# library's new version or a new library is in it without anyone writing it
# in. The base system alone (make base) has none of ZyperOS's files, and
# takes what it has.
ifeq ($(BR2_PACKAGE_BRICK_ROOTSWITCH),y)
ROOTFS_SQUASHFS_ARGS += -sort $(BR2_EXTERNAL_PX2_PATH)/board/brick/squashfs-sort.txt
else ifeq ($(BR2_PACKAGE_USBROLE),y)
PX2_BOOT_SORT = $(FS_DIR)/squashfs-boot-sort.txt
define PX2_BOOT_SORT_MAKE
	sh $(BR2_EXTERNAL_PX2_PATH)/board/zyperos/boot-sort.sh $(TARGET_DIR) \
		$(BR2_EXTERNAL_PX2_PATH)/board/px2/boot-order.txt $(TARGET_READELF) \
		$(if $(BR2_PACKAGE_ZYPEROS),,skip-missing) > $(PX2_BOOT_SORT)
endef
ROOTFS_SQUASHFS_PRE_GEN_HOOKS += PX2_BOOT_SORT_MAKE
ROOTFS_SQUASHFS_ARGS += -sort $(PX2_BOOT_SORT)
# ZyperOS on the Pixel 2 also reads those files ahead, in that order, from
# the start's first moment (board/px2/boot-read.sh says why). Not on the
# R36S, whose start is not measured with it.
ifeq ($(PLASTRON_DEVICE)$(BR2_PACKAGE_ZYPEROS),pixel2y)
define PX2_BOOT_READ_MAKE
	sh $(BR2_EXTERNAL_PX2_PATH)/board/px2/boot-read.sh $(TARGET_DIR) $(PX2_BOOT_SORT)
endef
ROOTFS_SQUASHFS_PRE_GEN_HOOKS += PX2_BOOT_READ_MAKE
endif
endif

# SQLite links its library against readline and ncurses, which only its
# sqlite3 shell uses: Buildroot's sqlite.mk passes -lreadline -lncurses as
# the whole build's LDFLAGS where both are selected (bash selects them, for
# ports), and its configure puts those into libsqlite3.so's link too. So
# every program with a database, the launcher first, loaded 0.7 MB of
# libraries it never calls at each start (libsqlite3.so's NEEDED,
# 1.1.1-rc.10). SQLite's own configure keeps readline to the shell
# (--with-readline-ldflags), so the flags go there instead. The Pixel 2's
# and the R36S's.
ifeq ($(BR2_PACKAGE_USBROLE)$(BR2_PACKAGE_SQLITE)$(BR2_PACKAGE_NCURSES)$(BR2_PACKAGE_READLINE),yyyy)
SQLITE_CONF_ENV = \
	CFLAGS="$(filter-out -DHAVE_READLINE=1,$(SQLITE_CFLAGS))" \
	LDFLAGS="$(filter-out -lreadline -lncurses,$(SQLITE_LDFLAGS))"
SQLITE_CONF_OPTS += --enable-readline \
	--with-readline-cflags=-I$(STAGING_DIR)/usr/include \
	--with-readline-ldflags="-lreadline -lncurses"
endif

# Desktop OpenGL in SDL2, on the display through EGL, for PortMaster's ports:
# Stardew Valley's MonoGame asks SDL for an OpenGL 2.1 context, which the port
# serves with its own gl4es (OpenGL over the GLES2 Panfrost already has),
# named in SDL_VIDEO_GL_DRIVER, and a port with no gl4es gets Mesa's own
# desktop GL from libglvnd's libOpenGL.so.0 (package/mesa3d-px2). Buildroot
# ties SDL2's OpenGL to X11, so it is asked for here. Its configure wants
# GL/gl.h, which libglvnd installs (Mesa's own, -Dopengl=true, without it).
ifeq ($(BR2_PACKAGE_MESA3D_PX2),y)
SDL2_CONF_OPTS += --enable-video-opengl
endif

# The 32-bit ARM (armhf) libraries of an aarch64 system (configs/
# lib32_defconfig): package/lib32 puts them in that system's /usr/lib32,
# beside its own 64-bit ones in /lib and /usr/lib, and the 32-bit loader
# has to find them there by itself, as PortMaster's 32-bit ports and the
# box86 they run x86 games with expect of a system that has armhf
# libraries in /usr/lib32. glibc's loader looks in its
# slibdir and its libdir when nothing else names a folder, so its slibdir
# is /usr/lib32: its own libraries go there, and its loader looks there
# first, then in /usr/lib, where it passes over the system's 64-bit
# libraries as the wrong class. The loader itself stays
# /lib/ld-linux-armhf.so.3, the interpreter every armhf program names.
ifeq ($(BR2_PLASTRON_LIB32_WORLD),y)
GLIBC_CONF_ENV += libc_cv_slibdir=/usr/lib32 libc_cv_rtlddir=/lib
# And Mesa's GBM backend (dri_gbm.so), which libgbm loads from a folder
# fixed when it is built ($libdir/gbm): the system's /usr/lib/gbm is its
# 64-bit one
MESA3D_PX2_CONF_OPTS += -Dgbm-backends-path=/usr/lib32/gbm
endif
