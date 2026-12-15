################################################################################
#
# lib32: the 32-bit ARM libraries, from the build of configs/lib32_defconfig
#
################################################################################

# No source of its own: the libraries are that build's packages', each
# built from its source there, with its license and source in that
# build's legal-info (scripts/release.sh puts it in the release's).
LIB32_SOURCE =
LIB32_LICENSE = the 32-bit build's packages' (its legal-info)

# That build's output, beside this one: scripts/build.sh builds it there
# first (FLAVOR=lib32), and empties this package's build when it has
# built it again, so the copy follows it
LIB32_WORLD = $(BASE_DIR)-lib32/target

# Buildroot's checks of the image's programs are for the image's own
# architecture: these are the other one, built and stripped by their own
# build. Its check takes folders only, so the loader's file is in
# /usr/lib32 too, and /lib has a link to it
LIB32_BIN_ARCH_EXCLUDE = /usr/lib32

# The libraries in /usr/lib32, where the 32-bit loader looks for them
# (glibc's slibdir there, external.mk), and the loader beside them, with
# /lib/ld-linux-armhf.so.3, where every armhf program asks for it, a link
# to it: the C library's own and the rest from that build's /usr/lib (its
# /usr/lib32 is a link to it, Buildroot's for a 32-bit system), the
# compiler's from its /lib, with the folders of libraries they load from
# beside them (gbm/, Mesa's GBM backend; ladspa/, ZyperOS's equalizer;
# pulseaudio/, PulseAudio's common library). No headers, static
# libraries, pkg-config or CMake files: that build's target has none to
# begin with, as Buildroot keeps them in staging; and not libstdc++'s
# Python file for gdb. A link that pointed into another of that build's
# folders points to its file's new place, here.
define LIB32_INSTALL_TARGET_CMDS
	@test -x $(LIB32_WORLD)/lib/ld-linux-armhf.so.3 || { \
		echo "lib32: no 32-bit libraries in $(LIB32_WORLD): scripts/build.sh builds them first (FLAVOR=lib32)" >&2; \
		exit 1; }
	rm -rf $(TARGET_DIR)/usr/lib32
	mkdir -p $(TARGET_DIR)/usr/lib32
	$(INSTALL) -m 0755 $(LIB32_WORLD)/lib/ld-linux-armhf.so.3 $(TARGET_DIR)/usr/lib32/
	ln -sf ../usr/lib32/ld-linux-armhf.so.3 $(TARGET_DIR)/lib/ld-linux-armhf.so.3
	for d in lib usr/lib; do \
		find $(LIB32_WORLD)/$$d -maxdepth 1 \( -name '*.so' -o -name '*.so.*' \) \
			! -name ld-linux-armhf.so.3 ! -name '*-gdb.py' \
			-exec cp -a {} $(TARGET_DIR)/usr/lib32/ \; || exit 1; \
	done
	for sub in gbm ladspa pulseaudio; do \
		if [ -d $(LIB32_WORLD)/usr/lib/$$sub ]; then \
			cp -a $(LIB32_WORLD)/usr/lib/$$sub $(TARGET_DIR)/usr/lib32/ || exit 1; \
		fi; \
	done
	find $(TARGET_DIR)/usr/lib32 -type l | while read -r l; do \
		[ -e "$$l" ] && continue; \
		t=$$(basename "$$(readlink "$$l")"); \
		if [ -e "$$(dirname "$$l")/$$t" ]; then ln -sf "$$t" "$$l"; \
		else echo "lib32: $$l points nowhere ($$(readlink "$$l"))" >&2; exit 1; fi; \
	done
	$(LIB32_THEORA_LINK)
endef

# libtheoradec.so.1, the name the ports ask for, as the 64-bit system has
# it (board/zyperos/ports-post-build.sh): Theora's own is .so.2, the same
# library
define LIB32_THEORA_LINK
	if [ -e $(TARGET_DIR)/usr/lib32/libtheoradec.so.2 ]; then \
		ln -sf libtheoradec.so.2 $(TARGET_DIR)/usr/lib32/libtheoradec.so.1; \
	fi
endef

$(eval $(generic-package))
