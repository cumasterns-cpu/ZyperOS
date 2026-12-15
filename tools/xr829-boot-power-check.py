#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""make check-xr829-boot-power: the XR829 unpowered from power-on until its
drivers power it, as TrimUI's boot loader leaves it.

The XR829 is the Wi-Fi and Bluetooth chip of the TrimUI Brick, Brick Pro and
Smart Pro. TrimUI's boot loader sets its supply, the AXP2202's BLDO1, to
3.3 V and leaves it off: its sys_config has "bldo1_vol = 3300", and
Allwinner's U-Boot (axp_set_power_supply_output) switches off a rail whose
value is 10000 or less, where "1003300" would be on. Then the chip's drivers
are its one owner: sunxi-wlan and sunxi-bt each hold the chip's enable low
(WL_REG_ON on PL5, BT_RST_N on PL2) at their probe, and power BLDO1 only
when Wi-Fi or Bluetooth is turned on.

Our boot loader's LDO table (board/brick/u-boot/patches, patch 0004) was read
from a running TrimUI system with its Wi-Fi on, so it switched BLDO1 on at
every start, with both enables floating until the kernel's probes, and the
kernel's regulator cleanup switched it off again ("axp2202-bldo1: disabling"
in every Brick and Smart Pro kernel log). Patch 0013 leaves it off.

What this holds:

  1. Each board's device tree (brick, brickpro, smartpro) powers the chip
     from axp2202-bldo1 (the wlan node's wlan_power1, the bt node's
     bt_power1), the rail this check knows the switch of: bit 4 of the
     AXP2202's register 0x90 (the kernel's axp2101-regulator.c, AXP2202
     BLDO1: AXP2202_LDO_EN_CFG0, BIT(4)).
  2. The boot loader's patches, the Brick's then the Smart Pro's, in the
     order the build applies them (plastron/scripts/build-brick-bootloader.sh),
     leave one entry for 0x90 in the LDO table, with bit 4 clear, and BLDO1's
     voltage (0x97) at 0x1c, 3.3 V, TrimUI's 3300; and no other write to 0x90.
  3. The committed boot loaders (board/brick/bootloader for the Brick and
     Brick Pro, board/smartpro/bootloader) carry that table once, with that
     0x90 value: they are built with it.

Host Python, no device."""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
B = ROOT / 'plastron/buildroot/board'
TREES = ('brick/dts/sun50iw10p1-trimui-brick.dts', 'brick/dts/sun50iw10p1-trimui-brickpro.dts',
         'smartpro/dts/sun50iw10p1-trimui-smartpro.dts')
SERIES = (sorted((B / 'brick/u-boot/patches').glob('*.patch')) +
          sorted((B / 'smartpro/u-boot/patches').glob('*.patch')))
LOADERS = ('brick/bootloader/u-boot-sunxi-with-spl.bin', 'smartpro/bootloader/u-boot-sunxi-with-spl.bin')
RAIL = 'axp2202-bldo1'
ENABLE_REG, RAIL_BIT, RAIL_VREG = 0x90, 4, 0x97
VOLT_33 = 0x1c   # 0.5 V + 28 x 0.1 V
fails = 0


def ok(what):
    print(f'  ok   {what}')


def bad(what):
    global fails
    fails += 1
    print(f'  FAIL {what}')


# 1. The rail
for t in TREES:
    text = (B / t).read_text()
    wlan = re.findall(r'wlan_power1 = "([^"]+)";', text)
    bt = re.findall(r'bt_power1 = "([^"]+)";', text)
    if wlan == [RAIL] and bt == [RAIL]:
        ok(f'{t}: the XR829 on {RAIL} (wlan_power1, bt_power1)')
    elif not wlan and not bt and re.search(r'^/include/ "sun50iw10p1-trimui-brick\.dts"$', text, re.M):
        ok(f'{t}: the XR829 as the Brick\'s tree has it (it includes the Brick\'s)')
    else:
        bad(f'{t}: the XR829\'s supply is {wlan or "none"} / {bt or "none"}, not {RAIL}: '
            'this check knows the switch of BLDO1 alone')

# 2. The table, after every patch in order: an entry a "+" line adds, a "-"
# line takes away, as patch applies them
ENTRY = re.compile(r'\{ (0x[0-9a-f]{2}), (0x[0-9a-f]{2}) \}')
table = {}
other = []
for p in SERIES:
    for line in p.read_text(errors='replace').splitlines():
        if not line or line.startswith(('+++', '---')) or line[0] not in '+-':
            continue
        entries = ENTRY.findall(line)
        for reg, val in entries:
            reg, val = int(reg, 16), int(val, 16)
            if line[0] == '+':
                table.setdefault(reg, []).append(val)
            else:
                if val in table.get(reg, []):
                    table[reg].remove(val)
        if line[0] == '+' and not entries and re.search(r'pmic_bus_(write|setbits|clrbits)\(0x90\b', line):
            other.append(f'{p.name}: {line[1:].strip()}')
if other:
    bad('another write to 0x90 in the boot loader\'s patches: ' + '; '.join(other))
en = table.get(ENABLE_REG, [])
vb = table.get(RAIL_VREG, [])
if len(en) != 1 or len(vb) != 1:
    bad(f'the LDO table has {len(en)} entries for 0x90 and {len(vb)} for 0x97, not one each')
    sys.exit(1)
en, vb = en[0], vb[0]
if en & (1 << RAIL_BIT):
    bad(f'the boot loader switches BLDO1 on (0x90 = {en:#04x}, bit {RAIL_BIT} set): the XR829 has power '
        'before its drivers hold its enables low; TrimUI\'s leaves it off (bldo1_vol = 3300)')
else:
    ok(f'the boot loader leaves BLDO1 off (0x90 = {en:#04x}, bit {RAIL_BIT} clear), as TrimUI\'s')
if vb == VOLT_33:
    ok('BLDO1 set to 3.3 V (0x97 = 0x1c), TrimUI\'s 3300')
else:
    bad(f'BLDO1 set to 0x97 = {vb:#04x}, not 0x1c (3.3 V, TrimUI\'s 3300)')

# 3. The committed boot loaders, built with that table: the voltages 0x93 to
# 0x9f in the table's order, then 0x90 and 0x91
volts = [0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f]
if all(len(table.get(r, [])) == 1 for r in volts + [0x91]):
    run = bytes(b for r in volts for b in (r, table[r][0]))
    for f in LOADERS:
        data = (B / f).read_bytes()
        at = [m.start() for m in re.finditer(re.escape(run), data)]
        if len(at) != 1:
            bad(f'{f}: the LDO table found {len(at)} times, not once')
            continue
        tail = data[at[0] + len(run):at[0] + len(run) + 4]
        want = bytes((ENABLE_REG, en, 0x91, table[0x91][0]))
        if tail == want:
            ok(f'{f}: built with the table (0x90 = {en:#04x})')
        else:
            bad(f'{f}: its table ends {tail.hex(" ")}, not {want.hex(" ")}: '
                'make -C plastron brick-bootloader smartpro-bootloader')
else:
    bad('the LDO table does not have one entry for each of 0x91 and 0x93 to 0x9f')

print(f'xr829-boot-power: {"FAILED, " + str(fails) if fails else "all passed"}')
sys.exit(1 if fails else 0)
