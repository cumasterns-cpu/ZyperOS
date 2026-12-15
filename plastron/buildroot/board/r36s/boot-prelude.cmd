# The R36S's part of boot.scr; board/zyperos/boot-slots.cmd follows. The
# Pixel 2's (board/px2/boot-prelude.cmd says why each line is what it is),
# with the R36S's device tree, a serial console on the kernel's line while
# it is a test card, and r36s-boot.txt on the boot
# partition, which a tester edits on any computer to try another device tree
# or a panel's overlay without building anything (docs/devices/r36s.md, "On
# a test card").
setenv kernel_addr_r 0x02200000
setenv zy_root /dev/mmcblk0p
setenv zy_dtb rk3326-gameconsole-r36s-zyperos.dtb
# ROCKNIX's way for the R36S's other panels: an overlay on the boot
# partition, applied over the device tree when it is there
setenv zy_overlay overlays/mipi-panel.dtbo
setenv zy_ovl_addr 0x0a200000
# watchdog.open_timeout=60: the watchdog the Pixel 2's U-Boot starts is the
# kernel's to pet, 60 s at most, until plastron's hwdog opens it at init's
# first step, as on the Pixel 2 (its boot-prelude.cmd). The R36S's kernel
# left it unpetted until 2026-11-28, and the chip reset itself 21 s into
# every start (rk3326-gameconsole-r36s-zyperos.dts, &wdt). And panic=10, not
# 30: the watchdog's first stage is a panic (its pre-timeout interrupt), and
# its second, the chip's own reset, comes one TOP (21 s) after it, so a panic
# waiting 30 s never got to restart through the RK817 (the Pixel 2's
# boot-prelude.cmd chose 10 for the same reason).
setenv zy_args "rootfstype=squashfs ro rootwait console=ttyS2,1500000 console=tty1 panic=10 loglevel=7 watchdog.open_timeout=60"
# The tester's own settings, KEY=VALUE lines (zy_dtb=, zy_overlay=,
# zy_args=), read over the ones above. Loaded where the kernel goes next,
# as nothing else is there yet. zy_handheld (below) is the card's alone:
# emptied first, so only a line on the card names a handheld.
setenv zy_handheld
if load ${devtype} ${devnum}:${distro_bootpart} ${kernel_addr_r} /r36s-boot.txt; then
	env import -t ${kernel_addr_r} ${filesize}
fi
# The PX30's own resets (its watchdog, its thermal cut-off) restart the RK817
# too, the Pixel 2's zypmicrst (board/px2/boot-prelude.cmd says why, and
# board/px2/u-boot/patches/0006 what it writes): GPIO0_A4 in its function 2,
# the SoC's reset out, and the RK817's sleep pin set to restart it. Alone,
# the chip's reset leaves vccio_sd at 1.8 V and the card in its UHS
# signalling, which the boot ROM cannot read, and the R36S has nothing else
# to start from: black until a power-off. The R36S's wiring is the Pixel 2's
# there: its own firmware's device tree arms the same pair at every start,
# the RK817's "pmic-reset" pin state, soc_slppin_rst (GPIO0_A4, function 2)
# with rk817_slppin_rst (its sleep pin's reset function), on board R36S-V21
# 2024-12-18 2604 and R36S-Plus-V20 2551 (djparentx/dArkOSen-R36S at
# 28f5427f7ae953ee6e813618705baf569fef0f27, boot/dtb/r36s/*/
# rk3326-r36s-linux.dtb and rk3326-r36splus-linux.dts), and ROCKNIX's tree
# keeps the three soc_slppin states on GPIO0_A4 (rk3326-gameconsole-r3xs.dtsi).
# zypmicrst arms it only when the line reads high in function 2. zy_pmicrst=0
# in r36s-boot.txt leaves it off, for a clone wired otherwise.
if test "${zy_pmicrst}" != "0"; then
	zypmicrst
fi
# zy_panel=N: the overlay overlays/panel-N.dtbo, so a card can hold the
# overlays of several panels and r36s-boot.txt picks one with a digit
if test -n "${zy_panel}"; then
	setenv zy_overlay overlays/panel-${zy_panel}.dtbo
fi
# zy_handheld=ID: a handheld this card runs beside the R36S, one that
# config/handhelds lists as carried by the R36S's image ("ID r36s"), for
# the boards whose panel does not tell them apart (the installer writes the
# line for them). The kernel's line names it (zyperos.handheld=ID, from
# boot-slots.cmd), and ZyperOS's launcher, which links the carried
# handhelds' profiles beside the R36S's, wears it before it lays anything
# out (src/profile.c); an id it has no profile for keeps the R36S's. The
# card's line is kept as it is. A card that names none: zy_panel=plus is
# the R36S Plus (board R36S Plus-V20 2025-03-18), the R36S's board with a
# 720x720 panel, so that panel names it; zy_panel=rgb20s is the Powkiddy
# RGB20S, whose panel no other board of the R36S's has, so it names that
# one; any other panel names nothing, and the system runs as the R36S.
if test -z "${zy_handheld}"; then
	if test "${zy_panel}" = "plus"; then
		setenv zy_handheld r36splus
	fi
	if test "${zy_panel}" = "rgb20s"; then
		setenv zy_handheld rgb20s
	fi
fi
# With no panel picked and no overlays/mipi-panel.dtbo on the card, panel 4's
# overlay (boot-slots.cmd): a card as it comes lit board R36S-V12 only once
# zy_panel=4 was set (Sylver, 2026-11-27), the device tree's own panel 0
# stayed black. Panel 4 is the NV3051D that dArkOSRE's own device trees give
# its boards R36S-V12 2023-08-18 Panel 4 and HL-R36H-V20 2024-05-18; its
# boards R36S-V21 (2550, 2551, 2552), R36S-V22, R36XX-V21 and HL-R36H-V21
# have panel 4v22, whose init sequence is panel 4's without its first sleep
# out and display on (0x11 0x00, 0x29 0x00), which it then sends anyway, so
# panel 4's overlay is meant to light those too. Only R35S-V11 and R36S-V12
# Panel 0 there have panel 0. Each board's panel-init-sequence compared with
# overlays/panel-*.dts, from southoz/dArkOSRE-R36 at
# 3f372c85aa53a26b265c3dc0c2661ec0fae5faf0, files/BOOT/dtb/r36s/*/
# rk3326-r36s-linux.dtb. dArkOSen-R36S's trees agree (djparentx/
# dArkOSen-R36S at 28f5427f7ae953ee6e813618705baf569fef0f27,
# boot/dtb/r36s/*/): panel 4 or 4v22 on R36S-V12 Panel 4, every R36S-V21
# (2503 to 2604), every R36S-V22 and R36S-V30 2603.
# No firmware found reads which panel a unit has:
# ROCKNIX picks it by hand (its R36S overlay, FDTOVERLAYS in
# packages/u-boot/config/extlinux/extlinux.conf), dArkOSRE by a script on a
# computer (files/BOOT/dtb/select_devices.sh), ArkOS R3XS by keys held at
# power-on (AeolusUX/ArkOS-R3XS README). docs/devices/r36s.md, "Panels".
setenv zy_panel_default 4
# zy_board=ID: a genuine R36S board with parts of its own the tree leaves
# out, overlays/board-ID.dtbo, laid on the tree after the panel's overlay
# (boot-slots.cmd): board-r36xx.dtbo powers the R36XX's own Wi-Fi chip
# (docs/devices/r36s.md, "The R36XX"), board-rgb20s.dtbo gives the
# Powkiddy RGB20S's GPIO0_B7 to its rumble motor, not to the OTG port's 5 V
# ("The Powkiddy RGB20S"), and board-motor.dtbo does the same for an R36S
# whose owner added a motor on that line ("An R36S with a motor added").
# Read from r36s-boot.txt above.
# zy_clone=ID: a clone board (docs/devices/r36s.md, "Clones"), its buttons,
# sticks and power rails on other pins than the genuine R36S's. Its device
# tree is ZyperOS's clone tree (rk3326-gameconsole-r36s-clone-zyperos.dts,
# on ROCKNIX's EE clone), with the board's own overlay, overlays/clone-ID.dtbo
# (its panel, the panel's reset and power, the sticks' enable line, the
# speaker's amplifier, its battery), made from its board's stock tree
# (board/r36s/overlays/README). The installer
# writes it from its Clone boards list. Last, so a clone never gets the
# genuine R36S's panel default: on the clone tree a genuine panel's overlay
# drives the wrong reset line, and no genuine board's overlay, made for the
# genuine tree. Nor a carried handheld (zy_handheld): each is a genuine R36S
# board's, and the clone tree is none of theirs.
#
# And its sound follows its headphone jack (zyaudio=JACK, package/
# jackswitch), where the genuine R36S's is held at HP (etc/default/
# jackswitch): a clone's jack line moves, and the sound card its overlay
# turns on says where its speaker is, on an amplifier fed from the
# headphone output (HP) or on the RK817's own class D (SPK), which HP
# leaves silent: held at HP, a G80CA-MB Panel 8 played its headphones and
# never its speaker (a tester's logs, 2026-12-11). A zy_audio= line in
# r36s-boot.txt still wins.
if test -n "${zy_clone}"; then
	setenv zy_dtb rk3326-gameconsole-r36s-clone-zyperos.dtb
	setenv zy_overlay overlays/clone-${zy_clone}.dtbo
	setenv zy_panel_default
	setenv zy_board
	setenv zy_handheld
	if test -z "${zy_audio}"; then
		setenv zy_audio JACK
	fi
fi
