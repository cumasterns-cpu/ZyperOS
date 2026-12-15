#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""make check-smartpros-motor: the TrimUI Smart Pro S's rumble motor has power.

The motor runs on PH12 high and PWM0 channel 7 (PK23). TrimUI's own system
buzzes it by PH12 alone (trimui_scened writes gpio236 1, waits 50 ms, writes
0) and holds PH12 low from the start (runtrimui.sh). The kernel's
pwm-vibrator (drivers/input/misc/pwm-vibra.c, Linux 5.15) has one way to
power a motor: its vcc supply, which it enables as an effect starts and
disables as the effect stops. So PH12 is that supply, a fixed regulator on
the line, and nothing else holds the line:

  - the pwm-vibrator on PWM0 channel 7, 50 us, its "enable" PWM, with a
    vcc-supply;
  - that supply a regulator-fixed on PH12, high to run (GPIO_ACTIVE_HIGH and
    enable-active-high: without the second, gpiolib turns the line round
    for a fixed regulator), not on at boot and not always on, so the line is
    low from the start and high only while an effect plays;
  - PH12 named nowhere else: no gpio-hog (one held it low for good, so no
    effect ever ran the motor), and no pmu_acin_usbid_drv on the AXP2202's
    USB supply (TrimUI's tree gives it PH12; the driver drives it high at
    its probe once its gpio supply is on);
  - the kernel has pwm-vibra and fixed regulators built in, and the
    launcher's GPIO page names PH12 as the regulator's.

  smartpros-motor-check.py
      The board's device tree as written (board/smartpros/dts), its kernel
      config and the launcher's GPIO table. Host Python, no device.
  smartpros-motor-check.py --dtb FILE [--dtc PATH]
      The same of a built tree (build-smartpros-kernel.sh runs it on
      smartpros.dtb): the vibrator's supply by its phandle, the line by the
      pin controller's phandle, and no hog on it.
"""
import argparse
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
BOARD = os.path.join(ROOT, 'plastron', 'buildroot', 'board', 'smartpros')
DTS = os.path.join(BOARD, 'dts', 'sun55iw3p1-trimui-smartpros.dts')
DEFCONFIG = os.path.join(BOARD, 'linux', 'smartpros_defconfig')
GPIO_TABLE = os.path.join(ROOT, 'src', 'device', 'smartpros_gpio.h')
# PH12: port H (7), pin 12, Allwinner's number 7 x 32 + 12
PORT, PIN, NUMBER = 7, 12, 236

failed = []


def check(ok, what):
    print(('  ok   ' if ok else '  FAIL ') + what)
    if not ok:
        failed.append(what)
    return ok


def uncommented(text):
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


def block_at(text, at):
    """The body between the brace at or after `at` and its match"""
    i = text.index('{', at)
    depth = 0
    for j in range(i, len(text)):
        if text[j] == '{':
            depth += 1
        elif text[j] == '}':
            depth -= 1
            if depth == 0:
                return text[i + 1:j]
    return ''


def labelled(text, label):
    """The body of the node `label: name { ... }`, or None"""
    m = re.search(r'(^|[\s;{])%s:\s*[\w@,.-]+\s*\{' % re.escape(label), text)
    return block_at(text, m.end() - 1) if m else None


def own(body):
    """A node's own properties: its body without its children's"""
    out, depth = [], 0
    for ch in body:
        if ch == '{':
            depth += 1
        elif ch == '}':
            depth -= 1
        elif depth == 0:
            out.append(ch)
    return ''.join(out)


def prop(body, name):
    """A property's value as written (None when absent, '' for a flag)"""
    m = re.search(r'(^|[\s;])%s\s*(=\s*([^;]*))?;' % re.escape(name), own(body))
    if not m:
        return None
    return ' '.join((m.group(3) or '').split())


def check_source():
    print('the board\'s device tree (%s)' % os.path.relpath(DTS, ROOT))
    with open(DTS) as f:
        text = uncommented(f.read())
    vib = labelled(text, 'pwm_vibrator')
    if not check(vib is not None and prop(vib, 'compatible') == '"pwm-vibrator"', 'a pwm-vibrator, pwm_vibrator'):
        return
    check(prop(vib, 'status') in (None, '"okay"'), 'the vibrator on')
    check(prop(vib, 'pwms') == '<&pwm0 7 50000 0>' and prop(vib, 'pwm-names') == '"enable"',
          'its "enable" PWM: PWM0 channel 7, 50 us, normal')
    ch7 = re.search(r'&pwm0_7\s*\{', text)
    check(ch7 is not None and prop(block_at(text, ch7.end() - 1), 'status') == '"okay"', 'PWM0 channel 7 on (PK23)')
    supply = re.fullmatch(r'<&(\w+)>', prop(vib, 'vcc-supply') or '')
    if not check(supply is not None, 'the vibrator has a vcc-supply, its motor\'s power'):
        return
    reg = labelled(text, supply.group(1))
    if not check(reg is not None and prop(reg, 'compatible') == '"regulator-fixed"',
                 'its supply %s a fixed regulator' % supply.group(1)):
        return
    check(prop(reg, 'gpio') == '<&pio PH %d GPIO_ACTIVE_HIGH>' % PIN, 'the regulator on PH%d, high to run' % PIN)
    check(prop(reg, 'enable-active-high') == '', 'enable-active-high, so gpiolib keeps the line high to run')
    check(prop(reg, 'regulator-boot-on') is None and prop(reg, 'regulator-always-on') is None,
          'not on at boot, not always on: PH%d low until an effect plays' % PIN)
    check(prop(reg, 'status') in (None, '"okay"'), 'the regulator on')
    names = re.findall(r'\bPH\s+%d\b|"PH%d"' % (PIN, PIN), text)
    check(len(names) == 1, 'PH%d named once in the tree, by the regulator (named %d times)' % (PIN, len(names)))
    check('pmu_acin_usbid_drv' not in text, 'no pmu_acin_usbid_drv on the AXP2202\'s USB supply')

    print('the kernel (%s)' % os.path.relpath(DEFCONFIG, ROOT))
    with open(DEFCONFIG) as f:
        cfg = set(f.read().split())
    for opt in ('CONFIG_INPUT_PWM_VIBRA=y', 'CONFIG_REGULATOR_FIXED_VOLTAGE=y'):
        check(opt in cfg, opt)

    print('the launcher (%s)' % os.path.relpath(GPIO_TABLE, ROOT))
    with open(GPIO_TABLE) as f:
        rows = re.findall(r'\{\s*%d,\s*"PH%d",\s*"([^"]*)",\s*(\w+),\s*(true|false),[^}]*"([^"]*)",\s*\w+\s*\}'
                          % (NUMBER, PIN), f.read())
    check(rows == [('vcc-vibrator', 'DEV_GPIO_POWER', 'true', 'regulator-fixed')],
          'its GPIO page: PH%d an output, the power, vcc-vibrator, held by regulator-fixed' % PIN)


# ---- a built tree, as dtc writes it out ----

def parse_dts_out(text):
    """dtc -O dts's text as nodes: {path: {prop: value}}"""
    nodes, stack = {}, []
    for raw in text.splitlines():
        line = raw.strip()
        if not line or line.startswith('/dts-v1/') or line.startswith('/memreserve/'):
            continue
        m = re.fullmatch(r'(?:[\w-]+:\s*)?([^\s{]+)\s*\{', line)
        if m:
            name = m.group(1)
            path = '/' if name == '/' else (stack[-1].rstrip('/') + '/' + name)
            stack.append(path)
            nodes[path] = {}
            continue
        if line == '};':
            stack.pop()
            continue
        m = re.fullmatch(r'([^\s=]+)(?:\s*=\s*(.*))?;', line)
        if m and stack:
            nodes[stack[-1]][m.group(1)] = ' '.join((m.group(2) or '').split())
    return nodes


def cells(value):
    m = re.fullmatch(r'<([^>]*)>', value or '')
    return [int(x, 0) for x in m.group(1).split()] if m else None


def check_dtb(path, dtc):
    print('the built tree %s' % path)
    out = subprocess.run([dtc, '-q', '-I', 'dtb', '-O', 'dts', path], capture_output=True, text=True)
    if not check(out.returncode == 0, 'dtc reads it'):
        return
    nodes = parse_dts_out(out.stdout)
    by_phandle = {cells(p['phandle'])[0]: n for n, p in nodes.items() if 'phandle' in p}
    vibs = [n for n, p in nodes.items() if p.get('compatible') == '"pwm-vibrator"' and p.get('status', '"okay"') == '"okay"']
    if not check(len(vibs) == 1, 'one pwm-vibrator on (%s)' % ' '.join(vibs)):
        return
    vib = nodes[vibs[0]]
    pio = [n for n, p in nodes.items() if p.get('compatible') == '"allwinner,sun55iw3-pinctrl"']
    if not check(len(pio) == 1 and 'phandle' in nodes[pio[0]], 'the pin controller (allwinner,sun55iw3-pinctrl)'):
        return
    pio_ph = cells(nodes[pio[0]]['phandle'])[0]
    pwm = cells(vib.get('pwms'))
    check(pwm is not None and pwm[1:] == [7, 50000, 0] and vib.get('pwm-names') == '"enable"',
          'its "enable" PWM: channel 7, 50 us, normal')
    sup = cells(vib.get('vcc-supply'))
    reg_path = by_phandle.get(sup[0]) if sup else None
    if not check(reg_path is not None, 'the vibrator has a vcc-supply'):
        return
    reg = nodes[reg_path]
    check(reg.get('compatible') == '"regulator-fixed"' and reg.get('status', '"okay"') == '"okay"',
          'its supply %s a fixed regulator, on' % reg_path)
    check(cells(reg.get('gpio')) == [pio_ph, PORT, PIN, 0], 'the regulator on PH%d (the pin controller, %d %d), high to run'
          % (PIN, PORT, PIN))
    check('enable-active-high' in reg and 'regulator-boot-on' not in reg and 'regulator-always-on' not in reg,
          'enable-active-high, not on at boot, not always on')
    # Every other user of the line: a property naming the pin controller
    # and PH12, or a hog under it
    others = []
    for n, p in nodes.items():
        for k, v in p.items():
            c = cells(v)
            if n == reg_path and k == 'gpio':
                continue
            if c and any(c[i:i + 3] == [pio_ph, PORT, PIN] for i in range(len(c) - 2)):
                others.append('%s:%s' % (n, k))
        if 'gpio-hog' in p and n.startswith(pio[0] + '/'):
            c = cells(p.get('gpios'))
            if c and any(c[i:i + 2] == [PORT, PIN] for i in range(0, len(c) - 1, 3)):
                others.append('%s (a hog)' % n)
    check(not others, 'PH%d held by nothing else%s' % (PIN, (': ' + ', '.join(others)) if others else ''))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dtb')
    ap.add_argument('--dtc', default='dtc')
    a = ap.parse_args()
    if a.dtb:
        check_dtb(a.dtb, a.dtc)
    else:
        check_source()
    if failed:
        print('smartpros-motor-check: %d failed' % len(failed))
        sys.exit(1)
    print('smartpros-motor-check: all held')


if __name__ == '__main__':
    main()
