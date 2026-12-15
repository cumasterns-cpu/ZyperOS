#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""check-lstick-tab: Left Stick as D-pad is a row of a game's Controls tab
(DESIGN.md 11.76, src/lstick.h), not of MENU > System: on 2026-12-04, after
playing with it on my R36S, I made it a game's choice, for this game or
every game of its system, On from the start.

The real launcher (build-native/zyperos, make native) in desk mode's dummy
window, as check-ingame-colors runs it, on the README's demonstration card,
with a Diatom of the check's own on the resident's socket (src/resident.c):
a game a power-off left running, so the start goes straight back into it
with the menu up, its RUN line kept. Then:
  - as every handheld in config/handhelds, a Game Boy game: RUN says the
    panel's lit height, panel_h_um= its profile's screen.active_h_mm in
    micrometres, which Diatom draws the launcher's units over the game
    with (src/canvasfit.h: the R36S's image runs on an R36S Plus, the
    Brick's on a Brick Pro, and the panel alone does not say its glass);
  - as every handheld in config/handhelds whose profile has a left stick
    (the R36S and the Smart Pro; desk's `stick l` answered), a Game Boy
    game (a system whose
    controllers had no stick, config/systems.cfg's lstick| lines): RUN says
    lstick=dpad, as it ships; R1, R1, the Controls tab: Left Stick as D-pad
    right under Applies To; Right on it keeps This Game's Off
    (lstick.GB.<file>) and tells the paused game at once (SETLSTICK
    lstick=off); Left puts it back On, the key gone, SETLSTICK lstick=dpad;
    Applies To turned to the system, Right keeps the system's Off
    (lstick.GB), and the game, with none of its own, is told so; B: the
    game goes on;
  - as the R36S, an N64 game (its games read the stick): no row, and RUN
    says no lstick;
  - as every other handheld (the Pixel 2 and the Brick), which have no left
    stick: no row, and RUN says no lstick;
  - as the R36S, a card whose handheld turned the old MENU > System row Off
    (lstick.dpad off in the device's database): RUN says no lstick, and
    Right on the row keeps This Game's On (lstick.GB.<file> on), which only
    an Off row turns to: the Off carries over;
  - as every handheld, MENU > System from the home: Hotkeys and Power
    Button there, no Left Stick as D-pad (nor on any other row of the tab);
  - as the R36S, the menu over your PICO-8 (--port-menu PICO8 CART): its
    Controls tab has the row under Applies To; Right keeps the cart's Off
    (lstick.PICO8.<cart>); B asks to start the cart again (PICO-8 reads it
    as it starts), and Later writes the pads' lines with no left stick.
Every wait is for an event, never a time or a count of frames
(tools/deskwalk.py): the panel a key lands on, as desk's `state` says it, a
setting, a line the stand-in Diatom was sent, or the launcher's end.

    python3 tools/lstick-tab-check.py          (make check-lstick-tab, after make native)
    python3 tools/lstick-tab-check.py --binary PATH    another launcher's walk
"""
import argparse
import importlib.machinery
import importlib.util
import os
import re
import shutil
import socket
import sqlite3
from contextlib import closing
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from handhelds import ids  # noqa: E402
ROW = 'Left Stick as D-pad'
RESTART_Q = 'Start Cart Again'
fails = []


def check(ok, what):
    print(f'  {"ok  " if ok else "FAIL"} {what}')
    if not ok:
        fails.append(what)


def module(name, path):
    loader = importlib.machinery.SourceFileLoader(name, str(path))
    spec = importlib.util.spec_from_loader(name, loader)
    mod = importlib.util.module_from_spec(spec)
    loader.exec_module(mod)
    return mod


dw = module('deskwalk', ROOT / 'tools/deskwalk.py')


class Diatom:
    """The resident emulator's side of its socket, as check-ingame-colors's:
    READY to a connection, RUNNING to RUN, PAUSED to PAUSE, RUNNING to
    RESUME, EXIT to STOP. Every line it was sent is kept, in `lines`."""

    def __init__(self, path):
        self.lines = []
        self.srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.srv.bind(str(path))
        self.srv.listen(4)
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        while True:
            try:
                c, _ = self.srv.accept()
            except OSError:
                return
            threading.Thread(target=self.talk, args=(c,), daemon=True).start()

    def talk(self, c):
        answers = {'RUN': b'RUNNING\n', 'PAUSE': b'PAUSED\n', 'RESUME': b'RUNNING\n',
                   'STOP': b'EXIT\treason=user\n'}
        buf = b''
        try:
            c.sendall(b'READY\n')
            while True:
                got = c.recv(4096)
                if not got:
                    return
                buf += got
                while b'\n' in buf:
                    line, buf = buf.split(b'\n', 1)
                    text = line.decode(errors='replace')
                    self.lines.append(text)
                    if text.split('\t')[0] in answers:
                        c.sendall(answers[text.split('\t')[0]])
        except OSError:
            return
        finally:
            c.close()

    def words(self):
        return [line.split('\t')[0] for line in self.lines]

    def run(self):
        """The RUN line's keys, as a set of key=value"""
        for line in self.lines:
            if line.startswith('RUN\t'):
                return set(line.split('\t')[1:])
        return set()

    def close(self):
        self.srv.close()


def setting(db, key):
    """A key of a card's database, None when it is not there"""
    if not db.exists():
        return None
    with closing(sqlite3.connect(db)) as c, c:
        row = c.execute('SELECT value FROM settings WHERE key = ?', (key,)).fetchone()
    return row[0] if row else None


def put(db, key, value):
    with closing(sqlite3.connect(db)) as c, c:
        c.execute('INSERT OR REPLACE INTO settings (key, value) VALUES (?, ?)', (key, value))


def left_running(card, tag, folder, game):
    """The game on the card, and what POWER in it leaves (power_off): its
    marker, asked-for off, and its auto state"""
    rom = card / 'Roms' / folder / game
    rom.parent.mkdir(parents=True, exist_ok=True)
    rom.write_bytes(bytes(32768))
    state = card / 'shared/.zyperos' / folder / f'{game}.auto.state'
    state.parent.mkdir(parents=True, exist_ok=True)
    state.write_bytes(b'state')
    (card / 'ZyperOS/.playing').write_text(f'{tag}\n{game}\noff\n')


class Start:
    """One launcher on `card` as `device`, desk mode, with a stand-in Diatom"""

    def __init__(self, binary, desk, tmp, card, device, name, args=()):
        self.sock = Path(tempfile.gettempdir()) / f'zyperos-lstick-{os.getpid()}-{name}.sock'
        dsock = Path(tempfile.gettempdir()) / f'zyperos-lstick-{os.getpid()}-{name}-d.sock'
        self.flags = tmp / f'{name}-flags'
        self.flags.mkdir(exist_ok=True)
        for f in (self.sock, dsock):
            if f.exists():
                f.unlink()
        self.paths = (self.sock, dsock)
        env = desk.card_env(card, None)
        env.update(SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', ZYPEROS_DESK_FORCE='1',
                   ZYPEROS_DESK_SOCK=str(self.sock), ZYPEROS_FLAG_DIR=str(self.flags),
                   ZYPEROS_CTL_DIR=str(tmp / f'{name}-ctl'), ZYPEROS_DIATOM_SOCKET=str(dsock),
                   ZYPEROS_DIATOM_PIDFILE=str(tmp / f'{name}-diatom.pid'))
        env.pop('ZYPEROS_HEADLESS', None)
        self.diatom = Diatom(dsock)
        self.log = tmp / f'{name}.log'
        self.out = open(self.log, 'w')
        self.proc = subprocess.Popen([str(binary)] + list(args) + ['--device', device], env=env,
                                     stdout=self.out, stderr=subprocess.STDOUT)
        self.walk = dw.Walk(self.sock, self.proc, self.log)

    def paused(self):
        """The start went back into the game, its menu up"""
        return dw.until(lambda: (self.sock.exists() and 'PAUSE' in self.diatom.words()) or
                        self.proc.poll() is not None) and 'PAUSE' in self.diatom.words() and \
            self.walk.up('Game')

    def told(self, line):
        """The stand-in Diatom was sent `line`"""
        return dw.until(lambda: line in self.diatom.lines, 10)

    def stop(self):
        if self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait()
        self.out.close()
        self.diatom.close()
        for f in self.paths:
            if f.exists():
                f.unlink()


def controls(w):
    """R1, R1 from the Game tab: the Controls tab, and its rows from the
    top (Applies To first)"""
    ok = w.step('r1', 'Display') and w.step('r1', 'Controls', 'Applies To')
    return w.rows() if ok else []


def lit_um(device):
    """The handheld's lit height in micrometres, as its profile writes it
    (src/device/<id>_profile.c's screen.active_h_mm)"""
    text = (ROOT / 'src' / 'device' / f'{device}_profile.c').read_text(encoding='utf-8')
    m = re.search(r'\.active_h_mm\s*=\s*([0-9]+(?:\.[0-9]+)?)f?\b', text)
    return round(float(m.group(1)) * 1000) if m else None


def left_stick(s):
    """Whether the handheld the launcher runs as has a left stick, as its
    profile says (desk's `stick l` is answered where it has one, as
    src/lstick.c's lstick_here reads it); 0 0 leaves it where it rests"""
    return bool(dw.ask(s.sock, 'stick l 0 0').get('ok'))


def game_walk(binary, desk, tmp, base, device):
    """A Game Boy game's Controls tab as `device`"""
    card = tmp / f'gb-{device}'
    shutil.copytree(base, card, symlinks=True)
    game = 'Lstick Test.gb'
    left_running(card, 'GB', 'Game Boy', game)
    lib = card / 'shared/.zyperos/library.db'
    s = Start(binary, desk, tmp, card, device, f'gb-{device}')
    name = f'{device}, a Game Boy game'
    try:
        if not s.paused():
            check(False, f'{name}: the start goes back into the game, the menu up')
            return
        here = left_stick(s)
        run = s.diatom.run()
        um = lit_um(device)
        check(um is not None and f'panel_h_um={um}' in run,
              f'{name}: RUN says its glass, panel_h_um={um} '
              f'({sorted(k for k in run if k.startswith("panel"))})')
        if here:
            check('lstick=dpad' in run, f'{name}: RUN says lstick=dpad, On as it ships ({sorted(run)})')
        else:
            check(not any(k.startswith('lstick') for k in run),
                  f'{name}: no left stick, RUN says no lstick ({sorted(run)})')
        w = s.walk
        rows = controls(w)
        if not here:
            check(rows and ROW not in rows, f'{name}: no left stick, no {ROW} row ({rows})')
            return
        check(rows[:2] == ['Applies To', ROW], f'{name}: the Controls tab: {ROW} right under Applies To ({rows})')
        check(w.to('down', ROW, 'Controls'), f'{name}: the cursor on it')
        w.press('right')
        check(dw.until(lambda: setting(lib, f'lstick.GB.{game}') == 'off', 10),
              f'{name}: Right keeps This Game\'s Off ({setting(lib, f"lstick.GB.{game}")})')
        check(s.told('SETLSTICK\tlstick=off'), f'{name}: and tells the paused game at once (SETLSTICK lstick=off)')
        n = len(s.diatom.lines)
        w.press('left')
        check(dw.until(lambda: setting(lib, f'lstick.GB.{game}') is None, 10),
              f'{name}: Left puts it back On, what it falls back to: the key goes')
        check(dw.until(lambda: 'SETLSTICK\tlstick=dpad' in s.diatom.lines[n:], 10),
              f'{name}: SETLSTICK lstick=dpad ({s.diatom.lines[n:]})')
        check(w.to('up', 'Applies To', 'Controls'), f'{name}: up to Applies To')
        w.press('right')
        check(w.to('down', ROW, 'Controls'), f'{name}: Applies To the system, and down to the row')
        n = len(s.diatom.lines)
        w.press('right')
        check(dw.until(lambda: setting(lib, 'lstick.GB') == 'off', 10) and
              setting(lib, f'lstick.GB.{game}') is None,
              f'{name}: Right keeps the system\'s Off (lstick.GB {setting(lib, "lstick.GB")}), not the game\'s')
        check(dw.until(lambda: 'SETLSTICK\tlstick=off' in s.diatom.lines[n:], 10),
              f'{name}: the game, with none of its own, is told Off ({s.diatom.lines[n:]})')
        w.press('b')
        dw.until(lambda: 'RESUME' in s.diatom.words(), 10)
        check('RESUME' in s.diatom.words(), f'{name}: B: the menu closes and the game goes on')
    except OSError as e:
        check(False, f'{name}: the launcher answered its socket ({e})')
    finally:
        s.stop()


def n64_walk(binary, desk, tmp, base):
    """An N64 game's Controls tab as the R36S: no row"""
    card = tmp / 'n64-r36s'
    shutil.copytree(base, card, symlinks=True)
    left_running(card, 'N64', 'Nintendo 64', 'Lstick Test.z64')
    s = Start(binary, desk, tmp, card, 'r36s', 'n64-r36s')
    name = 'r36s, an N64 game'
    try:
        if not s.paused():
            check(False, f'{name}: the start goes back into the game, the menu up')
            return
        run = s.diatom.run()
        check(not any(k.startswith('lstick') for k in run), f'{name}: RUN says no lstick ({sorted(run)})')
        rows = controls(s.walk)
        check(rows and 'D-pad as Stick' in rows and ROW not in rows,
              f'{name}: its games read the stick: D-pad as Stick, no {ROW} row ({rows})')
    finally:
        s.stop()


def moved_walk(binary, desk, tmp, base):
    """The old MENU > System row turned Off on this handheld: its Off kept"""
    card = tmp / 'moved-r36s'
    shutil.copytree(base, card, symlinks=True)
    game = 'Lstick Test.gb'
    left_running(card, 'GB', 'Game Boy', game)
    put(card / 'userdata/zyperos.db', 'lstick.dpad', 'off')
    lib = card / 'shared/.zyperos/library.db'
    s = Start(binary, desk, tmp, card, 'r36s', 'moved-r36s')
    name = 'r36s, the old MENU > System row Off'
    try:
        if not s.paused():
            check(False, f'{name}: the start goes back into the game, the menu up')
            return
        run = s.diatom.run()
        check(not any(k.startswith('lstick') for k in run), f'{name}: RUN says no lstick: Off carried over ({sorted(run)})')
        w = s.walk
        rows = controls(w)
        check(ROW in rows and w.to('down', ROW, 'Controls'), f'{name}: the row in the Controls tab ({rows})')
        w.press('right')
        check(dw.until(lambda: setting(lib, f'lstick.GB.{game}') == 'on', 10),
              f'{name}: Right keeps This Game\'s On, so the row said Off ({setting(lib, f"lstick.GB.{game}")})')
        check(s.told('SETLSTICK\tlstick=dpad'), f'{name}: and the game is told On')
        check(setting(card / 'userdata/zyperos.db', 'lstick.dpad') == 'off',
              f'{name}: the old key left as it was, for the other games')
    finally:
        s.stop()


def system_walk(binary, desk, tmp, base, device):
    """MENU > System from the home as `device`: no Left Stick as D-pad"""
    card = tmp / f'menu-{device}'
    shutil.copytree(base, card, symlinks=True)
    s = Start(binary, desk, tmp, card, device, f'menu-{device}')
    name = f'{device}, MENU > System'
    try:
        w = s.walk
        ok = w.up() and w.step('menu', None) and dw.until(lambda: w.state().get('screen', '') != '')
        for _ in range(8):
            if w.at('System'):
                break
            w.step('r1', None)
        rows = w.rows(most=24) if ok and w.at('System') else []
        check('Hotkeys' in rows and 'Power Button' in rows,
              f'{name}: the System tab, its Hotkeys and Power Button ({rows})')
        check(rows and ROW not in rows, f'{name}: no {ROW} row there')
    finally:
        s.stop()


def pico8_walk(binary, desk, tmp, base):
    """The menu over your PICO-8 as portkeys starts it, as the R36S"""
    card = tmp / 'p8-r36s'
    shutil.copytree(base, card, symlinks=True)
    cart = card / 'Roms/PICO-8/celeste.p8'
    cart.parent.mkdir(parents=True, exist_ok=True)
    cart.write_text('pico-8 cartridge\n')
    (card / 'Bios/PICO-8').mkdir(parents=True, exist_ok=True)
    for f in ('pico8_64', 'pico8.dat'):
        (card / 'Bios/PICO-8' / f).write_bytes(b'stand-in')
    (card / 'ZyperOS/pico8').mkdir(parents=True, exist_ok=True)
    (card / 'ZyperOS/pico8/PICO-8.sh').write_text('#!/bin/sh\n')
    lib = card / 'shared/.zyperos/library.db'
    s = Start(binary, desk, tmp, card, 'r36s', 'p8-r36s', ['--port-menu', 'PICO8', str(cart)])
    (s.flags / 'zyperos-port-menu-mem').unlink(missing_ok=True)
    pad = s.flags / 'zyperos-pico8-pad'
    name = 'r36s, over your PICO-8'
    try:
        w = s.walk
        ok = w.up('Game', 'Continue') and w.step('l1', 'Controls', 'Applies To')
        rows = w.rows() if ok else []
        check(rows[:2] == ['Applies To', ROW], f'{name}: L1, the Controls tab: {ROW} under Applies To ({rows})')
        check(w.to('down', ROW, 'Controls'), f'{name}: the cursor on it')
        w.press('right')
        check(dw.until(lambda: setting(lib, 'lstick.PICO8.celeste.p8') == 'off', 10),
              f'{name}: Right keeps the cart\'s Off ({setting(lib, "lstick.PICO8.celeste.p8")})')
        check(w.step('b', RESTART_Q, 'Later'),
              f'{name}: B asks to start the cart again, PICO-8 reading it as it starts, the cursor on Later')
        lines = [x for x in pad.read_text().splitlines() if x] if pad.exists() else []
        check(lines and not any('leftx' in x for x in lines),
              f'{name}: the pads\' lines written with no left stick ({lines})')
        rc = w.ends('a')
        check(rc == 10, f'{name}: Later: the cart goes on ({rc})')
    finally:
        s.stop()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--binary', default=str(ROOT / 'build-native/zyperos'))
    args = ap.parse_args()
    binary = Path(args.binary)
    if not binary.is_file():
        print(f'check-lstick-tab: {binary} missing (make native)')
        return 1
    desk = module('desk', ROOT / 'tools/desk')
    rs = module('readme_shots', ROOT / 'tools/readme-shots.py')
    tmp = Path(tempfile.mkdtemp(prefix='zyperos-lstick-'))
    try:
        base = tmp / 'base'
        rs.demo_card(base, None, {'artwork': {}})
        desk.card_sounds(base)
        subprocess.run([str(binary), '--set', 'tour.done=1'], env=desk.card_env(base, None), check=True,
                       stdout=subprocess.DEVNULL)
        # Every handheld in config/handhelds: the row where its profile
        # has a left stick, none where it has not, and never in MENU > System
        for device in ids():
            print(f'as the {device}, a Game Boy game:')
            game_walk(binary, desk, tmp, base, device)
        print('as the r36s, an N64 game:')
        n64_walk(binary, desk, tmp, base)
        print('as the r36s, the old MENU > System row Off:')
        moved_walk(binary, desk, tmp, base)
        for device in ids():
            print(f'as the {device}, MENU > System:')
            system_walk(binary, desk, tmp, base, device)
        print('as the r36s, over your PICO-8:')
        pico8_walk(binary, desk, tmp, base)
    finally:
        if not fails:
            shutil.rmtree(tmp, ignore_errors=True)
    if fails:
        print(f'check-lstick-tab: {len(fails)} failed (logs in {tmp})')
        return 1
    print('ok: Left Stick as D-pad in a game\'s Controls tab where the system had no stick and the handheld '
          'has a left stick, On as it ships, kept for the game or its system and sent at once; none in '
          'MENU > System; an old Off there carried over')
    return 0


if __name__ == '__main__':
    sys.exit(main())
