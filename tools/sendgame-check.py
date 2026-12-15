#!/usr/bin/env python3
"""Share Games' transport on the host, with no handheld.

The sending handheld's side: build-native/sendgame-plan lists a game's files
as Share Games would send them (src/sendplan.h, Delete Game's own rule read
the other way), and curl, the launcher's own HTTP client (src/net.h), sends
each one as the File Transfer page sends an upload (res/web/app.js): its
size and time name it, GET /api/upload says how much the other card keeps,
and PUT /api/file?...&from=N goes on from there. The receiving handheld's
side is the real File Transfer server, build-native/portal-serve, over a
second scratch card: nothing new on that side.

    make check-sendgame

Checked: which files each kind takes and which stay, a game that leads out
of its folders refused, every file on the other card to the byte with no
.part left and nothing else there touched, the other card's shelf listing
the games with their picture and video (portal-serve games: the shelf's own
scan and lookup), a file the server took whole not sent again, and an
upload cut halfway (portal-serve's "cut", as a Wi-Fi drop ends every
connection) going on from the byte the other card kept."""
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.parse
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PLAN = Path(os.environ.get('ZYPEROS_SENDGAME_PLAN', ROOT / 'build-native/sendgame-plan'))
SERVE = ROOT / 'build-native/portal-serve'
GBA, PS1 = 'Game Boy Advance', 'PlayStation'
fails = 0


def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what)
    if not ok:
        fails += 1


def put(path, size=0, data=None):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data if data is not None else os.urandom(size))


def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def tree(card):
    """Every file on a card, by its path, with its checksum"""
    return {str(p.relative_to(card)): sha(p) for p in sorted(card.rglob('*')) if p.is_file()}


def card_a(card):
    """The sending handheld's card: a cartridge with its cover, video, save
    and states, and what stays (a fetch's leftover, the cover put aside, the
    achievement cache, Undo Load's state) and a neighbour of a longer name;
    a disc set in its own folder with a computer's .DS_Store; a loose .cue
    with its tracks, one large enough to cut halfway"""
    g, st = card / 'Roms' / GBA, card / '.userdata/shared/.zyperos' / GBA
    put(g / 'Moss Knight (USA).gba', 300_000)
    put(g / 'Moss Knight (USA) (Rev 1).gba', 300_000)
    put(g / '.media/Moss Knight (USA).png', 4_000)
    put(g / '.media/Moss Knight (USA).mp4', 90_000)
    put(g / '.media/Moss Knight (USA).png.part', 100)
    put(g / '.media/.before/Moss Knight (USA).png', 100)
    put(g / '.cheevos/Moss Knight (USA).set', 100)
    put(card / 'Saves/Moss Knight (USA).srm', 131_072)
    for slot in ('auto', '1', 'undo'):
        put(st / f'Moss Knight (USA).gba.{slot}.state', 8_102)
        put(st / f'Moss Knight (USA).gba.{slot}.bmp', 2_000)
    p = card / 'Roms' / PS1
    sheet = ('FILE "Ember Vale (Track 1).bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n'
             'FILE "Ember Vale (Track 2).bin" BINARY\n  TRACK 02 AUDIO\n    INDEX 01 00:00:00\n')
    put(p / 'Ember Vale/Ember Vale.cue', data=sheet.encode())
    put(p / 'Ember Vale/Ember Vale (Track 1).bin', 400_000)
    put(p / 'Ember Vale/Ember Vale (Track 2).bin', 60_000)
    put(p / 'Ember Vale/.DS_Store', 10)
    put(p / '.media/Ember Vale.png', 3_000)
    put(p / 'Glass Garden.cue', data=sheet.replace('Ember Vale', 'Glass Garden').encode())
    put(p / 'Glass Garden (Track 1).bin', 24 * 1024 * 1024 + 4321)
    put(p / 'Glass Garden (Track 2).bin', 70_000)


def card_b(card):
    """The receiving handheld's card as a first start leaves it, with a game
    of its own that must stay as it is"""
    for line in (ROOT / 'config/systems.cfg').read_text().splitlines():
        if line.startswith('sys|'):
            (card / 'Roms' / line.split('|')[2]).mkdir(parents=True, exist_ok=True)
    for folder in ('Saves', 'Bios', '.userdata/shared/.zyperos', 'ZyperOS'):
        (card / folder).mkdir(parents=True, exist_ok=True)
    shutil.copyfile(ROOT / 'config/systems.cfg', card / 'ZyperOS/systems.cfg')
    shutil.copytree(ROOT / 'res/system-icons', card / 'ZyperOS/system-icons')
    put(card / 'Roms' / GBA / 'Coral Bay.gba', 200_000)


def plan(card, folder, tag, file, name, kinds='game,art', core='', exts=''):
    out = subprocess.run([str(PLAN), str(card), folder, tag, file, name, kinds, core, exts],
                         capture_output=True, text=True)
    files = []
    for line in out.stdout.splitlines():
        f = line.split('\t')
        if f[0] in ('game', 'art', 'saves', 'states'):
            files.append({'kind': f[0], 'root': f[1], 'rel': f[2], 'size': int(f[3]), 'mod': int(f[4])})
    return out.returncode, files, out.stdout


class Server:
    """build-native/portal-serve over the receiving card, its stop and its
    drops on stdin (tools/portal-check.py's)"""

    def __init__(self, card, web):
        self.p = subprocess.Popen([str(SERVE), str(card), str(web), 'usb', 'update=off'],
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.pin, port = self.p.stdout.readline().split()
        self.origin = f'http://127.0.0.1:{port}'

    def say(self, line):
        self.p.stdin.write(line + '\n')
        self.p.stdin.flush()

    def stop(self):
        try:
            self.p.stdin.close()
        except BrokenPipeError:
            pass
        self.p.wait(timeout=10)


class Sender:
    """The sending handheld: curl with the session the PIN gave"""

    def __init__(self, server, base):
        self.s, self.jar = server, base / 'jar'
        out = subprocess.run(['curl', '-sS', '-o', '/dev/null', '-w', '%{http_code}', '-c', str(self.jar),
                              '--data-binary', server.pin, f'{server.origin}/api/auth'], capture_output=True, text=True)
        self.ok = out.stdout == '200'

    def key(self, f):
        """Which file it is, as the page names an upload: its path, size and
        time (encodeURIComponent's way: a space is %20, never +)"""
        q = urllib.parse.quote(f"{f['root']}/{f['rel']}", safe='')
        return f"p={q}&size={f['size']}&mod={f['mod']}"

    def folders(self, f):
        """The folders on the way, made as the page makes a dropped folder's
        (POST /api/mkdir; one there already answers 409). A .media folder is
        the server's own to make, with the first cover (src/hare.c)."""
        parts, codes = f['rel'].split('/')[:-1], []
        for i in range(1, len(parts) + 1):
            if parts[i - 1].startswith('.'):
                break
            q = urllib.parse.quote(f"{f['root']}/{'/'.join(parts[:i])}", safe='')
            out = subprocess.run(['curl', '-sS', '-o', '/dev/null', '-w', '%{http_code}', '-b', str(self.jar),
                                  '-X', 'POST', f'{self.s.origin}/api/mkdir?p={q}'], capture_output=True, text=True)
            codes.append(out.stdout)
        return all(c in ('200', '409') for c in codes)

    def kept(self, f):
        """What the other card keeps of the file: {have, done, busy}"""
        out = subprocess.run(['curl', '-sS', '-b', str(self.jar), f"{self.s.origin}/api/upload?{self.key(f)}"],
                             capture_output=True, text=True)
        return json.loads(out.stdout)

    def put_cmd(self, f, card, at, limit=None):
        cmd = ['curl', '-sS', '-o', '/dev/null', '-w', '%{http_code}', '-b', str(self.jar),
               '-T', str(card / ('Roms' if f['root'] == 'roms' else 'Saves' if f['root'] == 'saves'
                                 else '.userdata/shared/.zyperos') / f['rel']),
               '-C', str(at), f"{self.s.origin}/api/file?{self.key(f)}&from={at}"]
        return cmd + (['--limit-rate', limit] if limit else [])

    def send(self, f, card):
        """One file, from what the other card keeps: 'sent', 'kept' (taken
        whole already) or the HTTP status of a refusal"""
        k = self.kept(f)
        if k['done']:
            return 'kept'
        if not self.folders(f):
            return 'no folder'
        out = subprocess.run(self.put_cmd(f, card, k['have']), capture_output=True, text=True)
        return 'sent' if out.stdout == '200' else out.stdout + out.stderr


def main():
    for tool in (PLAN, SERVE):
        if not tool.is_file():
            subprocess.run(['make', '-s', str(tool.relative_to(ROOT))], cwd=ROOT, check=True)
    with tempfile.TemporaryDirectory(prefix='zyperos-sendgame-check-') as tmp:
        base = Path(tmp)
        a, b, web = base / 'a', base / 'b', base / 'web'
        card_a(a)
        card_b(b)
        shutil.copytree(ROOT / 'res/web', web)
        for font in ('menu.ttf', 'title.ttf'):
            shutil.copyfile(ROOT / 'res/fonts' / font, web / font)

        print('what each kind takes, and what stays:')
        rc, moss, _ = plan(a, GBA, 'GBA', 'Moss Knight (USA).gba', 'Moss Knight (USA)', 'game,art', 'mgba', 'gba,agb,zip')
        got = sorted(f['rel'] for f in moss)
        check(rc == 0 and got == [f'{GBA}/.media/Moss Knight (USA).mp4', f'{GBA}/.media/Moss Knight (USA).png',
                                  f'{GBA}/Moss Knight (USA).gba'],
              f'a cartridge: the game, its cover and its video, and not its neighbour (Rev 1): {got}')
        rc, mossall, _ = plan(a, GBA, 'GBA', 'Moss Knight (USA).gba', 'Moss Knight (USA)', 'game,art,saves,states',
                              'mgba', 'gba,agb,zip')
        extra = sorted((f['root'], f['rel']) for f in mossall if f['kind'] in ('saves', 'states'))
        check(rc == 0 and extra == [('saves', 'Moss Knight (USA).srm')] + sorted(
            ('states', f'{GBA}/Moss Knight (USA).gba.{s}.{e}') for s in ('auto', '1') for e in ('state', 'bmp')),
              f'with saves and states: the save, Auto and slot 1 with their pictures, not Undo Load\'s: {extra}')
        names = ' '.join(f['rel'] for f in mossall)
        check('.part' not in names and '.before' not in names and '.cheevos' not in names,
              "never a fetch's leftover, the cover put aside or the achievement cache")
        rc, ember, _ = plan(a, PS1, 'PS1', 'Ember Vale/Ember Vale.cue', 'Ember Vale', 'game,art', 'pcsx_rearmed', 'cue,chd')
        got = sorted(f['rel'] for f in ember)
        check(rc == 0 and got == [f'{PS1}/.media/Ember Vale.png', f'{PS1}/Ember Vale/Ember Vale (Track 1).bin',
                                  f'{PS1}/Ember Vale/Ember Vale (Track 2).bin', f'{PS1}/Ember Vale/Ember Vale.cue'],
              f'a disc set in its folder: the folder whole, no .DS_Store, and its cover: {got}')
        rc, glass, _ = plan(a, PS1, 'PS1', 'Glass Garden.cue', 'Glass Garden', 'game,art', 'pcsx_rearmed', 'cue,chd')
        got = sorted(f['rel'] for f in glass)
        check(rc == 0 and got == [f'{PS1}/Glass Garden (Track 1).bin', f'{PS1}/Glass Garden (Track 2).bin',
                                  f'{PS1}/Glass Garden.cue'],
              f'a loose .cue: the sheet and the tracks it names: {got}')
        rc, _, out = plan(a, PS1, 'PS1', '../Glass Garden.cue', 'Glass Garden')
        check(rc == 2 and out.startswith('refused\toutside'), f'a game out of its folders is refused: {out.strip()}')

        print('sent to the other handheld, File Transfer\'s server over its card:')
        before = tree(b)
        server = Server(b, web)
        try:
            sender = Sender(server, base)
            check(sender.ok, 'the PIN gave the sender a session')
            res = [sender.send(f, a) for f in mossall + ember]
            check(all(r == 'sent' for r in res), f'every file of the cartridge and the disc set sent: {res}')
            big, rest = glass[0] if glass[0]['size'] > 1 << 24 else glass[1], None
            rest = [f for f in glass if f is not big]
            check(all(sender.send(f, a) == 'sent' for f in rest), "the loose .cue's sheet and small track sent")
            # A drop in the middle of the big track: the send goes slowly,
            # the server ends every connection once part of it is on the card
            check(sender.folders(big), "the big track's folder is there")
            p = subprocess.Popen(sender.put_cmd(big, a, 0, limit='3M'), stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                 text=True)
            seen, t0 = 0, time.time()
            while time.time() - t0 < 20:
                seen = sender.kept(big)['have']
                if seen >= 4 << 20:
                    break
                time.sleep(0.1)
            server.say('cut')
            code = p.communicate(timeout=20)[0]
            t0 = time.time()
            while time.time() - t0 < 5:
                k = sender.kept(big)
                if not k['busy']:
                    break
                time.sleep(0.1)
            check(code != '200' and 0 < k['have'] < big['size'] and not k['done'],
                  f"cut halfway: the other card keeps {k['have']} of {big['size']} bytes (curl said {code or 'nothing'})")
            r = sender.send(big, a)
            check(r == 'sent', f"and it goes on from byte {k['have']}: {r}")
            check(sender.send(big, a) == 'kept', 'a file the server took whole is not sent again')
        finally:
            server.stop()
        after = tree(b)
        sent = mossall + ember + glass
        want = {f"{'Roms' if f['root'] == 'roms' else 'Saves' if f['root'] == 'saves' else '.userdata/shared/.zyperos'}/{f['rel']}": f
                for f in sent}
        same = all(after.get(k) == sha(a / k) for k in want)
        check(same, f'each of the {len(want)} files is on the other card to the byte')
        check(not [k for k in after if k.endswith('.part')], 'no .part left on the other card')
        # File Transfer's own list of the parts it may go on with
        # (src/hare.c), empty once every file is whole
        parts = '.userdata/shared/transfer-parts.txt'
        check(after.get(parts) in (None, hashlib.sha256(b'').hexdigest()), "File Transfer's list of parts is empty")
        others = {k: v for k, v in after.items() if k not in want and k != parts}
        changed = sorted(set(others.items()) ^ set(before.items()))
        check(not changed, f'nothing else on the other card changed: {changed}')
        shelf = subprocess.run([str(SERVE), str(b), str(web), 'games'], capture_output=True, text=True).stdout
        rows = {tuple(line.split('\t')[:2]): line.split('\t') for line in shelf.splitlines() if line.count('\t') >= 4}
        m = rows.get((GBA, 'Moss Knight (USA).gba'))
        check(bool(m) and m[3].endswith('/.media/Moss Knight (USA).png') and m[4].endswith('/.media/Moss Knight (USA).mp4'),
              f"the other card's shelf has the cartridge with its picture and video: {m}")
        check((PS1, 'Ember Vale/Ember Vale.cue') in rows and (PS1, 'Glass Garden.cue') in rows,
              f"and both PlayStation games: {sorted(k for k in rows if k[0] == PS1)}")
    print('check-sendgame: ' + ('passed' if not fails else f'{fails} failed'))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
