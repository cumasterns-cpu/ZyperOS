#!/usr/bin/env python3
"""The genuine R36S boards' own overlays (make check-r36s-boards).

Some boards the R36S's card starts on its genuine tree
(board/r36s/dts/rk3326-gameconsole-r36s-zyperos.dts) have a part of their own
that tree leaves out. Each such board has an overlay,
board/r36s/overlays/board-ID.dtbo, that r36s-boot.txt's zy_board=ID picks,
and U-Boot lays it on the tree after the panel's overlay (boot-slots.cmd).
The genuine tree itself stays as it is for every other board.

  r36xx  the R36XX: its own Wi-Fi chip, an RTL8188ETV on the OTG
         controller's USB lines, powered by the RK817's LDO9 at 3.3 V, on
         for good (vcc_wifi), as the R36XX's own tree has it
         (lcdyk0517/arkos4clone at 984506ce201e1433aafacba87409a9969fab1943,
         boot/dArkOS/consoles/r36xx/rk3326-r36xx-linux.dtb, MIT, read as
         data). The genuine tree has LDO9 as an empty node, which the kernel
         turns off 30 s after the start.

  rgb20s the Powkiddy RGB20S: GPIO0_B7 is its rumble motor's line, driven by
         PWM0, not the OTG port's 5 V switch (vcc_host) it is on the genuine
         R36S, and the board powers its OTG port itself. vcc_host off, the
         OTG controller's 5 V a fixed one with no switch (vbus_otg), PWM0 on
         and the joypad's rumble on it, as the RGB20S's own tree
         (christianhaitian/linux, branch rg351, rk3326-rg351mp-linux.dts,
         (GPL-2.0+ OR MIT)) and ROCKNIX's (rk3326-powkiddy-rgb20s.dts at its
         20260901 tag, (GPL-2.0+ OR MIT)) have them, read as data.

  motor  a genuine R36S whose owner added a rumble motor on GPIO0_B7, the
         RGB20S's line on the same board design: the RGB20S's parts, and the
         model left as the R36S's (None below: the genuine tree's own).

  r36s-board-check.py
      Each overlay: its .dtbo is dtc's build of its .dts; it holds the
      board's lines below and nothing else; the card, the boot scripts,
      r36s-boot.txt and usbrole know it.
  r36s-board-check.py --base R36S.dtb [--fdtoverlay PATH] [--dtc PATH]
      And each overlay laid on the built genuine tree after each panel's
      overlay, with fdtoverlay (libfdt's fdt_overlay_apply, as U-Boot's fdt
      apply): the tree that comes out has the board's lines, differs from
      the tree with the panel alone by those lines only, and the genuine
      tree alone has none of them. post-image.sh and make r36s-kernel run
      this on the trees they built.
  r36s-board-check.py --tree DTB --board ID
      Whether one whole device tree has the board's lines: it fails on the
      genuine tree and passes on the tree with the board's overlay.
"""
import argparse
import importlib.util
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
# The clone check's device tree reader and its ok/FAIL lines, shared
_spec = importlib.util.spec_from_file_location('r36s_clone_check', os.path.join(HERE, 'r36s-clone-check.py'))
cc = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(cc)
check, load, nodes, Overlay, pins_held = cc.check, cc.load, cc.nodes, cc.Overlay, cc.pins_held

PLASTRON = os.path.join(HERE, '..')
REPO = os.path.join(PLASTRON, '..')
BOARD = os.path.join(PLASTRON, 'buildroot', 'board', 'r36s')
OVERLAYS = os.path.join(BOARD, 'overlays')
DTC = 'dtc'

# The RK817's LDO9 in the genuine tree: &i2c0 (px30.dtsi's i2c@ff180000),
# rk817: pmic@20, regulators, LDO_REG9 (rk3326-gameconsole-r3xs.dtsi)
LDO9 = '/i2c@ff180000/pmic@20/regulators/LDO_REG9'

# Each board: its model, and what its overlay does. A rail: the RK817 rail
# it needs on for good, the node, its name and its voltage, as the board's
# own tree has them. A motor: GPIO0_B7 is the rumble motor's (PWM0's), not
# vcc_host's, and the OTG controller's 5 V is a fixed one with no switch,
# its node, name and voltage.
BOARDS = {
    'r36xx': dict(kind='rail', model='GameConsole R36XX', rail=LDO9, name='vcc_wifi', uv=3300000),
    'rgb20s': dict(kind='motor', model='Powkiddy RGB20S', vbus='/regulator-vbus-otg', name='vbus_otg', uv=5000000),
    'motor': dict(kind='motor', model=None, vbus='/regulator-vbus-otg', name='vbus_otg', uv=5000000),
}

# The motor boards' joypad: PWM0, period 200000000 ns, normal polarity, and
# its rumble strength left as the board's tree has it (0, 0)
JOYPAD_PWM = [0, 200000000, 0]
JOYPAD_PROPS = ['pwm-names', 'pwms', 'rumble-boost-strong', 'rumble-boost-weak']
# The motor boards' overlay names these nodes of the genuine tree by label
MOTOR_LABELS = ['joypad', 'pwm0', 'usb20_otg', 'vcc_host']
# GPIO0_B7: bank 0, pin 15
B7 = (0, 15)


def rail_on(node, b):
    """The rail as the board needs it: named, at its voltage, always on"""
    return (node is not None and node.text('regulator-name') == b['name']
            and node.u32s('regulator-min-microvolt') == [b['uv']]
            and node.u32s('regulator-max-microvolt') == [b['uv']]
            and 'regulator-always-on' in node.props)


def check_overlay(bid, b):
    path = os.path.join(OVERLAYS, 'board-%s.dtbo' % bid)
    print('board-%s' % bid)
    if not check(os.path.isfile(path) and os.path.isfile(path[:-5] + '.dts'), 'board-%s.dts and .dtbo are there' % bid):
        return
    with tempfile.TemporaryDirectory() as t:
        out = os.path.join(t, 'o.dtbo')
        try:
            r = subprocess.run([DTC, '-q', '-@', '-I', 'dts', '-O', 'dtb', '-o', out, path[:-5] + '.dts'])
        except FileNotFoundError:
            sys.exit('r36s-board-check: no %s (dtc: brew install dtc, apt install device-tree-compiler)' % DTC)
        same = r.returncode == 0 and nodes(load(out)) == nodes(load(path))
    check(same, 'its .dtbo is dtc\'s build of its .dts')
    with open(os.path.join(BOARD, 'boot-slots.cmd')) as f:
        room = int(re.search(r'fdt resize (\d+)', f.read()).group(1))
    check(os.path.getsize(path) < room, 'its %d bytes fit the %d bytes of room U-Boot makes (fdt resize)' % (
        os.path.getsize(path), room))
    o = Overlay(path)
    if b['kind'] == 'motor':
        return check_motor_overlay(o, b)
    check(sorted(o.by) == sorted(['/', b['rail']]),
          'it changes the model and %s, nothing else: %s' % (b['rail'], ' '.join(sorted(map(str, o.by)))))
    model = o.by.get('/') and o.by['/'].text('model')
    check(model == b['model'] and sorted(o.by['/'].props) == ['model'], 'model "%s"' % model)
    rail = o.by.get(b['rail'])
    check(rail_on(rail, b), '%s: %s at %.1f V, always on' % (b['rail'], b['name'], b['uv'] / 1e6))
    mem = rail.at('regulator-state-mem') if rail is not None else None
    check(mem is not None and 'regulator-off-in-suspend' in mem.props, 'off in suspend, as the board\'s tree has it')


def vbus_fixed(node, b):
    """The OTG controller's 5 V as a motor board has it: a fixed regulator,
    named, at its voltage, with no switch (no GPIO)"""
    return (node is not None and node.text('compatible') == 'regulator-fixed'
            and node.text('regulator-name') == b['name']
            and node.u32s('regulator-min-microvolt') == [b['uv']]
            and node.u32s('regulator-max-microvolt') == [b['uv']]
            and not any(k in node.props for k in ('gpio', 'gpios', 'enable-active-high')))


def check_motor_overlay(o, b):
    check(sorted(o.by) == sorted(['/'] + MOTOR_LABELS),
          'it changes %sthe OTG port\'s 5 V, vcc_host, PWM0 and the joypad, nothing else: %s'
          % ('the model, ' if b['model'] else '', ' '.join(sorted(map(str, o.by)))))
    top = o.by.get('/')
    model = top.text('model') if top is not None else None
    if b['model']:
        check(top is not None and model == b['model'] and sorted(top.props) == ['model'], 'model "%s"' % model)
    else:
        check(top is not None and not top.props, 'no model: the tree\'s own stays')
    name = b['vbus'].lstrip('/')
    vbus = top.at(name) if top is not None else None
    check(top is not None and [k.name for k in top.kids] == [name] and vbus_fixed(vbus, b)
          and sorted(vbus.props) == sorted(['compatible', 'regulator-name', 'regulator-min-microvolt',
                                            'regulator-max-microvolt', 'phandle']),
          '%s: %s, a fixed %.0f V with no switch, and nothing else added' % (b['vbus'], b['name'], b['uv'] / 1e6))
    host, pwm, otg, joy = (o.by.get(k) for k in ('vcc_host', 'pwm0', 'usb20_otg', 'joypad'))
    check(host is not None and host.props == {'status': b'disabled\0'} and not host.kids,
          'vcc_host: disabled, and nothing else of it')
    check(pwm is not None and pwm.props == {'status': b'okay\0'} and not pwm.kids, 'PWM0: okay, and nothing else of it')
    ph = vbus.u32s('phandle') if vbus is not None else None
    check(otg is not None and sorted(otg.props) == ['vbus-supply'] and ph and otg.u32s('vbus-supply') == ph,
          'the OTG controller: vbus-supply %s, and nothing else of it' % b['name'])
    pw = joy.u32s('pwms') if joy is not None else None
    refs = o.refs.get((joy.path, 'pwms'), {}) if joy is not None else {}
    check(joy is not None and sorted(joy.props) == JOYPAD_PROPS and pw is not None and pw[1:] == JOYPAD_PWM
          and refs == {0: 'pwm0'} and joy.text('pwm-names') == 'enable'
          and joy.u32s('rumble-boost-weak') == [0] and joy.u32s('rumble-boost-strong') == [0],
          'the joypad: pwms <&pwm0 0 200000000 0>, pwm-names "enable", rumble-boost-weak and -strong 0')


def check_source():
    """The node the overlays name is the genuine tree's own, left empty there"""
    print('the genuine tree')
    with open(os.path.join(BOARD, 'dts', 'rk3326-gameconsole-r3xs.dtsi')) as f:
        src = f.read()
    m = re.search(r'^&i2c0 \{.*?^\trk817: pmic@20 \{.*?^\t\tregulators \{(.*?)^\t\t\};', src, re.M | re.S)
    ldo9 = m and re.search(r'^\t\t\tLDO_REG9 \{(.*?)^\t\t\t\};', m.group(1), re.M | re.S)
    check(ldo9 is not None, 'rk3326-gameconsole-r3xs.dtsi has &i2c0, pmic@20, regulators, LDO_REG9 (%s)' % LDO9)
    check(ldo9 is not None and ldo9.group(1).strip() == '/* unused */',
          'and LDO_REG9 is empty there, so each board that needs it says so')
    for f in sorted(os.listdir(os.path.join(BOARD, 'dts'))):
        if f.startswith('rk3326-gameconsole-r36s') and 'clone' not in f:
            with open(os.path.join(BOARD, 'dts', f)) as h:
                check('LDO_REG9' not in h.read(), '%s leaves LDO9 to rk3326-gameconsole-r3xs.dtsi' % f)


def read(rel):
    with open(os.path.join(REPO, rel)) as f:
        return f.read()


def check_wiring():
    print('the card, the boot scripts and r36s-boot.txt')
    on_disk = sorted(f[6:-5] for f in os.listdir(OVERLAYS) if f.startswith('board-') and f.endswith('.dtbo'))
    check(on_disk == sorted(BOARDS), 'the overlays here are the boards above: %s' % ' '.join(on_disk))
    img = read('plastron/buildroot/board/r36s/genimage.cfg')
    check(all('file overlays/board-%s.dtbo { image = "board-%s.dtbo" }' % (i, i) in img for i in BOARDS),
          'genimage.cfg puts every overlay on the card')
    post = read('plastron/buildroot/board/r36s/post-image.sh')
    check(re.search(r'^cp .*"\$BOARD_DIR"/overlays/board-\*\.dtbo', post, re.M) is not None and
          re.search(r'^python3 -I "\$BR2_EXTERNAL_PX2_PATH/\.\./scripts/r36s-board-check\.py" \\\n'
                    r'\t--base "\$BINARIES_DIR/rk3326-gameconsole-r36s-zyperos\.dtb" ', post, re.M) is not None,
          'post-image.sh copies the overlays and checks them on the built genuine tree')
    check(re.search(r'^python3 -I /src/scripts/r36s-board-check\.py --base "\$IMAGES/rk3326-gameconsole-r36s-zyperos\.dtb"',
                    read('plastron/scripts/build-r36s-kernel.sh'), re.M) is not None,
          'make r36s-kernel checks them on the tree it built')
    slots = read('plastron/buildroot/board/r36s/boot-slots.cmd')
    m = re.search(r'\nif test -n "\$\{zy_board\}"; then\n'
                  r'\tif load \$\{devtype\} \$\{devnum\}:\$\{distro_bootpart\} \$\{zy_ovl_addr\} '
                  r'/overlays/board-\$\{zy_board\}\.dtbo; then\n'
                  r'\t\tfdt addr \$\{zy_fdt\}\n\t\tfdt resize \d+\n\t\tfdt apply \$\{zy_ovl_addr\}\n\tfi\nfi\n', slots)
    panel = slots.find('fdt apply ${zy_ovl_addr}')
    check(m is not None and panel != -1 and m.start() > panel and m.end() < slots.find('\nbooti '),
          'boot-slots.cmd: zy_board=ID lays overlays/board-ID.dtbo after the panel\'s, before booti')
    pre = read('plastron/buildroot/board/r36s/boot-prelude.cmd')
    clone = re.search(r'\nif test -n "\$\{zy_clone\}"; then\n(.*?)\nfi\n', pre, re.S)
    check(clone is not None and '\tsetenv zy_board\n' in clone.group(1) + '\n',
          'boot-prelude.cmd: a clone board never gets a genuine board\'s overlay')
    txt = read('plastron/buildroot/board/r36s/r36s-boot.txt')
    check(not re.search(r'^\s*zy_board=', txt, re.M) and all('\n#zy_board=%s\n' % i in txt for i in BOARDS),
          'r36s-boot.txt: each board\'s line there, commented out (a card as built picks none)')
    ur = read('plastron/buildroot/board/r36s/rootfs-overlay/etc/default/usbrole')
    names = re.search(r'^FACTS_REGULATORS="([^"]*)"', ur, re.M)
    check(names is not None and all(b['name'] in names.group(1).split() for b in BOARDS.values()),
          'usbrole\'s facts name each board\'s rail, so a start\'s log says whether it is on')


def check_applied(bid, b, base, tool):
    """The board's overlay on the built genuine tree, after each panel's"""
    if b['kind'] == 'motor':
        return check_motor_applied(bid, b, base, tool)
    panels = sorted(f for f in os.listdir(OVERLAYS) if f.startswith('panel-') and f.endswith('.dtbo'))
    print('board-%s on %s, after each panel\'s overlay' % (bid, os.path.basename(base)))
    genuine = load(base)
    check(not rail_on(genuine.at(b['rail']), b) and 'regulator-always-on' not in genuine.at(b['rail']).props,
          'the genuine tree alone: %s not always on (the board\'s rail is not there)' % b['rail'])
    board = os.path.join(OVERLAYS, 'board-%s.dtbo' % bid)
    with tempfile.TemporaryDirectory() as t:
        for p in panels:
            alone, both = os.path.join(t, 'alone.dtb'), os.path.join(t, 'both.dtb')
            r1 = subprocess.run([tool, '-i', base, '-o', alone, os.path.join(OVERLAYS, p)], capture_output=True, text=True)
            r2 = subprocess.run([tool, '-i', base, '-o', both, os.path.join(OVERLAYS, p), board],
                                capture_output=True, text=True)
            if not check(r1.returncode == 0 and r2.returncode == 0, '%s then board-%s: fdtoverlay lays them%s' % (
                    p, bid, (': ' + (r1.stderr + r2.stderr).strip()) if r1.returncode or r2.returncode else '')):
                continue
            a, z = load(alone), load(both)
            ok = rail_on(z.at(b['rail']), b) and z.text('model') == b['model']
            # Nothing else moved: the same nodes and properties but the rail's
            # node (and its state-mem) and the model
            skip = lambda path: path == b['rail'] or path.startswith(b['rail'] + '/')
            na = [(p_, [kv for kv in props if not (p_ == '/' and kv[0] == 'model')]) for p_, props in nodes(a) if not skip(p_)]
            nz = [(p_, [kv for kv in props if not (p_ == '/' and kv[0] == 'model')]) for p_, props in nodes(z) if not skip(p_)]
            host = z.at(z.at('/__symbols__').text('vcc_host'))
            otg = z.at(z.at('/__symbols__').text('usb20_otg'))
            ph = (host.u32s('phandle') or [None])[0] if host is not None else None
            check(ok and na == nz and otg is not None and otg.u32s('vbus-supply') == [ph],
                  '%s then board-%s: %s %s at %.1f V always on, model "%s", the OTG port\'s 5 V still vcc_host, '
                  'nothing else changed' % (p, bid, b['rail'].split('/')[-1], b['name'], b['uv'] / 1e6, z.text('model')))


def by_phandle(root):
    return {n.u32s('phandle')[0]: n for n in root.walk() if n.u32s('phandle')}


def labelled(root, label):
    sym = root.at('/__symbols__')
    return root.at(sym.text(label)) if sym is not None and sym.text(label) else None


def motor_lines(root, b):
    """A whole tree's lines of a motor board: vcc_host off, the OTG port on
    the fixed 5 V, PWM0 on and alone on GPIO0_B7, the joypad's rumble on it"""
    host, pwm, otg, joy = (labelled(root, k) for k in ('vcc_host', 'pwm0', 'usb20_otg', 'joypad'))
    vbus = root.at(b['vbus'])
    ph = by_phandle(root)
    pw = joy.u32s('pwms') if joy is not None else None
    return dict(
        host=host is not None and not host.on(),
        vbus=vbus_fixed(vbus, b) and vbus.on() and otg is not None
        and otg.u32s('vbus-supply') == vbus.u32s('phandle'),
        pwm=pwm is not None and pwm.on(),
        pin=pwm is not None and pins_held(root, ph).get(B7) == {pwm.path},
        joypad=joy is not None and pw is not None and pwm is not None and pwm.u32s('phandle') is not None
        and pw == pwm.u32s('phandle') + JOYPAD_PWM and joy.text('pwm-names') == 'enable'
        and joy.u32s('rumble-boost-weak') == [0] and joy.u32s('rumble-boost-strong') == [0],
        model=b['model'] is None or root.text('model') == b['model'])


def check_motor_applied(bid, b, base, tool):
    panels = sorted(f for f in os.listdir(OVERLAYS) if f.startswith('panel-') and f.endswith('.dtbo'))
    print('board-%s on %s, after each panel\'s overlay' % (bid, os.path.basename(base)))
    genuine = load(base)
    g = motor_lines(genuine, b)
    host = labelled(genuine, 'vcc_host')
    check(host is not None and host.on() and pins_held(genuine, by_phandle(genuine)).get(B7) == {host.path}
          and not g['pwm'] and not g['joypad'] and genuine.at(b['vbus']) is None,
          'the genuine tree alone: GPIO0_B7 is vcc_host\'s, the OTG port\'s 5 V switch; PWM0 off, no rumble')
    board = os.path.join(OVERLAYS, 'board-%s.dtbo' % bid)
    with tempfile.TemporaryDirectory() as t:
        for p in panels:
            alone, both = os.path.join(t, 'alone.dtb'), os.path.join(t, 'both.dtb')
            r1 = subprocess.run([tool, '-i', base, '-o', alone, os.path.join(OVERLAYS, p)], capture_output=True, text=True)
            r2 = subprocess.run([tool, '-i', base, '-o', both, os.path.join(OVERLAYS, p), board],
                                capture_output=True, text=True)
            if not check(r1.returncode == 0 and r2.returncode == 0, '%s then board-%s: fdtoverlay lays them%s' % (
                    p, bid, (': ' + (r1.stderr + r2.stderr).strip()) if r1.returncode or r2.returncode else '')):
                continue
            a, z = load(alone), load(both)
            lines = motor_lines(z, b)
            # Nothing else moved: the same nodes and properties but the
            # model, the new 5 V (and its symbol), vcc_host's and PWM0's
            # status, the OTG controller's vbus-supply and the joypad's rumble
            paths = {k: (labelled(a, k).path if labelled(a, k) is not None else None) for k in MOTOR_LABELS}
            moved = {('/', 'model'), (paths['vcc_host'], 'status'), (paths['pwm0'], 'status'),
                     (paths['usb20_otg'], 'vbus-supply'), ('/__symbols__', 'vbus_otg')}
            moved |= {(paths['joypad'], k) for k in JOYPAD_PROPS}
            skip = lambda path: path == b['vbus'] or path.startswith(b['vbus'] + '/')
            keep = lambda tree: [(q, [kv for kv in props if (q, kv[0]) not in moved])
                                 for q, props in nodes(tree) if not skip(q)]
            if b['model'] is None:
                moved.discard(('/', 'model'))
            check(all(lines.values()) and keep(a) == keep(z),
                  '%s then board-%s: vcc_host off, the OTG port on %s (a fixed %.0f V), PWM0 alone on GPIO0_B7, '
                  'the joypad\'s rumble on it, model "%s", nothing else changed%s' % (
                      p, bid, b['name'], b['uv'] / 1e6, z.text('model'),
                      '' if all(lines.values()) else ' (not: %s)' % ' '.join(k for k, v in lines.items() if not v)))


def check_tree(path, bid):
    b = BOARDS[bid]
    root = load(path)
    print('%s: the lines of board %s' % (os.path.basename(path), bid))
    if b['kind'] == 'motor':
        for k, v in motor_lines(root, b).items():
            check(v, '%s as board %s has it' % (k, bid))
        return
    check(rail_on(root.at(b['rail']), b), '%s: %s at %.1f V, always on' % (b['rail'], b['name'], b['uv'] / 1e6))
    check(root.text('model') == b['model'], 'model "%s"' % root.text('model'))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--base')
    ap.add_argument('--fdtoverlay', default='fdtoverlay')
    ap.add_argument('--dtc', default='dtc')
    ap.add_argument('--tree')
    ap.add_argument('--board', choices=sorted(BOARDS))
    a = ap.parse_args()
    global DTC
    DTC = a.dtc
    if a.tree:
        check_tree(a.tree, a.board or 'r36xx')
    else:
        for bid, b in sorted(BOARDS.items()):
            check_overlay(bid, b)
        if a.base:
            for bid, b in sorted(BOARDS.items()):
                check_applied(bid, b, a.base, a.fdtoverlay)
        else:
            check_source()
            check_wiring()
    if cc.failed:
        print('r36s-board-check: %d failed' % len(cc.failed))
        sys.exit(1)
    print('r36s-board-check: all held')


if __name__ == '__main__':
    main()
