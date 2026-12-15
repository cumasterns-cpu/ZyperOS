#!/bin/sh
# The TrimUI Smart Pro's plastron board is the Brick's with a few lines of
# its own (plastron/buildroot/board/smartpro, configs/smartpro_defconfig).
# This holds it there: its Buildroot config, card layout and slot boot are
# the Brick's but for those lines, so a change to the Brick's is the Smart
# Pro's too, and its boot loader's memory values are the ones TrimUI's boot0
# carries for it (the device-modular spec's appendix, "the Smart Pro's
# firmware"), where its scan of the DX delays starts (patch 0002), which
# nothing on this Mac can try; the scan runs once per unit and its result is
# kept on the card (patch 0003, check-smartpro-dxrec).
set -u
cd "$(dirname "$0")/.."
B=plastron/buildroot
fails=0
ok() { echo "  ok   $1"; }
bad() { echo "  FAIL $1"; fails=$((fails + 1)); }
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT

# Lines that are not comments or blank
lines() { grep -v '^[[:space:]]*#' "$1" | grep -v '^[[:space:]]*$'; }

# 1. Buildroot: the Brick's, with its own device, name, post-script argument,
# boot pictures (its panel's 1280x720) and overlay after the Brick's
lines $B/configs/brick_defconfig |
	sed -e 's/^BR2_TARGET_GENERIC_HOSTNAME="brick"$/BR2_TARGET_GENERIC_HOSTNAME="smartpro"/' \
	    -e 's/^BR2_TARGET_GENERIC_ISSUE="brick"$/BR2_TARGET_GENERIC_ISSUE="smartpro"/' \
	    -e 's/^BR2_PLASTRON_DEVICE="brick"$/BR2_PLASTRON_DEVICE="smartpro"/' \
	    -e 's#^BR2_PACKAGE_SPLASH_FRAMES="frames-brick.bin"$#BR2_PACKAGE_SPLASH_FRAMES="smartpro/frames.bin"#' \
	    -e 's/^BR2_PACKAGE_SPLASH_FRAMES_LIGHT="frames-brick-light.bin"$/BR2_PACKAGE_SPLASH_FRAMES_LIGHT=""/' \
	    -e 's/^BR2_PACKAGE_SPLASH_SLOW="brick"$/BR2_PACKAGE_SPLASH_PICTURES="smartpro"\nBR2_PACKAGE_SPLASH_SLOW="smartpro"/' \
	    -e 's#^\(BR2_ROOTFS_POST_BUILD_SCRIPT=.*/board/brick/post-build.sh"\)$#\1\nBR2_ROOTFS_POST_SCRIPT_ARGS="smartpro"#' \
	    -e 's#^\(BR2_ROOTFS_OVERLAY=".*/board/brick/rootfs-overlay\)"$#\1 $(BR2_EXTERNAL_PX2_PATH)/board/smartpro/rootfs-overlay"#' \
	> "$T/want"
lines $B/configs/smartpro_defconfig > "$T/have"
if cmp -s "$T/want" "$T/have"; then
	ok "smartpro_defconfig is brick_defconfig with its own device, name, post-script argument, boot pictures and overlay"
else
	bad "smartpro_defconfig is not brick_defconfig with its own lines:"; diff "$T/want" "$T/have" | sed 's/^/       /'
fi

# 2. The card: the Brick's layout, its own boot label and device tree
lines $B/board/brick/genimage.cfg |
	sed -e 's/label = "BRICKBOOT"/label = "SMARTBOOT"/' \
	    -e 's#file a/brick.dtb { image = "brick.dtb" }#file a/smartpro.dtb { image = "smartpro.dtb" }#' \
	    -e '/file a\/brickpro.dtb /d' > "$T/want"
lines $B/board/smartpro/genimage.cfg > "$T/have"
cmp -s "$T/want" "$T/have" && ok "genimage.cfg is the Brick's with SMARTBOOT and smartpro.dtb, without the Brick Pro's tree" ||
	{ bad "genimage.cfg is not the Brick's with its two lines:"; diff "$T/want" "$T/have" | sed 's/^/       /'; }

# 3. The slot's boot: the Brick's with smartpro.dtb; the prelude the Brick's own
lines $B/board/brick/boot-slot.cmd | sed 's#^setenv zy_dtb brick.dtb$#setenv zy_dtb smartpro.dtb#' > "$T/want"
lines $B/board/smartpro/boot-slot.cmd > "$T/have"
cmp -s "$T/want" "$T/have" && ok "boot-slot.cmd is the Brick's with smartpro.dtb" ||
	{ bad "boot-slot.cmd is not the Brick's with smartpro.dtb:"; diff "$T/want" "$T/have" | sed 's/^/       /'; }
cmp -s $B/board/brick/boot-prelude.cmd $B/board/smartpro/boot-prelude.cmd &&
	ok "boot-prelude.cmd is the Brick's" || bad "boot-prelude.cmd is not the Brick's"

# 4. The boot loader's memory, LPDDR4 at 792 MHz, DCDC3 at 1.1 V: the values
# boot0 leaves on a running Smart Pro (TPR1, TPR11, TPR12 and TPR13 after its
# own setup and training), never its header's untrained TPR11 and TPR12
P=$B/board/smartpro/u-boot/patches/0001-trimui-smartpro-board.patch
for v in CONFIG_DRAM_CLK=792 CONFIG_SUNXI_DRAM_A133_LPDDR4=y CONFIG_AXP_DCDC3_VOLT=1100 \
	CONFIG_DRAM_SUNXI_DX_ODT=0x07070707 CONFIG_DRAM_SUNXI_DX_DRI=0x0d0d0d0d CONFIG_DRAM_SUNXI_CA_DRI=0x0e0e \
	CONFIG_DRAM_SUNXI_PARA0=0x0d0a050c CONFIG_DRAM_SUNXI_MR11=0x4 CONFIG_DRAM_SUNXI_MR12=0x72 \
	CONFIG_DRAM_SUNXI_MR14=0x7 CONFIG_DRAM_SUNXI_MR22=0x26 CONFIG_DRAM_SUNXI_TPR0=0x06060606 \
	CONFIG_DRAM_SUNXI_TPR1=0x84040404 CONFIG_DRAM_SUNXI_TPR6=0x48010101 CONFIG_DRAM_SUNXI_TPR10=0x273333 \
	CONFIG_DRAM_SUNXI_TPR11=0x211b151e CONFIG_DRAM_SUNXI_TPR12=0x14141312 CONFIG_DRAM_SUNXI_TPR13=0x7521 \
	CONFIG_DRAM_SUNXI_TPR14=0x2023211f; do
	grep -qx "+$v" "$P" || bad "the boot loader's defconfig has no $v"
done
grep -q '^+CONFIG_SUNXI_DRAM_A133_LPDDR3' "$P" && bad "the boot loader's defconfig asks for LPDDR3"
grep -q -e '^+CONFIG_DRAM_SUNXI_TPR11=0x241f1923' -e '^+CONFIG_DRAM_SUNXI_TPR12=0x14151313' "$P" &&
	bad "the boot loader's defconfig has boot0's header's untrained DX delays"
grep -q 'a/smartpro.dtb' "$P" && ! grep -q 'a/brick.dtb' "$P" &&
	ok "the boot loader: the memory values boot0 leaves, DCDC3 at 1.1 V, smartpro.dtb in its fallback" ||
	bad "the boot loader's fallback does not load smartpro.dtb"

# 4a. A charger plugged into a Smart Pro that is off starts it on the
# charging screen, as on the Brick (board/brick's u-boot patch 0012): its
# defconfig asks for it, and the committed SPL has it, the instruction that
# makes the mark's top half (movz #0x5a43, lsl 16, which the Brick's SPL has
# too) in its first 64 KiB, as little-endian words
spl_mark() { od -An -tx4 -v -N 65536 "$1" | tr -s ' ' '\n' | grep -c '^[5d]2ab48[67][0-9a-f]$'; }
grep -qx '+CONFIG_TRIMUI_CHARGER_STARTS=y' "$P" && [ "$(spl_mark $B/board/brick/bootloader/u-boot-sunxi-with-spl.bin)" -ge 1 ] &&
	[ "$(spl_mark $B/board/smartpro/bootloader/u-boot-sunxi-with-spl.bin)" -ge 1 ] &&
	ok "the boot loader: a charger starts it, as the Brick's (TRIMUI_CHARGER_STARTS, in the committed SPL)" ||
	bad "the Smart Pro's boot loader does not let a charger start it (TRIMUI_CHARGER_STARTS), or its SPL is built without it"

# 5. Its start: sppad, never brick-pad, on a Smart Pro
I=$B/board/brick/rootfs-overlay/etc/init.d/brick
awk '/device smartpro/,/^\telse$/' "$I" > "$T/sp"
grep -q '/usr/lib/zyperos/sppad' "$T/sp" && grep -q 'gpio107' "$T/sp" && ! grep -q 'brick-pad' "$T/sp" &&
	ok "the start script: on a Smart Pro, GPIO 107 and sppad, no brick-pad" ||
	bad "the start script's Smart Pro branch does not start sppad alone"

# 5a. That pin, PD11 (GPIO 107), stays the start script's, as TrimUI's tree
# leaves it (its runtrimui.sh drives it high, "PD11 pull high for VCC-5v"):
# on a Smart Pro it is the pad controllers' 5 V. The Brick's tree hands it to
# the LED driver (led_power_gpio, kernel patch 0046), which takes it at probe
# and holds it low while no LED is lit: copied over, sppad's export fails and
# the pads lose power. plastron/scripts/make-smartpro-dts.py leaves it out
DT=$B/board/smartpro/dts/sun50iw10p1-trimui-smartpro.dts
ledc() { awk 'index($0, "ledc: ledc@0x05018000 {") { on = 1 } on { print } on && /^\t\t};/ { exit }' "$1"; }
ledc $B/board/brick/dts/sun50iw10p1-trimui-brick.dts | grep -q 'led_power_gpio = <0x6b>;' &&
	ledc "$DT" | grep -q 'led_count = <0x17>;' && ! grep -q '^[[:space:]]*led_power_gpio = ' "$DT" &&
	ok "the device tree: no led_power_gpio, PD11 left to the start script as in TrimUI's" ||
	bad "the Smart Pro's device tree gives PD11 (GPIO 107, the pads' 5 V) to the LED driver, or the Brick's ledc moved"

# 5b. Its LEDs for the gauge (MENU > LED Lights, L2+R2): its own board file
# over the Brick's, its own card folder, its 23 LEDs as four lights, the
# centre light at the bottom (moroboshi69's Hardware Check walk), and the
# kernel's level limit kept, TrimUI's 60
G=$B/board/smartpro/rootfs-overlay/etc/default/gauge
grep -qx 'MODE=/mnt/SDCARD/.userdata/smartpro/side-lights' "$G" && grep -qx 'FRAME=/sys/class/led/frame' "$G" &&
	grep -qx 'FRAME_LEDS=23' "$G" && grep -qx 'FRAME_LIGHTS="0 1-4,12-15 5-8,16-19 9-11,20-22"' "$G" &&
	grep -qx 'BATTERY=/sys/class/power_supply/axp2202-battery/capacity' "$G" &&
	ok "the gauge's board file: its own folder, its 23 LEDs as four lights, the centre one at the bottom" ||
	bad "board/smartpro's etc/default/gauge does not name its folder, the frame and its four lights"
ledc "$DT" | grep -q 'led_max_level = <0x3c>;' &&
	ok "the device tree: the LEDs held to 60, TrimUI's limit" ||
	bad "the Smart Pro's device tree does not hold its LEDs to 60 (led_max_level)"

# 5c. Its LED 0, the centre light, is active low: from the same word in the
# same transfer as the rings it showed cyan for red, magenta for green and
# teal for orange (a tester's photos, 2026-12-14), each channel 255 less
# than its number. The device tree names it (led_active_low, LED 0 alone),
# and the kernel's patch 0064 reads that and sends such an LED each channel
# 255 less, after the limit, on the frame and the per-channel files alike
LP=$B/board/brick/linux/patches/0064-LEDs-whose-channels-are-active-low-led_active_low.patch
[ "$(ledc "$DT" | grep -c 'led_active_low = ')" = 1 ] && ledc "$DT" | grep -q 'led_active_low = <0x00>;' &&
	ok "the device tree: LED 0, the centre light, active low (led_active_low)" ||
	bad "the Smart Pro's device tree does not name LED 0 alone active low (led_active_low = <0x00>): its centre light shows each colour's opposite"
[ -f "$LP" ] && grep -q '^+	int count = of_property_count_u32_elems(np, "led_active_low");$' "$LP" &&
	grep -q '^+	return i < SUNXI_MAX_LED_COUNT && test_bit(i, led->active_low) ? v ^ 0xffffff : v;$' "$LP" &&
	grep -q '^+		led->data\[i\] = sunxi_led_word(led, i, words\[i\]);$' "$LP" &&
	grep -q '^+	led->data\[pcdev_group->led_num\] = sunxi_led_word(led, pcdev_group->led_num, new_data);$' "$LP" &&
	grep -q '^+		if (sunxi_led_word(led, i, led->data\[i\] & 0xffffff)) {$' "$LP" &&
	ok "the kernel: led_active_low read, its LEDs sent each channel 255 less on the frame and the per-channel files" ||
	bad "no kernel patch 0064 that reads led_active_low and sends those LEDs inverted on both paths"

# 6. Its part of the card script: the Brick's, which takes its folder from the
# system's device line (tools/launch-start-check.sh runs it as the Smart Pro)
cmp -s sd/brick/device.sh sd/smartpro/device.sh && grep -q '^smartpro) DEVICE_ID=smartpro ;;$' sd/brick/device.sh &&
	ok "the card script's device.sh is the Brick's, with the Smart Pro's own folder" ||
	bad "sd/smartpro/device.sh is not the Brick's, or the Brick's does not know the Smart Pro"

# 6a. The ports' part of the system, as the Brick's: the same fragments over
# its defconfig (plastron's scripts/build.sh merges them), for the ports the
# card script runs on it (HAS_PORTS, the Brick's device.sh)
frags() { sed -n 's/^FRAGMENTS=//p' "$1"; }
[ -n "$(frags $B/board/brick/brick.flavor)" ] &&
	[ "$(frags $B/board/smartpro/smartpro.flavor)" = "$(frags $B/board/brick/brick.flavor)" ] &&
	ok "its flavor merges the Brick's fragments, the ports' part with them" ||
	bad "smartpro.flavor's FRAGMENTS are not brick.flavor's ($(frags $B/board/smartpro/smartpro.flavor))"

# 7. Its DX delays found on each unit (patch 0002 after 0001, the Smart
# Pro's defconfig turning it on, the clock never lowered), once per unit and
# kept on the card (patch 0003), the committed boot loader built with both,
# and the values U-Boot puts in /dram logged by the start script
S=$B/board/smartpro/u-boot/patches/0002-a133-dram-dx-scan.patch
if [ -f "$S" ] && [ "$(ls $B/board/smartpro/u-boot/patches/)" = "$(printf '0001-trimui-smartpro-board.patch\n0002-a133-dram-dx-scan.patch\n0003-a133-dram-dx-record.patch')" ] &&
	grep -qx '+CONFIG_DRAM_SUNXI_A133_DX_SCAN=y' "$S" && ! grep -q 'FALLBACK_CLK' "$S" &&
	grep -q '^+static u32 mctl_dx_sweep' "$S" && grep -q '^+		r = sunxi_dram_a133_ft_fixup(blob);' "$S"; then
	ok "the boot loader: patch 0002 scans the DX delays per unit and puts them in /dram"
else
	bad "the boot loader's patches are not 0001, 0002 and 0003, or 0002 does not scan the DX delays on the Smart Pro"
fi
grep -aq 'DX scan %s:' $B/board/smartpro/bootloader/u-boot-sunxi-with-spl.bin &&
	grep -aq 'the DX delays do not read back' $B/board/smartpro/bootloader/u-boot-sunxi-with-spl.bin &&
	ok "the committed boot loader is built with the DX scan" ||
	bad "the committed boot loader has no DX scan: make smartpro-bootloader"
grep -aq 'no saved DX delays, %s' $B/board/smartpro/bootloader/u-boot-sunxi-with-spl.bin &&
	grep -aq 'saved to sector %d' $B/board/smartpro/bootloader/u-boot-sunxi-with-spl.bin &&
	ok "the committed boot loader keeps the DX delays on the card" ||
	bad "the committed boot loader scans at every start, no DX record: make smartpro-bootloader"
mkdir -p "$T/dram"
printf '\000\000\003\030' > "$T/dram/dram_clk"
printf '\041\033\025\036' > "$T/dram/dram_tpr11"
printf '\024\024\023\022' > "$T/dram/dram_tpr12"
got=$(BRICK_INIT_TEST=1; . "$I"; dram_values "$T/dram"; dram_values "$T/none")
[ "$got" = "792 MHz, dram_tpr11 0x211b151e, dram_tpr12 0x14141312" ] &&
	ok "the start script logs /dram's clock and DX delays, and nothing without them" ||
	bad "the start script's dram_values says \"$got\""

# 8. The halves' serial ports in its device tree, where sppad reads them
# (its board, tools/sppad_smartpro.c: the right half on /dev/ttyS3, the
# left on /dev/ttyS4; the Smart Pro S's board is its own file, on its own
# ports):
# uart3 and uart4 on, and their serial3 and serial4 aliases, without which
# Allwinner's driver fails their probe and the ports never appear (the
# Brick's tree has neither: its buttons are GPIOs)
DT=$B/board/smartpro/dts/sun50iw10p1-trimui-smartpro.dts
uarts=0
for u in 3:05000c00 4:05001000; do
	n=${u%%:*} base=${u#*:}
	grep -q "^		serial$n = \"/soc@03000000/uart@$base\\\\0" "$DT" &&
		awk -v h="uart$n: uart@$base {" 'index($0, h) { on = 1 } on && /status = "okay";/ { ok = 1 } on && /^\t\t};/ { exit } END { exit !ok }' "$DT" &&
		grep -q "\"/dev/ttyS$n\"" tools/sppad_smartpro.c && uarts=$((uarts + 1))
done
[ "$uarts" = 2 ] && ok "the device tree: uart3 and uart4 on, aliased serial3 and serial4, the ports sppad reads" ||
	bad "the device tree lacks uart3 or uart4 (on, with its serialN alias) for sppad's ports"

# 9. The G2D that turns fb0, there before the display driver needs it. The
# tree turns the 1280x720 framebuffer onto the 720x1280 panel
# (disp_rotation_used 1), so the display driver's fb_init asks the G2D for
# the turn (fb_g2d_rot_create, g2d_open), and g2d_open takes a mutex that
# only g2d_probe sets up: without the G2D's node, or with the G2D's
# module_init after drivers/video's in the link order, the kernel stops
# there, at "no boot_fb0", before userspace (the RAM-log card's 21 starts;
# start.1 and start.2, built from a main without either, stayed dark). So: the turn's
# kernel options in smartpro_defconfig (patch 0001), TrimUI's G2D node on,
# and a patch of the Smart Pro's that makes g2d_module_init a
# subsys_initcall on the A133 (CONFIG_ARCH_SUN50IW10P1)
K=$B/board/smartpro/linux/patches
disp() { awk 'index($0, "disp: disp@06000000 {") { on = 1 } on { print } on && /^\t\t};/ { exit }' "$1"; }
g2d() { awk 'index($0, "g2d: g2d@06480000 {") { on = 1 } on { print } on && /^\t\t};/ { exit }' "$1"; }
disp "$DT" | grep -q 'disp_rotation_used = <0x01>;' && disp "$DT" | grep -q 'degree0 = <0x03>;' &&
	grep -qx '+CONFIG_SUNXI_G2D=y' $K/0001-*.patch && grep -qx '+CONFIG_SUNXI_G2D_ROTATE=y' $K/0001-*.patch &&
	grep -qx '+CONFIG_SUNXI_DISP2_FB_HW_ROTATION_SUPPORT=y' $K/0001-*.patch &&
	ok "the device tree turns fb0 with the G2D, and smartpro_defconfig has the G2D and the turn" ||
	bad "the device tree does not turn fb0 (disp_rotation_used 1, degree0 3), or smartpro_defconfig lacks the G2D or the turn"
g2d "$DT" > "$T/g2d"
n=0
for p in 'compatible = "allwinner,sunxi-g2d";' 'reg = <0x00 0x6480000 0x00 0x3ffff>;' 'interrupts = <0x00 0x5b 0x04>;' \
	'clocks = <&clk_g2d>;' 'iommus = <&mmu_aw 0x05 0x01>;' 'status = "okay";'; do
	grep -qF "$p" "$T/g2d" && n=$((n + 1))
done
[ "$n" = 6 ] && ok "the device tree: the G2D's node on, TrimUI's (0x06480000, IRQ 91, its clock, IOMMU master 5)" ||
	bad "the device tree has no G2D node on (g2d@06480000, TrimUI's): fb_init's turn waits on a G2D that never probed"
# The patch: a hunk of drivers/char/sunxi_g2d/g2d_driver.c whose new lines
# put the A133 beside the A40i on subsys_initcall
awk '/^\+\+\+ b\/drivers\/char\/sunxi_g2d\/g2d_driver\.c/ { on = 1; next } /^\+\+\+ / { on = 0 }
	on && /^\+#if .*defined\(CONFIG_ARCH_SUN50IW10P1\)/ { a = 1; next }
	on && a && /^ subsys_initcall\(g2d_module_init\);$/ { ok = 1 } { a = 0 } END { exit !ok }' $K/*.patch &&
	ok "the kernel: the G2D probes before the display driver (g2d_module_init a subsys_initcall on the A133)" ||
	bad "no Smart Pro kernel patch makes g2d_module_init a subsys_initcall on the A133: the display driver's fb_init runs first and stops"

echo "smartpro-board: $fails failed"
[ "$fails" = 0 ]
