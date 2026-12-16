#!/usr/bin/env python3
"""Share Games' two ends on the host, each over a scratch card, on loopback.

build-native/share-serve is a handheld on its home that listens (src/share.h,
the receiving end, with File Transfer's server in its share mode);
build-native/share-send is one that sends (the sending end). Each runs the
engine the launcher runs.

    make check-share
"""
import hashlib
import os
import queue
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SERVE = ROOT / 'build-native/share-serve'
SEND = ROOT / 'build-native/share-send'
GBA, PS1 = 'Game Boy Advance', 'PlayStation'
fails = 0


def check(ok, what):
    global fails
    print(('ok   ' if ok else 'FAIL ') + what)
    if not ok:
        fails += 1


def put(path, size=0, data=None, seed=None):
    path.parent.mkdir(parents=True, exist_ok=True)
    if data is None:
        data = (hashlib.sha256((seed or str(path)).encode()).digest() * (size // 32 + 1))[:size]
    path.write_bytes(data)


def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def tree(card):
    return {str(p.relative_to(card)): sha(p) for p in sorted(card.rglob('*')) if p.is_file()}


def free_port():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(('127.0.0.1', 0))
    port = s.getsockname()[1]
    s.close()
    return port


def card_a(card):
    """The sending handheld: a cartridge with its cover and video, one the
    other has the same, one the other has in another copy, a disc set in
    its folder, a big cartridge for the network's breaks, and the
    PlayStation's BIOS file"""
    g = card / 'Roms' / GBA
    put(g / 'Moss Knight.gba', 300_000)
    put(g / '.media/Moss Knight.png', 4_000)
    put(g / '.media/Moss Knight.mp4', 90_000)
    put(g / 'Lumen Drift.gba', 200_000, seed='lumen')
    put(g / 'Sky Tide.gba', 250_000, seed='sky-ours')
    put(g / 'Big Harbor.gba', 24 * 1024 * 1024 + 777)
    p = card / 'Roms' / PS1 / 'Ember Vale'
    sheet = 'FILE "Ember Vale.bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n'
    put(p / 'Ember Vale.cue', data=sheet.encode())
    put(p / 'Ember Vale.bin', 500_000)
    put(card / 'Bios/scph5501.bin', 524_288)
    for folder in ('Saves', '.userdata/shared/.zyperos'):
        (card / folder).mkdir(parents=True, exist_ok=True)


def card_b(card):
    """The receiving handheld: Lumen Drift the same bytes, Sky Tide another
    copy, and a game of its own"""
    for line in (ROOT / 'config/systems.cfg').read_text().splitlines():
        if line.startswith('sys|'):
            (card / 'Roms' / line.split('|')[2]).mkdir(parents=True, exist_ok=True)
    for folder in ('Saves', 'Bios', '.userdata/shared/.zyperos'):
        (card / folder).mkdir(parents=True, exist_ok=True)
    put(card / 'Roms' / GBA / 'Lumen Drift.gba', 200_000, seed='lumen')
    put(card / 'Roms' / GBA / 'Sky Tide.gba', 250_000, seed='sky-theirs')
    put(card / 'Roms' / GBA / 'Coral Bay.gba', 100_000)


class Proc:
    """A tool's lines, read as they come"""

    def __init__(self, cmd, env):
        self.p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                  text=True, env=env)
        self.q, self.err, self.all = queue.Queue(), [], []
        threading.Thread(target=self.read, args=(self.p.stdout, True), daemon=True).start()
        threading.Thread(target=self.read, args=(self.p.stderr, False), daemon=True).start()

    def read(self, f, out):
        for line in f:
            (self.q.put(line.rstrip('\n')) if out else self.err.append(line.rstrip('\n')))

    def until(self, test, secs=20):
        """Lines until `test(line, block)` holds on one: the block of lines
        since the last '--' goes with it"""
        end, block = time.time() + secs, []
        while time.time() < end:
            try:
                line = self.q.get(timeout=0.1)
            except queue.Empty:
                continue
            self.all.append(line)
            if line == '--':
                if test(None, block):
                    return block
                block = []
            else:
                block.append(line)
                if test(line, block):
                    return block
        return None

    def say(self, line):
        self.p.stdin.write(line + '\n')
        self.p.stdin.flush()

    def stop(self):
        try:
            self.p.stdin.close()
        except BrokenPipeError:
            pass
        try:
            self.p.wait(timeout=10)
        except subprocess.TimeoutExpired:
            self.p.kill()


def rows_of(block):
    return {l.split('\t')[4]: (l.split('\t')[1], l.split('\t')[2]) for l in block if l.startswith('row\t')}


GAMES = {
    'moss': f'{GBA}:GBA:Moss Knight.gba:Moss Knight',
    'lumen': f'{GBA}:GBA:Lumen Drift.gba:Lumen Drift',
    'sky': f'{GBA}:GBA:Sky Tide.gba:Sky Tide',
    'big': f'{GBA}:GBA:Big Harbor.gba:Big Harbor',
    'ember': f'{PS1}:PS1:Ember Vale/Ember Vale.cue:Ember Vale',
}


def pair(base, name, games, extra=(), space=None, slow=0):
    """A fresh receiving card and its handheld, and the sender pointed at it"""
    a, b, web = base / f'{name}-a', base / f'{name}-b', base / 'web'
    card_a(a)
    card_b(b)
    env = {**os.environ, 'ZYPEROS_SHARE_PORT': str(free_port())}
    serve = Proc([str(SERVE), str(b), str(web), 'Brick 0C11'] + ([f'space={space}'] if space else []), env)
    serve.until(lambda l, b: l == 'ready')
    send = Proc([str(SEND), str(a), 'Pixel 2 7F2A', '127.0.0.1'] + [GAMES[g] for g in games] + list(extra),
                {**env, 'ZYPEROS_SHARE_CHUNK_MS': str(slow)} if slow else env)
    return a, b, serve, send


def asked(serve):
    """The offer as the receiver's player sees it, once nothing is being checked"""
    return serve.until(lambda l, b: l is None and any(x.startswith('stage\tasking') for x in b)
                       and not any('\tchecking\t' in x for x in b), 30)


def main():
    for tool in (SERVE, SEND):
        if not tool.is_file():
            subprocess.run(['make', '-s', str(tool.relative_to(ROOT))], cwd=ROOT, check=True)
    with tempfile.TemporaryDirectory(prefix='zyperos-share-check-') as tmp:
        base = Path(tmp)
        shutil.copytree(ROOT / 'res/web', base / 'web')

        print('found, offered, judged and taken:')
        a, b, serve, send = pair(base, 'one', ['lumen', 'moss', 'sky', 'ember'], ['bios=scph5501.bin:PlayStation'])
        before = tree(b)
        near = send.until(lambda l, b: l and l.startswith('near\t'))
        check(bool(near) and near[-1] == 'near\tBrick 0C11\t127.0.0.1', f'the sender found the other one: {near and near[-1]}')
        block = asked(serve)
        rows = rows_of(block or [])
        check(rows.get('Lumen Drift', ('',))[0] == 'same', f"the same bytes there are Already here: {rows.get('Lumen Drift')}")
        check(rows.get('Sky Tide', ('',))[0] == 'other', f"another copy there stays as it is: {rows.get('Sky Tide')}")
        check(rows.get('Moss Knight', ('',))[0] == 'new' and rows.get('Ember Vale', ('',))[0] == 'new',
              f"the others are new: {rows.get('Moss Knight')}, {rows.get('Ember Vale')}")
        check(rows.get('scph5501.bin', ('',))[0] == 'bios', f"the BIOS file it lacks is offered: {rows.get('scph5501.bin')}")
        take = [l for l in (block or []) if l.startswith('take\t')]
        want = 300_000 + 4_000 + 90_000 + 500_000 + len('FILE "Ember Vale.bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n') + 524_288
        check(bool(take) and int(take[0].split('\t')[1]) == want, f'it takes the new games, their art and the BIOS file: {take}')
        serve.say('take')
        end = send.until(lambda l, b: l and l.startswith('end\t'), 30)
        check(end and end[-1] == 'end\tdone', f'the sender says done: {end and end[-1]}')
        landed = serve.until(lambda l, b: l is None and any('stage\tdone' in x for x in b), 10)
        lines = serve.all
        check(any(l.startswith(f'landed\t{GBA}\troms/{GBA}\tMoss Knight.gba') for l in lines) and
              any(l.startswith(f'landed\t{PS1}\troms/{PS1}\tEmber Vale/Ember Vale.cue') for l in lines),
              'each game is said as it lands, for its shelf')
        after = tree(b)
        sent = {f'Roms/{GBA}/Moss Knight.gba', f'Roms/{GBA}/.media/Moss Knight.png', f'Roms/{GBA}/.media/Moss Knight.mp4',
                f'Roms/{PS1}/Ember Vale/Ember Vale.cue', f'Roms/{PS1}/Ember Vale/Ember Vale.bin', 'Bios/scph5501.bin'}
        check(all(after.get(k) == sha(a / k) for k in sent), 'every file it took is there to the byte')
        parts = '.userdata/shared/transfer-parts.txt'
        rest = {k: v for k, v in after.items() if k not in sent and k != parts}
        check(rest == before, f'nothing else changed there, Sky Tide and Lumen Drift as they were: '
                              f'{sorted(set(rest.items()) ^ set(before.items()))}')
        check(not [k for k in after if k.endswith('.part')], 'no .part left')
        serve.stop()
        send.stop()

        print('Not Now:')
        a, b, serve, send = pair(base, 'no', ['moss'])
        before = tree(b)
        asked(serve)
        serve.say('no')
        end = send.until(lambda l, b: l and l.startswith('end\t'), 20)
        check(end and end[-1] == 'end\trefused', f'the sender hears Not Now: {end and end[-1]}')
        parts = '.userdata/shared/transfer-parts.txt'
        check({k: v for k, v in tree(b).items() if k != parts} == before, 'and nothing came')
        serve.stop()
        send.stop()

        print('no room:')
        a, b, serve, send = pair(base, 'room', ['moss', 'ember'], space=100_000_000 + 450_000)
        rows = rows_of(asked(serve) or [])
        check(rows.get('Moss Knight', ('',))[0] == 'new' and rows.get('Ember Vale', ('',))[0] == 'no-room',
              f"what fits goes, in the order sent; the rest has no room: {rows}")
        serve.say('no')
        send.until(lambda l, b: l and l.startswith('end\t'), 20)
        serve.stop()
        send.stop()

        print('nothing it did not take, while files move:')
        a, b, serve, send = pair(base, 'gate', ['big', 'moss'], slow=20)
        asked(serve)
        serve.say('take')
        serve.until(lambda l, b: l is None and any('stage\tmoving' in x for x in b), 20)
        # The share's server: its port from the receiver's log
        port = next((int(l.split('server on port ')[1]) for l in serve.err if 'server on port ' in l), None)
        check(port is not None, f'the share is served: port {port}')
        if port:
            origin = f'http://127.0.0.1:{port}'

            def curl(*args):
                r = subprocess.run(['curl', '-sS', '-o', '/dev/null', '-w', '%{http_code}', *args],
                                   capture_output=True, text=True)
                return r.stdout

            ans = subprocess.run(['curl', '-sS', f'{origin}/share/answer'], capture_output=True, text=True).stdout
            token = next((l.split('\t')[1] for l in ans.splitlines() if l.startswith('token\t')), '')
            jar = base / 'jar'
            check(curl('-c', str(jar), '--data-binary', 'f' * 32, f'{origin}/api/auth') == '401', 'a wrong token is refused')
            check(curl('-c', str(jar), '--data-binary', token, f'{origin}/api/auth') == '200', 'the token signs in')
            q = lambda p, s: urllib.parse.quote(p, safe='') + f'&size={s}&mod=1'
            check(curl('-b', str(jar), '-T', str(a / f'Roms/{GBA}/Sky Tide.gba'),
                       f"{origin}/api/file?p={q(f'roms/{GBA}/Sky Tide.gba', 250_000)}&from=0") == '403',
                  'a file it did not take is refused')
            check(curl('-b', str(jar), '-T', str(a / f'Roms/{GBA}/Sky Tide.gba'),
                       f"{origin}/api/file?p={q(f'roms/{GBA}/Moss Knight.gba', 250_000)}&from=0") == '403',
                  'a file it took, at another size, is refused')
            check(curl('-b', str(jar), f"{origin}/api/list?p=roms") == '403', 'no listing')
            check(curl('-b', str(jar), f"{origin}/api/file?p={urllib.parse.quote(f'roms/{GBA}/Coral Bay.gba', safe='')}") == '403',
                  'no download')
            check(curl('-b', str(jar), '-X', 'POST', f"{origin}/api/delete?p=roms") == '403', 'no delete')
            check(curl(f'{origin}/') in ('401', '403') and curl('-b', str(jar), f'{origin}/') == '403',
                  "no File Transfer page")
            check(curl('-X', 'POST', '--data-binary', 'x', f'{origin}/share/offer') in ('400', '403'),
                  'no second offer on it')
            # A break in the middle of the big file: it goes on from the byte kept
            time.sleep(1.0)
            serve.say('cut')
        end = send.until(lambda l, b: l and l.startswith('end\t'), 60)
        check(end and end[-1] == 'end\tdone', f'after the cut it goes on to the end: {end and end[-1]}')
        check(any('goes on from byte' in l for l in send.err), 'and went on from the byte the other card kept')
        check(sha(b / f'Roms/{GBA}/Big Harbor.gba') == sha(a / f'Roms/{GBA}/Big Harbor.gba'), 'the big file is there to the byte')
        serve.stop()
        send.stop()

        print('Stop After This Game, and Cancel Now:')
        a, b, serve, send = pair(base, 'stop', ['big', 'moss'], slow=20)
        asked(serve)
        serve.say('take')
        serve.until(lambda l, b: l is None and any('stage\tmoving' in x for x in b), 20)
        time.sleep(0.5)
        send.say('stop')
        end = send.until(lambda l, b: l and l.startswith('end\t'), 60)
        check(end and end[-1] == 'end\tstopped', f'the sender stops after this game: {end and end[-1]}')
        check((b / f'Roms/{GBA}/Big Harbor.gba').is_file() and not (b / f'Roms/{GBA}/Moss Knight.gba').exists(),
              'the game on its way came, the next did not')
        serve.stop()
        send.stop()
        a, b, serve, send = pair(base, 'cancel', ['big', 'moss'], slow=20)
        asked(serve)
        serve.say('take')
        serve.until(lambda l, b: l is None and any('stage\tmoving' in x for x in b), 20)
        time.sleep(0.5)
        send.say('cancel')
        end = send.until(lambda l, b: l and l.startswith('end\t'), 30)
        serve.until(lambda l, b: l is None and any('stage\tdone' in x for x in b), 10)
        check(end and end[-1] == 'end\tstopped', f'Cancel Now stops the sender at once: {end and end[-1]}')
        time.sleep(0.3)
        left = [p for p in b.rglob('*') if p.name.endswith('.part') or p.name == 'Big Harbor.gba']
        check(not left, f'and the part there is deleted: {left}')
        serve.stop()
        send.stop()
    print('check-share: ' + ('passed' if not fails else f'{fails} failed'))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
