# The TrimUI Smart Pro

The Smart Pro (TG5040) runs the Brick's system with a few lines of its own
(`plastron/buildroot/board/smartpro`, checked by `make check-smartpro-board`).
Most of this page is about the one part where the two differ most: the boot
loader's setup of the memory, LPDDR4 at 792 MHz on the Allwinner A133P.

## In releases

From 1.1.1 the Smart Pro is in `config/devices`: `tools/release.sh` builds,
signs and checks its image and System Update's packs, ZyperOS Installer
offers it from the start, and the release candidates carry it from rc.10.
Its oldest system for a System Update is `res/update/min-system-smartpro`.

## What the Smart Pro has

Each line is a feature on the Smart Pro as 1.1.1 has it; the work that adds
more updates this list.

- Wi-Fi of its own, its own hotspot for File Transfer, and Bluetooth
  headphones for game sound.
- Its 1280x720 panel, mounted turned, filled in 16:9; both sticks reach games,
  and **Sticks** calibrates them (below).
  The kernel turns each page of fb0 onto the panel with the G2D, which probes
  before the display driver (`linux/patches/0005-The-G2D-probes-before-the-display-driver.patch`
  and the `g2d@06480000` node); without it the kernel hangs at fb_init.
  Each pan turns the page it goes to
  (`linux/patches/0008-The-G2D-turns-the-page-the-pan-goes-to.patch`); before,
  the G2D turned the page of the pan before, and the panel showed each frame
  one present late (`make check-g2d-pan`).
- Both halves' pads on uart3 and uart4 (the nodes and their serial3 and
  serial4 aliases), which sppad reads as one gamepad.
- The GPU systems (Dreamcast, NAOMI, Atomiswave, Nintendo 64, PSP, Saturn),
  the old-screen shaders, Screen Colors and Night Mode, as on the Brick.
- The Brick's closed files (graphics and Wi-Fi), from ZyperOS Installer.
- Each unit's memory timing found on its first start and kept on its card
  (below).
- PortMaster's ports, OpenBOR and your PICO-8 with its Shader and Border, with
  the ports' part of the Brick's system (`zyperos/ports.config`) and
  portkeys, zyhome and the ports' files in its payload; PortMaster gets
  1280x720, 16:9 and two sticks (`sd/smartpro/portmaster.txt`). No port
  needs turning: the kernel turns fb0, so `HAS_PORT_TURN` stays 0.
- The in-game menu over a port and over your PICO-8 (MENU), and Home on
  MENU+START held.
- PortMaster for use without Wi-Fi, from ZyperOS Installer.
- Left Stick as D-pad (MENU > System, under Hotkeys, On): the left stick moves
  the d-pad in games of systems with no stick, and in your PICO-8 (its
  mapping line names sppad's ABS_X and ABS_Y as `leftx:a0,lefty:a1`).
- Its switch on the bottom edge, PH19 (GPIO 243) as the Brick's side switch:
  TrimUI's start script exports it as its "DIP Switch PH19" and its own
  system runs a job the player picks at each flip. MENU > System > FN Switch
  gives it one (Mute, Fast Forward, Night Mode, Lights Off, Wi-Fi Off or
  Nothing), Nothing as it ships, as ZyperOS read nothing there before.
- Rumble (PH3, GPIO 227, the Brick's motor path), the side lights and L2+R2's
  battery level on its 23 LEDs (`board/smartpro/rootfs-overlay/etc/default/gauge`:
  LED 0, the bottom centre light, then both stick rings in three runs; LED 0
  is active low, each channel lit 255 less than its number, which its device
  tree's `led_active_low` tells the kernel), and the low-battery cutoff at
  3400 mV.
- NES Player 2 and the Link Cable over Wi-Fi. No Link Cable over a cable:
  the Brick's kernel has the USB host, but its AXP2202's Type-C logic is off
  (`pmu_usb_typec_used` 0 in TrimUI's tree), so usbrole never makes its port
  a host.
- The charging screen when a charger goes in while it is off
  (`CONFIG_TRIMUI_CHARGER_STARTS` in its U-Boot).
- A computer sees "TrimUI Smart Pro" on the USB cable, and Developer Mode
  reads `.userdata/smartpro/developer`.
- The release checks its image has dropbear and dropbearkey (`IMAGE_NEEDS`
  in `smartpro.flavor`), which USB File Transfer and Developer Mode run.
- Not yet seen on a unit: which way the FN switch is on (taken as the
  Brick's: the way that reads 1), where each group of LEDs starts in the stick rings
  and which way it runs (one line in the gauge file), its own hotspot for
  File Transfer and Player 2 (AP mode), the Charge Limit and the charging
  screen.

## The sticks

No driver reads the Smart Pro's controls: `tools/sppad.c` does, started by
the system before ZyperOS, and every program reads the gamepad it makes
(`-1800..1800` each way, as the R36S's driver reports). A stick's centre is
the mean of 8 readings at rest: a spread over 200 raw, TrimUI's own line
for a stick moved (MainUI's calibration, firmware 1.1.1), starts the count
again, so a stick held as the handheld starts is no centre until it is let
go. Its log (`/tmp/sppad.log`, in the logs a tester sends) says each
centre and how far its readings spread, the proof of that line on each
unit.

How far a stick goes each way is the calibration's, where one is kept
(**Sticks**, DESIGN.md 11.74): the launcher gives sppad a gain for each
direction at each start on sppad's socket (`/run/sppad/sppad.sock`, root's
alone: its folder 0700, the socket 0600, any other user's peer closed; the
commands in `tools/sppad.h`), so a push to 98% of the way measured is the
end. With
none kept, each direction learns its reach as it goes, as before: a third of
the centre's value until the stick goes further. TrimUI's own calibration
(`/mnt/UDISK/joypad.config` on the eMMC) is not read: ZyperOS never touches
the eMMC.

## The DX delays

Each byte lane of the memory bus has two delays in the DRAM PHY: TPR11 (the
write side, mainline's `DX_BIT_DELAY1`) and TPR12 (the read side,
`DX_BIT_DELAY0`), one 6-bit value per lane. The right values differ from unit
to unit: they depend on the board's traces and on the chips. TrimUI's boot0
does not trust fixed ones: it scans them once per unit and keeps the result.
In its v1.1.1 firmware (`boot0_sdcard.fex`, libdram V0.696, `init_DRAM()` at
0x26078; `u-boot.fex` at 0x4a000000):

- The scan (its log line: `after escan,dram_tpr11 = %x,dram_tpr12 = %x`) runs
  only while `dram_tpr13` bit 11 is set (the test at 0x260d0), and clears the
  bit when it passes (0x25882-0x25892).
- Its U-Boot copies the 32 `dram_para` words of that start into the boot0
  header on the eMMC and writes it with a new eGON checksum
  (`sunxi_sprite_download_boot0()` at 0x4a0625fc, the copy at
  0x4a062646-0x4a06264c); `dram_tpr1` bit 31 marks the copy done
  (0x4a0026aa).
- Later starts set the saved values up and run a short test (0x26168): 16 KiB
  at the start and at the middle of the memory. When it fails, one more setup
  and test (0x26184-0x261a2), then boot0 gives up and the boot ROM waits for
  USB (FEL, 0x27134). It never scans again.

The header on the card image has `dram_tpr13` 0x81d20 (bit 11 set); a running
Smart Pro has 0x7521, the same after the scan and the size detection (bits 0,
13 and 14 set, 11 and 19 cleared).

Mainline U-Boot's A133 driver only writes the values it is given. Until 0002,
our SPL wrote the values boot0 left on one running unit (`0x211b151e`,
`0x14141312`, PR #498). That unit boots; another unit's window can sit a few
steps away, and there the same values are on the edge.

## What SPL does now

`board/smartpro/u-boot/patches/0002-a133-dram-dx-scan.patch`
(`DRAM_SUNXI_A133_DX_SCAN`, the Smart Pro's defconfig only):

1. It finds the ranks and the bus width as before, with the configured values.
2. It sweeps TPR12 from 0 to 63 in all four lanes at once, TPR11 held. Each
   step is the driver's own full setup (`mctl_core_init()`, the sequence size
   detection already runs several times) and a 2 KiB test through the CPU:
   every DQ toggling, neighbours opposite, a walking one and a walking zero in
   each lane, each word's address, and a pseudo-random run. SPL runs with the
   data cache off, so every access reaches the memory. A wrong byte marks its
   lane as failed at that step.
3. Each lane gets the middle of its longest run of passing steps. A lane with
   fewer than 4 passing steps keeps its configured value.
4. The same for TPR11 with the TPR12 just found, then TPR12 again with the new
   TPR11.
5. Size detection and the full setup with those values, then a 64 KiB test at
   each end of the memory. If it fails, the same with the configured values.
   If those fail too, SPL sets up the configured values as before the scan
   and says so on the serial log. The clock always stays 792 MHz: boot0
   lowers its clock when its test fails, but which clock it takes is not
   known, and a clock lowered by guess is a workaround. A stock boot0 serial
   log with its `[AUTO DEBUG]` lines can show it later.

The PHY's own read and write training (TPR10 bits 22 and 23 in the H616
driver) is not used: no open source shows its registers on the A133, and no
Allwinner LPDDR4 parameter set in mainline (H616, A133, A523) turns it on.

## The scan, once per unit

`board/smartpro/u-boot/patches/0003-a133-dram-dx-record.patch`
(`DRAM_SUNXI_A133_DX_RECORD`, the Smart Pro's defconfig only) keeps the scan's
result as boot0 does, in a place of its own: SPL never writes over its own
image on the card, as a cut-short write there would stop the card from
starting. One sector of the card's gap between the boot loader and the boot
partition holds it: sector 8191, the last 512 bytes before 4 MiB. Nothing else
writes there; ZyperOS Installer's Update and a fresh install write it with the
image's zeros.

The record: `ZYDX`, version 1, the SoC's chip ID (the SID), the eGON checksum
of the SPL that wrote it, a CRC-32 of the configured DRAM values and the
clock, the two values found, the size the check found, and a CRC-32 of all of
it (`arch/arm/mach-sunxi/dram_sun50i_a133_dxrec.h` in the patch, which
`make check-smartpro-dxrec` runs on the host with a made-up unit and card).

1. SPL finds the ranks as before. When the boot ROM took it from the card's
   128 KiB (not FEL, not the eMMC), it sets the memory up with the configured
   values, as before patch 0002, tests the memory its BSS takes (the card
   driver keeps its state there), and reads the sector.
2. A record of this unit (the chip ID) from this SPL and these DRAM values:
   SPL sets the saved values up and runs the scan's own check (step 5 above).
   No scan, no write. When they fail the check, see below.
3. Anything else (an empty sector, another unit's record, another SPL's, a
   damaged one): the scan, as above. When every lane found its window and the
   check passed, SPL reads the sector again and writes the record, then reads
   it back. A sector that is neither empty nor a record is never written. A
   partial scan is never saved, so the next start scans again.

So a new card, a card written again, a new boot loader, or a card moved to
another Smart Pro scans once, on its first start.

## When the saved values fail

If the saved values fail the check (the unit changed, or the memory is warmer
or colder than at the scan), or the check finds another size than the record
says, SPL scans at once, as a first start does: from the configured values,
with the ranks it found, and saves the new result over the record when every
lane found its window and the check passed. About 1.4 s more on that start
only. A partial scan is used but not saved, so the next start tries the saved
values again; scanned values that fail the check too fall back to the
configured values. One scan a start, never more.

I chose this of three ways: the other two were the
configured values now with the sector cleared, so the next start scans; or,
as boot0, one more setup with the saved values and then the configured ones.
A scan is the only one of them that learns the unit's new window on that
start, and it is the path every first start already takes.

## Where the values show

The serial log (the UART pads, 1500000 baud):

```
DRAM:
DRAM: no saved DX delays, none on the card
DX scan read (dram_tpr12): lane0 0b-1f lane1 ...
DX scan write (dram_tpr11): lane0 ...
DX scan read (dram_tpr12): lane0 ...
DRAM: 792 MHz, dram_tpr11 = 0x........, dram_tpr12 = 0x........, scanned (... ms)
DRAM: saved to sector 8191
DRAM: 1024 MiB
```

That is a first start. The starts after it:

```
DRAM:
DRAM: 792 MHz, dram_tpr11 = 0x........, dram_tpr12 = 0x........, saved (... ms)
DRAM: 1024 MiB
```

A start whose saved values failed the check:

```
DRAM:
DRAM: 792 MHz, dram_tpr11 = 0x........, dram_tpr12 = 0x........, saved, failed the check (... ms)
DX scan read (dram_tpr12): lane0 ...
...
DRAM: 792 MHz, dram_tpr11 = 0x........, dram_tpr12 = 0x........, scanned (... ms)
DRAM: saved to sector 8191
DRAM: 1024 MiB
```

The `xx-yy` pairs are each lane's passing window. `partly scanned` means a lane
kept its configured value (not saved); `configured` means the scanned values
failed the check and the configured ones passed; `no values passed the
check` means neither did and the configured values are used anyway. Why a
start scans: `none on the card`, `damaged`, `an older format`, `another
unit's`, `another boot loader's`, `the sector is not ours` (never written),
`no memory for the card driver` or `the card did not read` (the configured
values or the card failed before the scan), `no chip ID`, `not started from
the card` (FEL). Why nothing was saved: `not saved, ...`, or `sector 8191 has
these values already`.

U-Boot proper reads the values back from the PHY and puts them in the kernel's
device tree, `/dram`, with boot0's names: `dram_clk`, `dram_tpr11`,
`dram_tpr12`. It reads all nine registers of each lane in both ranks; if they
do not agree, it sets nothing and says so on the serial log. The start script
(`/etc/init.d/brick`) writes them to `/tmp/boot-times`, which the log pack
carries:

```
dram: 792 MHz, dram_tpr11 0x211b151e, dram_tpr12 0x14141312
```

## What two units showed

The dram.1 and dram.2 test cards (2026-11-30 to 2026-12-01), each start from
fully off, with a memory test after it (memtester, 7 to 8 passes of 128 MiB):

| Unit | Starts | `dram_tpr11` | `dram_tpr12` | Memory test |
|---|---|---|---|---|
| Ben-Igel's | 4 | `0x1b141117`, then `0x1b141118` three times | `0x13141313` | all passed |
| moroboshi69's | 4 | `0x1a141118` | `0x15141312` | all passed |

So the delays read back in U-Boot, the clock stays 792 MHz, and each unit's
values stay within a step from start to start. The two units differ from each
other, and both are several steps from the fixed values one unit's boot0 left
(`0x211b151e`, `0x14141312`, lane 0 in the lowest byte): lane 0's write delay
`0x17` or `0x18` against `0x1e`, lane 3's `0x1a` or `0x1b` against `0x21`.

The scan took longer than its estimate (0.5 to 1 s from the code): 1.3 to
1.5 s more before the kernel on moroboshi69's unit, about 6 to 7 ms a step for
192 steps, then the check. The start.3 card's `about.txt` said 2.368 s before
the kernel; a Brick, with no scan, takes 1.03 to 1.11 s. That is why patch
0003 runs it once per unit. How wide each window is shows on the serial log
only (the `DX scan` lines), and no tester had a serial cable.

## Testing a build

On each unit, from a cold start (battery out or fully off, not a restart), on
a card just written:

1. The serial log, if you can: the first start has the `DX scan` lines,
   `scanned (... ms)` and `saved to sector 8191`; every start after it
   `saved (... ms)` and no `DX scan` line.
2. The log pack: the `dram:` line, the same on every start after the first;
   `about.txt`'s time before the kernel, about 1.2 s shorter from the second
   start on than on the first.
3. Five cold starts. The values should not change after the first. A start
   with `saved, failed the check` on the serial log scanned again: say so,
   with the values before and after.
4. A memory test at the end (the memtest card), long enough to warm the unit.

Several units, not one: the point of the scan is that units differ.
