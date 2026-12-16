#!/usr/bin/env python3
"""The R36S clone boards' device trees (make check-r36s-clones).

ZyperOS's clone tree (board/r36s/dts/rk3326-gameconsole-r36s-clone-zyperos.dts,
on ROCKNIX's EE clone) holds what the R36S-V12 clones share, and one overlay
per board (board/r36s/overlays/clone-*.dtbo, made from each board's stock
tree by scripts/r36s-panel.py --clone) holds what differs. r36s-boot.txt's
zy_clone= picks one, and U-Boot lays it on the clone tree with "fdt apply".

Each board's lines are below as its stock tree has them (dArkOSen-R36S,
djparentx/dArkOSen-R36S at 28f5427f7ae953ee6e813618705baf569fef0f27, MIT,
boot/dtb/clone/*/rk3326-r36s-linux.dtb; the K36's and the R36 Ultra's own,
rk3326-evb-lp3-v12-linux.dtb, and the R36S-V12 EE clone's, rf3536k3ka.dtb,
with their sticks' channels and orientation from lcdyk0517/arkos4clone at
de38c910be11d9de9e287db0e80eecab5523ca24, MIT, boot/dArkOS/consoles/k36/,
r36ultra/ and "clone type1 panel1"/), written out here by hand, apart
from the script that makes the overlays, so a change to either shows.

  r36s-clone-check.py
      Every overlay: its .dtbo is dtc's build of its .dts; its lines are the
      board's below; the card, the boot script and the installer know every
      board, and only those; and each board's sound, from the files: the
      speaker with nothing in the jack, the headphones with a plug.
  r36s-clone-check.py --base CLONE.dtb [--fdtoverlay PATH] [--dtc PATH]
      And each overlay laid on the built clone tree with fdtoverlay (libfdt's
      fdt_overlay_apply, as U-Boot's fdt apply): the tree that comes out
      drives the board's lines, has the parts every clone shares, and no pin
      is held by two parts. post-image.sh runs this on the card's own files,
      with the kernel's own fdtoverlay and dtc.
  r36s-clone-check.py --stock DIR
      And each overlay made again from DIR's stock trees (their file names as
      dArkOSen-R36S's folders, below), the same bytes as the one here.
  r36s-clone-check.py --vendor DIR --sticks DIR
      The same for the boards whose stock trees are their vendors' own (the
      K36's, the R36 Ultra's and the R36S-V12 EE clone's, in DIR as their
      folders below), with
      arkos4clone's boot/dArkOS/consoles/ for their sticks.
"""
import argparse
import os
import re
import struct
import subprocess
import sys
import tempfile

PLASTRON = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
REPO = os.path.join(PLASTRON, '..')
BOARD = os.path.join(PLASTRON, 'buildroot', 'board', 'r36s')
OVERLAYS = os.path.join(BOARD, 'overlays')
DTC = 'dtc'
BASE_DTS = os.path.join(BOARD, 'dts', 'rk3326-gameconsole-r36s-clone-zyperos.dts')
BASE_DTB = 'rk3326-gameconsole-r36s-clone-zyperos.dtb'
PANEL_PY = os.path.join(PLASTRON, 'scripts', 'r36s-panel.py')

# (bank, pin) from a pin's name, gpio3 PD3 = (3, 27)
def P(name):
    m = re.fullmatch(r'gpio(\d) P([ABCD])(\d)', name)
    return int(m.group(1)), 'ABCD'.index(m.group(2)) * 8 + int(m.group(3))

# The panels' modes: clock (kHz), horizontal and vertical (active, front
# porch, sync, back porch), the one nearest 60 Hz in each stock tree
MODE_A = '30000 640,168,8,161 480,16,2,14'
MODE_B = '30000 640,150,40,135 480,20,6,12'

# The sound cards an overlay turns on, by where the board's stock kernel
# plays its speaker (the clone tree's dts says why): an amplifier fed from
# the headphone output (its codec names use-ext-amplifier), the class D
# behind an amplifier line (a line, no use-ext-amplifier), the class D alone
# (no line)
AMPLIFIED, CLASSD_AMP, SIMPLE = 'rk817-sound-amplified', 'rk817-sound-classd-amp', 'rk817-sound-simple'
CARDS = (AMPLIFIED, CLASSD_AMP, SIMPLE)
LEFT = ['invert-absx', 'invert-absy']
BOTH = LEFT + ['invert-absrx', 'invert-absry']

# Each board, as its stock tree has it: the stock folder's name; the panel's
# reset; its power (a switch on a GPIO, or the RK817 rail it is on); the
# sticks' enable line and which axes the tree turns round; the speaker
# amplifier's line, or None, and its sound card; the battery's capacity
# (mAh); the panel's init commands and mode. An overlay that serves several
# boards has a name of its own, and the other boards' folders, whose trees
# give the same overlay but for the lines that name the trees (also). A
# board on its vendor's stock tree (vendor) has it under that folder (as
# VENDOR_FILE, or its own file name), and its sticks' tree (sticks) in
# arkos4clone's consoles; one with no second
# card slot (slot False) has its sdio turned off, or set up for the Wi-Fi
# chip soldered there: an RK915 (wifi, its host-wake line), as
# board/r36s/dts/rk3326-rk915.dtsi sets the slot up.
BOARDS = {
    'v1p3a': dict(stock='R36S-V12 2023-08-18 Variant 1 Panel 3 A', reset=P('gpio3 PD3'),
                  switch=P('gpio3 PA3'), rail=None, sticks=P('gpio2 PB3'), amp=P('gpio3 PA7'),
                  card=AMPLIFIED, mah=3124, init=151, mode=MODE_A),
    'v1p8a': dict(stock='R36S-V12 2023-08-18 Variant 1 Panel 8 A', reset=P('gpio3 PD3'),
                  switch=P('gpio3 PA3'), rail=None, sticks=P('gpio2 PB3'), amp=P('gpio3 PA7'),
                  card=AMPLIFIED, mah=3124, init=24, mode=MODE_B),
    'v2p1': dict(stock='R36S-V12 2023-08-18 Variant 2 Panel 1', reset=P('gpio3 PD3'),
                 switch=None, rail='vcc3v0_dvp', sticks=P('gpio2 PB4'), amp=None,
                 card=SIMPLE, mah=2808, init=24, mode=MODE_B),
    'v2p1a': dict(stock='R36S-V12 2023-08-18 Variant 2 Panel 1 A', reset=P('gpio3 PD3'),
                  switch=None, rail='vcc3v0_dvp', sticks=P('gpio2 PB4'), amp=P('gpio3 PA7'),
                  card=AMPLIFIED, mah=2808, init=24, mode=MODE_B),
    'v3p3': dict(stock='R36S-V12 2023-08-18 Variant 3 Panel 3', reset=P('gpio3 PB7'),
                 switch=P('gpio0 PB5'), rail=None, sticks=P('gpio2 PB3'), amp=P('gpio3 PA7'),
                 card=CLASSD_AMP, mah=3124, init=151, mode='26400 640,119,2,119 480,13,2,5'),
    'v3pa': dict(stock='R36S-V12 2023-08-18 Variant 3 Panel A', reset=P('gpio3 PB7'),
                 switch=P('gpio0 PB5'), rail=None, sticks=P('gpio2 PB3'), amp=P('gpio3 PA7'),
                 card=CLASSD_AMP, mah=3124, init=23, mode='30000 640,120,10,120 480,65,4,13'),
    'g80p8': dict(stock='G80CA-MB V1.2-20250422 Panel 8', name='G80C-MB and G80CA-MB Panel 8',
                  also=['G80C-MB V1.1-20250319 Panel 8', 'G80CA-MB V1.2-20250423 Panel 8',
                        'G80CA-MB V1.3-20251212 Panel 8'],
                  reset=P('gpio3 PD3'), switch=P('gpio3 PA3'), rail=None, sticks=P('gpio2 PB3'),
                  amp=None, card=SIMPLE, mah=3124, init=24, mode=MODE_B),
    'g80p9': dict(stock='G80CA-MB V1.2-20250422 Panel 9', name='G80C-MB and G80CA-MB Panel 9',
                  also=['G80C-MB V1.1-20250319 Panel 9', 'G80CA-MB V1.2-20250423 Panel 9'],
                  reset=P('gpio3 PD3'), switch=P('gpio3 PA3'), rail=None, sticks=P('gpio2 PB3'),
                  amp=None, card=SIMPLE, mah=3124, init=151, mode=MODE_A),
    # The K36: its stock trees' Panel 1 (and the same with "V2" and "2TF")
    # and Panel 4; its right stick turned round as well as its left
    # (arkos4clone's k36 tree, and a K36 on 1.1.2-rc.1, whose right stick
    # ran the wrong way with the left alone turned)
    'k36p1': dict(stock='K36/Stock (Panel1)', name='K36 Panel 1',
                  also=['K36/Stock (Panel1 V2)', 'K36/Stock (Panel1 2TF)'], vendor=True,
                  sticks_tree='k36/rk3326-k36-linux.dtb', inverts=BOTH,
                  reset=P('gpio3 PB7'), switch=P('gpio0 PB5'), rail=None, sticks=P('gpio2 PB4'),
                  amp=P('gpio3 PA7'), card=CLASSD_AMP, mah=2353, init=24,
                  mode='30000 640,150,50,150 480,20,6,12'),
    # The R36S-V12 EE clone (an R36S clone on the K36's board, printed
    # R36S-V12 2023-08-18 too), Panel 1: the K36 Panel 1's lines and panel,
    # its own battery, and its right stick NOT turned round. The board comes
    # both ways: arkos4clone has a tree for each ("clone type1 panel1", the
    # left stick turned alone, and "clone type1 panel1 invert", all four, as
    # its K36 tree), and nothing on the board tells them apart. A unit that
    # ran k36p1 on 1.1.2-rc.2 ran its right stick the wrong way on both axes
    # (the same unit, with the left turned alone, on 1.1.2-rc.1: right).
    # Its stock tree's file is rf3536k3ka.dtb. The third EE clone Panel 1
    # tree, Stock (P1) (from handhelds.wiki), names another battery (1848
    # mAh)
    'eep1': dict(stock='R36S EE-Clone/Stock (P1) [E93995] (2025)', name='R36S-V12 EE clone Panel 1',
                 also=['R36S EE-Clone/Stock (P1) [Indian] (shared by Nico Angelis)'], vendor=True,
                 file='rf3536k3ka.dtb', sticks_tree='clone type1 panel1/rk3326-r36s-type1-panel1-linux.dtb',
                 inverts=LEFT, reset=P('gpio3 PB7'), switch=P('gpio0 PB5'), rail=None, sticks=P('gpio2 PB4'),
                 amp=P('gpio3 PA7'), card=CLASSD_AMP, mah=2808, init=24,
                 mode='30000 640,150,50,150 480,20,6,12'),
    'k36p4': dict(stock='K36/Stock (Panel4)', name='K36 Panel 4', vendor=True,
                  sticks_tree='k36/rk3326-k36-linux.dtb', inverts=BOTH,
                  reset=P('gpio3 PB7'), switch=P('gpio0 PB5'), rail=None, sticks=P('gpio2 PB4'),
                  amp=P('gpio3 PA7'), card=CLASSD_AMP, mah=2353, init=151,
                  mode='30000 640,46,2,44 480,16,2,14'),
    # The R36 Ultra: its two stock trees, the same 720x720 panel at 50 and
    # 45 MHz; its sdio is its RK915 Wi-Fi's, no second slot: both trees'
    # wireless-wlan, wifi_chip_type "rk915", its enable on gpio0 PA2
    # (WIFI,poweren_gpio) and its host-wake on gpio0 PA1 (WIFI,host_wake_irq)
    'ultrav1': dict(stock='R36 Ultra (emmc)/Stock', name='R36 Ultra V1', vendor=True,
                    sticks_tree='r36ultra/rk3326-r36ultra-linux.dtb', slot=False, wifi=P('gpio0 PA1'),
                    reset=P('gpio3 PD3'), switch=P('gpio3 PA3'), rail=None, sticks=P('gpio2 PB3'),
                    amp=P('gpio3 PA7'), card=CLASSD_AMP, mah=2832, init=24,
                    mode='50000 720,140,80,140 720,20,4,20'),
    'ultrav2': dict(stock='R36 Ultra (emmc)/Stock V2', name='R36 Ultra V2', vendor=True,
                    sticks_tree='r36ultra/rk3326-r36ultra-linux.dtb', slot=False, wifi=P('gpio0 PA1'),
                    reset=P('gpio3 PD3'), switch=P('gpio3 PA3'), rail=None, sticks=P('gpio2 PB3'),
                    amp=P('gpio3 PA7'), card=CLASSD_AMP, mah=2832, init=24,
                    mode='45000 720,140,80,140 720,20,4,20'),
}
VENDOR_FILE = 'rk3326-evb-lp3-v12-linux.dtb'

# An RK915's slot, as board/r36s/dts/rk3326-rk915.dtsi sets it up: its enable
# line, GPIO0_A2, the slot's power sequence; the slot's switches
RK915_ENABLE = P('gpio0 PA2')
RK915_SLOT = ('non-removable', 'no-sd', 'no-mmc', 'supports-rk915', 'keep-power-in-suspend', 'mmc-pwrseq')

# What the clone tree holds for every board (rk3326-gameconsole-r36s-clone-zyperos.dts)
SHARED = dict(dc=P('gpio3 PA5'), host=P('gpio3 PA4'), led=P('gpio0 PC1'), jack=P('gpio2 PC6'))

# The headphone jack's line, gpio2 PC6 with its pull-up, as a clone reads it:
# low with nothing in the jack, high with a plug. A G80CA-MB Panel 8 read it
# low at two starts that played nothing at all ("gpio-22 ... in lo", the
# pin's pull up), held at HP, where its headphones play, so none were in; in
# a later test the line moved with each plug, and its speaker stayed silent
# with headphones in or out (a tester's logs, 2026-12-11)
JACK_LINE = dict(empty=0, plug=1)

failed = []


def check(ok, what):
    print(('  ok   ' if ok else '  FAIL ') + what)
    if not ok:
        failed.append(what)
    return ok


def name(line):
    return 'gpio%d P%s%d' % (line[0], 'ABCD'[line[1] // 8], line[1] % 8)


# ---- a flattened device tree ------------------------------------------------

class Node:
    def __init__(self, nm, parent):
        self.name, self.parent, self.props, self.kids = nm, parent, {}, []

    @property
    def path(self):
        if self.parent is None:
            return '/'
        up = self.parent.path
        return (up if up != '/' else '') + '/' + self.name

    def u32s(self, k):
        v = self.props.get(k)
        return None if v is None else list(struct.unpack('>%dI' % (len(v) // 4), v))

    def text(self, k):
        v = self.props.get(k)
        return None if v is None else v.rstrip(b'\0').decode(errors='replace')

    def texts(self, k):
        v = self.props.get(k)
        return [] if v is None else [x.decode() for x in v.rstrip(b'\0').split(b'\0')]

    def walk(self):
        yield self
        for k in self.kids:
            yield from k.walk()

    def at(self, path):
        n = self
        for part in [p for p in path.split('/') if p]:
            n = next((k for k in n.kids if k.name == part), None)
            if n is None:
                return None
        return n

    def on(self):
        n = self
        while n is not None:
            if n.text('status') not in (None, 'okay', 'ok'):
                return False
            n = n.parent
        return True


def fdt(data):
    _, _, off_struct, off_strings = struct.unpack('>IIII', data[:16])
    i, root, cur = off_struct, None, None
    while True:
        tok, = struct.unpack('>I', data[i:i + 4])
        i += 4
        if tok == 1:
            end = data.index(b'\0', i)
            node = Node(data[i:end].decode(), cur)
            i = (end + 4) & ~3
            if cur:
                cur.kids.append(node)
            else:
                root = node
            cur = node
        elif tok == 2:
            cur = cur.parent
        elif tok == 3:
            size, at = struct.unpack('>II', data[i:i + 8])
            i += 8
            end = data.index(b'\0', off_strings + at)
            cur.props[data[off_strings + at:end].decode()] = data[i:i + size]
            i = (i + size + 3) & ~3
        elif tok == 9:
            return root


def load(path):
    with open(path, 'rb') as f:
        return fdt(f.read())


def nodes(root):
    """A tree as its nodes and their properties, in order: two dtc versions
    can lay the same tree out in other bytes (the strings block)"""
    return [(n.path, sorted(n.props.items())) for n in root.walk()]


# ---- an overlay, read alone --------------------------------------------------

class Overlay:
    """An overlay's fragments by what they name: a label (&label) or a path
    (&{/path}), and the labels its cells name (its __fixups__)"""
    def __init__(self, path):
        self.root = load(path)
        self.by = {}
        self.refs = {}     # (fragment path, property) -> {offset: label}
        fix = self.root.at('/__fixups__')
        targets = {}
        for label, v in (fix.props.items() if fix else []):
            for ref in v.rstrip(b'\0').decode().split('\0'):
                where, prop, off = ref.rsplit(':', 2)
                if prop == 'target':
                    targets[where] = label
                else:
                    self.refs.setdefault((where, prop), {})[int(off)] = label
        for frag in self.root.kids:
            if not frag.name.startswith('fragment@'):
                continue
            key = targets.get(frag.path) or frag.text('target-path')
            self.by[key] = frag.at('__overlay__')

    def gpio(self, key, prop):
        """A GPIO property of the fragment for key, as (bank, pin, flags)"""
        node = self.by.get(key)
        v = node.u32s(prop) if node else None
        refs = self.refs.get((node.path, prop), {}) if node else {}
        if not v or len(v) != 3 or not refs.get(0, '').startswith('gpio'):
            return None
        return int(refs[0][4:]), v[1], v[2]

    def gpio_at(self, node, prop):
        """A GPIO property of any node of the overlay, as (bank, pin, flags)"""
        v = node.u32s(prop)
        refs = self.refs.get((node.path, prop), {})
        if not v or len(v) != 3 or not refs.get(0, '').startswith('gpio'):
            return None
        return int(refs[0][4:]), v[1], v[2]

    def pins(self, key):
        node = self.by.get(key)
        v = node.u32s('rockchip,pins') if node else None
        return None if not v or len(v) != 4 else (v[0], v[1], v[2])


def check_overlay(oid, b):
    path = os.path.join(OVERLAYS, 'clone-%s.dtbo' % oid)
    print('clone-%s (%s)' % (oid, b['stock']))
    if not check(os.path.isfile(path) and os.path.isfile(path[:-5] + '.dts'), 'clone-%s.dts and .dtbo are there' % oid):
        return
    with tempfile.TemporaryDirectory() as t:
        out = os.path.join(t, 'o.dtbo')
        try:
            r = subprocess.run([DTC, '-q', '-@', '-I', 'dts', '-O', 'dtb', '-o', out, path[:-5] + '.dts'])
        except FileNotFoundError:
            sys.exit('r36s-clone-check: no %s (dtc: brew install dtc, apt install device-tree-compiler)' % DTC)
        same = r.returncode == 0 and nodes(load(out)) == nodes(load(path))
    check(same, 'its .dtbo is dtc\'s build of its .dts')
    # U-Boot lays it on the tree in place, in the room boot-slots.cmd's fdt
    # resize makes: everything the overlay adds is in it, so it fits when the
    # overlay itself does
    with open(os.path.join(BOARD, 'boot-slots.cmd')) as f:
        room = int(re.search(r'fdt resize (\d+)', f.read()).group(1))
    check(os.path.getsize(path) < room, 'its %d bytes fit the %d bytes of room U-Boot makes (fdt resize)' % (
        os.path.getsize(path), room))
    o = Overlay(path)
    model = o.by.get('/') and o.by['/'].text('model')
    check(model == 'R36S clone: ' + b.get('name', b['stock']), 'model "%s"' % model)
    panel = o.by.get('internal_display')
    if not check(panel is not None and panel.text('compatible') == 'rocknix,generic-dsi',
                 'the panel is generic-dsi\'s'):
        return
    desc = panel.texts('panel_description')
    m = next((l for l in desc if l.startswith('M ')), '')
    got = re.match(r'M clock=(\d+) horizontal=([\d,]+) vertical=([\d,]+)', m)
    check(got and ' '.join(got.groups()) == b['mode'], 'its mode %s' % b['mode'])
    check(sum(1 for l in desc if l.startswith('I ')) == b['init'], 'its %d init commands' % b['init'])
    check(o.gpio('internal_display', 'reset-gpios') == b['reset'] + (1,), 'reset on %s, active low' % name(b['reset']))
    check(o.pins('lcd_rst') == b['reset'] + (0,), 'the reset pin is a GPIO (lcd_rst)')
    supply = b['rail'] or 'vcc18_lcd0'
    sup = [o.refs.get((panel.path, k), {}).get(0) for k in ('vdd-supply', 'iovcc-supply')]
    check(sup == [supply, supply], 'the panel\'s vdd and iovcc on %s' % supply)
    if b['switch']:
        check(o.gpio('vcc18_lcd0', 'gpio') == b['switch'] + (0,), 'its power switch on %s, on while high' % name(b['switch']))
        check(o.pins('vcc18_lcd_n') == b['switch'] + (0,), 'the switch\'s pin is a GPIO (vcc18_lcd_n)')
    else:
        check(o.by.get('vcc18_lcd0') is not None and o.by['vcc18_lcd0'].text('status') == 'disabled',
              'no power switch: vcc18_lcd0 off')
    check(o.gpio('joypad', 'amux-en-gpios') == b['sticks'] + (1,), 'the sticks\' enable on %s' % name(b['sticks']))
    pad = o.by.get('joypad')
    turned = sorted(k for k in BOTH if pad is not None and k in pad.props)
    check(turned == sorted(b.get('inverts', LEFT)), 'the sticks\' axes turned round: %s' % ' '.join(b.get('inverts', LEFT)))
    if b['amp']:
        check(o.gpio('spk_amp', 'enable-gpios') == b['amp'] + (0,), 'the amplifier line on %s' % name(b['amp']))
    else:
        check('spk_amp' not in o.by, 'no amplifier line')
    check(o.by.get('/' + b['card']) is not None and not any('/' + c in o.by for c in CARDS if c != b['card']),
          'the sound card %s' % b['card'])
    sdio = o.by.get('sdio')
    if b.get('slot', True):
        check(sdio is None, 'the second slot left as the clone tree has it')
    elif b.get('wifi'):
        check(sdio is not None and sdio.text('status') == 'okay'
              and all(k in sdio.props for k in RK915_SLOT)
              and sdio.u32s('max-frequency') == [50000000],
              'no second slot: sdio is the RK915\'s, %s, at 50 MHz' % ', '.join(RK915_SLOT))
        seq = o.by.get('/') and o.by['/'].at('rk915-pwrseq')
        check(seq is not None and seq.text('compatible') == 'mmc-pwrseq-simple'
              and o.gpio_at(seq, 'reset-gpios') == RK915_ENABLE + (1,)
              and seq.u32s('post-power-on-delay-ms') == [200]
              and sdio.u32s('mmc-pwrseq') == seq.u32s('phandle'),
              'its power sequence: the RK915\'s enable on %s, active low, 200 ms' % name(RK915_ENABLE))
        chip = sdio.at('wifi@1') if sdio is not None else None
        check(chip is not None and chip.text('compatible') == 'rockchip,rk915' and chip.u32s('reg') == [1]
              and o.gpio_at(chip, 'interrupts-extended') == b['wifi'] + (1,)
              and o.refs.get((chip.path, 'nvmem-cells'), {}).get(0) == 'cpu_id',
              'wifi@1 is the RK915, its interrupt %s on its rising edge, its MAC from cpu_id' % name(b['wifi']))
    else:
        check(sdio is not None and sdio.text('status') == 'disabled', 'no second slot: sdio off')
    bat = o.by.get('battery')
    check(bat is not None and bat.u32s('charge-full-design-microamp-hours') == [b['mah'] * 1000],
          'a %d mAh battery' % b['mah'])


# ---- an overlay on the built clone tree --------------------------------------

def gpio_of(root, by_phandle, node, prop):
    v = node.u32s(prop)
    if not v or len(v) != 3:
        return None
    bank = by_phandle.get(v[0])
    banks = {'ff040000': 0, 'ff250000': 1, 'ff260000': 2, 'ff270000': 3}
    if bank is None or '@' not in bank.name or bank.name.split('@')[1] not in banks:
        return None
    return banks[bank.name.split('@')[1]], v[1], v[2]


def pins_held(root, by_phandle):
    """Each pin an enabled part holds: by its default pin states and by its
    GPIO lines, (bank, pin) -> {the part}"""
    held = {}

    def owner(n):
        while n is not None and 'compatible' not in n.props:
            n = n.parent
        return n.path if n is not None else '?'
    for n in root.walk():
        if n.path.startswith('/__') or not n.on() or (n.parent and n.parent.name == 'pinctrl'):
            continue
        if n.path.startswith('/pinctrl'):
            continue
        names = n.texts('pinctrl-names')
        for k in n.props:
            if k.startswith('pinctrl-') and k != 'pinctrl-names':
                idx = int(k.split('-')[1])
                if idx >= len(names) or names[idx] not in ('default', 'init'):
                    continue
                for h in n.u32s(k):
                    st = by_phandle.get(h)
                    pins = (st.u32s('rockchip,pins') if st else None) or []
                    for j in range(0, len(pins) - 3, 4):
                        held.setdefault((pins[j], pins[j + 1]), set()).add(owner(n))
            elif k == 'cd-gpios' and 'non-removable' in n.props:
                # The mmc core asks for a slot's card detect only when it is
                # removable (mmc_of_parse, drivers/mmc/core/host.c), so a
                # non-removable slot's, left from the tree it was laid on,
                # holds no pin
                continue
            elif (k.endswith('-gpios') or k.endswith('-gpio') or k == 'gpios' or k == 'gpio') \
                    and len(n.props[k]) == 12:
                g = gpio_of(root, by_phandle, n, k)
                if g:
                    held.setdefault(g[:2], set()).add(owner(n))
    return held


def check_applied(oid, b, base, tool):
    print('clone-%s on %s' % (oid, os.path.basename(base)))
    with tempfile.TemporaryDirectory() as t:
        out = os.path.join(t, 'applied.dtb')
        r = subprocess.run([tool, '-i', base, '-o', out, os.path.join(OVERLAYS, 'clone-%s.dtbo' % oid)],
                           capture_output=True, text=True)
        if not check(r.returncode == 0, 'fdtoverlay lays it on the clone tree%s' % (
                (': ' + r.stderr.strip()) if r.returncode else '')):
            return
        root = load(out)
    ph = {}
    for n in root.walk():
        v = n.u32s('phandle')
        if v:
            ph[v[0]] = n
    label = lambda lb: root.at(root.at('/__symbols__').text(lb))
    gp = lambda n, k: n is not None and gpio_of(root, ph, n, k)
    check(root.text('model') == 'R36S clone: ' + b.get('name', b['stock']), 'model "%s"' % root.text('model'))
    panel = label('internal_display')
    check(panel.text('compatible') == 'rocknix,generic-dsi' and panel.on(), 'the panel: generic-dsi, on')
    check(gp(panel, 'reset-gpios') == b['reset'] + (1,), 'the panel\'s reset on %s' % name(b['reset']))
    vdd = ph.get((panel.u32s('vdd-supply') or [0])[0])
    io = ph.get((panel.u32s('iovcc-supply') or [0])[0])
    if b['switch']:
        check(vdd is io and vdd is not None and vdd.on() and vdd.text('compatible') == 'regulator-fixed'
              and gp(vdd, 'gpio') == b['switch'] + (0,), 'the panel\'s power: a switch on %s' % name(b['switch']))
    else:
        check(vdd is io and vdd is not None and vdd.text('regulator-name') == b['rail'] and vdd.on()
              and vdd.u32s('regulator-min-microvolt') == [3300000],
              'the panel\'s power: the RK817\'s %s at 3.3 V' % b['rail'])
        check(not label('vcc18_lcd0').on(), 'vcc18_lcd0 off, its pin left alone')
    pad = label('joypad')
    check(gp(pad, 'amux-en-gpios') == b['sticks'] + (1,), 'the sticks\' enable on %s' % name(b['sticks']))
    check([pad.u32s(k) for k in ('joypad-vendor', 'joypad-product', 'joypad-revision')] ==
          [[0x0001], [0x1188], [0x0188]] and pad.text('joypad-name') == 'r36s_Gamepad',
          'the pad as the genuine R36S\'s, r36s_Gamepad 0001:1188:0188 (R36S_SDL_PAD)')
    turned = sorted(k for k in BOTH if k in pad.props)
    check(turned == sorted(b.get('inverts', LEFT)) and pad.u32s('amux-channel-mapping') == [2, 3, 1, 0],
          'the sticks\' channels 2 3 1 0, their axes turned round: %s' % ' '.join(b.get('inverts', LEFT)))
    amp = label('spk_amp')
    cards = {c: root.at('/' + c) for c in CARDS}
    card = cards[b['card']]
    check(None not in cards.values(), 'the tree has the three sound cards (%s)' % ', '.join(CARDS))
    check(card is not None and card.on() and not any(n is not None and n.on() for c, n in cards.items() if c != b['card']),
          'the sound card %s, the only one on' % b['card'])
    if b['amp']:
        check(amp.on() and gp(amp, 'enable-gpios') == b['amp'] + (0,), 'the amplifier line on %s' % name(b['amp']))
    else:
        check(not amp.on(), 'no amplifier line')
    check(card is not None and gp(card, 'simple-audio-card,hp-det-gpios') == SHARED['jack'] + (0,),
          'the jack on gpio2 PC6, active high')
    bat = label('battery')
    check(bat.u32s('charge-full-design-microamp-hours') == [b['mah'] * 1000], 'a %d mAh battery' % b['mah'])
    # The parts every clone shares
    dc = root.at('/dc-charger')
    check(dc is not None and dc.on() and gp(dc, 'gpios') == SHARED['dc'] + (0,), 'the DC port: dc-charger on gpio3 PA5')
    host = label('vcc_host')
    check(gp(host, 'gpio') == SHARED['host'] + (0,) and 'regulator-always-on' not in host.props
          and ph.get(label('usb20_otg').u32s('vbus-supply')[0]) is host,
          'the OTG port\'s 5 V on gpio3 PA4, under the controller')
    led = [n for n in label('leds').kids if n.on() and 'gpios' in n.props]
    check(len(led) == 1 and gp(led[0], 'gpios') == SHARED['led'] + (0,) and led[0].u32s('color') == [1]
          and led[0].text('function') == 'status', 'one light, red:status on gpio0 PC1')
    check(label('wdt').on() and not label('emmc').on() and label('adc_keys').on(),
          'the watchdog on, no eMMC, the volume keys on the ADC')
    aliases = root.at('/aliases')
    check(aliases.text('mmc0') == label('sdmmc').path and aliases.text('mmc1') == label('sdio').path
          and 'mmc2' not in aliases.props, 'the boot card mmc0, the other slot mmc1')
    sdio = label('sdio')
    if b.get('wifi'):
        seq = ph.get((sdio.u32s('mmc-pwrseq') or [0])[0])
        chip = sdio.at('wifi@1')
        cell = ph.get((chip.u32s('nvmem-cells') or [0])[0]) if chip is not None else None
        check(sdio.on() and all(k in sdio.props for k in RK915_SLOT) and sdio.u32s('max-frequency') == [50000000],
              'no second slot: sdio on for the RK915, %s, at 50 MHz' % ', '.join(RK915_SLOT))
        check(seq is not None and seq.on() and seq.text('compatible') == 'mmc-pwrseq-simple'
              and gp(seq, 'reset-gpios') == RK915_ENABLE + (1,) and seq.u32s('post-power-on-delay-ms') == [200],
              'the RK915\'s enable on %s, the slot\'s mmc-pwrseq-simple, active low, 200 ms' % name(RK915_ENABLE))
        check(chip is not None and chip.text('compatible') == 'rockchip,rk915'
              and gp(chip, 'interrupts-extended') == b['wifi'] + (1,)
              and cell is not None and label('cpu_id') is cell,
              'wifi@1 is the RK915, its interrupt on %s, rising, its MAC from the OTP\'s cpu_id' % name(b['wifi']))
    else:
        check(sdio.on() == b.get('slot', True), 'the second slot %s' % ('on' if b.get('slot', True) else 'off'))
    # The SoC's reset out to the RK817's sleep pin, GPIO0_A4 in function 2,
    # which U-Boot's zypmicrst sets (u-boot/patches/0006): the state the
    # stock trees name pmic-reset, as the genuine R36S's
    rst = label('soc_slppin_rst').u32s('rockchip,pins')
    check(rst is not None and rst[:3] == [0, 4, 2], 'the RK817\'s reset line, gpio0 PA4 in function 2 (zypmicrst)')
    twice = {p: o for p, o in pins_held(root, ph).items() if len(o) > 1}
    check(not twice, 'no pin held by two parts%s' % ''.join(
        '; %s: %s' % (name(p), ', '.join(sorted(o))) for p, o in sorted(twice.items())))


# ---- the card, the boot script, the installer --------------------------------

def read(rel):
    with open(os.path.join(REPO, rel)) as f:
        return f.read()


def check_wiring():
    print('the card, the boot script and the installer')
    on_disk = sorted(f[6:-5] for f in os.listdir(OVERLAYS) if f.startswith('clone-') and f.endswith('.dtbo'))
    check(on_disk == sorted(BOARDS), 'the overlays here are the boards above: %s' % ' '.join(on_disk))
    img = read('plastron/buildroot/board/r36s/genimage.cfg')
    check(all('file overlays/clone-%s.dtbo ' % o in img for o in BOARDS) and 'file a/%s ' % BASE_DTB in img,
          'genimage.cfg puts the clone tree and every overlay on the card')
    post = read('plastron/buildroot/board/r36s/post-image.sh')
    check('overlays/clone-*.dtbo' in post and 'r36s-clone-check.py' in post,
          'post-image.sh copies the overlays and checks them on the built clone tree')
    pre = read('plastron/buildroot/board/r36s/boot-prelude.cmd')
    check(re.search(r'if test -n "\$\{zy_clone\}"; then\n\tsetenv zy_dtb %s\n\tsetenv zy_overlay overlays/clone-\$\{zy_clone\}\.dtbo\n'
                    % re.escape(BASE_DTB), pre) is not None,
          'boot-prelude.cmd: zy_clone=ID boots the clone tree with overlays/clone-ID.dtbo')
    check(pre.rfind('zy_clone') > pre.rfind('setenv zy_panel_default 4'),
          'boot-prelude.cmd: zy_clone comes after the panel\'s default, so it wins')
    rs = read('installer/src-tauri/src/r36s.rs')
    ids = re.findall(r'^\s*clone\("([a-z0-9]+)",', rs, re.M)
    check(sorted(ids) == sorted(BOARDS), 'the installer\'s Clone boards are the boards above: %s' % ' '.join(ids))
    for rel in ('plastron/buildroot/configs/r36s_defconfig', 'plastron/scripts/build-r36s-kernel.sh',
                'plastron/buildroot/external.mk'):
        check(BASE_DTB[:-4] in read(rel), '%s builds the clone tree' % rel.split('/')[-1])
    check('CONFIG_SND_SOC_SIMPLE_AMPLIFIER=y' in read('plastron/buildroot/board/r36s/linux-r36s.fragment'),
          'the kernel has simple-audio-amplifier, the clones\' speaker amplifier')


# ---- the sound: what plays with nothing in the jack, and with headphones ----
#
# The codec's "Playback Mux" (upstream rk817_codec.c) powers one of its two
# outputs: HP, the headphone output, or SPK, the RK817's own class D (SPKO).
# A speaker on the class D (the EE clone's card without an amplifier, its
# "Internal Speakers" on SPKO) is silent at HP; a speaker on an amplifier fed
# from the headphone output (the card with one) is silent at SPK. jackswitch
# sets the mux (package/jackswitch): one output for good (zyaudio=HP or SPK
# on the kernel's line, else OUTPUT= in the image's etc/default/jackswitch),
# or it follows the jack (zyaudio=JACK): HP while the kernel's switch says
# headphones, else the speaker's output, HP where the card has an "Internal
# Speakers Switch" (its pin-switches), SPK otherwise. Each board's boot is
# read from the files: the kernel's line boot-prelude.cmd and boot-slots.cmd
# give a clone, the image's etc/default/jackswitch, the clone tree's jack,
# the card its overlay turns on.

def code_of(text, script=False):
    """A dts without its /* */ and // comments, or a script without its #
    ones"""
    if script:
        return re.sub(r'^\s*#.*\n', '', text, flags=re.M)
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    return re.sub(r'//.*$', '', text, flags=re.M)


def block(text, head):
    """The body of the first node or block that starts with `head` (which
    ends with its opening brace), to its closing brace"""
    i = text.find(head)
    if i < 0:
        return None
    i += len(head)
    depth, j = 1, i
    while depth:
        depth += {'{': 1, '}': -1}.get(text[j], 0)
        j += 1
    return text[i:j - 1]


def strings(body, prop):
    m = re.search(re.escape(prop) + r'\s*=\s*(.*?);', body or '', re.S)
    return re.findall(r'"([^"]*)"', m.group(1)) if m else []


def jack_active_low(card, clone, ee):
    """The card's jack in the built clone tree: the clone tree's line over
    the EE clone's, True if active low"""
    for body in (block(clone, '&{/%s} {' % card), block(clone, '\t%s {' % card), block(ee, '\t%s {' % card)):
        m = re.search(r'simple-audio-card,hp-det-gpios\s*=\s*<&gpio2 RK_PC6 GPIO_ACTIVE_(LOW|HIGH)>', body or '')
        if m:
            return m.group(1) == 'LOW'
    return None


def card_body(card, clone, ee):
    """A card's node: the EE clone's, or the clone tree's own"""
    return block(ee, '\t%s {' % card) or block(clone, '\t%s {' % card)


def speaker_on(card, clone, ee):
    """Where the card's speaker plays from, by its routing: SPK (the class
    D's SPKO, straight or through an amplifier) or HP (an amplifier whose
    inputs are HPOL and HPOR)"""
    route = strings(card_body(card, clone, ee), 'simple-audio-card,routing')
    feeds = {}
    for sink, source in zip(route[0::2], route[1::2]):
        feeds.setdefault(sink, set()).add(source)
    spk = feeds.get('Internal Speakers', set())
    if spk == {'SPKO'}:
        return 'SPK'
    amp_in = set().union(*(feeds.get(s.replace('OUT', 'IN'), set()) for s in spk)) if spk else set()
    if not spk or not all(s.startswith('Speaker Amp OUT') for s in spk):
        return None
    return {frozenset({'HPOL', 'HPOR'}): 'HP', frozenset({'SPKO'}): 'SPK'}.get(frozenset(amp_in))


def jackswitch_mux(mode, switch, headphones):
    """jackswitch's "Playback Mux": its one output for good, or the jack's"""
    if mode in ('HP', 'SPK'):
        return mode
    return 'HP' if headphones else ('HP' if switch else 'SPK')


def check_sound():
    print('the sound on each board, with nothing in the jack and with headphones')
    B = 'plastron/buildroot/board/r36s/'
    clone, ee = code_of(read(B + 'dts/rk3326-gameconsole-r36s-clone-zyperos.dts')), \
        code_of(read(B + 'dts/rk3326-gameconsole-eeclone.dts'))
    pre, slots = code_of(read(B + 'boot-prelude.cmd'), True), code_of(read(B + 'boot-slots.cmd'), True)
    js = read('plastron/buildroot/package/jackswitch/src/jackswitch.c')
    # jackswitch as the model above has it
    check('"JACK"' in js and re.search(r'if \(fixed && !strcmp\(fixed, "JACK"\)\)\s*fixed = NULL;', js)
          and 'snd_ctl_elem_id_set_name(id, "Internal Speakers Switch");' in js
          and '? "SPK" : "HP";' in js and 'headphones ? "HP" : speaker' in js,
          'jackswitch: zyaudio=JACK follows the jack, the speaker on HP with an "Internal Speakers Switch", else SPK')
    # The kernel's line on a clone's boot: zy_audio as boot-prelude.cmd
    # leaves it with no zy_audio= in r36s-boot.txt, which boot-slots.cmd
    # passes as zyaudio=
    body = re.search(r'^if test -n "\$\{zy_clone\}"; then\n(.*?)^fi$', pre, re.S | re.M)
    body = body.group(1) if body else ''
    m = re.search(r'if test -z "\$\{zy_audio\}"; then\s*setenv zy_audio (\S+)\s*fi', body)
    passed = 'zyaudio=${zy_audio}' in slots
    mode = m.group(1) if m and passed else None
    check(pre.count('setenv zy_audio') == (1 if m else 0),
          'boot-prelude.cmd sets zy_audio only for a clone, the genuine R36S keeps its file\'s output')
    out = re.search(r'^OUTPUT=(\S+)$', read(B + 'rootfs-overlay/etc/default/jackswitch'), re.M)
    mode = mode or (out.group(1) if out else None)
    print('  a clone boots with %s' % ('zyaudio=%s' % m.group(1) if m and passed else
                                      'no zyaudio=, so jackswitch reads OUTPUT=%s' % (out and out.group(1))))
    for oid, b in sorted(BOARDS.items()):
        card = b['card']
        need = speaker_on(card, clone, ee)
        low = jack_active_low(card, clone, ee)
        switch = 'Internal Speakers' in strings(card_body(card, clone, ee), 'simple-audio-card,pin-switches')
        if not check(need is not None and low is not None,
                     'clone-%s: %s, its speaker on %s, its jack active %s' % (
                         oid, card, need, 'low' if low else 'high')):
            continue
        said = lambda level: (level == 0) if low else (level == 1)
        empty = jackswitch_mux(mode, switch, said(JACK_LINE['empty']))
        check(empty == need, 'clone-%s, nothing in the jack: the switch says %s, Playback Mux %s, %s' % (
            oid, 'headphones' if said(JACK_LINE['empty']) else 'none', empty,
            'the speaker plays' if empty == need else 'the speaker on %s stays silent' % need))
        plug = jackswitch_mux(mode, switch, said(JACK_LINE['plug']))
        check(plug == 'HP', 'clone-%s, headphones in: Playback Mux %s, %s' % (
            oid, plug, 'the headphones play' if plug == 'HP' else 'the headphones stay silent'))


def check_stock(stock, vendor=False, sticks=None):
    print('the overlays made again from the stock trees in %s' % stock)
    file = VENDOR_FILE if vendor else 'rk3326-r36s-linux.dtb'
    with tempfile.TemporaryDirectory() as t:
        for oid, b in sorted(BOARDS.items()):
            if b.get('vendor', False) != vendor:
                continue
            extra = ['--sticks', os.path.join(sticks, b['sticks_tree'])] if vendor else []
            own = b.get('file', file)
            src = os.path.join(stock, b['stock'], own)
            if not check(os.path.isfile(src), '%s is there' % os.path.relpath(src, stock)):
                continue
            out = os.path.join(t, 'clone-%s.dtbo' % oid)
            r = subprocess.run([sys.executable, '-I', PANEL_PY, '--clone', src, out, b.get('name', '')] + extra,
                               capture_output=True, text=True)
            mine = os.path.join(OVERLAYS, 'clone-%s.dts' % oid)
            made = out[:-5] + '.dts'
            same = r.returncode == 0 and open(made).read() == open(mine).read()
            check(same, 'clone-%s.dts: the same as r36s-panel.py --clone makes%s' % (
                oid, (': ' + r.stderr.strip()) if r.returncode else ''))
            # All but the line that names the stock tree
            body = lambda t: [l for l in t.splitlines() if not l.endswith(own + ')')]
            for other in b.get('also', []):
                src = os.path.join(stock, other, own)
                out = os.path.join(t, 'also.dtbo')
                r = subprocess.run([sys.executable, '-I', PANEL_PY, '--clone', src, out, b['name']] + extra,
                                   capture_output=True, text=True)
                check(r.returncode == 0 and body(open(out[:-5] + '.dts').read()) == body(open(mine).read()),
                      'clone-%s serves %s too' % (oid, other))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--base')
    ap.add_argument('--fdtoverlay', default='fdtoverlay')
    ap.add_argument('--dtc', default='dtc')
    ap.add_argument('--stock')
    ap.add_argument('--vendor')
    ap.add_argument('--sticks')
    a = ap.parse_args()
    if bool(a.vendor) != bool(a.sticks):
        ap.error('--vendor and --sticks go together')
    global DTC
    DTC = a.dtc
    for oid, b in sorted(BOARDS.items()):
        check_overlay(oid, b)
    if a.base:
        for oid, b in sorted(BOARDS.items()):
            check_applied(oid, b, a.base, a.fdtoverlay)
    else:
        check_wiring()
        check_sound()
    if a.stock:
        check_stock(a.stock)
    if a.vendor:
        check_stock(a.vendor, True, a.sticks)
    if failed:
        print('r36s-clone-check: %d failed' % len(failed))
        sys.exit(1)
    print('r36s-clone-check: all held')


if __name__ == '__main__':
    main()
