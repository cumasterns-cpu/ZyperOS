# Third-party notices

plastron's own code (its build scripts, board files, init scripts, packages
and patches written for it) is licensed under the GNU General Public License,
version 3 or later; see `LICENSE`. It was MIT until 2026-10-25. Patches to the
kernel and U-Boot are under their GPL, as the code they change is. Patches to
SDL2 (`buildroot/board/zyperos/patches/sdl2` and
`buildroot/board/brick/patches/sdl2`) are under SDL2's zlib license for the
same reason, so SDL2 stays under its own terms for every program that loads
it, PortMaster's closed-source ports among them.

The images plastron builds carry a great deal that isn't plastron's: the
Linux kernel, boot loaders, Buildroot's system and the libraries ZyperOS runs
on, and on the TrimUI Brick two closed parts. They keep their own licenses.
This file says what they are and where they come from, credits the projects
plastron builds on even where no license asks for it, and points to the full
package lists. A release's `ZyperOS-v<version>-<device>-sources.tar` carries
the license texts and sources of everything in its image.

On a card, these notices are in the `Licenses` folder, beside ZyperOS's and
Diatom's.

## Both devices

- **Buildroot** 2026.02.3 (GPL-2.0-or-later), https://buildroot.org: builds
  each system, its compiler and every package in it.
- **The packages in each image**, with their versions, licenses and where
  they come from: `buildroot/board/px2/third-party-packages.md` for the GKD
  Pixel 2 and `buildroot/board/brick/third-party-packages.md` for the TrimUI
  Brick, made from Buildroot's own manifest of a release build
  (`scripts/third-party.py`). Among them: glibc, BusyBox, SDL2 with
  SDL2_image and SDL2_ttf, FFmpeg, ALSA, curl, OpenSSL, SQLite, zlib, libpng,
  exfatprogs, wpa_supplicant, and on the Brick BlueZ and bluez-alsa.
- **Syncthing** 2.2.0 (MPL-2.0), https://syncthing.net: ZyperOS's Sync,
  built from its source release (`buildroot/package/syncthing`), its Go
  modules vendored in it, on the four release handhelds. Buildroot's Go
  (go-bin, Go 1.26.3, BSD-3-Clause) builds it; a release's sources tar
  carries Go's source too.
- **Josefin Sans** (SIL Open Font License 1.1), by Santiago Orozco: the boot
  splash's lettering is drawn from it (`scripts/make-logo.py`).
- **ladspa.h**, the LADSPA 1.1 API header (LGPL-2.1-or-later), by Richard
  W.E. Furse, Paul Barton-Davis and Stefan Westerfeld, as alsa-lib carries
  it: the ports' equalizer plugin builds against it
  (`buildroot/package/zyperos-eq/src/ladspa.h`).

## GKD Pixel 2

- **Linux** 7.1.2 (GPL-2.0), https://kernel.org, with patches from
  **ROCKNIX** (https://rocknix.org) for the RK3326 and its handhelds: the
  panel, the joypad, the battery, USB and the PX30S changes
  (`buildroot/board/px2/patches/linux`, the ones whose names start
  `1-` to `5-`). Of those, `1-linux-wireless-*` are two rtw88 patches from
  the linux-wireless list, by Ping-Ke Shih and Marcin Ślusarz, that keep a
  USB RTL8821CU powered (not merged upstream). The rest are plastron's.
- **The device tree**, `rk3326s-gkd-pixel2.dts` (GPL-2.0-or-later or MIT),
  reconstructed from GameKiddy's own device tree for the Pixel 2 in the
  layout ROCKNIX's RK3326 boards use, on Rockchip's `rk3326.dtsi`.
- **U-Boot** v2025.10 (GPL-2.0-or-later), https://u-boot.org, built the way
  ROCKNIX builds it for the RK3326, with ROCKNIX's patch and plastron's
  (`buildroot/board/px2/u-boot`).
- **Rockchip's rkbin** (Rockchip's binary license),
  https://github.com/rockchip-linux/rkbin: the DDR init
  (`rk3326_ddr_333MHz_v2.12.bin`) and BL31 (`rk3326_bl31_v1.37.elf`) at
  3e288fe, and the miniloader (`rk3326_miniloader_v1.40.bin`) at 74213af,
  which start the Pixel 2 and stay resident under Linux. Closed, and
  redistributed as rkbin allows. Its packing tools run only at build time.
- **Rockchip's PX30S DDR parameters** (GPL-2.0-or-later or MIT), from
  `px30s-dram-default-timing.dtsi` and `px30-dram-default-timing.dtsi` in
  https://github.com/rockchip-linux/kernel (develop-5.10), compiled into
  U-Boot's FSP_INIT patch, and the order they go in from Rockchip's U-Boot's
  `dmc_fsp.c` (GPL-2.0-or-later).
- **Mesa** (MIT and others), https://mesa3d.org: OpenGL ES and desktop
  OpenGL for the Mali GPU, through Panfrost, 26.2.6 as released
  (`package/mesa3d-px2/`). Its build also builds Mesa's own compilers for
  the build machine, with LLVM and clang there, for Panfrost's precompiled
  GPU programs; none of them goes into the image.
- **libglvnd** (its own MIT-style license, with Apache-2.0 Khronos headers,
  MIT parts and uthash's BSD license),
  https://gitlab.freedesktop.org/glvnd/libglvnd: 1.7.0 as released,
  Buildroot's package, with EGL and OpenGL ES and no GLX. Its libEGL,
  libGLES* and libOpenGL (desktop OpenGL with no X11) stand in front of
  Mesa and send each call to it. The R36S's and the G350's images have it
  too, with the same Mesa.
- **rtl8188eu** (GPL-2.0), https://github.com/benetti-engineering/rtl8188eu:
  Realtek's driver for the RTL8188EU USB Wi-Fi adapters, which the ZyperOS
  image loads for them in place of the kernel's rtl8xxxu, since it can be an
  access point (ZyperOS's hotspot). Buildroot's package at 2ef2819, with
  upstream's "Fix build for kernel 7.1" (cca7c28) as a patch. It carries
  Realtek's firmware for the chip, `rtl8188eufw.bin`, which is closed and
  redistributed as Buildroot's package does. **hostapd** (BSD-3-Clause),
  http://w1.fi, runs the access point.
- **Realtek's rtw88 firmware**, from **linux-firmware** 20251011,
  https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git:
  the ten `rtw88/rtw*.bin` that Buildroot's
  `BR2_PACKAGE_LINUX_FIRMWARE_RTL_RTW88` installs (837,776 bytes), for the
  kernel's rtw88 driver. Each USB chip it drives here loads its own:
  `rtw8822b_fw.bin` (RTL8822BU), `rtw8821c_fw.bin` (RTL8821CU),
  `rtw8821a_fw.bin` (RTL8821AU, RTL8811AU), `rtw8812a_fw.bin` (RTL8812AU),
  `rtw8814a_fw.bin` (RTL8814AU), `rtw8822c_fw.bin` and `rtw8822c_wow_fw.bin`
  (RTL8822CU) and `rtw8723d_fw.bin` (RTL8723DU). Closed, and
  redistributable: linux-firmware's `WHENCE` says so of every one of them,
  under `LICENCE.rtlwifi_firmware.txt`.
- **MediaTek's and Ralink's Wi-Fi firmware**, from the same linux-firmware,
  for the kernel's USB drivers of their chips: `mediatek/mt7601u.bin`
  (`BR2_PACKAGE_LINUX_FIRMWARE_MEDIATEK_MT7601U`, with the link `mt7601u.bin`
  `WHENCE` names) for mt7601u; `mediatek/mt7610e.bin`
  (`BR2_PACKAGE_LINUX_FIRMWARE_MEDIATEK_MT7610E`) for mt76x0u, which asks
  for it first and for `mt7610u.bin` only without it; `mediatek/mt7662.bin`
  and `mediatek/mt7662_rom_patch.bin`
  (`BR2_PACKAGE_LINUX_FIRMWARE_MEDIATEK_MT76X2E`, with the links
  `mt7662.bin` and `mt7662_rom_patch.bin`, the names mt76x2u asks for) for
  mt76x2u; and `rt2870.bin` for rt2800usb, which
  `BR2_PACKAGE_LINUX_FIRMWARE_RALINK_RT2XX` installs with `rt2860.bin` and
  `rt3071.bin` (for drivers not built here) and the links `rt3070.bin` and
  `rt3090.bin`. 254,830 bytes in all. Closed, and redistributable, as
  `WHENCE` says of each: `mt7601u.bin` and the two `mt7662` files under
  `LICENCE.ralink_a_mediatek_company_firmware`, `mt7610e.bin` under
  `LICENCE.mediatek` (Buildroot's legal-info names the first for it; the
  second is in the linux-firmware source a release's sources carry), and
  the Ralink files under `LICENCE.ralink-firmware.txt`.
- **Realtek's rtlwifi firmware**, from the same linux-firmware: the
  `rtlwifi/*.bin` that Buildroot's `BR2_PACKAGE_LINUX_FIRMWARE_RTL_81XX` (15
  files, 357,344 bytes) and `BR2_PACKAGE_LINUX_FIRMWARE_RTL_87XX` (11 files,
  341,734 bytes) install, with the links `WHENCE` names for them, for the
  kernel's rtl8xxxu driver; the RTL8723BU adapters load
  `rtl8723bu_nic.bin`. Two files more that the options leave out,
  `rtlwifi/rtl8710bufw_SMIC.bin` and `rtlwifi/rtl8710bufw_UMC.bin` (46,404
  bytes) for the RTL8188GU, are added to the list by
  `buildroot/external.mk`. Closed, and redistributable under the
  same licence, as `WHENCE` says of every one of them.
- **aic8800** (GPL-2.0-only), https://github.com/shenmintao/aic8800d80 at
  139780f220e8d9b3fe59d453996f208fc77ab9da: AIC's ((c) AIC semiconductor)
  USB Wi-Fi driver for the AIC8800D80 adapters, as that repository keeps it
  building on current kernels, from AIC's driver for the Tenda U11; AIC
  agreed to its source being under GPLv2, which
  https://github.com/radxa-pkg/aic8800 (commit 969601fd) records and whose
  `src/LICENSE` that repository's `LICENSE` copies
  (`package/aic8800/`, on the Pixel 2's and the R36S's images). And the
  AIC8800D80's USB firmware from the same commit, eight files (775,052
  bytes) in `/lib/firmware/aic8800D80`: AIC's, closed, with no license file
  of their own there; linux-firmware carries AIC's SDIO build of the same
  chip's firmware under `LICENSE.aic` (redistribution of the unchanged
  files allowed), but not this USB build, whose `fmacfw` differs from it.
  Of the eight, `fw_adid_8800d80_u02.bin` is the same bytes as
  linux-firmware's `aic/aic8800d80/fw_adid_8800d80_u02.bin`.
  `package/aic8800/aic8800.mk` holds each to its SHA-256. The ids of the USB
  drive these adapters show first, which a usb_modeswitch config of the
  package ejects, are the driver's own `aic.rules`'.
- **Python** 3.14 (PSF-2.0 and others), https://python.org, with
  **libffi** (MIT), **xz**'s liblzma (0BSD and public domain) and
  **SDL2_mixer** (Zlib), https://libsdl.org: what **PortMaster**
  (https://portmaster.games, MIT) runs on. The ZyperOS image carries no part
  of PortMaster: ZyperOS's Ports shelf downloads it from PortMaster's own
  releases (https://github.com/PortsMaster/PortMaster-GUI) when the player
  asks. And **Mozilla's root certificates** (MPL-2.0), as Debian's
  ca-certificates package, https://salsa.debian.org/debian/ca-certificates,
  for HTTPS from curl, Python and OpenSSL.
- **libudev-zero** 1.0.5 (ISC), https://github.com/illiliti/libudev-zero:
  `libudev.so.1` without udev (`package/libudev-zero/`), which PortMaster's
  Westonpack runtime loads; the library alone goes into the image. And
  **Info-ZIP's zip** 3.0 (Info-ZIP license), https://infozip.sourceforge.net,
  which PortMaster's GameMaker ports pack their assets with.

## TrimUI Brick

- **Linux** 4.9.191 (GPL-2.0) as Allwinner made it for the A133, from
  **Creality's** Sonic Pad SDK (https://github.com/CrealityTech/sonic_pad_os
  at 7f37a7f, `lichee/linux-4.9`), less 11 closed binaries the Brick never
  builds. It carries Allwinner's drivers, **X-Powers'** drivers for the
  AXP2202 power chip, **XRadio's** XR829 Wi-Fi and Bluetooth drivers, and
  **Imagination Technologies'** GPU kernel driver (dual MIT and GPL-2.0).
- **plastron's patches** to it (`buildroot/board/brick/linux/patches`),
  which bring in mainline Linux's exFAT driver (Samsung, GPL-2.0) and the
  SDK's AXP2202 charger driver, among the Brick's own changes.
- **The device tree**, `buildroot/board/brick/dts`: **Allwinner's** A133
  device tree as it came on the Brick, decompiled and cut down to what
  plastron uses, with Allwinner's names for its parts. The TrimUI Brick
  Pro's (`sun50iw10p1-trimui-brickpro.dts`) is the Brick's with the values
  where **TrimUI's** own Brick Pro tree (its firmware 1.1.1) has others:
  facts (the panel's timings, pins, the sticks' bus).
- **The panels' init tables** in `brick_panel.c` (kernel patches 0012 and
  0053): facts (each panel's commands and waits, and how it is told apart)
  read from **TrimUI's** U-Boot for the Brick and for the Brick Pro.
- **U-Boot** at 5e3b01c (GPL-2.0-or-later), https://u-boot.org, with
  plastron's patches for the A133 and the Brick
  (`buildroot/board/brick/u-boot/patches`).
- **Trusted Firmware-A** at 5103554 (BSD-3-Clause),
  https://www.trustedfirmware.org: its BL31.
- **Two closed parts**, not covered by plastron's license, and neither in
  the image nor in its release: the image only links to them in the
  card's boot partition (`closed/`), where ZyperOS Installer puts each
  player's own copy, fetched from where they are published and checked
  against the sums plastron's build checks:
  - **Imagination Technologies'** PowerVR DDK 1.11@5516664 userspace
    libraries and firmware for the GE8300 GPU (OpenGL ES, EGL), under
    Imagination's terms, as Allwinner ships them for the A133.
  - **XRadio's** firmware for the XR829 Wi-Fi and Bluetooth chip, with no
    license stated.

  Both as Creality's Sonic Pad SDK has them, but for the XR829's Wi-Fi
  firmware itself (`fw_xr829.bin`): the one **TrimUI's** own firmware runs,
  XR_C09.08.52.73, the bytes of its 1.1.1, as Knulli carries them
  (https://github.com/knulli-cfw/knulli-linux at 7dabcbb,
  `board/allwinner/a133/fsoverlay/lib/firmware`).

## R36S (a start, no image yet)

- **The device tree**, `rk3326-gameconsole-r36s.dts`,
  `rk3326-gameconsole-r3xs.dtsi` and `rk3326-device-group-r36.dtsi`
  (GPL-2.0-or-later or MIT), (c) JELOS, as ROCKNIX's 20260901 release has
  them (https://github.com/ROCKNIX/distribution, `projects/ROCKNIX/devices/
  RK3326/linux/dts/rockchip/`), unchanged, on the Pixel 2's `rk3326.dtsi`.
- **Linux** as the Pixel 2's, above, with `board/r36s/linux-r36s.fragment`.
- **The panels' overlays**, `board/r36s/overlays/panel-*.dts` and their
  `.dtbo` builds: facts (each panel's init sequence, mode, size and DSI
  settings) read by `scripts/r36s-panel.py` out of the stock R36S device
  trees in https://github.com/lcdyk0517/arkos4clone (MIT, (c) 2025 lcdyk),
  commit 94d5431f070857736ae2ebe40e567608a08db47d,
  `boot/dArkOS/consoles/origin panel*/`. Panel 0's init sequence is also in
  ArkOS's kernel (https://github.com/christianhaitian/linux, branch rg351,
  `rk3326-r35s-linux.dts`, GPL-2.0+ OR MIT) and panel 4v22's in
  https://github.com/sudowaffles/dtb-r36s-v30-20251811 (GPL-2.0).
  The R36S Plus's, `panel-plus`, from the same repository at commit
  24618f78f0dec8ef797e31345da727865a5418ee,
  `boot/dArkOS/consoles/r36splus/rk3326-r36splus-linux.dtb`; its init
  sequence and mode are also in Zenith's R36S Plus tree
  (https://github.com/zenmode-adri/Zenith, commit
  c8f9cd83d426ecceffcd4033e863d882e74f09a8,
  `rk3326-gameconsole-r36splus.dts`, GPL-2.0+ OR MIT).
  The Powkiddy RGB20S's, `panel-rgb20s`, from ArkOS's kernel
  (https://github.com/christianhaitian/linux, branch rg351, commit
  ec4c2d51f3e6c1235ce0389fc195b8add390a49e, `rk3326-rg351mp-linux.dts`,
  GPL-2.0+ OR MIT), as the RGB20S's dArkOS card has it built; its init
  sequence and first mode are also in ROCKNIX's
  `rk3326-powkiddy-rgb20s.dts` (20260901, GPL-2.0+ OR MIT).
  `board/r36s/overlays/README` lists which file each comes from.
- **The clone boards' device tree**, `rk3326-gameconsole-eeclone.dts`
  (GPL-2.0-or-later or MIT), (c) 2024-present ROCKNIX and (c) 2025 Danil
  Zagoskin, as ROCKNIX's 20260901 release has it (same folder as above),
  unchanged, under `rk3326-gameconsole-r36s-clone-zyperos.dts`, ours.
- **The clone boards' overlays**, `board/r36s/overlays/clone-*.dts` and
  their `.dtbo` builds: facts (each board's panel, its reset and power lines,
  its sticks' enable line, its speaker's amplifier and its battery) read by
  `scripts/r36s-panel.py --clone` out of the stock device trees in
  https://github.com/djparentx/dArkOSen-R36S (MIT, (c) djparentx), commit
  28f5427f7ae953ee6e813618705baf569fef0f27, `boot/dtb/clone/*/
  rk3326-r36s-linux.dtb`, read as data. `scripts/r36s-panel.py --clone`
  reads them as `rocknix_dtbo.py` does, which ROCKNIX's 20260901 release
  runs at a clone's first start (https://github.com/stolen/overlay_server,
  MIT, (c) 2025 Danil Zagoskin, commit
  04e5e55b82d30c5c03d060f44cb6d7cd8840f531); nothing of it is copied. `board/r36s/overlays/README` lists which tree each comes from.
- **rk915** (GPL-2.0-only), https://github.com/ImanolBarba/rk915 at
  bf237144d8fde7dffaef1777350b23d5d40d0920: Rockchip's driver for its RK915
  SDIO Wi-Fi chip ((c) 2021 Fuzhou Rockchip Electronics), which some
  R36S-family clones carry, as Imanol-Mikel Barba ported it to mainline
  Linux, the commit Batocera builds for the R36 Ultra
  (`package/rk915/`, with plastron's patches there). And the chip's
  firmware from the same commit, `rk915_fw.bin` (48,056 bytes) and
  `rk915_patch.bin` (16,716 bytes), in `/lib/firmware`: Rockchip's, closed,
  with no license of their own stated anywhere, shipped as that repository
  and Batocera ship them; `package/rk915/rk915.mk` holds each to its
  SHA-256. The chip's wiring in `board/r36s/dts/rk3326-rk915.dtsi` is read
  from the boards' device trees in https://github.com/lcdyk0517/arkos.bsp.5.10
  (GPL-2.0, commit 54f84f58f38f697768b385a3cf7c7f15d167156c), and the two
  kernel patches `board/px2/patches/linux/9-r36s-rk915-*` carry the driver's
  own MMC changes (from https://github.com/gamely-code/rk915 and the ports
  above), rewritten for 7.1.

## TrimUI Smart Pro S (in testing)

- **Linux** 5.15.147 (GPL-2.0) as **Radxa** publishes Allwinner's AIoT
  kernel for the A523 (https://github.com/radxa/kernel at e414998, branch
  allwinner-aiot-linux-5.15) with **Allwinner's** BSP beside it as `bsp/`
  (https://github.com/radxa/allwinner-bsp at 2045a3c, branch
  cubie-aiot-v1.4.6), the pair Radxa's own package of it builds
  (radxa-pkg/linux-aw2501 5.15.147-20). The BSP carries Allwinner's
  drivers, **X-Powers'** drivers for the AXP2202, **Arm's** Mali kbase
  r42p0 for the Mali-G57 (GPL-2.0) and **AICSemi's** AIC8800 Wi-Fi and
  Bluetooth drivers (GPL-2.0).
- **plastron's patches** to it (`buildroot/board/smartpros/linux/patches`)
  and its config, `smartpros_defconfig`, which started as **TrimUI's** own
  (their firmware 1.0.1's).
- **The device tree**, `buildroot/board/smartpros/dts`, on the BSP's
  `sun55iw3p1.dtsi`: facts (pins, supplies, timings, the battery's model,
  the fan's levels) read from **TrimUI's** device tree in their firmware
  1.0.1; the panel modules' init tables and timings, facts read from
  **TrimUI's** U-Boot in the same firmware.
- **U-Boot** at v2027.01-rc4 (GPL-2.0-or-later), https://u-boot.org, with
  plastron's patches for the board (`buildroot/board/smartpros/u-boot/
  patches`).
- **Trusted Firmware-A** (BSD-3-Clause) as **Jernej Skrabec's** A523 port
  has it, https://github.com/jernejsk/arm-trusted-firmware at e019f64,
  branch a523-v4: its BL31, with plastron's patch
  (`buildroot/board/smartpros/tf-a/patches`).
- How the board boots from its card (the boot ROM's 128 KiB place, the
  A523's BL31 and DRAM setup on a real unit): facts from
  https://github.com/MidG971/trimui_smart_pro_s at c6f267d
  (GPL-2.0-only or MIT), read as notes; nothing of it is copied.
- **AIC's firmware** for the AIC8800D80 Wi-Fi and Bluetooth chip, as
  linux-firmware has it (https://git.kernel.org/pub/scm/linux/kernel/git/
  firmware/linux-firmware.git at c46910a, `aic/aic8800d80`, v6.9.1.1),
  under AIC's own license (`LICENSES/LICENSE.aic` there), which lets the
  image carry it unchanged: `package/aic8800-firmware`.
- **BlueZ**'s hciattach with an `aic` type for the AIC8800's Bluetooth
  (GPL-2.0-or-later, as BlueZ): the vendor commands and their values are
  facts from **Allwinner's** own support for the chip in their Tina SDK's
  bluez package (`012-add-aw869b-hciattach-support.patch`), written again
  for BlueZ 5.79 (`buildroot/board/smartpros/patches/bluez5_utils`).
- **One closed part**, not covered by plastron's license, never in the
  image or a release, and fetched onto the player's card by ZyperOS
  Installer into the boot partition's `closed/`, as the Brick's are:
  **Arm's** Mali-G57 user-space driver (EGL, OpenGL ES, GBM and a Vulkan
  ICD in `libmali.so.0.32.0`, r32p0-01eac1), with no license of its own,
  byte for byte the one TrimUI's firmware 1.0.1 for the Smart Pro S
  carries, as Knulli publishes it
  (https://github.com/knulli-cfw/mali-g57-sunxi-drivers at fe75f26):
  `package/mali-g57`, `buildroot/board/smartpros/closed-files.txt`. The
  build links against Khronos' EGL and OpenGL ES headers and Mesa's
  `gbm.h` (MIT), fetched with it by `scripts/fetch-smartpros-inputs.sh`.

## BatleXP G350

- **The device tree**, `rk3326-batlexp-g350.dts` (GPL-2.0-or-later or MIT,
  (c) 2025 lcdyk) and `retrogame_joypad_s2_f1.dtsi` (the file has no
  license or copyright line), as ROCKNIX's 20260901 release has them
  (https://github.com/ROCKNIX/distribution, `projects/ROCKNIX/devices/
  RK3326/linux/dts/rockchip/`), unchanged, on the R36S's
  `rk3326-gameconsole-r3xs.dtsi` (above: the same file in that release) and
  the Pixel 2's `rk3326.dtsi`.
- **Linux** as the Pixel 2's, above, with `board/g350/linux-g350.fragment`.
- **The panels' overlays**, `board/g350/overlays/panel-0.dts`, `panel-1.dts`
  and their `.dtbo` builds: panel facts (init sequences, modes, physical size
  and DSI flags) extracted by `scripts/r36s-panel.py` from the two stock
  BatleXP G350 device trees, `rk3326-batlexp-linux.dtb` and
  `rk3326-batlexp-linux1.dtb`, from the G350's stock firmware, provided by
  vibeveloper (https://github.com/vibeveloper). Panel 0's ST7703 init
  sequence is also in https://github.com/lcdyk0517/arkos4clone (MIT, (c)
  2025 lcdyk) and ROCKNIX's `rk3326-batlexp-g350.dts`.
  `board/g350/overlays/README` lists both panels.

## Files in this repository that aren't plastron's

```
  buildroot/board/px2/patches/linux/
                   Patches to the Linux kernel, from ROCKNIX and from
                   kernel.org, and our own. GPL-2.0, as the kernel is.

  buildroot/board/px2/dts/
                   The Pixel 2 device tree, from ROCKNIX, (c) GameKiddy and
                   Rockchip. GPL-2.0+ OR MIT, as each file states.

  buildroot/board/r36s/dts/
                   The R36S device tree, from ROCKNIX, (c) JELOS, and its
                   EE clone tree, (c) ROCKNIX and Danil Zagoskin.
                   GPL-2.0+ OR MIT, as each file states.

  buildroot/board/r36s/overlays/
                   The R36S panels' overlays, made by scripts/r36s-panel.py
                   from the stock device trees in lcdyk0517/arkos4clone
                   (MIT), and the clone boards' overlays, made by it from
                   the stock device trees in djparentx/dArkOSen-R36S (MIT).
                   Its README says which comes from which.

  buildroot/board/g350/dts/
                   The BatleXP G350 device tree, from ROCKNIX, (c) 2025 lcdyk.
                   GPL-2.0+ OR MIT, as the file states; its joypad's
                   retrogame_joypad_s2_f1.dtsi has no license line. On the
                   R36S's rk3326-gameconsole-r3xs.dtsi (board/r36s/dts).

  buildroot/board/g350/overlays/
                   The BatleXP G350 panels' overlays, made by
                   scripts/r36s-panel.py from the two device trees of the
                   G350's stock firmware, provided by vibeveloper (Panel 0
                   also in lcdyk0517/arkos4clone, MIT). Its README says
                   which panel comes from which.

  buildroot/board/px2/linux.config.rocknix
                   ROCKNIX's kernel config for the RK3326, which
                   scripts/kernel-config.sh starts from.

  buildroot/board/px2/u-boot/
                   Patches and sources for U-Boot, from ROCKNIX and
                   Hardkernel, and our own. GPL-2.0+, as U-Boot is.

  buildroot/board/px2/bootloader/
                   The Pixel 2's bootloader, made by make bootloader: our
                   U-Boot (GPL-2.0+), built from source, with Rockchip's
                   prebuilt BL31, DDR init and miniloader, redistributed
                   unmodified under Rockchip's terms
                   (github.com/rockchip-linux/rkbin, the commits
                   scripts/build-bootloader.sh pins).

  buildroot/board/brick/linux/patches/
                   Patches to Allwinner's Linux 4.9, our own, bringing in
                   mainline Linux's exFAT driver and the SDK's AXP2202
                   charger driver. GPL-2.0, as the kernel is.

  buildroot/board/brick/dts/
                   The Brick's device tree: Allwinner's A133 device tree as
                   it came on the Brick, decompiled and cut down. GPL-2.0,
                   as the kernel is.

  buildroot/board/brick/u-boot/patches/
                   Patches to U-Boot for the A133 and the Brick, our own.
                   GPL-2.0+, as U-Boot is.

  buildroot/board/brick/bootloader/
                   The Brick's boot loader, made by make brick-bootloader:
                   our U-Boot (GPL-2.0+) and TF-A's BL31 (BSD-3-Clause),
                   both built from source.

  buildroot/package/splash/frames.bin, frames-brick.bin,
  frames-brick-light.bin
                   ZyperOS's boot animation, Zyper, from ZyperOS's
                   tools/genboot.py. GPL-3.0-or-later.
```
