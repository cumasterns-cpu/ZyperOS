# Adding a handheld

This is the way to bring ZyperOS to a handheld it does not run on yet, in
the order a port is done. It is written from how the four handhelds it runs
on came in: the GKD Pixel 2 (RK3326S, the first), the TrimUI Brick (A133P),
the TrimUI Smart Pro (A133P, on the Brick's files) and the R36S (RK3326, on
the Pixel 2's). Their commits are the best examples there are:

    git log --reverse --oneline --grep='Smart Pro' --grep=smartpro
    git log --reverse --oneline -i --grep=r36s

Read [CONTRIBUTING.md](../CONTRIBUTING.md) first. Its rule, root cause and
not workarounds, holds for a port as for any change, and a port meets it
more than most: a value guessed for a handheld (a key code, a voltage, a
clock) is a workaround until it is measured or read from the handheld's own
firmware.

Start a "New device" issue (the form asks for what is needed) and come to
the [ZyperOS Discord](https://discord.gg/Ust8sE22Tm): each handheld in
testing gets a channel of its own, where its test cards are passed round.

## The pieces, and where each one lives

`<id>` is the handheld's id: lower case letters and digits only
(`pixel2`, `brick`, `smartpro`, `r36s`). It becomes C names
(`device_profile_<id>`, `<ID>_INPUT`), the card's `.userdata/<id>` folder,
the release's file names (`ZyperOS-v<version>-<id>.img.xz`) and the site's
`?device=<id>`, so pick it once.

| Part | Files | Step |
|---|---|---|
| The list of handhelds | `config/handhelds` → `src/device/handhelds.h` (`make device-files`) | 1 |
| The system image | `plastron/buildroot/board/<board>/` with its `<id>.flavor`, `plastron/buildroot/configs/<id>_defconfig`, a target in `plastron/Makefile` | 1 |
| The build and the card's layout | `src/device/<id>_build.c` → `config/device/<id>.mk`, `<id>.system` (`make device-files`) | 1 |
| The card's script | `sd/<id>/device.sh` | 1 |
| The keys | `src/device/<id>_input.h` | 1 |
| What the handheld is | `src/device/<id>_profile.c` | 2 |
| Its GPIO lines, for Developer Tools | `src/device/<id>_gpio.h`, the profile's `gpio` | 2 |
| What it does at run time | `src/device/<backend>.c`, `<backend>_hw.c`, `<backend>_levels.h` | 1, 4 |
| Diatom, over a game | `diatom/port/<port>.c`, `diatom/port/<port>.mk` | 3 |
| portkeys, over a port | `tools/pkdev_<backend>.c` (`tools/pkdev.h`): the codec, the backlight and the battery as portkeys drives them, and where its overlay goes, the DRM display's cursor window or a layer of the display's own (`pkdev_layer`, `tools/pklayer.h`) | 4 |
| The drawing for the tutorial and Controls | `src/device/<id>_model.c`, its art in `src/tourdevice.c` | 5 |
| The site's 3D model | `tools/build-<id>-model.py` → `site/models/<id>.glb` and its pictures | 5 |
| The site and the README | `site/devices.json`, `README.md` | 9 |
| The installer | one row of `DEVICES` in `installer/src-tauri/src/cards.rs`, and its copy in `installer/ui/app.js` | 8 |
| Its page | `docs/devices/<id>.md` | all |

The Smart Pro's `<backend>` and `<port>` are `brick`: a handheld whose board
is another's says so in its `_build.c` and runs that one's files.

## The rule for device code

Everything that is one handheld's lives in that handheld's own files, behind
the shared hooks (`plat_*` in `src/platform.h`, `diatom_port_*` in
`diatom/include/diatom_port.h`). Shared code asks the profile what the
handheld has (`plat_profile()`, `plat_has_rumble()`) and the platform what
it is doing. It never asks which handheld it is: no `if` on a device's name
in `src/` outside `src/device/`, in plastron's shared packages or in
`sd/zyperos/`. `make check-devices` runs `tools/devices-lint.py`, which
fails on that.

Where a new handheld needs something no profile field or hook says yet (a
lid that closes, a second screen, a shape of screen not seen before), add
the field or the hook, give every existing profile its value, and use it
from shared code by what it is, never by the device. Say so in the pull
request.

## Pick the device to copy

Copy the handheld closest to yours, part by part. The board (boot loader,
kernel, device tree) and the platform layer (display, GPU, sound, power)
may come from different ones.

| Your handheld | Its board, from | Its platform layer and Diatom port, from |
|---|---|---|
| Rockchip RK3326 on a mainline kernel (ROCKNIX's) | `r36s` (the Pixel 2's system, its own kernel fragment, device trees and boot partition) | `src/device/r36s.c` and `diatom/port/r36s.c`: each sets the `RK_*` switches and includes the Pixel 2's file |
| Allwinner A133 or A133P on Allwinner's 4.9 kernel, PowerVR GPU | `smartpro` (the Brick's files with its own device tree, boot loader and panel) | `brick` (the Smart Pro runs the Brick's files: `ZYDEV_BACKEND = brick`) |
| Allwinner A523 on Allwinner's 5.15 BSP, its display on DRM/KMS, ARM's Mali driver | `smartpros` (its own board: the BSP kernel and device tree, mainline U-Boot with the A523's BL31, the Brick's card layout and post scripts) | `src/device/smartpros.c` and `diatom/port/smartpros.c`: each sets the Pixel 2's file's switches by feature (`RK_BATTERY`, `RK_MUTE_SW`, `RK_WIFI_CHIP`, `RK_POWER`, `RK_CPUFREQ2`, ...) and includes it; the motor is whichever input device rumbles, the pad's own first |
| Another chip on a mainline kernel with DRM/KMS and Panfrost, for example the Allwinner H700 as ROCKNIX runs it | a new board, laid out as `r36s` is (a defconfig, a kernel fragment, the device tree, `boot-slots.cmd`, `genimage.cfg`, `post-image.sh`), with the chip's own U-Boot | the Pixel 2's display, GPU and input path (KMS, GBM, EGL, evdev) fits; its sound, backlight and battery are the RK817's, so a new `src/device/<id>.c` that copies what fits is cleaner than `#include "pixel2.c"` with new switches |

A switch inside a platform file names a feature (`RK_JACK`, `RK_STICKS`,
`RK_DMC`), never a device. That keeps the file shared and the rule above
true.

## 1. Boot, display, input

Goal: the card starts, the screen shows the launcher, every key reaches it.

**The image.** plastron builds it with Buildroot in Docker
([plastron/README.md](../plastron/README.md)). Copy the closest board:

- `plastron/buildroot/board/<board>/`: `genimage.cfg` (the card's
  partitions), `boot-prelude.cmd` and `boot-slots.cmd` (or the Brick's
  `boot-slot.cmd`: the start, and System Update's two system slots, A and
  B, which `board/zyperos/post-image-slots.sh` lays out for every
  handheld), `post-image.sh`, the kernel fragment (`linux-<id>.fragment`)
  or the kernel's patches, `dts/` (the device tree), and
  `rootfs-overlay/etc/default/*` for the board's own defaults (the data
  partition, the USB role, the jack, the crash log).
- `plastron/buildroot/configs/<id>_defconfig`, with
  `BR2_PLASTRON_DEVICE="<id>"`.
- Its flavor file, `plastron/buildroot/board/<board>/<id>.flavor`: plain
  `KEY=value` lines that `plastron/scripts/flavor.sh` reads and explains
  (`DEVICE=<id>`, `NAME`, `SOC`, `DEFCONFIG=<id>_defconfig`, `FRAGMENTS`,
  `OUTPUT=/work/output-<id>`). The shared scripts (`build.sh`,
  `release.sh`, `third-party.py`, the kernel scripts) read it and name no
  device; what is one chip's is keyed on `SOC`. `make -C plastron` builds
  it with `FLAVOR=<id>`. Add a target in `plastron/Makefile`, as `r36s` has.
- The boot animation's facts in the defconfig, or in the board's fragment
  when the splash comes from one, as on the R36S (`BR2_PACKAGE_SPLASH_FB`,
  `_FRAMES`, `_FRAMES_LIGHT`, `_PICTURES`, `_SLOW`;
  `package/splash/Config.in` says each). The Pixel 2's are the defaults.
- The boot partition's FAT label, at most 11 capitals (`R36SBOOT`,
  `SMARTBOOT`): the profile's `boot_label` and the installer read it.

The first build takes hours (the whole toolchain).

**OpenGL for ports.** On Mesa (the Pixel 2's system, `package/mesa3d-px2`:
the Pixel 2, the R36S, the G350), the image has OpenGL ES 1.1, OpenGL ES 2.0
to 3.1 and desktop OpenGL, all through EGL, with no X11: libglvnd's
`libEGL`, `libGLES*` and `libOpenGL.so.0` in front of Mesa
(`BR2_PACKAGE_LIBGLVND=y` in the defconfig), so a port that asks SDL for a
desktop OpenGL context gets one. There is no `libGL.so.1`: libglvnd builds
it only with GLX, which needs X11, and SDL loads `libOpenGL.so.0` when
`libGL.so.1` is not there; a port that links `libGL.so.1` itself brings its
own (PortMaster's ports bring gl4es). A handheld on a closed GPU driver (the
Brick's and the Smart Pro's PowerVR, the Smart Pro S's Mali-G57) has that
driver's OpenGL ES alone and no desktop OpenGL, so a port that needs desktop
GL and brings no gl4es does not start there. A new Mesa board sets the same
option, and `make check-portlibs` holds its config to
`board/px2/ports-libs.txt`.

**The build.** `src/device/<id>_build.c` (`src/device/build.h`) says the
architecture, the platform layer and Diatom port it runs, the card's
partition numbers and the helpers its payload carries. Start with
`DEV_HELPER_UPDATE` and add the rest (ports, Home, Player 2) when each is
tried on one: the R36S's first card carried Home and System Update only.

**The list.** Add the id to `config/handhelds`, the one list of the
handhelds in the tree, then `make device-files`: it writes
`src/device/handhelds.h` (the C lists' X-macro) and `config/device/<id>.*`.
Nothing else lists it by hand: the Makefile, `src/profile.c`, the
generator, `check-device-compile` and the shot checks all read it.
`make check-devicegen` fails while a profile, a build, a card folder or a
`config/device` file disagrees with the list. A handheld listed there has
its build and its profile (step 2) both, so the first pull request carries
the two.

A handheld that is another's board with another panel (the R36S Plus: the
R36S with a 720x720 screen) has no image of its own. Its line names the
image that carries it, `r36splus r36s`: it has its profile, and no build,
card folder or `config/device` files. The image's build links its profile,
the shots and the checks wear it as any other, and `make device-files`
writes it into `ZY_HANDHELDS` but not `ZY_IMAGES`.

The card tells the boot which handheld it is, and the boot puts
`zyperos.handheld=<id>` on the kernel's line, which the launcher wears
(`src/profile.c`). On the R36S's card it is a line in `r36s-boot.txt`
(`zy_handheld=<id>`, or the Plus's panel, `zy_panel=plus`). On the Brick's
card it is `zy_handheld=<id>` in `brick-boot.txt`, the only line its boot
takes from that file; a handheld there whose board needs its own device
tree has it in each slot beside `brick.dtb`, as `<id>.dtb`, which System
Update's system pack carries with the rest, and a slot without it boots as
the Brick (`make check-brick-carried`). ZyperOS Installer writes the line.

**The card's script.** `sd/<id>/device.sh` is sourced by
`sd/zyperos/launch.sh`: the card folder and the `HAS_*` switches for what
is on. Copy the closest one and turn off what is not tried.

**The keys.** `src/device/<id>_input.h` (`src/device/devinput.h`) is the
one table of the key codes and sticks the handheld sends, each mapped to a
logical button (`src/inmodel.h`). The launcher, Diatom
(`diatom/port/padmap.h`) and Home all read it. The codes come from
`evtest` on a real unit, or from its stock device tree until then; say which
in a comment. A handheld another's image carries sends its image's codes,
and new ones only for keys that image's handhelds lack (the Brick Pro's L3,
R3 and HOME), so Diatom and Home read one table for the image
(`<ID>_IMAGE_INPUT`). On the Brick's kernel, brick-pad takes each key's pin
and code from the handheld's own device tree (`make check-brick-pad`).

**The platform layer.** `src/device/<backend>.c` (and its `_hw.c`) is what
the launcher asks the handheld. Every hook in `src/platform.h`,
`src/device.h`, `src/usbpeer.h`, `src/usbport.h`, `src/hwreport.h` and
`src/stickcal.h` ends in one mark:

- `/* required */`: the platform file defines it (the display and its
  present, input, the levels, the backlight, the battery, the cable's
  address, the power key). About 27; nothing links without them.
- `/* optional: <default> */`: `src/platform_default.c` gives a weak
  default that says the handheld lacks the part, until the platform file
  defines its own. Add each when that part works.
- `/* shared: <file> */`: that file defines it for every handheld; a
  platform file never does.

Start with the required ones and add the rest part by part.
`make check-platform-hooks` finds each backend from `config/device/*.mk`
and fails on a required hook it lacks.

**Sticks to calibrate.** What reads the sticks is a file of its own,
`src/device/<name>_sticks.c`, which answers `plat_stick_gains` with a
reader (`src/stickcal.h`: here, measure, read, write, own); the build names
it (`sticks` in `src/device/<id>_build.c`, `ZYDEV_STICKS`). The R36S's is
`rocknix_sticks.c` (its joypad driver's gain files), the Smart Pro's
`sppad_sticks.c` (its pad program's socket). A handheld whose sticks read
the same way names that file; one of another kind adds its own. Nothing
shared changes: the Sticks row, the measure, Try It and the tutorial step
come with the reader (DESIGN.md 11.74). Checks: `make check-stickcal`, `make
check-platform-hooks`.

Checks: `make check-devicegen`, `make check-platform-hooks`, `make
check-plastron-flavors`, `make check-inmodel`, and on Linux `make
check-device-compile`. A first card is good when the screen, the keys
and the log come back (step 10).

## 2. The device profile

`src/device/<id>_profile.c` (`src/device/profile.h`) is plain data: facts,
never guesses, each with where it came from.

- **Name:** `name` as people call it, `short_name` as one handheld names
  another and About's thanks name its kernel ("The G350 kernel": it fits
  beside the maker in every language, where a long full name does not),
  `kernel` who made that kernel.
- **Folders:** `userdata` (the id) and `boot_label`.
- **Screen:** the panel's pixels as it scans, its `turn`, the lit area in
  millimetres, the aspect. The canvas follows from it (`src/canvasfit.h`):
  at least 1024 x 768, wider on a wider shape and taller on a narrower one,
  1368 x 768 on 16:9, 1024 x 1024 on 1:1, any shape from 1:1 to 2:1
  (`check-devices` takes what the canvas takes; DESIGN.md 2 says where a
  screen puts the added room); and taller at its shape where the lit height
  is more than the R36S's 52.5 mm, so a unit is never larger on the glass
  than the R36S's (1624 x 912 on the Smart Pro's 61.8 mm 16:9). So the lit
  height is measured, not guessed: it sets the size of every letter. The
  aspect must be the panel's own shape: Diatom and portkeys know only the
  panel, and make the same canvas from it and the same lit height (the
  launcher sends Diatom its profile's with each game, RUN `panel_h_um=`;
  portkeys wears the profile the boot names; `src/canvasfit.h`, which the
  launcher's copy onto the panel, Diatom's level bar, On-Screen Stats and
  notices, and portkeys all take their place and scale from;
  `check-canvasfit` holds each profile to it and gives each its row). Its
  lit width over its canvas's width is how big a unit is on the glass:
  `check-devices` prints it for every handheld and fails one under the GKD
  Pixel 2's, 48.8 mm over 1024 units (0.0477 mm), the smallest screen
  ZyperOS ships, and its lit height over its canvas's height over the
  R36S's, 52.5 mm over 768 units (0.0684 mm); see Known gaps.
- **Buttons as printed** (`dev_button`): every control once, its label as
  the case prints it ("FN" where the R36S's MENU says FN), its cap (round,
  pill, rocker, d-pad, shoulder, stick) and its mark (DESIGN.md 11.9). A
  vendor's logo is never a mark: the key is then its word, as the Brick's
  MENU. A handheld with no MENU key prints none: the player's MENU Button
  is MENU there (src/menubutton.h: R3 first where it prints the stick, else
  SELECT held), which the launcher, Diatom, portkeys and Home read, and the
  buttons it prints decide what MENU Button offers (`make check-menubutton`).
- **Chords** (`dev_chords`): how brightness is changed (keys of its own,
  or MENU with a volume key), MENU seen when let go, Home on MENU+START, the
  battery's lights on L2+R2, a left stick that moves as the d-pad.
- **Input:** `.input = <ID>_INPUT`, and `sdl_pad` for PICO-8 where known.
- **What it has:** Bluetooth, Wi-Fi (none, adapter, built in), GPU shaders
  and GPU cores, one speaker or two, a mute switch, rumble, Screen Colors,
  Player 2 and the Link Cable. A feature is on when it was tried on one, not
  before.
- **Power:** `thermal_zones` by the device tree's names, `batt_empty_mv`.
- **Card slots:** `card_slots`, 1, or 2 where a second microSD slot holds
  games beside the system card, and then `slot2_name`, the second slot's
  name as the case prints it ("TF2"). A second slot also needs its image's
  side: plastron's `cardslot` in its defconfig (it selects fsck.fat and
  e2fsck) and `etc/default/cardslot` in its board's overlay, naming the
  slot's disk as the device tree's mmc alias fixes it (`DISK=mmcblk1`), the
  same `SLOT=` and `CHECK_LOG=` on the system card
  (`plastron/buildroot/package/cardslot/src/cardslot.h`). A handheld that
  another's image carries states its own slots in its profile.
  `make check-cardslot-image` holds the two sides to each other.
- **The USB port's 5 V out:** `usb_5v`, the regulator its tree gives the
  USB controller as `vbus-supply`, by its `regulator-name` ("otg_switch",
  "vcc_host", "axp2202-drivevbus"); `NULL` where the tree has none.
- **GPIO lines:** `.gpio` and `.n_gpio`, from a table in
  `src/device/<id>_gpio.h` (`src/device/devgpio.h`): every line the device
  tree names, a line each with its global number, its pin as the SoC's
  manual names it, its name in the tree, its group (keys, power, lights,
  other), in or out, active low, its pull, the node that owns it, and for a
  key the control it sends. A handheld on another's tree takes that one's
  table, as the R36S Plus takes the R36S's. Each line says which tree file
  it is read from.
- **Model:** `.model = &td_model_<id>`, or `NULL` until step 5.

**Developer Tools** (MENU > About, with Developer Mode on; DESIGN.md 11.80)
reads all of it, and adds nothing of its own: Buttons and Input's test
takes the buttons as printed, their codes from `.input` and the sticks'
calibration; GPIO takes the table above and the kernel's own list
(debugfs, mounted read only for the page); Power and USB takes
`thermal_zones`, `usb_5v` and `/sys/class/power_supply`; Clocks reads
cpufreq and every devfreq device the kernel has; Glyphs and 3D Model take
the buttons and `.model`. A port gives the facts in the profile and the
kernel's drivers; no page has a device's name in it.

With its id in `config/handhelds` (step 1), the host build links it,
`--device <id>` wears it and every check that poses each handheld takes
it. A check that holds each handheld to its own answers fails a handheld
with none, never passes it unlooked at: give it its row in
`tools/devices-check.c`'s `FACTS` (its function, as each handheld there
has), in `tools/zyhome-check.c`'s `FACTS` (its MENU and START codes, where
its payload carries zyhome), and in `tools/shotvideo-check.c`'s cases (its
canvas and panel, under the present code its platform layer runs). Look at
it on the computer:

    build-native/zyperos --shot /tmp/tour.png --device <id> --tour menu 2000

**The Shader list's pictures.** The in-game menu's Shader and Strength
lists show a scene through each filter at the panel's own pixels, read
from `res/shaderdemo/<W>x<H>/`, where W x H is the panel as the launcher
reads it (`dmode_surface`: the profile's panel, turned, which is Diatom's
surface too). A panel no handheld had before needs its own set, or the
list shows a black picture: add its row to `DEV` in `tools/shaderdemo.c`
(the 4:3 picture on the panel, the close-up at its pixels, Sharp-Shimmerless
on the CPU or the GPU as its Diatom port draws it), set `.shaderdemo =
"<W>x<H>"` in `src/device/<id>_build.c` (none carries 1024x768) and run
`make device-files`, then `make shaderdemo`, look at them, and
`python3 tools/shaderdemo-check.py --write`. Look at the list on the
computer:

    python3 tools/i18n-shots.py --lang en --device <id> --keep /tmp/shots gamemenu-shader-list-crt

Checks: `make check-devices`, `make check-cardslot-image`, `make check-inmodel`, `make check-shaderdemo`
(it fails on a listed handheld whose panel has no set, or whose build
carries another panel's).

## 3. Diatom

`diatom/port/<port>.c` is Diatom's side of the handheld: the
`diatom_port_*` functions in `diatom/include/diatom_port.h`. They are the
picture (`present`, the GPU path, the planes, the overlay and the border),
the sound (`audio_write`, `audio_set`, mute), the keys and sticks
(`input_poll`, `input_state`, `input_axes`, and `input_lstick`, the left
stick with the launcher's own dead middle out, for Left Stick as D-pad),
rumble, the volume and brightness bar (`level_*`), the power and clock
(`power`, `fast_clock`) and the low battery. A port on another's board is
that one's file with its own keys, as `diatom/port/r36s.c` is. Its libraries and extra sources go
in `diatom/port/<port>.mk` (a port on another's hardware includes that
one's, as `r36s.mk` includes `pixel2.mk`); `diatom/Makefile` names no
port. Add the port's line to `check-device-compile`'s Diatom part.

Checks: Diatom's own (`make -C diatom check`), and `make
check-device-compile` on Linux.

## 4. Audio, power, battery, charging

These live in the platform layer, `src/device/<backend>.c`, with the
numbers in `src/device/<backend>_levels.h` (the Pixel 2's and the Brick's
say how each was found):

- **Volume:** which mixer control, the window the 21 positions span for the
  speaker and the headphones (set by ear on a unit, a game playing), the
  boost cells past the top, and how the jack is read, if it is.
- **Brightness:** the backlight's rungs and the boost over the top (a
  gamma table where the display has one, as the R36S's tree adds).
- **Battery:** the fuel gauge or the PMIC's level, the empty voltage under
  load, charging from the charger's own state.
- **Charging while off, the charge limit, the side lights:** plastron's
  `gauge` and `lastoff` packages, with the board's defaults in
  `rootfs-overlay/etc/default/`.
- **The log pack's report:** `src/device/<backend>_hw.c`, `plat_hw_facts`.
- **Hardware Check** (Developer Tools): the motor's buzz is Rumble's own
  (`plat_rumble_buzz`), and the lights' walk goes through the LED class
  (`/sys/class/leds`); a handheld whose LEDs have a power line of their own
  that its kernel leaves off defines `plat_lights_power`, as the Brick's
  `src/device/brick_hw.c` does for PD11. The other handhelds need nothing:
  its default says the lights are powered.
- **The hardware watchdog:** a freeze with no panic must end in a restart,
  not a screen frozen until POWER is held. Every handheld's image pets its
  chip's watchdog with plastron's `hwdog` (`plastron/buildroot/package/hwdog`),
  which stops petting when the launcher's heartbeat has not changed for
  150 s (`src/wdog.h` writes it). The image needs:
  - `BR2_PACKAGE_HWDOG=y` in its Buildroot config;
  - in its `etc/inittab`, `hwdog -b` on a sysinit line and `hwdog` on a
    respawn line, with the same `-n FILE:OFFSET` if it keeps a note. A note
    under `/sys` needs the line after `mount -a`. Nothing else in the
    image's `etc/` writes `/dev/watchdog`;
  - a kernel with `CONFIG_WATCHDOG` and the SoC's driver built in
    (`SUNXI_WATCHDOG` for the A133, `DW_WATCHDOG` for the RK3326), and no
    `CONFIG_WATCHDOG_NOWAYOUT`, so a shutdown can stop it;
  - a device tree that has the watchdog on. The A133's tree carries the
    node, on. `px30.dtsi` has it off, so an RK3326 board's tree turns
    `&wdt` on.

  The two chips differ. On the RK3326, U-Boot starts the watchdog and the
  kernel pets it until `hwdog` opens it (60 s at most,
  `watchdog.open_timeout` in `boot-prelude.cmd`). On the A133, the BSP's
  `sunxi_wdt` starts it at its probe with 16 s and the kernel never pets
  it, so `hwdog` runs right after init's mounts and keeps the device's own
  timeout. The A133's RAM keeps nothing across the watchdog's reset, so
  `hwdog -n` keeps a short note of how the session ended in the RTC's
  general-purpose registers (kernel patch 0058, Linux's NVMEM provider for
  them), and says it in the kernel's log at the next start. The tests are in
  [docs/building.md](building.md), "A freeze, and the watchdogs".
- **The overlay over a port** (the volume bar, the notices, the low-battery
  disc, On-Screen Stats): portkeys (`tools/pkdev_<backend>.c`) puts it up
  over a running port without touching the port's display. Where the display
  is DRM's and the port holds its master (the Pixel 2, the R36S, the G350),
  it goes on the DRM display's cursor window, and `pkdev_layer` is `NULL`.
  Where the panel is a framebuffer no program is master of, `pkdev_layer`
  gives a layer of the display's own. The Brick, the Brick Pro and the Smart
  Pro have no DRM display (`/dev/dri/card0` is the GPU alone): their panel is
  Allwinner's disp2 engine, whose fb0 is one layer that each program's
  display context pans. `tools/pklayer_sunxi.c` puts one picture on the
  engine's channel 2, layer 0, at zorder 8, in three uncached buffers of the
  CMA heap, and turns it off as the last thing up goes. It reads the panel's
  size from the engine and its turn from fb0's `rotate` as portkeys starts,
  so a handheld on the same engine needs nothing more than its profile; a
  turn or a panel shape it does not know gets no overlay. A handheld on
  another display engine adds a backend behind `tools/pklayer.h`'s
  `pklayer_ops`. `make check-pklayer` runs the backend against a stand-in
  `/dev/disp` for the Brick, the Brick Pro and the Smart Pro; add a new
  A133 handheld's profile and model files to `PKLAYER_PROFILES` in
  `mk/checks/check-pklayer.mk`, and its row to `A133` in
  `tools/pklayer-check.c`.

Every number comes from the handheld's stock firmware (its device tree, its
scripts, its kernel's driver) or from a measurement on a unit, said where it
is used. Copy the mechanism the stock firmware uses, as CONTRIBUTING.md
says.

Checks: `make check-battempty`, `make check-hwdog-devices`,
`make check-pklayer`, `make check-devices`, and on Linux `make
check-device-compile`.

## 5. The 3D model and the drawing

There are two models of a handheld, and each wants calipers and photos of a
real one (the R36S's came from the maker's photos and iFixit's teardown;
`docs/devices/r36s.md`, "Measurements" and "Photos" say what to send).

**The launcher's drawing** (the tutorial beside its lessons, the Controls
tab, desk mode's window and the Simulator): `src/device/<id>_model.c`
(`src/device/td_model.h`). It holds each key's place on its face in
millimetres, the views the tutorial turns to, the kept boxes for its
textures, and `flat`, the handheld drawn flat for the two windows. Its body
is drawn by code in `src/tourdevice.c`, chosen by the model's `art`: the
Brick and the R36S share one art (a slab with a back ledge) with their own
measures, the Pixel 2 and the Smart Pro have their own. A handheld shaped
like one of them takes that art with its own measures; another shape needs
an art of its own there. Then `make handhelds` writes the Simulator's copy.

The kept boxes are how big each kept texture must be: the tutorial's, from
the screen's corner, and the Controls tab's, from the pose's middle
(`keep_tour` and `keep_tab`). The one camera is a mild perspective, so the
nearer side of a turning handheld grows past its flat drawing. Measure the
boxes on the built launcher, not by eye (the two checks below run it
headless, as `tools/tour-shot-check.py` shows):

    build-native/zyperos --shot box.png --theme light --device <id> --handheld-box tour
    build-native/zyperos --shot box.png --theme light --device <id> --handheld-box tab

`--handheld-box` (no word measures both) draws the handheld in every pose
and every frame of every turn, prints a `HANDHELD-BOX:` line for each pose
that leaves its box, and a count at the end. Make each box fit the reach
with a little to spare, until none is out. A box that is too small cuts the
figure off, on the handheld and on the host alike.

Checks: `make check-model` (every key once, the views, the kept boxes; add
the handheld's row in `tools/model-check.c`'s `FACTS`: one whose profile
has a model of its own and no row fails), `make check-simhandhelds`,
`make check-tour-shots` (its row in `tools/tour-shot-check.py`'s
`HANDHELD`, the sides its lessons' keys are lit on), and `make
check-keymap` for a button no handheld had before.

**The site's model:** `tools/build-<id>-model.py`, a Blender script, writes
`site/models/<id>.glb` and its poster, thumb and music pictures
(`site/models/README.md` says how the Pixel 2's was made and reviewed). The
site's hero picker reads `site/devices.json` (step 9) and puts that model
on the stage. `video/device/render-device.py` renders it for the videos.

## 6. Controls, tutorial chords, glyphs

Nothing here is written per handheld: the screens draw from the profile.

- **Glyphs** (DESIGN.md 11.9): a screen names a button by its id's name
  ("A", "SELECT", "L1") and the glyph is the one this handheld prints, from
  its `buttons` table. A chord is named by what it does
  (`dev_role_keys`), so each handheld says its own.
- **MENU > Controls and a game's Controls tab** (DESIGN.md 11.28):
  `src/controls.c`, drawn in this handheld's glyphs beside its drawing.
- **The tutorial** (DESIGN.md 11.10): every lesson answers from the input
  engine (`src/inengine.h`), with this handheld's chords and its MENU word.
- **Hotkeys** (DESIGN.md 11.61): the capture screens read the logical
  buttons.

Look at each on the computer with `--device <id>`, in both themes, and in
desk mode (`tools/desk run --device <id>`).

Checks: `make check-inmodel` (every code, stick, chord and lesson),
`make check-controls`, `make check-controls-shots`, `make
check-tour-chords`, `make check-capture-glyphs`, `make check-hotkeys`.

## 7. Strings and shots

A string must fit on every handheld it is drawn on. `tools/i18n-shots.py`
shoots every screen in every language as each handheld in
`config/handhelds`, and so do the other shot checks (`about-shot-check`,
`confirm-fit-check`, `capture-glyphs-check`, `tour-chords-check`,
`saver-place-check`, `tour-shot-check`'s Leave a Game): they read the
list through `tools/handhelds.py`, so a handheld is shot from the day it
is listed. The boot screen's checks (`tools/bootslow-check.c`,
`tools/bootword-check.py`) keep a row of facts a handheld (its frames,
their folder, turned or not) and fail on a listed handheld with none. A
line that
names the handheld's own key goes through the profile (`dev_menu_word`),
never a new string per device. A handheld with a new canvas (a 16:9 or a
square screen) needs its layouts looked at too: `--controls-fit` and the
shots say what is cut.

Checks: `make check-i18n-shots`, `make check-about-shots`, `make
check-confirm`. They are heavy: run them under a heavy slot
(`python3 tools/check-run.py check-i18n-shots`).

## 8. The installer

ZyperOS Installer ([installer/README.md](../installer/README.md)) knows
each handheld from one row of `DEVICES` in
`installer/src-tauri/src/cards.rs`: its id, its name as the profile says
it, its name in a sentence ("the R36S"), the line under its button, its
boot label, the variable that names a test image (`ZYPEROS_<ID>_IMAGE`),
where its card's boot loader starts (`boot_loader_at`: an update writes
from there through the root), whether its images list closed files
(`closed`), whether it runs ports, and its boards where a card differs by
board. Nothing else in the installer names a device. Add the row, and the
same words in `installer/ui/app.js`'s `DEVICES`, which draws the page's
device buttons. The tests hold the row to the profile's `name` and
`boot_label`, `boot_loader_at` to the u-boot offset in its board's
`genimage.cfg` (the plastron flavor whose `DEVICE` is its image's),
`closed` to its image's Buildroot config (one of plastron's packages it
builds writes a list in `/usr/share/zyperos/closed`), `ports` to
`ZYDEV_HELPERS` in `config/device/<id>.mk`, and the page's copy to the row.

A handheld another's image carries with a board of its own (the TrimUI
Brick Pro on the Brick's) has a row too, its `carried_by` that handheld's id:
its card is that image, written with `zy_handheld=<id>` in `brick-boot.txt`
(`installer/src-tauri/src/carried.rs`), and the installer offers it for an
image with its device tree (`a/<id>.dtb`) and refuses an older one. One on
an image whose boards are picked (the Powkiddy RGB20S on the R36S's) is that
image's board of the same id in its module (`r36s.rs`): its card gets that
board's lines, and an image with no overlays for them is refused.

A handheld whose boards differ in a way the card must know (the R36S's
panels) has a module of its own for the choice, as
`installer/src-tauri/src/r36s.rs` is, named in its row's `boards`. The
installer offers a test device to everyone, with In testing under its
name, and writes its card only from an image file the tester picks, until a
release carries it. At that first release its id joins `config/devices` and
the `CARRIED` list in `app.js`.

ZyperOS Installer for Android ([android/README.md](../android/README.md))
has no table of handhelds of its own. It reads
`android/app/src/main/assets/installer-data.json`, which
`tools/installer-data.py` writes from `config/handhelds`, `config/devices`,
the profiles (`name`, `boot_label`), and the desktop installer's tables in
`installer/src-tauri/src/` (`cards.rs`, `carried.rs`, `r36s.rs`, `install.rs`,
`closed.rs`). The desktop installer's tests hold the same file to those
tables. So after the row above, a new `config/handhelds` line or a change to
one of those tables, run `make installer-data` and commit the file; never edit
it by hand. A handheld that `config/devices` lists shows in the app with no
code change.

Checks: `make check-installer`, `make check-installer-data` (it fails when the
file is stale), and the Rust tests (`cargo test --locked` in
`installer/src-tauri`, which CI runs).

## 9. The site and the README

- `site/devices.json`: one entry a handheld, with `"test": true` until a
  release carries it. Copy the R36S's: its name, size, color, model and
  pictures, captures, facts, what it is missing and why, and its own lines.
  `make check-site-devices` builds the site with made-up handhelds added
  and opens it in headless Chrome at a computer's and a phone's width.
- `README.md`: its line under the handhelds, saying plainly what works and
  what does not yet.
- `docs/devices/<id>.md`: its page, laid out as
  [docs/devices/r36s.md](devices/r36s.md) is: tried on a real unit (a
  table, part by part), what is done, which boards there are, the hardware
  with where each fact comes from, the boot loader, the kernel, a test card
  (building, flashing, what differs from a release, logs back), what is
  left in order, what to ask a tester, and what only a real unit can
  answer.

## 10. Release and test cards

**A test card** is one image built to test a change on one handheld:

    make -C plastron <id> DEV_KEYS=

It writes `plastron/out/<id>-sdcard.img`. Testers get it in the handheld's
Discord channel, with a short list of what changed, what to test and how
to write it (ZyperOS Installer, Image file). The maintainer publishes it as
a pre-release of its own; it is never a release. The card's log is in
`zyperos-setup.txt` on the boot partition and in `.userdata/<id>/logs/` on
the games partition; File Transfer's **Download logs** gets them too.

**A release** carries a handheld from the version a tester has passed it:
it joins `config/devices` then, never before, and stays. It needs its
`res/update/min-system-<id>` for System Update; in its flavor file
`RELEASE=1`, `SYSTEM_BOOT` for the boot files System Update's system pack
carries beside the kernel (and `SYSTEM_BOOT_LZ4` for the ones it carries
LZ4-compressed too, `docs/updates.md`, "The kernel's form"), and
`IMAGE_NEEDS` for the programs the image
must carry; a `board/<board>/release-sources.sh` that lists what is built
outside Buildroot (even nothing; `release.sh` refuses a released board
without one); and a `release-<id>` target in `plastron/Makefile`.
`third-party.py` takes its name from the
flavor's `NAME`. A handheld that
needs closed files (the Brick's GPU and Wi-Fi) has them fetched by the
installer onto the player's card, never in the image or the release.

Checks: `make check-plastron-flavors`, `make check-release-devices`,
`make check-third-party-rows`.

## 11. The checks

Run the checks for what you changed (`make check-<name>`; each one's row is
in [docs/building.md](building.md)). For a new handheld:

| Check | What it holds |
|---|---|
| `check-devices` | the profile whole, its own answers, no interface smaller than the Pixel 2's nor larger than the R36S's, and no device by name in shared code |
| `check-devicegen` | `config/device/<id>.*` is what its `_build.c` says, and `config/handhelds` agrees with every other list |
| `check-platform-hooks` | the platform layer defines every required hook |
| `check-plastron-flavors` | the flavor files agree with the configs |
| `check-device-compile` | every device file compiles (Linux, CI's `devices` job) |
| `check-inmodel` | every key, stick, chord and tutorial lesson |
| `check-model`, `check-simhandhelds` | the drawing and the Simulator's copy |
| `check-hwdog-devices` | its image pets the chip's watchdog with `hwdog`, and the kernel and device tree have the watchdog on |
| `check-pklayer` | the overlay over a port on a display engine's own layer (the A133 handhelds) |
| `check-tour-shots`, `check-tour-chords` | the tutorial on it, its handheld inside its kept box (`--handheld-box tour`) |
| `check-shaderdemo` | the Shader list's pictures for its panel, and its payload carrying them |
| `check-controls`, `check-controls-shots`, `check-capture-glyphs` | Controls and Hotkeys in its glyphs, the Controls tab's handheld inside its kept box (`--handheld-box tab`) |
| `check-devtools` | every key in Buttons and Input's test, and its GPIO table (it fails on a handheld with none, a line twice, or a key line no button sends) |
| `check-devtools-shots` | every Developer Tools page drawn on it, light and dark, nothing cut |
| `check-i18n-shots`, `check-about-shots`, `check-confirm` | every string fits |
| `check-site-devices` | the site with its entry |
| `check-installer` | the installer |
| `check-installer-data` | the data both installers read is what `tools/installer-data.py` writes |
| `check-release-devices` | at its first release |
| `check-building-doc` | after adding a check |

A board may need its own check, as `check-smartpro-board` (the Smart Pro's
board is the Brick's but for its own lines) and `check-splash-r36s` (its
boot pictures are the Pixel 2's, turned) do: each is one file in
`mk/checks/`, with its row.

## Known gaps

What a porter still meets that is not made from the profile or the lists
yet. Each is said here so a port does not take it for a rule.

- **The drawing's body is code per shape.** `td_model.h`'s `td_art` and
  the art switch in `src/tourdevice.c` (`slab_draw`, `smartpro_draw`, the
  Pixel 2's) name each art. A handheld shaped like one of them takes that
  art with its own measures; a new shape adds an art there (step 5).
- **No lid.** A clamshell's lid has no profile field and no hook yet, so
  nothing in the launcher can ask whether it is closed. It needs a design
  decision first (what a closed lid does to a game, to sleep and to a
  download, DESIGN.md's sleep rules). Say so in the "New device" issue
  rather than reading the lid's switch in the platform file.
- **Some of plastron's packages still name a device:** `package/usbdrive`
  takes the Brick's facts with `-DUSBDRIVE_BRICK` (`devices-lint` counts
  those five conditions as known, so they only go down),
  `package/zyperos/zyperos.mk` installs the SSH tools on `pixel2` alone,
  and `plastron/Makefile` has a target a handheld. A new board reads what
  it needs from its own files; one of these that does not fit is moved
  into the board's files in the port, not given one more case.
- **No handheld drawn smaller than the Pixel 2.** Every size in DESIGN.md
  is in canvas units, so a unit's millimetres on the glass are how big text
  and keys are. `check-devices` fails a handheld whose lit width over its
  canvas's width is under the GKD Pixel 2's (48.8 mm over 1024 units): its
  interface would be smaller than on any handheld ZyperOS ships. That is a
  design decision to make first (a canvas of fewer units for it, or
  layouts of its own), in the "New device" issue, not a value to lower.
  The other way, nothing is drawn larger than on the R36S: a glass taller
  than its 52.5 mm gets a taller canvas by the rule itself
  (`src/canvasfit.h`), and `check-devices` fails a unit larger than its
  0.0684 mm up.
- **What stays by hand is facts, held per handheld.** Every check that
  poses each handheld takes its list from `config/handhelds`, the profiles
  or the builds (`tools/handhelds.py`, `src/device/handhelds.h`,
  `config/device/<id>.mk`, the flavor's kernel config through
  `tools/kernelcfg.sh`). What a check holds a handheld to, its own answers,
  is written by hand in a row keyed by its id (`devices-check.c`,
  `model-check.c`, `zyhome-check.c`, `tour-shot-check.py`,
  `gpu-upright-check.py`'s `PORTS` with its half in
  `diatom/test/upright_test.c`, `shotvideo-check.c`'s cases, the boot
  screen's rows in `bootslow-check.c` and `bootword-check.py`), and each of
  those checks fails a handheld that has the thing it holds and no row.
  Scenes a check sets on one handheld because the thing is there alone
  (the Link Cable page as the Pixel 2, the USB-C cable's joiner in desk
  mode; Left Stick as D-pad over your PICO-8 as the R36S) are scenes, not
  lists of handhelds.

## What makes a port mergeable

- **Root cause, not workarounds** (CONTRIBUTING.md). No delay against a
  race, no retry loop, no restart watch, no value lowered by guess.
- **Modular device code.** Its own files behind the shared hooks; no
  device name in a shared condition. `make check-devices` passes.
- **Every check that goes over the handhelds passes.** `make
  check-handhelds` runs each check that reads `config/handhelds` or goes
  over every handheld (each says `#@ handhelds` in its `mk/checks` file),
  for a new handheld and for a new row of one in a shared file (a device
  line in another handheld's board or init script, a carried handheld's
  line); then `make preflight` on main with the port merged, as for every
  pull request (docs/building.md).
- **Developer Tools knows it.** Its GPIO table in
  `src/device/<id>_gpio.h`, read from its device tree line by line, and its
  profile's `usb_5v`; `make check-devtools` fails on a handheld with no
  table, and `make check-devtools-shots` draws every page on it.
- **Evidence for every hardware fact.** A key code, a voltage, a panel, a
  clock or a GPIO says where it comes from: the stock firmware's device
  tree or scripts (with its version), upstream Linux, another firmware for
  it (ROCKNIX, Knulli, muOS, ArkOS) at a named commit, or a measurement on a
  unit. A fact not yet seen on a real unit is said to be untried.
- **No closed files beyond what the repository already accepts.** Closed
  firmware that a project redistributes under its own license (Rockchip's
  rkbin, linux-firmware) is listed in `plastron/THIRD-PARTY.md`. Closed
  libraries that ZyperOS may not pass on are never in the image or the
  release: the installer fetches them onto the player's card, as for the
  Brick. A port that needs a new one says so first. Its image lists it as
  the Brick's does (a package writes
  `/usr/share/zyperos/closed/<package>.list`), its installer row says
  `closed`, and its boot partition holds both slots and its closed files
  three times over (plastron's `board/zyperos/boot-room.py` checks it at
  every build).
- **Licenses.** Every source file has its SPDX line; code taken from another
  project keeps its license and its credit in `plastron/THIRD-PARTY.md` or
  `THIRD-PARTY-LICENSES.md`; art that is not ours never goes in.
- **A test card for testers,** and its results on the handheld's page.
- **The pull request's sections** (the template): Root cause ("Not a fix"
  for a new handheld), Why this is the proper fix (how the stock firmware
  and the other firmwares do it), Workaround?, What changes, Checked (the
  checks and the real unit), Not checked.

A port can come in parts, each a pull request that leaves every handheld
building: the board and a first test card, then the profile and the input,
then Diatom, then the drawing, and so on.
