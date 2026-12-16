#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""check-card2-walk: a second card in the real launcher (DESIGN.md "A second
card", src/card2_shelf.h), as my picks in the second card lab have it
(2026-12-10): one library, the card's name in the details, grey when out,
asked once.

The real launcher (build-native/zyperos, make native) in desk mode's dummy
window as the R36S, whose profile has two card slots, on the README's
demonstration card. cardslot is a state file of the walk's own
(ZYPEROS_CARDSLOT_STATE) and the mounted card a folder (ZYPEROS_CARD2), as
ROCKNIX leaves one: roms/gba with two games of its own and one the system
card has too, and roms/gbc, a system the system card has no game for.
Then:
  - the card in at the start: the question over the home, "A second card is
    in TF2", the cursor on Add Its Games; A: "3 games joined from the second
    card", and the home has the Game Boy Color, the second card's alone;
  - on the GBA shelf, the second card's games, named as its gamelist.xml
    names them; X on one: the details' Card row says Second Card; the game
    on both cards is there once;
  - the state file says "absent": "Second card out", its games stay, grey:
    A on one is refused, "Put the second card back in TF2", A's word "Play
    (card out)", and the Card row "Second Card (out)";
  - the state file mounted again: "Second card back: its games are in",
    and under it "Next time, put it in with the handheld off.", which the
    card in at the start never got;
  - the state file "repairing" (the repair Storage asks for): its games
    grey, nothing said; mounted again: read again, nothing said;
  - a start with the card out: no Game Boy Color on the home, the GBA shelf
    without the second card's games, no question;
  - a start with the card in: "Second card ready: 3 games joined", asked no
    more; with the place left on the Game Boy Color (the second card's own
    shelf, not on the home until its games join), the home goes there as
    they join, unless the player moved first;
  - a power-off in a game the second card alone has: the next start, its
    card read after the home, goes back into it once its games join; with
    no card in, nothing starts and the record stays for the next start; a
    game on neither card: its record cleared once the card's games join;
  - another card (a new serial), Not Now: "Not now: Storage can add it
    later", none of its games, and no question at the next start;
  - a card with an OpenBOR game (run as a program: a port's request), and
    one with a PICO-8 cart, each joined, then the game a FIFO and the cart a
    link to the system card, as an ext4 card can have them: A on each is
    refused, "couldn't start it", before any way it starts;
  - a card with a port beside its folder (PortMaster's layout, its
    port.json there) and PortMaster's script another system left: the port
    joins the Ports shelf and the script does not; Delete Game on it asks,
    its folders found on its own card; A starts its script there;
  - as the Pixel 2, whose profile has one slot, with the same card in the
    same state: nothing of it at all;
  - as the R36S on a system older than its ZyperOS folder, whose "has" line
    names no cardslot (ZYPEROS_SYSTEM_FILE stands for /etc/zyperos/system,
    which names it in every walk above), a new card in: nothing of it at all
    either (card2_offered).
Every wait is for an event, never a time or a count of frames
(tools/deskwalk.py): the panel a key lands on, as desk's `state` says it, a
string drawn, or a line of the launcher's log.

    python3 tools/card2-walk-check.py          (make check-card2-walk, after make native)
    python3 tools/card2-walk-check.py --binary PATH    another launcher's walk
"""
import argparse
import importlib.machinery
import importlib.util
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import deskwalk as dw  # noqa: E402

ASK = 'A second card is in TF2'
# The line for a card put in while the handheld runs, its first line as the
# pill breaks it
PUT_IN = 'Next time, put it in'
SERIAL, OTHER = '1A2B-3C4D', '9F9F-0000'
MINE = ['Lumen Drift (USA).gba', 'Moss Garden (World).gba']
fails = []


def check(ok, what):
    print(('  ok   ' if ok else '  FAIL ') + what)
    if not ok:
        fails.append(what)


def module(name, path):
    loader = importlib.machinery.SourceFileLoader(name, str(path))
    spec = importlib.util.spec_from_loader(name, loader)
    m = importlib.util.module_from_spec(spec)
    loader.exec_module(m)
    return m


def mounted(serial):
    return (f'seq 1\nstate mounted\nslot TF2\ndisk mmcblk1\ndev /dev/mmcblk1p1\nfs exfat\nkind exFAT\n'
            f'label GAMES\nserial {serial}\nsize 255870000000\n')


class Start:
    """One launcher on the card, as `device`, its walk and its log"""

    def __init__(self, binary, env, tmp, device, name):
        self.sock = Path(tempfile.gettempdir()) / f'zyc2-{os.getpid()}-{name}.sock'
        self.sock.unlink(missing_ok=True)
        # Desk mode in SDL's dummy window, as every desk mode check runs it:
        # no window or sound on the computer, desk mode on anyway (src/device/desk.c)
        e = dict(env, ZYPEROS_DESK_SOCK=str(self.sock), SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
                 ZYPEROS_DESK_FORCE='1')
        e.pop('ZYPEROS_HEADLESS', None)
        self.log = tmp / f'{name}.log'
        self.proc = subprocess.Popen([str(binary), '--device', device], env=e, stdout=open(self.log, 'w'),
                                     stderr=subprocess.STDOUT)
        self.walk = dw.Walk(self.sock, self.proc, self.log)

    def stop(self):
        if self.proc.poll() is None:
            self.proc.kill()
        self.proc.wait()
        self.sock.unlink(missing_ok=True)


def drawn(w, text):
    return dw.until(lambda: any(text in d for d in w.drawn()), 15)


def home_has(w, tag):
    """`tag` among the home's systems: Right once round them all"""
    first = w.state().get('focus')
    for _ in range(40):
        if w.at('systems', tag):
            return True
        was = w.state().get('cursor')
        w.press('right')
        if not dw.until(lambda: w.state().get('cursor') != was, 10) or w.state().get('focus') == first:
            return w.at('systems', tag)
    return False


def shelf_games(w):
    """The games on the shelf stood on, Right once round them all (the cover
    row's step; Down jumps an initial)"""
    seen, first = [], w.state().get('focus')
    for _ in range(40):
        seen.append(w.state().get('focus'))
        was = w.state().get('cursor')
        w.press('right')
        if not dw.until(lambda: w.state().get('cursor') != was, 10) or w.state().get('focus') == first:
            break
    return seen


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--binary', default=str(ROOT / 'build-native/zyperos'))
    args = ap.parse_args()
    binary = Path(args.binary)
    if not binary.is_file():
        print(f'check-card2-walk: {binary} missing (make native)')
        return 1
    desk = module('desk', ROOT / 'tools/desk')
    rs = module('readme_shots', ROOT / 'tools/readme-shots.py')
    tmp = Path(tempfile.mkdtemp(prefix='zyperos-card2-'))
    starts = []

    def start(device, name):
        s = Start(binary, env, tmp, device, name)
        starts.append(s)
        return s

    try:
        card, c2, state = tmp / 'card', tmp / 'card2', tmp / 'cardslot-state'
        rs.demo_card(card, None, {'artwork': {}})
        desk.card_sounds(card)
        gba = sorted((card / 'Roms').glob('Game Boy Advance/*.gba'))
        both = gba[0].name if gba else 'none.gba'
        (c2 / 'roms/gba').mkdir(parents=True)
        (c2 / 'roms/gbc').mkdir()
        for g in MINE + [both]:
            (c2 / 'roms/gba' / g).write_bytes(b'\0' * 4096)
        (c2 / 'roms/gbc/Tidepool (USA).gbc').write_bytes(b'\0' * 4096)
        # ROCKNIX's names for its games, in its gamelist.xml
        (c2 / 'roms/gba/gamelist.xml').write_text(
            '<?xml version="1.0"?>\n<gameList>\n  <game>\n    <path>./Moss Garden (World).gba</path>\n'
            '    <name>Moss Garden Deluxe</name>\n  </game>\n</gameList>\n')
        dw.write_whole(state, mounted(SERIAL))
        env = desk.card_env(card, None)
        (tmp / 'system').write_text('has cardslot\n')
        (tmp / 'system-old').write_text('has usbdrive hostapd\n')
        # The launcher's flags (a port's request, its way back) in the
        # walk's folder, never the computer's /tmp
        (tmp / 'flags').mkdir()
        env.update(ZYPEROS_FLAG_DIR=str(tmp / 'flags'))
        env.update(ZYPEROS_CARDSLOT_STATE=str(state), ZYPEROS_CARD2=str(c2),
                   ZYPEROS_SYSTEM_FILE=str(tmp / 'system'))
        env.pop('ZYPEROS_CARDSLOT_CTL', None)
        subprocess.run([str(binary), '--set', 'tour.done=1'], env=env, check=True, stdout=subprocess.DEVNULL)

        print('as the r36s, the card in at the start:')
        s = start('r36s', 'first')
        w = s.walk
        check(w.up() and dw.until(lambda: w.at(ASK), 20), f'the question over the home: "{ASK}"')
        check(w.at(ASK, 'Add Its Games'), 'its cursor on Add Its Games')
        w.press('a')
        check(drawn(w, '3 games joined from the second card'),
              '"3 games joined from the second card": two GBA games and the Game Boy Color\'s')
        check(not any(PUT_IN in d for d in w.drawn()), 'in at the start: no "Next time, put it in..."')
        check(dw.until(lambda: w.at('systems'), 10) and home_has(w, 'GBC'),
              'the home has the Game Boy Color, the second card\'s alone')
        check(home_has(w, 'GBA') and w.step('a', 'games'), 'the GBA shelf')
        games = shelf_games(w)
        check(all(any(g.split(' (')[0] in (x or '') for x in games) for g in MINE),
              f'its two games of the second card on the one shelf ({games})')
        check('Moss Garden Deluxe' in games, 'named as its gamelist.xml names it')
        title = both.split(' (')[0]
        check(sum(1 for x in games if (x or '').startswith(title)) == 1,
              f'the game on both cards there once ({title})')
        check(w.to('right', 'Lumen Drift', 'games', most=40), 'on the second card\'s game')
        check(w.step('x', 'Lumen Drift') and drawn(w, 'Second Card'), 'X: the Card row says Second Card')
        check(w.step('b', 'games'), 'B: the shelf')

        print('the card out, and back:')
        dw.write_whole(state, 'seq 2\nstate absent\nslot TF2\ndisk mmcblk1\n')
        check(drawn(w, 'Second card out'), '"Second card out"')
        check(w.at('games', 'Lumen Drift'), 'its game still where it was')
        check(drawn(w, 'Play (card out)'), 'A\'s word: "Play (card out)"')
        w.press('a')
        check(drawn(w, 'Put the second card back in TF2'), 'A on it: "Put the second card back in TF2"')
        check(w.at('games', 'Lumen Drift') and 'launch:' not in s.log.read_text(errors='replace'),
              'and nothing starts')
        check(w.step('x', 'Lumen Drift') and drawn(w, 'Second Card (out)'), 'X: "Second Card (out)"')
        check(w.step('b', 'games'), 'B: the shelf')
        dw.write_whole(state, mounted(SERIAL).replace('seq 1', 'seq 3'))
        check(drawn(w, 'Second card back: its games are in'), '"Second card back: its games are in"')
        check(drawn(w, PUT_IN), 'put in while it ran: "Next time, put it in with the handheld off." under it')

        print('the repair Storage asks for:')
        said = lambda text: sum(1 for d in w.drawn() if text in d)
        outs, backs = said('Second card out'), said('Second card back')
        dw.write_whole(state, mounted(SERIAL).replace('seq 1', 'seq 4').replace('state mounted', 'state repairing'))
        check(dw.until(lambda: 'card2: the card\'s repair begun' in s.log.read_text(errors='replace'), 10) and
              said('Second card out') == outs, 'repairing: its games grey, and no "Second card out"')
        dw.write_whole(state, mounted(SERIAL).replace('seq 1', 'seq 5'))
        check(dw.until(lambda: s.log.read_text(errors='replace').count('card2: read again,') >= 1, 10) and
              said('Second card back') == backs, 'mounted after it: read again, and no "Second card back"')
        s.stop()

        print('a start with the card out:')
        dw.write_whole(state, 'seq 1\nstate absent\nslot TF2\ndisk mmcblk1\n')
        s = start('r36s', 'out')
        w = s.walk
        check(w.up('systems') and not home_has(w, 'GBC'), 'no Game Boy Color on the home')
        check(home_has(w, 'GBA') and w.step('a', 'games'), 'the GBA shelf')
        games = shelf_games(w)
        check(not any('Lumen Drift' in (x or '') or 'Moss Garden' in (x or '') for x in games),
              f'none of the second card\'s games, nothing grey ({games})')
        check(not w.at(ASK) and ASK not in w.drawn(), 'no question')
        s.stop()

        print('a start with the card in:')
        dw.write_whole(state, mounted(SERIAL))
        s = start('r36s', 'ready')
        w = s.walk
        check(w.up() and drawn(w, 'Second card ready: 3 games joined'), '"Second card ready: 3 games joined"')
        check(ASK not in w.drawn(), 'asked once: no question')
        s.stop()

        print('a start with the card in, the place left on its own shelf:')
        # The power-off left the home on the Game Boy Color, a shelf the
        # second card's games alone make, so it is not on the home until
        # they join, which on a handheld comes seconds after the home, once
        # cardslot has checked and mounted the card (here: "checking" at the
        # start, then mounted). The home goes there when they join, the
        # player not having moved; and stays where the player went if they did
        checking = mounted(SERIAL).replace('state mounted', 'state checking')
        again = mounted(SERIAL).replace('seq 1', 'seq 2')
        (card / 'ZyperOS/.last').write_text('GBC\nTidepool (USA).gbc\n\n')
        dw.write_whole(state, checking)
        s = start('r36s', 'place')
        w = s.walk
        check(w.up('systems') and not w.at('systems', 'GBC'), 'the home up before the card is read: not on its shelf yet')
        dw.write_whole(state, again)
        check(drawn(w, 'Second card ready: 3 games joined') and dw.until(lambda: w.at('systems', 'GBC'), 10),
              'once its games joined, the home on the Game Boy Color, where the power-off left it')
        s.stop()
        (card / 'ZyperOS/.last').write_text('GBC\nTidepool (USA).gbc\n\n')
        dw.write_whole(state, checking)
        s = start('r36s', 'place-moved')
        w = s.walk
        check(w.up('systems'), 'the home up')
        was = w.state().get('focus')
        w.press('right')
        check(dw.until(lambda: w.state().get('focus') != was, 10), 'Right before the card is read: the next shelf')
        moved = w.state().get('focus')
        dw.write_whole(state, again)
        check(drawn(w, 'Second card ready: 3 games joined') and w.at('systems', moved),
              f'its games joined: the home stays where the player went ({moved})')
        s.stop()

        print('a power-off in a game on the second card, then a start:')
        # Powered off in the Game Boy Color game, which the second card alone
        # has (.playing as a power-off leaves it, and its auto state): its
        # card is read seconds after the home on a handheld (cardslot's
        # "checking", then mounted), and the start goes back into it then
        diatom = card / 'ZyperOS/diatom'
        diatom.write_text('#!/bin/sh\nprintf "%s\\n" "$@" -- >> "$(dirname "$0")/diatom-args.txt"\nexit 0\n')
        diatom.chmod(0o755)
        args = card / 'ZyperOS/diatom-args.txt'
        playing = card / 'ZyperOS/.playing'
        auto = card / 'shared/.zyperos/gbc/Tidepool (USA).gbc.auto.state'
        auto.parent.mkdir(parents=True, exist_ok=True)
        auto.write_bytes(b'state')
        checking = mounted(SERIAL).replace('state mounted', 'state checking')
        again = mounted(SERIAL).replace('seq 1', 'seq 2')

        def roms():
            t = args.read_text().splitlines() if args.exists() else []
            return [t[i + 1] for i in range(len(t) - 1) if t[i] == '--rom']

        args.unlink(missing_ok=True)
        playing.write_text('GBC\nTidepool (USA).gbc\noff\n')
        dw.write_whole(state, checking)
        s = start('r36s', 'resume')
        w = s.walk
        check(w.up('systems') and not roms() and playing.exists(),
              'the home before the card is read: nothing started, the record kept')
        dw.write_whole(state, again)
        tidepool = str(c2 / 'roms/gbc/Tidepool (USA).gbc')
        check(dw.until(lambda: roms() == [tidepool], 20),
              f'its games joined: back into Tidepool from the second card ({roms()})')
        s.stop()

        # The second card not in at this start: the record is kept, for the
        # start that has it
        args.unlink(missing_ok=True)
        playing.write_text('GBC\nTidepool (USA).gbc\noff\n')
        dw.write_whole(state, 'seq 1\nstate absent\nslot TF2\ndisk mmcblk1\n')
        s = start('r36s', 'resume-nocard')
        w = s.walk
        check(w.up('systems') and dw.until(lambda: 'kept for the second card' in s.log.read_text(errors='replace'), 10)
              and not roms(), 'no second card: the home, nothing started')
        s.stop()
        check(playing.exists() and playing.read_text().startswith('GBC\nTidepool'),
              'and the record kept for the next start')

        # Its card read, the game not on it: the record cleared then
        args.unlink(missing_ok=True)
        playing.write_text('GBC\nGone Away (USA).gbc\noff\n')
        dw.write_whole(state, checking)
        s = start('r36s', 'resume-gone')
        w = s.walk
        check(w.up('systems') and playing.exists(), 'a game on no card: the record kept while the card is read')
        dw.write_whole(state, again)
        check(drawn(w, 'Second card ready: 3 games joined') and dw.until(lambda: not playing.exists(), 10)
              and not roms(), 'its games joined without it: nothing started, the record cleared')
        s.stop()
        auto.unlink()
        diatom.unlink()
        dw.write_whole(state, mounted(SERIAL))

        print('another card, Not Now:')
        dw.write_whole(state, mounted(OTHER))
        s = start('r36s', 'other')
        w = s.walk
        check(w.up() and dw.until(lambda: w.at(ASK), 20), 'the question for the new card')
        w.press('b')
        check(drawn(w, 'Not now: Storage can add it later'), 'B, Not Now: "Not now: Storage can add it later"')
        check(dw.until(lambda: w.at('systems'), 10) and not home_has(w, 'GBC'), 'none of its games')
        s.stop()
        s = start('r36s', 'other-again')
        w = s.walk
        check(w.up('systems') and dw.until(lambda: 'its games not used' in s.log.read_text(errors='replace')) and
              not w.at(ASK) and ASK not in w.drawn(), 'the next start: not asked again, its games not used')
        s.stop()

        print('a card joined, then its game a FIFO; another, then its cart a link:')
        cases = (('3333-CCCC', 'OpenBOR', 'OPENBOR', 'Brawl (World).pak', 'fifo'),
                 ('4444-DDDD', 'PICO-8', 'PICO8', 'Cart (World).p8', 'link'))
        for serial, folder, tag, name, kind in cases:
            game = c2 / 'roms' / folder / name
            game.parent.mkdir()
            game.write_bytes(b'\0' * 4096)
            dw.write_whole(state, mounted(serial))
            s = start('r36s', serial)
            w = s.walk
            check(w.up() and dw.until(lambda: w.at(ASK), 20), f'the question for the card with {name}')
            w.press('a')
            check(drawn(w, 'games joined from the second card'), 'its games joined')
            # as an ext4 card can have it once it is in: a FIFO under the
            # game's name, or a link to the system card's game
            game.unlink()
            if kind == 'fifo':
                os.mkfifo(game)
            else:
                game.symlink_to(gba[0] if gba else card / 'Roms')
            check(dw.until(lambda: w.at('systems'), 10) and home_has(w, tag) and w.step('a', 'games') and
                  w.to('right', name.split(' (')[0], 'games', most=40), f'on {name}')
            w.press('a')
            refused = f'refused: {name} is no plain file on the second card'
            check(dw.until(lambda: refused in s.log.read_text(errors='replace'), 10) and
                  drawn(w, "couldn't start it"), f'A on it ({kind}): "couldn\'t start it", nothing started')
            s.stop()
            game.unlink()
            game.parent.rmdir()

        print('a card with a port beside its folder, and PortMaster\'s script another system left:')
        ports = c2 / 'roms' / 'ports'
        ports.mkdir()
        shutil.copy(ROOT / 'tools/fixtures/ports/Star Farm.sh', ports)
        shutil.copytree(ROOT / 'tools/fixtures/ports/starfarm', ports / 'starfarm')
        (ports / 'PortMaster.sh').write_text('#!/bin/bash\n')
        dw.write_whole(state, mounted('8888-FFFF'))
        s = start('r36s', 'port')
        w = s.walk
        check(w.up() and dw.until(lambda: w.at(ASK), 20), 'the question for the card with a port')
        w.press('a')
        check(drawn(w, '4 games joined from the second card'),
              '"4 games joined": its three and its port, not PortMaster\'s script')
        check(dw.until(lambda: w.at('systems'), 10) and home_has(w, 'PRT') and w.step('a', 'games') and
              w.to('right', 'Star Farm', 'games', most=40), 'on the Ports shelf, its port Star Farm')
        check(w.step('x', 'Star Farm') and drawn(w, 'Second Card'), 'X: the Card row says Second Card')
        check(w.to('down', 'Delete Game', most=24) and w.step('a', 'Delete Game', 'Cancel'),
              'Delete Game asks: its folders found on the second card, by its port.json there')
        check(w.step('b', 'Star Farm') and w.step('b', 'games', 'Star Farm'), 'Cancel, and back on the shelf')
        w.press('a')
        want = f'port: {ports / "Star Farm.sh"}'
        check(dw.until(lambda: want in s.log.read_text(errors='replace'), 10),
              'A: the port starts from its script on the second card')
        s.stop()
        shutil.rmtree(ports)
        # The port never ran: no way back into its shelf for the next start
        for f in (tmp / 'flags').iterdir():
            f.unlink()
        (card / 'ZyperOS/.last').unlink(missing_ok=True)

        print('as the pixel2, one slot, the same card in:')
        dw.write_whole(state, mounted('5555-AAAA'))
        s = start('pixel2', 'pixel2')
        w = s.walk
        check(w.up('systems') and not home_has(w, 'GBC') and ASK not in w.drawn(), 'nothing of it')
        check('card2:' not in s.log.read_text(errors='replace'), 'not a word of it in the log')
        s.stop()

        print('as the r36s on a system with no cardslot, a new card in:')
        dw.write_whole(state, mounted('7777-BBBB'))
        env['ZYPEROS_SYSTEM_FILE'] = str(tmp / 'system-old')
        s = start('r36s', 'no-cardslot')
        w = s.walk
        check(w.up('systems') and not home_has(w, 'GBC') and ASK not in w.drawn(), 'nothing of it')
        check('card2:' not in s.log.read_text(errors='replace'), 'not a word of it in the log')
        s.stop()
    finally:
        for s in starts:
            s.stop()
        if not fails:
            shutil.rmtree(tmp, ignore_errors=True)
    if fails:
        print(f'check-card2-walk: {len(fails)} failed (logs in {tmp})')
        return 1
    print('ok: a second card asked about once, its games joined as one library, its name in the '
          'details, grey and refused while it is out, back again, none after a start without it, '
          'a game that became a FIFO or a link never started, '
          'and nothing of it on a handheld with one slot or a system with no cardslot')
    return 0


if __name__ == '__main__':
    sys.exit(main())
