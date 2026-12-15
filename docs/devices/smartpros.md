# TrimUI Smart Pro S

TrimUI's TG5050: an Allwinner A523 (four Cortex-A55 at up to 1416 MHz and
four at up to 2160 MHz, a Mali-G57 MC1), 1 GB of LPDDR4, an AXP2202 power
chip (AXP717C on the silk) with an AXP1530 for the big cores, an AIC8800D80
for Wi-Fi 6 and Bluetooth, a 4.96 in 720x1280 panel mounted turned, a fan,
two sticks, an FN switch and HOME, in the Smart Pro's body. ZyperOS runs
from its own microSD card and never writes to the handheld's eMMC: take the
card out and it starts TrimUI's system again.

Its device id is `smartpros`. It is in testing and **has not started on a
unit yet**: everything below is built from TrimUI's own firmware and other
people's notes, and nothing is seen on a Smart Pro S.

## Tried on a real Smart Pro S

| Part | State |
|---|---|
| Boot from the card | built, never run |
| Panel and backlight | built, never run |
| Controls, sticks, FN, HOME | built, never run |
| Sound, jack | built, never run |
| Battery, charging | built, never run |
| Wi-Fi | built, never run |
| Fan | built, never run |
| GPU (ARM's Mali driver) | built, never run |
| Bluetooth (headsets, pads) | built, never run |
| Rumble | built, never run |
| LED Lights (the sticks' rings and the middle light) | built, never run |
| Power levels (CPU and GPU ceilings for a game) | built, never run |
| Screen Colors, Night Mode (the display's gamma table) | built, never run |
| NES Player 2 (its hotspot, the USB cable), Link Cable over Wi-Fi | built, never run |
| Ports (PortMaster), portkeys, your PICO-8's Shader and Border | built, never run |
| Flash Drive (the card as a USB drive) | not built yet: the USB cable's link has no owner here (its usbgadget leaves it to usbrole, which this image has not) |
| Link Cable on a USB cable, USB host, video out | off, not built for it yet |

## What is done

- **Its own image** (plastron's `board/smartpros`, `configs/smartpros_defconfig`):
  the Brick's card layout and post scripts, so System Update, rootswitch and
  ZyperOS Installer treat it as they treat the Brick.
- **The kernel**: Allwinner's 5.15.147 BSP for the A523, as Radxa publishes
  it, with three patches: Arm's Mali kbase built into the kernel, the panel
  driver asking the panel which of TrimUI's nine modules it is, and the LED
  controller taking every LED in one write (`/sys/class/led/frame`).
- **The boot loader**: mainline U-Boot and Jernej Skrabec's A523 BL31, from
  128 KiB into the card, with the DRAM values mainline's A523 boards boot
  with.
- **The launcher and Diatom**: the GKD Pixel 2's KMS, GBM and EGL path, with
  this board's parts by feature (`src/device/smartpros.c`,
  `diatom/port/smartpros.c`).
- **The controls**: sppad with this board's frames (`tools/sppad_smartpros.c`).
- **The drawing and the site's model**: the Smart Pro's body with HOME
  beside POWER and the fan's vents.
- **Bluetooth**: the AIC8800's, on UART1 beside its Wi-Fi on SDIO, with the
  Brick's BlueZ, bluez-alsa, headsets and pads. The chip's driver loads the
  Bluetooth firmware with the Wi-Fi's; hciattach's `aic` type
  (`board/smartpros/patches/bluez5_utils`) sends the vendor commands
  Allwinner's own hciattach sends (a reset, the address, the always-on
  block's parameters, the low-power settings: the 104 bytes are TrimUI's
  hciattach's, byte for byte), and `init.d/bluetooth` keeps the adapter's
  address on the state partition, so headsets know it from boot to boot.
- **Rumble**: its motor on PWM0 channel 7, which the kernel's pwm-vibrator
  makes a force-feedback device of its own. The launcher (MENU > Sound >
  Rumble, Developer Tools' Hardware Check) and Diatom run it as the Pixel
  2's runs its joypad's: each finds the motor by what the input devices
  report, the pad's own or, where the pad has none (sppad's), the first
  device that rumbles. Its core options turn on the N64's Rumble Pak and
  PrBoom's rumble, and nothing else (`src/device/smartpros_coreopts.c`).
- **LED Lights**: its 17 LEDs (the middle light, then a ring of eight round
  the left stick and one round the right, in the chain's order, as TrimUI's
  kernel lays out its frames), drawn by plastron's gauge as four lights, as
  on the Smart Pro: the charging bar, the low battery's red flash, the
  volume and brightness, files and covers, achievements, the level, and
  L2+R2. The BSP's LED driver gives each LED's channels a file of their own;
  kernel patch 0003 adds the Brick's frame, every LED in one write and one
  transfer, packed red first as TrimUI's kernel packs it, each channel held
  to TrimUI's 60, the transfers one at a time, and dark at a power-off.
  RGB, as the Smart Pro's: MENU > LED Lights' Color, Effect and Brightness
  at rest, and its three zones one by one (the middle light, each stick's
  ring: `FRAME_ZONES` in its gauge file).
- **Power levels**: a game's FULL, MEDIUM and LIGHT (`config/systems.cfg`)
  on the A523's own clocks (`diatom/port/smartpros.c`): both clusters of
  Cortex-A55 and the Mali-G57's devfreq, from its device tree's OPP tables.
  FULL is each one's top; LIGHT holds each cluster to 1008 MHz and the GPU to
  400 MHz, MEDIUM to 1344 MHz and 648 MHz, where the voltage steps. The fast
  clock (fast forward, a core that draws with the GPU, a DS game) holds both
  clusters at their tops, and the GPU at 888 MHz with it. On-Screen Stats
  reads its own zones and battery.
- **Screen Colors and Night Mode**, as on the Pixel 2: the display's own
  gamma table, the CRTC's GAMMA_LUT, which the A523's display engine takes
  at 1024 entries where the Pixel 2's VOP takes 256. `src/panelgamma.c` now
  fills a table at the CRTC's own size (the code values' table on the
  entries that fall on one, a straight line between), and the Pixel 2's
  256 come out as they did.
- **NES Player 2 and the Link Cable over Wi-Fi**, as on the Smart Pro: p2d
  in its payload, on its own radio's hotspot (the AIC8800 as an access
  point, its Wi-Fi script's `radio`) and on the USB cable to a computer.
  Not the Link Cable on a USB cable: its port's role is its Type-C chip's
  (HUSB311), which nothing here drives yet.
- **Ports**, as on the Pixel 2, whose DRM display it shares. What they need
  of this image, and what gives it: the ports' part of the system
  (`board/zyperos/ports.config`, bash and the libraries and commands
  PortMaster's ports and runtimes load); EGL, OpenGL ES 1 and 2 and GBM,
  which ARM's Mali driver answers for in one library, the card's closed
  file, under the four names Mesa gives them on the Pixel 2
  (`board/smartpros/ports-libs.txt`, held by `make check-portlibs`); a
  kernel that mounts PortMaster's runtimes (loop devices, squashfs with
  gzip, `make check-portkernel`); PortMaster's files in the payload, and its
  facts for it (`sd/smartpros/portmaster.txt`: 1280x720, two sticks,
  PortMaster's name for the chip, a527); a port's picture turned onto the
  portrait panel by plastron's SDL2, as on the Pixel 2 (`launch.sh` now
  turns on any portrait panel, not on the Pixel 2's size alone); the
  loading screen held by the DRM splash; and portkeys (the volume keys,
  POWER and the in-game menu over a port) with this board's levels,
  battery and charger (`tools/pkdev_smartpros.c`).
- **The boot animation**: the DRM splash, its frames and first start
  pictures turned onto the 720x1280 panel (`make-splash-frames.py --smartpros`).
- **ZyperOS Installer**: its row, the Brick's card layout, and its closed file.

## The hardware

Facts from TrimUI's firmware 1.0.1 (20251218, `trimui_tg5050_20251218_v1.0.1.7z`
on github.com/trimui/firmware_smartpro_s), its device tree, its U-Boot and its
programs, unless a line says otherwise.

| Part | Fact | Where from |
|---|---|---|
| Panel | DSI1, 4 lanes, RGB888, 720x1280; reset PD22; rails AXP2202 cldo4 (3.3 V) and cldo1 (1.8 V) | TrimUI's tree |
| Panel modules | TrimUI's U-Boot reads DCS 04h and DAh-DCh and picks one of nine modules (gc9702c, otm1289a, er68576, st7703, nv3052, axs1832, ft8756, gh7003, gh8555bc); with no match, the PB11 level (1: ft8756, else er68576). Six run at 69 MHz (h 720/752/756/844, v 1280/1296/1300/1309); the tree's own is ft8756 at 62.017 MHz | TrimUI's U-Boot, its kernel's copies of the tables |
| Backlight | pwm-backlight, PWM0 channel 0 on PD23, 50000 ns, 0-255 | TrimUI's tree |
| Controls | two microcontrollers, RX only, 19200 8N1: left on UART5 (PK17), right on UART7 (PK13), powered by PK12 and PK16. 19-byte frames: 0xFF, a byte not read, a 32-bit button word (low byte first), low-byte-first stick words (left X, Y at 6 and 8; right at 10 and 12), 0xFE | trimui_inputd |
| HOME, VOL+, VOL- | the LRADC: 410, 646 and 900 mV | TrimUI's tree |
| FN switch | PL11, polled; TrimUI sends it as SW_TABLET_MODE. Here: MENU > System > FN Switch picks its job, Mute on a new card, as the Brick's | trimui_inputd, trimui_scened |
| Rumble | pwm-vibrator, PWM0 channel 7 (PK23), 50000 ns | TrimUI's tree |
| LEDs | 17 on the LED controller (PH19), power PK18: the middle one (0), the left stick's ring (1-8), the right's (9-16); TrimUI's frames are red-first words, each channel at 60 at most | TrimUI's tree and kernel (its LED thread) |
| Fan | pwm-fan, PWM0 channel 10 (PB6), 40000 ns, inverted. TrimUI's `thermald` sets it every 5 s from the hottest of three zones: off under 42 C, states 11 to 21 at 42, 48, 51, 54, 57, 60, 63, 66, 70 and 75 C. Here the kernel's thermal zones do the same with active trips | thermald |
| Sound | the A523's own codec: line out to the speakers' amplifier (PH6), HPOUT to the jack, the jack read by the codec. TrimUI sets LINEOUT Gain to 23 at each start | TrimUI's tree, runtrimui.sh |
| Wi-Fi, Bluetooth | AIC8800D80 on SDIO1 (PG0-PG5), enables PL7, PM5 and PM1; Bluetooth on UART1 at 1500000 | TrimUI's tree and scripts |
| Battery | 5000 mAh, 4.2 V, 1000 mA charge | TrimUI's tree |
| DRAM | LPDDR4 at 1200 MHz, 1 GB | boot0's table |
| Storage | microSD on SDC0 (card detect PF6), eMMC on SDC2, which this system keeps off | TrimUI's tree |
| Boot | the boot ROM reads the card first, from 128 KiB on a GPT card | a third party's notes (github.com/MidG971/trimui_smart_pro_s at c6f267d) |

## The boot loader

`make -C plastron smartpros-bootloader` builds mainline U-Boot (v2027.01-rc4)
with TF-A's BL31 from Jernej Skrabec's `a523-v4` branch into
`board/smartpros/bootloader/u-boot-sunxi-with-spl.bin`, 128 KiB into the
card. It runs the card's `boot.scr`, the Brick's two-slot script, and leaves
its own times in the kernel's device tree (`/bootstage`), which the start
copies into the log pack. No SCP firmware: ZyperOS never suspends to RAM.

Its DRAM values are the ones mainline's own A523 boards have (the Radxa
Cubie A5E's and the Avaota A1's, LPDDR4 at 1200 MHz), not the ones in
TrimUI's boot0 header. With boot0's (its TPR6, TPR10, TPR11 and TPR12),
mainline's A523 driver fails the board's DRAM test ("DRAM test failure",
0 MiB) and SPL stops there, before anything lights: 1.1.2-rc.2's card left a
Smart Pro S dark, as if it had not turned on. With these, a TG5050's serial
console shows SPL finding its 1 GiB and the boot going on to Linux
(github.com/MidG971/trimui_smart_pro_s, `uboot/DRAM-PARAMS.md`).
`make check-smartpros-boot` holds the defconfig and the committed SPL to
them, and reads a built image's boot area with `SMARTPROS_IMG=<image>`.

## The kernel

`make -C plastron smartpros-kernel` builds Allwinner's 5.15.147 BSP
(radxa/kernel at e414998 with radxa/allwinner-bsp at 2045a3c) with
`board/smartpros/linux/smartpros_defconfig`. Everything the first frame
needs is built in (the display, the panel, the GPU's kbase, the controls'
UARTs, the keys, the card); Wi-Fi's modules load when Wi-Fi is on, after
ZyperOS's first frame. The kernel line has no earlycon, initcall_debug or
slub_debug.

## A test card

### Building it

    make -C plastron smartpros-kernel
    make -C plastron smartpros-fetch
    make -C plastron smartpros

`smartpros-fetch` fetches ARM's Mali library (49 MB) and the AIC8800's
firmware into `~/smartpros-runtime`, each checked. The image is
`plastron/out/smartpros-sdcard.img`.

### Writing it

From 1.1.2's release candidates a release carries its image
(`config/devices`), in testing: ZyperOS Installer's pick says In testing, as
the site's list does, until someone has run it. The installer writes the
release's image, or an image file, and puts ARM's Mali library in the boot
partition's `closed/`. Without it nothing draws, and the card's
`zyperos-no-start.txt` says why.

### What to send back

- Whether the panel lights, and the log pack (File Transfer, Download
  logs): its hardware report says which panel module the kernel found and
  the boot's marks, from U-Boot's start to ZyperOS's first frame.
- With a UART on PB9/PB10 (115200), the boot log, if the panel stays dark.

## What is left, in order

1. A unit's first boot: DRAM, the 128 KiB lookup, the panel's ID read, the
   BSP kernel under this BL31, power off.
2. The controls' bit table and the sticks' directions on a unit; the FN
   switch's side for on (its jobs: Mute on a new card).
3. The volume windows by ear; the backlight's floor; the speaker and the
   jack switching (TrimUI's kernel switches the amplifier itself).
4. The closed file's message on the panel: the DRM splash has no picture
   for a card without ARM's library (the Brick's framebuffer splash has);
   the card's `zyperos-no-start.txt` says it until then.
5. Bluetooth on a unit: the attach (`logread` and the kernel log say
   each vendor command's answer), a headset's sound and its keys, a pad,
   and Bluetooth with Wi-Fi on and off in either order.
6. Rumble on a unit: the Hardware Check's buzz at each level, a game's
   (an N64 game with the Rumble Pak), and how strong the weakest level is
   on this motor.
7. LED Lights on a unit: red and green the right way round (the bottom
   light red at a low battery), where in its ring each of the gauge's runs
   sits (a photo of L2+R2 at a known level), the Hardware Check's walk.
8. The power levels on a unit: a light and a medium system at full speed
   under their ceilings (On-Screen Stats, the log's "power up" lines), and
   the battery they save against FULL.
9. Player 2 from a phone on its hotspot and from a computer on the cable;
   the Link Cable between it and another handheld over Wi-Fi.
10. Ports on a unit: a port that draws with OpenGL ES (and one with SDL's
    renderer) turned onto the panel, a Westonpack port, a runtime's mount,
    and portkeys' bar and menu over a port (the cursor window or an overlay
    plane: the log says which).
11. The USB-C chip (HUSB311), the USB3 host and DisplayPort out.

## What only a unit can answer

Which way the panel's quarter turn goes; which panel module each unit has;
whether linux-firmware's AIC8800D80 files (v6.9.1.1) suit the BSP's driver,
whose own firmware in TrimUI's system is another build; how warm the fan's
curve keeps it.
