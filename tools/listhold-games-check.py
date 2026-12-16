#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""check-listhold-games: the game lists held go faster the longer Up is
held, on the clock every list has (DESIGN.md 11.3, src/keyrepeat.h), in the
real launcher in desk mode's dummy window (src/device/desk.h), driven over
its control socket.

Up held past REPEAT_FASTEST_MS on a shelf's List, on its Grid's rows, on
the home's Grid and on MENU > System > Storage's list: desk's `state` says
its repeats come every REPEAT_FASTEST_RATE_MS, a list's top pace, and the
cursor walked a row at a time to the first and stopped there. On the cover
row and the home's Spotlight, where Up jumps a letter or a group along a
row that goes round, the one pace: every REPEAT_RATE_MS however long it is
held (in_repeat_even).

The pace is read off the launcher's own clock (desk's `every`), never
timed here: a slow runner draws fewer frames in the hold, and its repeats
still come on the pace of the time held. The curve itself, frame by frame,
is check-listhold's.

build-native/zyperos must be built (make native)."""
import importlib.util
import re
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


SK = module('shelfkeys', ROOT / 'tools/shelfkeys-check.py')
H = SK.H
ask, tap, until, settle = H.ask, H.tap, H.until, H.settle
KR = (ROOT / 'src/keyrepeat.h').read_text()


def define(name):
    return int(re.search(rf'#define {name}\s+(\d+)', KR).group(1))


ONE_PACE = define('REPEAT_RATE_MS')
TOP_PACE = define('REPEAT_FASTEST_RATE_MS')
TOP_AT = define('REPEAT_FASTEST_MS')
fails = []


def check(ok, what):
    print(('ok   ' if ok else 'FAIL ') + what)
    if not ok:
        fails.append(what)


def held(sock, button='up', to=None):
    """`button` held past REPEAT_FASTEST_MS, and a few frames drawn after,
    so repeats came on the pace of that time; desk's `state` then, and
    every cursor drawn while it was held. With `to`, held on until the
    cursor is there and a few frames more: a repeat comes at most once a
    frame, and on a busy runner the frames come slower than a list's top
    pace, so a hold of that time alone ended short of the first (19 to 2
    of 20 games, a preflight's Mac half, where the pace's own steps are
    over 40). Every `state` empties the trail, so each one's is kept"""
    ask(sock, 'state')                        # empties the trail
    ask(sock, f'press {button}')
    time.sleep((TOP_AT + 400) / 1000)
    ask(sock, 'wait-frames 3', timeout=60)
    st = ask(sock, 'state')
    walked = st.get('trail', [])
    if to is not None and st.get('cursor') != to:
        def step():
            s = ask(sock, 'state')
            walked.extend(s.get('trail', []))
            return s.get('cursor')
        until(step, lambda c: c == to, 30.0)
        ask(sock, 'wait-frames 3', timeout=60)
        walked.extend(ask(sock, 'state').get('trail', []))
    ask(sock, f'release {button}')
    time.sleep(0.15)
    st['walked'] = walked
    return st


def walked_by(st, start, step, end):
    """The cursors drawn went from `start` by `step` to `end` and stayed"""
    seen = [start] + [c for c in st['walked']]
    seen = [c for i, c in enumerate(seen) if i == 0 or c != seen[i - 1]]
    return seen[-1] == end and all(b - a == step for a, b in zip(seen, seen[1:])), seen


def shelf(tmp, view):
    got = SK.run(tmp, view, f'hold-{view}')
    if not got:
        return
    sock, p, log = got
    try:
        n = SK.N
        if view == 'covers':
            st = held(sock)
            check(st['every'][0] == ONE_PACE,
                  f'cover row: Up held jumps a letter at the one pace ({st["every"][0]} ms, '
                  f'{ONE_PACE} the one pace)')
            return
        # A press goes round to the last game (Up on the list, Left on the
        # grid, whose Up stops at its top row); held from there, Up walks
        # back up
        tap(sock, 'up' if view == 'list' else 'left')
        c = until(lambda: SK.cursor(sock), lambda c: c == n - 1, 5.0)
        settle(sock)
        st = held(sock, to=0 if view == 'list' else None)
        check(st['every'][0] == TOP_PACE,
              f'{view}: Up held past {TOP_AT} ms repeats every {TOP_PACE} ms, a list\'s top pace '
              f'({st["every"][0]} ms)')
        if view == 'list':
            ok, seen = walked_by(st, c, -1, 0)
            check(ok, f'list: it walked a game at a time to the first and stopped there ({seen})')
        else:
            seen = [c] + st['walked']
            steps = {a - b for a, b in zip(seen, seen[1:])}
            ok = c == n - 1 and len(seen) > 2 and len(steps) == 1 and seen[-1] < next(iter(steps))
            check(ok, f'grid: it walked up a row at a time to the top row and stopped there ({seen})')
    finally:
        SK.stop(sock, p, log)


def home(tmp):
    """The home with 12 systems: its Grid, then Spotlight"""
    import os
    import subprocess
    base = tmp / 'home'
    env = H.card(base, 12)
    # Games of some size, so each system is a row of Storage's list
    for f in (base / 'Roms').rglob('Example.*'):
        f.write_bytes(b'\0' * 65536)
    sock = Path(tempfile.gettempdir()) / f'zyperos-listhold-{os.getpid()}.sock'
    env.update(SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', ZYPEROS_DESK_FORCE='1',
               ZYPEROS_DESK_SOCK=str(sock), ZYPEROS_FLAG_DIR=str(tmp / 'home-flags'),
               ZYPEROS_CTL_DIR=str(tmp / 'home-ctl'))
    (tmp / 'home-flags').mkdir()
    env.pop('ZYPEROS_HEADLESS', None)
    log = open(tmp / 'home.log', 'w')
    p = subprocess.Popen([str(SK.BINARY), '--device', 'pixel2'], env=env, stdout=log, stderr=subprocess.STDOUT)
    try:
        for _ in range(200):
            if sock.exists() or p.poll() is not None:
                break
            time.sleep(0.05)
        check(sock.exists(), 'home: the control socket is up')
        if not sock.exists():
            print((tmp / 'home.log').read_text()[-2000:])
            return
        until(lambda: ask(sock, 'state').get('screen'), lambda s: s == 'systems', 10.0)
        settle(sock)
        # The Grid's last system, then Up held: its rows to the first
        tap(sock, 'left')
        c = until(lambda: ask(sock, 'state')['cursor'], lambda c: c == 11, 5.0)
        settle(sock)
        st = held(sock)
        check(st['every'][0] == TOP_PACE,
              f'home Grid: Up held past {TOP_AT} ms repeats every {TOP_PACE} ms ({st["every"][0]} ms)')
        check(bool(st['walked']) and st['walked'][-1] < c, f'home Grid: it walked up its rows ({[c] + st["walked"]})')
        # START: Spotlight, whose Up jumps a group along the row
        tap(sock, 'start')
        settle(sock)
        st = held(sock)
        check(st['every'][0] == ONE_PACE,
              f'home Spotlight: Up held jumps a group at the one pace ({st["every"][0]} ms)')
        # START twice more, back to the Grid the check began on
        tap(sock, 'start')
        settle(sock)
        tap(sock, 'start')
        settle(sock)
        storage(sock, p, tmp / 'home.log')
    finally:
        try:
            ask(sock, 'quit')
            p.wait(timeout=10)
        except Exception:
            pass
        if p.poll() is None:
            p.kill()
            p.wait()
        log.close()
        if sock.exists():
            sock.unlink()


def storage(sock, proc, logpath):
    """MENU > System > Storage, its list held"""
    dw = module('deskwalk', ROOT / 'tools/deskwalk.py')
    w = dw.Walk(sock, proc, logpath)
    ok = w.step('menu', None) and dw.until(lambda: w.state().get('screen', '') != '')
    for _ in range(8):
        if not ok or w.at('System'):
            break
        w.step('r1', None)
    ok = ok and w.at('System') and w.to('down', 'Storage', 'System', most=24)
    check(ok, 'MENU > System, on Storage')
    if not ok:
        return
    tap(sock, 'a')
    # The list, once the walk of the card has rows under the cursor
    ok = dw.until(lambda: w.state().get('cursor', -1) >= 0 and w.state().get('screen') == 'Storage', 20)
    check(ok, f'Storage open, on its list ({w.state().get("screen")}, {w.state().get("cursor")})')
    if not ok:
        return
    tap(sock, 'up')
    settle(sock)
    c = ask(sock, 'state')['cursor']
    st = held(sock, to=0)
    check(st['every'][0] == TOP_PACE,
          f'Storage: Up held past {TOP_AT} ms repeats every {TOP_PACE} ms, a row at a time '
          f'({st["every"][0]} ms)')
    ok, seen = walked_by(st, c, -1, 0)
    check(c > 3 and ok, f'Storage: it walked a row at a time to the first and stopped there ({seen})')


def main():
    if not SK.BINARY.is_file():
        print('check-listhold-games: build-native/zyperos missing (make native)')
        return 1
    with tempfile.TemporaryDirectory(prefix='zyperos-listhold-') as t:
        tmp = Path(t)
        for view in ('list', 'grid', 'covers'):
            shelf(tmp, view)
        home(tmp)
    if fails:
        print(f'listhold-games: {len(fails)} failed')
        return 1
    print('listhold-games: ok')
    return 0


if __name__ == '__main__':
    sys.exit(main())
