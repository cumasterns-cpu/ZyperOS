#!/usr/bin/env python3
"""The File Transfer page, driven in a browser: make check-portal.

    make build-native/portal-serve
    python3 tools/portal-check.py [--chrome PATH]

build-native/portal-serve serves the real page (res/web) and the real routes
(src/hare.c) over a scratch card of freeware names, as tools/readme-shots.py
does for its pictures, and headless Chrome runs the page over the DevTools
protocol. What it holds, each a thing added on 2026-11-06:

  - every folder wears its pixel art (the shelf's, served at /icons/KEY.png):
    a console its own, Atomiswave too though it has no games, the card's
    folders in the sidebar theirs, Menu Music the cassette; a folder of
    ROMs that is no system, such as ROGUE's old BGM, the plain one
  - dot folders (.media) are not listed, and are when Settings says so
  - a console's .media, dropped onto its folder or in a folder picked,
    goes up with its covers, and nothing else hidden does (2026-11-07)
  - a batch that does not fit the card is asked about before a byte goes,
    with the files that fit offered in their order
  - the uploads show the time left for all of them, once there is a speed,
    every file not sent yet counted (2026-12-12: none was, "0 B left")
  - a folder of hundreds of small files, picked whole (2026-12-11: a game's
    folder of 2,500 went at two or three files a second): each lands to the
    byte, and the page makes each file's row once, however long the queue
  - a file of an exact multiple of 128 KiB, which Safari over the cable
    never hears the answer to, goes with the page's trailer and lands to the
    byte: an upload, a cover, an update's file (2026-11-07)
  - the handheld's "stop after this file": the file on its way finishes, the
    rest stay on the computer and the panel says so, however soon after the
    stop that file ends (the handheld's answer to it says so)
  - Settings: the update over the cable, off on an image with no release key,
    and with one, the files dropped, sent, checked and installed
  - a Brick whose system is behind its folder (2026-12-05: of its four files
    from GitHub only the last came): the heading names the system's version,
    each file has a link of its own, and each clicked brings its file to the
    computer from another address, as GitHub's are, the page staying; then
    chosen, ticked as they come, they go and install
  - the page in the handheld's language (MENU > Language, 2026-11-07): every
    word from its strings, the name the cable's, sizes the language's way
  - a row dragged onto a folder's row or a crumb above moves there on the
    card, the rows picked with it too (Shift, Ctrl or Cmd with a press), by
    mouse or by a finger held still a moment, a disc set's folder whole; a
    name already there is refused and said (2026-11-13)
  - picking several (1.0.6): a finger held still picks a row, a press then
    picks or unpicks (a folder too, without opening it), Select all, Ctrl+A
    and Escape; Move to folder walks from the folder above, off for ROMs
    itself and for where they are, New folder makes one and opens it, and
    the move lands; Delete asks once for all of them
  - the page named after its link, as the handheld's screen is: USB File
    Transfer over the cable and Wi-Fi File Transfer over Wi-Fi, in its tab,
    on the PIN screen and over the folders, and never a name the browser
    kept from the other link, nor one a tab kept open from the File
    Transfer before: the PIN screen that comes back when the next one
    opens at the same address, the page after its PIN, and a page the
    browser brings back with Back are the new link's
  - the PIN screen (2026-11-19, an idea on the Discord): the first box has
    the cursor as the page comes up, before the handheld has answered, so
    the PIN can be typed straight away and what is typed stays; a digit
    typed with the cursor out of the boxes goes into the first empty one
  - a drop in the middle of an upload (2026-11-14: a 517 MB disc lost
    whole to a few seconds without Wi-Fi): the file waits for the handheld,
    says how much it kept and, after a while, the address to check, then
    goes on from there and lands to the byte; Stop sending lets the handheld
    go of its part; ten minutes with no answer give up, and Try again goes
    on from the part; a page loaded again, with the same file picked again,
    goes on from it too
  - a console's own folder (GBA, NES...) stays where it is (1.0.6 rc.3:
    console folders do not move on the File Transfer
    page): its menu opens it and says why that is all, a drag, a pick
    or a finger held on it says the same and nothing moves, Cmd+A leaves it
    out, the device refuses its move, rename and delete itself, and a
    folder of games in it still moves
  - the second card (DESIGN.md 11.15, a handheld with a slot for one): a
    place of its own after ROMs, wearing the card's mark, its tree as the
    card has it with each system's name under its folder and a note under
    the list, ROMs's heading saying it is the system card's, and the room a
    line and a meter for each card by its name; pulled out, the place dim
    with the card crossed, opening it the handheld's words and no upload,
    its line gone; put back, as before. A two-slot handheld whose cardslot
    has said nothing, and a one-slot one, keep today's page. In every
    language, each word its own, nothing cut in the sidebar, and its
    pictures, light and dark, in build-native/portal-shots/
  - each game wears the picture the handheld shows for it, and the listing
    names its video, as the launcher's own lookup finds them (2026-11-20,
    metior on the Discord: "The web interface doesn't read from the
    EmulationStation folder structure for images and video like the OS
    itself does"): on a card with EmulationStation's layouts (Knulli's
    gamelist.xml, images/ and videos/, Skraper's media/, ArkOS's and ROGUE
    OS's downloaded_images/ and downloaded_videos/) and ZyperOS's own
    .media, every game's answers on the page are build-native/portal-serve
    games' (the shelf's scan and src/esmedia.h's game_media), a disc set's
    folder and a game in a folder of games too, each picture comes, and a
    picture or a gamelist.xml sent from the page shows on the next listing

No device is touched and nothing is fetched from the internet: the release
GitHub would answer is given to the page. Chrome is needed; without it the
check says so and fails, as a check that cannot run is not a pass.
"""
import argparse
import base64
import contextlib
import http.server
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time
from types import SimpleNamespace
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('readme_shots', ROOT / 'tools/readme-shots.py')
rs = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rs)

failures = 0


def check(ok, what):
    global failures
    print(('  ok: ' if ok else '  FAIL: ') + what, flush=True)
    if not ok:
        failures += 1


@contextlib.contextmanager
def scratch(prefix):
    """A temp folder, removed afterwards however long Chrome takes to let go:
    its helper processes can still write into the profile here for a moment
    after the browser has exited, and TemporaryDirectory's removal then
    failed the check (seen under make check's parallel run, 2026-11-06)"""
    path = tempfile.mkdtemp(prefix=prefix)
    try:
        yield path
    finally:
        for _ in range(50):
            shutil.rmtree(path, ignore_errors=True)
            if not os.path.exists(path):
                break
            time.sleep(0.1)


class Page:
    """A served page in a headless Chrome tab"""

    def __init__(self, chrome, base):
        self.profile = base / 'chrome'
        # Chrome's own lines kept, for a Chrome that never comes up
        self.err = base / 'chrome-stderr.txt'
        err = open(self.err, 'wb')
        self.browser = subprocess.Popen(
            [chrome, '--headless=new', '--remote-debugging-port=0', f'--user-data-dir={self.profile}',
             '--no-first-run', '--no-default-browser-check', '--disable-background-networking',
             '--disable-component-update', '--disable-sync', '--no-pings',
             # at the priority of a page in front, as tools/play-check.py's
             # CHROME_FLAGS says: covered or in the background, Chrome turns
             # its renderer down, and the page's timed steps came late
             '--disable-renderer-backgrounding', '--disable-background-timer-throttling',
             '--disable-backgrounding-occluded-windows', 'about:blank'],
            stdout=subprocess.DEVNULL, stderr=err)
        err.close()
        # Chrome writes its port once it is up: a minute at most, as a
        # loaded machine starts it slowly (2026-11-24: 10 s, under make
        # check's parallel run, left DevToolsActivePort unwritten)
        end = time.time() + 60
        while time.time() < end and self.browser.poll() is None:
            port = self.profile / 'DevToolsActivePort'
            if port.is_file() and port.read_text().strip():
                break
            time.sleep(0.1)
        port = self.profile / 'DevToolsActivePort'
        if not (port.is_file() and port.read_text().strip()):
            code = self.browser.poll()
            if code is None:
                self.browser.kill()
                self.browser.wait()
            raise RuntimeError(rs.chrome_failed(self.err, code))
        debug = port.read_text().split()[0]
        target = next(t for t in json.load(urllib.request.urlopen(f'http://127.0.0.1:{debug}/json/list'))
                      if t['type'] == 'page')
        self.dt = rs.DevTools(target['webSocketDebuggerUrl'])
        self.dt.call('Network.enable')
        self.dt.call('Emulation.setDeviceMetricsOverride', width=1280, height=800, deviceScaleFactor=1, mobile=False)
        self.dt.call('Emulation.setEmulatedMedia', features=[{'name': 'prefers-reduced-motion', 'value': 'reduce'}])

    def js(self, expr):
        r = self.dt.call('Runtime.evaluate', expression=expr, returnByValue=True, awaitPromise=True)
        if 'exceptionDetails' in r:
            raise RuntimeError(f'{expr[:60]}...: {r["exceptionDetails"]}')
        return r.get('result', {}).get('value')

    def until(self, expr, seconds=30):
        """expr again until it holds, at most `seconds`, and once more at the
        end: it returns as soon as it holds, so the ceiling is only how long
        a loaded machine may take, never a guess at how long a step takes"""
        end = time.time() + seconds
        while time.time() < end:
            if self.js(expr):
                return True
            time.sleep(0.1)
        return bool(self.js(expr))

    def close(self):
        self.browser.terminate()
        self.browser.wait()


class Server:
    """build-native/portal-serve over a card, with its stop question on stdin;
    `env`, more of the environment (a second card's stand-ins)"""

    def __init__(self, card, web, *args, env=None):
        self.p = subprocess.Popen([str(ROOT / 'build-native/portal-serve'), str(card), str(web), *args],
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
                                  env={**os.environ, **env} if env else None)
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


class Relay:
    """One address for the page across servers, as http://zyperos.local is
    the page's address over either link: the handheld closes one File
    Transfer and opens the next, a new server with a new PIN, at the same
    address. Each connection goes on to the server of the moment (to)."""

    def __init__(self):
        self.listen = socket.socket()
        self.listen.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.listen.bind(('127.0.0.1', 0))
        self.listen.listen(16)
        self.listen.settimeout(0.2)
        self.origin = f'http://127.0.0.1:{self.listen.getsockname()[1]}'
        self.port = None
        self.closed = False
        # Each connection's two ends, to the server of the moment
        self.lock = threading.Lock()
        self.pairs = []
        threading.Thread(target=self.accept, daemon=True).start()

    def to(self, server):
        """The next connections go to `server`, and every one still open to
        the last server is closed first, as a handheld's server closes the
        browser's connections as it stops. Left to pipe, a close went on
        only when its thread next ran: on a loaded runner the page's next
        questions went into a connection whose server was gone, and waited
        there for the relay"""
        with self.lock:
            for pair in self.pairs:
                for s in pair:
                    try:
                        s.shutdown(socket.SHUT_RDWR)
                    except OSError:
                        pass
            self.pairs = []
            self.port = int(server.origin.rsplit(':', 1)[1])
        return server

    def at(self, server):
        """The server as the page reaches it: the relay's address, its PIN"""
        return SimpleNamespace(origin=self.origin, pin=server.pin)

    def accept(self):
        while not self.closed:
            try:
                near, _ = self.listen.accept()
            except socket.timeout:
                continue
            except OSError:
                return
            near.settimeout(None)
            with self.lock:
                try:
                    far = socket.create_connection(('127.0.0.1', self.port))
                except OSError:
                    near.close()
                    continue
                self.pairs.append((near, far))
            for a, b in ((near, far), (far, near)):
                threading.Thread(target=self.pipe, args=(a, b), daemon=True).start()

    @staticmethod
    def pipe(a, b):
        """One way until either end closes, then both ends shut: a server
        that stops closes the browser's connection, as the handheld's does"""
        try:
            while True:
                data = a.recv(65536)
                if not data:
                    break
                b.sendall(data)
        except OSError:
            pass
        for s in (a, b):
            try:
                s.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass

    def close(self):
        self.closed = True
        self.listen.close()


# The page's questions for its link (askLink: a /link.js script of its own
# beside the one index.html loads, removed once it is answered or failed,
# the page named after the answer in the same step), counted from here on:
# WATCH_ASKS, then ASKED once each one made is done. A wait for the page's
# own answer, so the name it shows then is its last word on the link; the
# name was waited for a fixed 5 s, a guess at how long the page takes to
# ask a handheld one line.
WATCH_ASKS = """(() => {
    const mine = (n) => n.nodeName === 'SCRIPT' && n.getAttribute('src') === '/link.js';
    const asks = window.__asks = { made: 0, done: 0 };
    if (window.__asksSeen) __asksSeen.disconnect();
    window.__asksSeen = new MutationObserver((ms) => {
        for (const m of ms) {
            asks.made += [...m.addedNodes].filter(mine).length;
            asks.done += [...m.removedNodes].filter(mine).length;
        }
    });
    __asksSeen.observe(document.head, { childList: true });
    return true;
})()"""
ASKED = "!!window.__asks && __asks.made > 0 && __asks.done === __asks.made"


def fresh(page, url):
    """A new page at url: by way of about:blank, waited for, or Chrome holds
    the second navigation behind the first. An upload the page is in the middle
    of is let go first: the page asks before it is left (beforeunload), and
    the question would hold the navigation."""
    page.js("typeof sending === 'undefined' || (sending = false)")
    page.dt.call('Page.navigate', url='about:blank')
    page.until("location.href === 'about:blank'")
    page.dt.call('Page.navigate', url=url)


def signed_in(page, server, path='roms'):
    fresh(page, f'{server.origin}/#{path}')
    page.until("document.readyState === 'complete' && typeof sendPin === 'function'")
    page.js(f"sendPin({json.dumps(server.pin)})")
    return page.until("!document.getElementById('app').hidden && "
                      "(document.querySelectorAll('#list li').length > 0 || !document.getElementById('settings').hidden)")


# EmulationStation's layouts beside ZyperOS's own (DESIGN.md 11.40), with
# pictures a browser draws: the shelf's own pixel art and a photo
ES_PNG = ROOT / 'res/system-icons/NDS.png'
ES_JPG = ROOT / 'res/readme/zyper-photo.jpg'
ES_LIST = '''<?xml version="1.0"?>
<gameList>
	<game>
		<path>./Mario Kart DS (USA).nds</path>
		<name>Mario Kart DS</name>
		<image>./images/mkds-box.png</image>
		<video>./videos/mkds.mp4</video>
	</game>
</gameList>
'''


def es_card(card):
    """Each layout's games, and what the shelf shows for each:
    nds is Knulli's and Batocera's (gamelist.xml naming files no name rule
    finds, images/<name>-thumb.jpg and videos/<name>.mp4 by name, a game in
    a folder of games, one with ZyperOS's own cover over ES's, one with
    nothing); psx Skraper's media/ and, for a disc set in its own folder,
    ArkOS's and ROGUE OS's downloaded_images/ and downloaded_videos/; SNES
    ZyperOS's own .media, a game in a folder of games with its cover in its
    console's .media; gba a game whose picture comes from the page later"""
    roms = card / 'Roms'
    png, jpg = ES_PNG.read_bytes(), ES_JPG.read_bytes()

    def put(rel, data=b'game'):
        path = roms / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    put('nds/Mario Kart DS (USA).nds')
    put('nds/gamelist.xml', ES_LIST.encode())
    put('nds/images/mkds-box.png', png)
    put('nds/videos/mkds.mp4', b'mp4')
    put('nds/Tetris DS (Europe).nds')
    put('nds/images/Tetris DS (Europe)-thumb.jpg', jpg)
    put('nds/videos/Tetris DS (Europe).mp4', b'mp4')
    put('nds/Picross DS (Europe).nds')
    put('nds/images/Picross DS (Europe)-image.jpg', jpg)
    put('nds/.media/Picross DS (Europe).png', png)
    put('nds/Hacks/Hack DS.nds')
    put('nds/images/Hack DS-image.png', png)
    put('nds/Bare DS.nds')
    put('psx/Crash (USA).chd')
    put('psx/media/box2dfront/Crash (USA).png', png)
    put('psx/media/videos/Crash (USA).mp4', b'mp4')
    put('psx/Spyro (USA)/Spyro (USA).cue', b'FILE "Spyro (USA).bin" BINARY\n')
    put('psx/Spyro (USA)/Spyro (USA).bin')
    put('psx/downloaded_images/Spyro (USA).png', png)
    put('psx/downloaded_videos/Spyro (USA).mp4', b'mp4')
    put('SNES/Own Game.sfc')
    put('SNES/.media/Own Game.png', png)
    put('SNES/.media/Own Game.mp4', b'mp4')
    put('SNES/Hacks/Own Hack.sfc')
    put('SNES/.media/Own Hack.png', png)
    put('gba/Later.gba')


def shelf_games(card, web):
    """What the handheld shows for each game on the card, by its own scan and
    lookup (portal-serve games): {(folder, file): (dir, cover, video)}, the
    picture and the video as the page's paths, None for none"""
    out = subprocess.run([str(ROOT / 'build-native/portal-serve'), str(card), str(web), 'games'],
                         capture_output=True, text=True, check=True).stdout
    roms = str(card / 'Roms') + '/'
    page_path = lambda p: 'roms/' + p[len(roms):] if p.startswith(roms) else (p or None)
    games = {}
    for line in out.splitlines():
        folder, file, d, cover, video = line.split('\t')
        games[(folder, file)] = (int(d), page_path(cover), page_path(video))
    return games


# The page's upload jobs, each looked up by its file's name. The queue
# itself is no record: 2.5 s after its last file is done the page empties
# it (app.js's clean), and a look at queue[0] then threw, or a wait for
# the queue to be done never ended, when the check looked late
# (2026-11-24, make check's parallel run). BATCH starts a batch: every job
# the page queues from then on, kept as the page queues it.
BATCH = ("window.__jobs = []; if (!queue.__kept) { queue.__kept = true; "
         "queue.push = function (...j) { __jobs.push(...j); return Array.prototype.push.apply(this, j); }; }")
JOBS = "JSON.stringify(__jobs.map((j) => j.file.name + ' ' + j.state + ' ' + (j.why || '')))"


def held(page):
    """A finger held still until the page lifts what it is on: its own
    timer (app.js's dragLift, LIFT_MS after the press) has fired, waited
    for rather than slept for. A sleep of 0.7 s for the page's 0.45 s let
    the finger go before a loaded machine's timer came, and the row was
    never picked (2026-11-24, make check's parallel run). The lift itself
    is the page's: a page that never lifts a held row fails here."""
    return page.until("!!drag && drag.on")


def batch_went(*names):
    """The batch went: these files and no others queued, each done, nothing
    sending"""
    return (f"!sending && JSON.stringify(__jobs.map((j) => j.file.name).sort()) === {json.dumps(json.dumps(sorted(names), separators=(',', ':')))}"
            " && __jobs.every((j) => j.state === 'done')")


RELEASE = {'tag_name': 'v0.4.1', 'assets': [
    {'name': 'ZyperOS-pixel2-update.txt', 'size': 18000, 'browser_download_url': 'https://example.invalid/a'},
    {'name': 'ZyperOS-v0.4.1-pixel2-update.zpk', 'size': 38000000, 'browser_download_url': 'https://example.invalid/b'}]}


def _rel(tag, draft=False, pre=True, list_=True):
    v = tag.split('v', 1)[-1]
    assets = [{'name': 'ZyperOS-v%s-pixel2-update.zpk' % v, 'size': 9000000, 'browser_download_url': 'https://example.invalid/p'}]
    if list_:
        assets.append({'name': 'ZyperOS-pixel2-update.txt', 'size': 18000, 'browser_download_url': 'https://example.invalid/l'})
    return {'tag_name': tag, 'draft': draft, 'prerelease': pre, 'assets': assets}


# A game's folder of small files, as a port's is (the folder step)
FOLDER_FILES = 240

# A Brick's: the folder's list and pack, then the system's (app.js needed())
BRICK_FILES = ['ZyperOS-brick-update.txt', 'ZyperOS-v0.4.1-brick-update.zpk',
               'ZyperOS-brick-system.txt', 'ZyperOS-v0.4.1-brick-system.zpk']


class Downloads:
    """GitHub's release downloads, on another address than the page's as
    github.com is: /download/NAME sends on to /assets/NAME, which answers
    the file (its name, as its bytes) as an attachment, as GitHub does"""

    def __init__(self):
        class Handler(http.server.BaseHTTPRequestHandler):
            def do_GET(h):
                kind, name = h.path.split('/')[1:3]
                if kind == 'download':
                    h.send_response(302)
                    h.send_header('Location', '/assets/' + name)
                    h.send_header('Content-Length', '0')
                    h.end_headers()
                    return
                body = name.encode()
                h.send_response(200)
                h.send_header('Content-Type', 'application/octet-stream')
                h.send_header('Content-Disposition', 'attachment; filename=' + name)
                h.send_header('Content-Length', str(len(body)))
                h.end_headers()
                h.wfile.write(body)

            def log_message(h, *args):
                pass

        self.httpd = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
        self.origin = f'http://127.0.0.1:{self.httpd.server_address[1]}'
        threading.Thread(target=self.httpd.serve_forever, daemon=True).start()

    def release(self):
        return {'tag_name': 'v0.4.1', 'assets': [
            {'name': n, 'size': 9000000 if n.endswith('.zpk') else 18000,
             'browser_download_url': f'{self.origin}/download/{n}'} for n in BRICK_FILES]}

    def close(self):
        self.httpd.shutdown()
        self.httpd.server_close()


# The release list on the Test channel (docs/updates.md, "Channels"): rc.9
# before rc.10, so only the number decides; a test card, a draft, a kit and
# a candidate without the list, all newer, passed by
RELEASE_LIST = [_rel('test/v0.9.0-memtest.1'), _rel('v0.9.0-rc.1', draft=True), _rel('v0.9.0-kit.1'),
                _rel('v0.6.0-rc.1', list_=False), _rel('v0.5.0-rc.9'), _rel('v0.5.0-rc.10'),
                _rel('v0.4.1', pre=False)]


# ---- the second card ----------------------------------------------------------

LANGS = ('en', 'zh-Hans', 'es', 'pt-BR', 'fr', 'de', 'ja', 'it', 'vi', 'ko')
SHOTS = ROOT / 'build-native/portal-shots'


def string(sid, lang):
    """A string of res/strings in a language, as tools/i18n.py reads it"""
    name = sid.split('.')[0]
    at = None
    for line in (ROOT / 'res/strings' / f'{name}.txt').read_text(encoding='utf-8').splitlines():
        if line.startswith('['):
            at = line.strip('[]')
        elif at == sid and line.startswith(lang + ' = '):
            return line[len(lang) + 3:]
    raise KeyError(f'{sid} {lang}')


def card2_card(base):
    """A second card from another system: ROCKNIX's roms/ with its own
    folder names, a BIOS folder beside it; and cardslot's state file"""
    c2 = base / 'card2'
    for folder in ('psx', 'snes', 'gba', 'nds', 'n64', 'dreamcast', 'psp'):
        (c2 / 'roms' / folder).mkdir(parents=True)
    (c2 / 'roms/psx/Crash (USA).chd').write_bytes(b'disc' * 1000)
    (c2 / 'bios').mkdir()
    state = base / 'cardslot/state'
    state.parent.mkdir()
    return c2, state


def card2_state(state, word):
    """cardslot's state file, written whole and renamed in as cardslot does;
    None: no file, a cardslot that has said nothing"""
    if word is None:
        state.unlink(missing_ok=True)
        return
    tmp = state.with_suffix('.new')
    tmp.write_text(f'state {word}\nslot TF2\nfs exfat\n')
    tmp.replace(state)


def shot(page, name, dark=False):
    """The page as it is, light or dark, into build-native/portal-shots"""
    page.dt.call('Emulation.setEmulatedMedia', features=[
        {'name': 'prefers-reduced-motion', 'value': 'reduce'},
        {'name': 'prefers-color-scheme', 'value': 'dark' if dark else 'light'}])
    page.until("document.fonts.status === 'loaded'", 10)
    data = page.dt.call('Page.captureScreenshot', format='png')['data']
    SHOTS.mkdir(parents=True, exist_ok=True)
    (SHOTS / f'{name}.png').write_bytes(base64.b64decode(data))
    page.dt.call('Emulation.setEmulatedMedia', features=[{'name': 'prefers-reduced-motion', 'value': 'reduce'}])


CRUMBS = "document.getElementById('crumbs').textContent"
SIDE = """(() => { const id = (x) => document.getElementById(x), shown = (x) => id(x) && !id(x).hidden;
    return { places: [...document.querySelectorAll('#places button')].map((b) => [b.textContent,
        b.querySelector('img') ? b.querySelector('img').getAttribute('src')
                               : [...b.classList].find((c) => c.startsWith('i-')), b.classList.contains('dim')]),
    lines: [id('roomline').textContent, shown('room2') ? id('roomline2').textContent : null],
    cut: [...document.querySelectorAll('#places button, .room span, #crumbs > *')]
        .filter((e) => e.scrollWidth > e.clientWidth + 1).map((e) => e.textContent),
    crumbs: id('crumbs').textContent,
    note: shown('card2note') ? id('card2note').textContent : null,
    out: shown('cardout') ? id('cardoutmsg').textContent : null,
    tools: !id('tools').hidden,
    keys: [...document.querySelectorAll('*')].flatMap((e) => [e.getAttribute('aria-label') || '',
        e.childNodes.length === 1 && e.firstChild.nodeType === 3 ? e.textContent : ''])
        .filter((w) => /^[a-z_]+(\\.[a-z0-9_]+)+$/.test(w)) }; })()"""


def second_card(page, card, web, base):
    """The second card's place, in and out, and in every language (see the
    top); the names the handheld's, by res/strings"""
    c2, state = card2_card(base)
    env = {'ZYPEROS_CARD2': str(c2), 'ZYPEROS_CARDSLOT_STATE': str(state)}
    eight = ['ROMs', 'Music', 'Audiobooks', 'Videos', 'Menu Music', 'BIOS', 'Saves', 'Save States']

    print('a two-slot handheld whose cardslot has said nothing: today\'s page')
    server = Server(card, web, 'card2=TF2', 'space=26.2/64', env=env)
    check(signed_in(page, server) and page.until("document.getElementById('roomline').textContent !== ''"),
          'the page came up')
    got = page.js(SIDE)
    check([p[0] for p in got['places']] == eight and got['lines'] == ['26.1 GB free of 64.0 GB', None],
          f"no second card's place, one meter: {got['places']}, {got['lines']}")
    server.stop()

    print('the second card in:')
    card2_state(state, 'mounted')
    server = Server(card, web, 'card2=TF2', 'space=26.2/64', 'space2=76.8/256', env=env)
    check(signed_in(page, server, 'card2/roms') and page.until("(document.getElementById('roomline2') || {}).textContent"),
          'the page came up in the second card')
    got = page.js(SIDE)
    check([p[0] for p in got['places']] == ['ROMs', 'Second Card'] + eight[1:] and
          got['places'][1][1:] == ['i-card', False] and got['places'][0][1] == '/icons/ROMS.png',
          f"the second card is the place after ROMs, wearing the card's mark: {got['places']}")
    check(got['lines'] == ['System Card: 26.1 GB free of 64.0 GB', 'Second Card: 76.7 GB free of 256.0 GB'],
          f"a line and a meter for each card, by its name: {got['lines']}")
    check(got['crumbs'] == 'Second Card›roms' and
          got['note'] == 'The card as it is: its own folder names, as the handheld reads them.',
          f"its tree as the card has it, and the note under it: {got['crumbs']}, {got['note']}")
    rows = page.js("""[...document.querySelectorAll('#list li')].map((li) => [li.querySelector('.name').firstChild.textContent,
        (li.querySelector('.sys') || {}).textContent || '', (li.querySelector('.sico img') || {}).src || ''])""")
    psx = next((r for r in rows if r[0] == 'psx'), None)
    check(psx and psx[1] == 'PlayStation' and psx[2].endswith('/icons/PS1.png'),
          f"a system's folder by the card's own name, its system's name under it: {psx}")
    check(page.js("(entries.find((e) => e.name === 'psx') || {}).console === true"), "and it stays where it is")
    page.js("enqueue([new File(['new disc'], 'Spyro (USA).chd')], 'card2/roms/psx')")
    check(page.until("queue.length > 0 && queue.every((j) => j.state === 'done')") and
          (c2 / 'roms/psx/Spyro (USA).chd').read_bytes() == b'new disc',
          "an upload lands in the card's own folder")
    page.js("open('roms')")
    page.until("cwd === 'roms'")
    crumbs = page.js(CRUMBS)
    check(crumbs == 'ROMs · system card' and page.js("document.getElementById('card2note').hidden"),
          f"ROMs says it is the system card's: {crumbs}")
    shot(page, 'en-card2-roms')

    print('pulled out:')
    card2_state(state, 'absent')
    # The page hears it at its next question: the room, asked again until
    # the handheld's poll has read the state file
    check(page.until("drawRoom(), roots[1] && roots[1].out === true && document.getElementById('room2').hidden"),
          'the room says it went')
    got = page.js(SIDE)
    check(got['places'][1][1:] == ['i-card-out', True] and got['lines'] == ['System Card: 26.1 GB free of 64.0 GB', None],
          f"the place dim with the card crossed, its line gone: {got['places'][1]}, {got['lines']}")
    page.js("open('card2')")
    check(page.until("!(document.getElementById('cardout') || { hidden: true }).hidden"), 'opening it says so')
    got = page.js(SIDE)
    check(got['out'] == 'The second card is not in TF2.' and not got['tools'] and got['note'] is None,
          f"the handheld's words, by its slot, and no upload: {got['out']}, tools {got['tools']}")
    shot(page, 'en-card2-out')
    # On a phone, Upload floats over the page: it goes too, and the page
    # around the words is the page as it is anywhere else
    page.dt.call('Emulation.setDeviceMetricsOverride', width=390, height=844, deviceScaleFactor=2, mobile=True)
    phone = page.js("""({ fab: getComputedStyle(document.getElementById('fab')).display,
        pad: getComputedStyle(document.getElementById('app')).paddingTop })""")
    check(phone['fab'] == 'none' and phone['pad'] == '0px', f"a phone's Upload goes with the card out: {phone}")
    shot(page, 'en-card2-out-phone')
    page.dt.call('Emulation.setDeviceMetricsOverride', width=1280, height=800, deviceScaleFactor=1, mobile=False)
    page.js("queue.length = 0; enqueue([new File(['late'], 'Late.chd')], 'card2/roms/psx')")
    check(page.until("queue.length === 1 && queue[0].state === 'failed'") and
          page.js("queue[0].why") == 'The second card is not in TF2.' and
          not (c2 / 'roms/psx/Late.chd').exists(),
          f"an upload to it is refused, and says why: {page.js('queue.length && queue[0].why')}")

    print('put back:')
    card2_state(state, 'mounted')
    check(page.until("drawRoom(), roots[1] && roots[1].out === false && !document.getElementById('room2').hidden && "
                     "document.getElementById('cardout').hidden && cwd === 'card2' && entries.length === 2"),
          'the place is in again, its tree and its line with it')
    server.stop()

    print("the second card in every language, light and dark:")
    for lang in LANGS:
        card2_state(state, 'mounted')
        server = Server(card, web, 'card2=TF2', 'space=26.2/64', 'space2=76.8/256', f'lang={lang}', env=env)
        ok = signed_in(page, server, 'card2/roms') and page.until(
            "(document.getElementById('roomline2') || {}).textContent")
        got = page.js(SIDE)
        second = string('transfer.root_card2', lang)
        check(ok and got['places'][1][0] == second and got['lines'][0].startswith(string('web.room.system_card', lang)) and
              got['lines'][1].startswith(second) and got['note'] == string('web.card2.note', lang),
              f"{lang}: the place, the lines and the note in its words: {got['places'][1][0]}, {got['lines']}, {got['note']}")
        check(not got['keys'] and not got['cut'], f"{lang}: every word found its string, none cut: {got['keys']}, {got['cut']}")
        shot(page, f'{lang}-card2')
        shot(page, f'{lang}-card2-dark', dark=True)
        page.js("open('roms')")
        page.until("cwd === 'roms'")
        crumb = string('web.crumb.system_card', lang).replace('%s', string('transfer.root_roms', lang))
        crumbs = page.js(CRUMBS)
        check(crumbs == crumb, f"{lang}: ROMs's heading: {crumbs}")
        card2_state(state, 'absent')
        page.until("drawRoom(), roots[1] && roots[1].out === true")
        page.js("open('card2')")
        page.until("!(document.getElementById('cardout') || { hidden: true }).hidden")
        got = page.js(SIDE)
        check(got['out'] == string('hare.card2_out', lang).replace('%s', 'TF2') and not got['cut'],
              f"{lang}: the card out, in its words: {got['out']}, cut {got['cut']}")
        shot(page, f'{lang}-card2-out')
        server.stop()
    print(f'  (the pictures: {SHOTS.relative_to(ROOT)}/)')


def throttle(page, up):
    """Uploads at `up` bytes a second, or as fast as they go (-1)"""
    page.dt.call('Network.emulateNetworkConditions', offline=False, latency=0,
                 downloadThroughput=-1, uploadThroughput=up)


# The handheld's own word on its transfers (GET /api/state), asked from the
# page with its sign-in
STATE = "fetch('/api/state', { cache: 'no-store' }).then((r) => r.json())"


def time_left_and_stop(page, server, card):
    """The time left for a batch, then the handheld stopping after the file
    on its way: `server` signed in to with the page in roms/NES, and gone
    after, as the handheld closes"""
    print('the time left, and the handheld stopping after the file on its way:')
    nes = card / 'Roms/NES'
    queue_left = "document.getElementById('queueleft').textContent"
    # Slow enough that the time left shows for half a minute: it comes once
    # three seconds have gone by, and a loaded machine still reads it well
    # before the batch is done
    throttle(page, 65536)
    page.js(BATCH + "; enqueue([new File([new Uint8Array(1500000)], 'Spacegulls.nes'), "
            "new File([new Uint8Array(400000)], 'Witch n Wiz.nes'), "
            "new File([new Uint8Array(400000)], 'From Below.nes')], 'roms/NES')")
    shown = page.until(f"/ left · about \\d+ (s|min)$/.test({queue_left})")
    # The line against what the queue has not sent yet, read in the same
    # moment: every file's bytes, the ones waiting too (2026-12-12: the
    # line said "0 B left · about 5 s" all the way through a batch, the
    # files of neither card counted)
    said, want, left = page.js(f"""(() => {{
        const left = queue.reduce((n, j) => n + (j.state === 'done' ? 0 : j.file.size - (j.loaded || 0)), 0);
        return [{queue_left}, human(left), left]; }})()""")
    # and the time this batch's own: at 64 KiB/s what is left takes
    # left/65536 s, and the page's speed, a few seconds of it with the
    # first bytes' burst, is never twice that. The last batch's words,
    # kept for a second, said "about 5 s" (2026-12-12, Linux: "2.3 MB left
    # · about 5 s" before a second had gone by)
    eta = re.search(r'about (\d+) (s|min)$', said or '')
    secs = int(eta.group(1)) * (60 if eta.group(2) == 'min' else 1) if eta else 0
    check(shown and left > 0 and said.startswith(want + ' left · about ') and secs * 2 * 65536 >= left,
          f'the queue says what is left and the time: {said} ({want} not sent yet)')
    throttle(page, -1)
    check(page.until(batch_went('Spacegulls.nes', 'Witch n Wiz.nes', 'From Below.nes')),
          'and the batch went: ' + page.js(JOBS))
    page.js("fresh()")

    # The stop, with Lizard on its way: a crawl (a minute and a half for
    # Lizard) keeps it going until the handheld has taken the stop (its own
    # word), then the rest of it goes at once. So the file ends right after the stop, sooner than the page
    # asks the handheld again (every two seconds), as a small file does; the
    # handheld closes as soon as it is in, and the page hears it in the
    # answer to that file. The stop said when the time left showed came at a
    # moment of the browser's choosing: on a loaded machine with Lizard in
    # and Micro Mages on its way, and the page, asking too late, took the
    # handheld gone for a drop (2026-12-12, "Waiting for the handheld")
    throttle(page, 16384)
    page.js(BATCH + "; enqueue([new File([new Uint8Array(1500000)], 'Lizard.nes'), "
            "new File([new Uint8Array(400000)], 'Micro Mages.nes'), "
            "new File([new Uint8Array(400000)], 'Alter Ego.nes')], 'roms/NES')")
    ego = (nes / 'Alter Ego.nes').read_bytes()
    on_way = page.until(STATE + ".then((s) => s.uploads === 1)") and page.js("__jobs[0].state") == 'sending'
    server.say('after')
    check(on_way and page.until(STATE + ".then((s) => s.closing && s.uploads === 1)"),
          'the handheld stops after the file on its way: ' + page.js(JOBS))
    throttle(page, -1)
    check(page.until("document.getElementById('queuehead').textContent === '1 sent, 2 not sent'"),
          'the file on its way finished and the rest stayed: ' +
          str(page.js("document.getElementById('queuehead').textContent")))
    check('closing' in (page.js(queue_left) or ''), 'the panel says the handheld closed it')
    try:
        gone = server.p.wait(timeout=30) == 0
    except subprocess.TimeoutExpired:
        gone = False
    check(gone, 'and File Transfer closed once it was in')
    check((nes / 'Lizard.nes').read_bytes() == bytes(1500000) and not (nes / 'Micro Mages.nes').exists() and
          (nes / 'Alter Ego.nes').read_bytes() == ego and not list(nes.glob('*.part')),
          'on the card: the first file, whole, and nothing of the rest')
    server.stop()


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--chrome', default=rs.CHROME)
    args = ap.parse_args()
    if not Path(args.chrome).is_file():
        print(f'FAIL: no browser at {args.chrome} (--chrome PATH)')
        return 1
    # make check-portal has just built it; run alone, this builds it once
    if not (ROOT / 'build-native/portal-serve').is_file():
        subprocess.run(['make', '-s', 'build-native/portal-serve'], cwd=ROOT, check=True)
    with scratch('zyperos-portal-check-') as temporary:
        base = Path(temporary)
        card, web = base / 'card', base / 'web'
        rs.portal_card(card)
        # ROGUE OS's menu music folder, an ordinary folder since 1.0.5
        (card / 'Roms/BGM').mkdir(exist_ok=True)
        rs.web_dir(web)
        (card / 'Roms/NES/.media').mkdir()
        page = Page(args.chrome, base)
        try:
            print('the folders, their art, and what is hidden:')
            server = Server(card, web, 'usb', 'update=off')
            check(signed_in(page, server), 'the page came up past the PIN')
            got = page.js("""(() => { const row = (n) => [...document.querySelectorAll('#list li')]
                .find((li) => li.querySelector('.name').textContent === n);
                const src = (n) => { const r = row(n); const i = r && r.querySelector('.sico img');
                    return i ? i.getAttribute('src') : null; };
                return { nes: src('NES'), aw: src('Atomiswave'), bgm: src('BGM'), snes: src('SNES'),
                         tile: row('NES') && row('NES').querySelector('.sico').style.getPropertyValue('--sys'),
                         places: [...document.querySelectorAll('#places button')].map((b) =>
                             b.querySelector('img') ? b.querySelector('img').getAttribute('src')
                                                    : [...b.classList].find((c) => c.startsWith('i-'))) }; })()""")
            check(got['nes'] == '/icons/NES.png' and got['snes'] == '/icons/SNES.png', f"consoles wear the shelf's art: {got}")
            check(got['aw'] == '/icons/AW.png', 'Atomiswave, with no games, has its art')
            check(got['bgm'] == '/icons/FOLDER.png', f"Roms/BGM is an ordinary folder: {got['bgm']}")
            check(bool(got['tile']), "a console's tile is in its color")
            server.stop()
            # Folder Color (MENU > Display > Theme): every console's tile in
            # its color, and each its own again without it
            server = Server(card, web, 'usb', 'update=off', 'folders=teal')
            check(signed_in(page, server), 'the page came up with Folder Color on Teal')
            tiles = page.js("""(() => { const tile = (n) => { const r = [...document.querySelectorAll('#list li')]
                .find((li) => li.querySelector('.name').textContent === n);
                return r && r.querySelector('.sico').style.getPropertyValue('--sys'); };
                return [tile('NES'), tile('SNES'), tile('BGM')]; })()""")
            check(tiles[0] == tiles[1] == '#3FD4C0' and not tiles[2],
                  f"Folder Color takes every console's tile, and no other folder's: {tiles}")
            server.stop()
            server = Server(card, web, 'usb', 'update=off')
            check(signed_in(page, server), 'and the page came up again as it ships')
            check(got['places'] == ['/icons/ROMS.png', '/icons/MUSIC.png', '/icons/BOOKS.png', '/icons/VIDEOS.png',
                                    '/icons/BGM.png', '/icons/BIOS.png', '/icons/SAVES.png', '/icons/STATES.png'],
                  f"the card's folders wear theirs, Music its vinyl album, Menu Music the cassette: {got['places']}")
            # Lazy, so the ones on screen: those below come as they scroll in
            check(page.until("[...document.querySelectorAll('#list .sico img, #places img')]"
                             ".filter((i) => i.getBoundingClientRect().top < innerHeight)"
                             ".every((i) => i.complete && i.naturalWidth > 0)"),
                  'every picture on screen came')
            page.js("go('roms/NES', 'none')")
            check(page.until("cwd === 'roms/NES'") and
                  not page.js("[...document.querySelectorAll('#list .name')].some((n) => n.textContent === '.media')"),
                  '.media is not listed')
            page.js("document.getElementById('showhidden').click(); go('roms/NES', 'none')")
            check(page.until("[...document.querySelectorAll('#list .name')].some((n) => n.textContent === '.media')"),
                  'Show hidden folders lists it')
            page.js("document.getElementById('showhidden').click()")

            print("each game's picture and video, as the handheld finds them:")
            es_card(card)
            server.stop()
            server = Server(card, web, 'usb', 'update=off')
            check(signed_in(page, server), 'the page came up over a card with EmulationStation folders')
            listing = lambda path: page.js(f"api('GET', '/api/list?p=' + enc({json.dumps(path)}))"
                                           ".then((r) => r.json())")['entries']
            # A folder listed before it has ES's media, and a picture and a
            # gamelist.xml sent from the page: on the next listing
            check(not any(e.get('cover') for e in listing('roms/gba')), 'gba has no picture yet')
            sent = page.js("""(async () => {
                await api('POST', '/api/mkdir?p=' + enc('roms/gba/images'));
                await api('POST', '/api/mkdir?p=' + enc('roms/gba/clips'));
                await putFile('roms/gba/images/Later-image.png', await (await fetch('/icons/GBA.png')).blob());
                await putFile('roms/gba/clips/Later.mp4', new Blob(['mp4']));
                await putFile('roms/gba/gamelist.xml', new Blob(['<gameList><game><path>./Later.gba</path>' +
                    '<video>./clips/Later.mp4</video></game></gameList>']));
                return 'sent'; })().catch((e) => e.message)""")
            check(sent == 'sent', f'the picture and the list went: {sent}')
            later = {e['name']: e for e in listing('roms/gba')}.get('Later.gba', {})
            check(later.get('cover') == 'roms/gba/images/Later-image.png' and
                  later.get('video') == 'roms/gba/clips/Later.mp4',
                  f'and the next listing has them: {later}')
            games = shelf_games(card, web)
            want = {('nds', 'Mario Kart DS (USA).nds'): ('roms/nds/images/mkds-box.png', 'roms/nds/videos/mkds.mp4'),
                    ('nds', 'Tetris DS (Europe).nds'): ('roms/nds/images/Tetris DS (Europe)-thumb.jpg',
                                                         'roms/nds/videos/Tetris DS (Europe).mp4'),
                    ('nds', 'Picross DS (Europe).nds'): ('roms/nds/.media/Picross DS (Europe).png', None),
                    ('nds', 'Hacks/Hack DS.nds'): ('roms/nds/images/Hack DS-image.png', None),
                    ('nds', 'Bare DS.nds'): (None, None),
                    ('psx', 'Crash (USA).chd'): ('roms/psx/media/box2dfront/Crash (USA).png',
                                                 'roms/psx/media/videos/Crash (USA).mp4'),
                    ('psx', 'Spyro (USA)/Spyro (USA).cue'): ('roms/psx/downloaded_images/Spyro (USA).png',
                                                            'roms/psx/downloaded_videos/Spyro (USA).mp4'),
                    ('SNES', 'Own Game.sfc'): ('roms/SNES/.media/Own Game.png', 'roms/SNES/.media/Own Game.mp4'),
                    ('SNES', 'Hacks/Own Hack.sfc'): ('roms/SNES/.media/Own Hack.png', None),
                    ('gba', 'Later.gba'): ('roms/gba/images/Later-image.png', 'roms/gba/clips/Later.mp4')}
            got = {k: games.get(k, (0, 'not a game', ''))[1:] for k in want}
            check(got == want, f"the handheld's lookup finds each layout's: {got}")
            # Every game on the card, the page's answers against the handheld's:
            # a game is the entry its launch path names in the folder it is in
            place = lambda folder, file, d: (f'roms/{folder}' + (f'/{file[:d]}' if d else ''),
                                             file[d + 1 if d else 0:].split('/')[0])
            lists, wrong = {}, []
            for (folder, file), (d, cover, video) in sorted(games.items()):
                where, entry = place(folder, file, d)
                if where not in lists:
                    lists[where] = {e['name']: e for e in listing(where)}
                row = lists[where].get(entry, {})
                if (row.get('cover'), row.get('video')) != (cover, video):
                    wrong.append(f"{folder}/{file}: page {row.get('cover')}, {row.get('video')}; "
                                 f"handheld {cover}, {video}")
            check(len(games) >= len(want) and not wrong,
                  f"every game's picture and video on the page are the handheld's ({len(games)} games): {wrong}")
            # And drawn: each row's picture is the one named, and it came
            for where in ['roms/nds', 'roms/nds/Hacks', 'roms/psx', 'roms/SNES', 'roms/SNES/Hacks', 'roms/gba']:
                page.js(f"go({json.dumps(where)}, 'none')")
                page.until(f"cwd === {json.dumps(where)}")
                shown = lambda: page.js("""Object.fromEntries([...document.querySelectorAll('#list li')].map((li) => {
                    const i = li.querySelector('img.cover');
                    return [li.querySelector('.name').textContent,
                            i ? [new URL(i.src).searchParams.get('p'), i.complete && i.naturalWidth > 0] : null]; }))""")
                expect = {}
                for (folder, file), (d, cover, video) in games.items():
                    at, entry = place(folder, file, d)
                    if at == where:
                        expect[entry] = [cover, True] if cover else None
                page.until(f"(() => {{ const want = {json.dumps(expect)}; "
                           "return [...document.querySelectorAll('#list li')].every((li) => { "
                           "const w = want[li.querySelector('.name').textContent]; const i = li.querySelector('img.cover'); "
                           "return !w || (i && i.complete && i.naturalWidth > 0); }); })()")
                rows = shown()
                bad = {n: (rows.get(n), w) for n, w in expect.items() if rows.get(n) != w}
                check(not bad, f'{where}: each game wears its picture, and it came: {bad or sorted(expect)}')

            print("a console's .media, dropped or picked, and nothing else hidden:")
            # A picked folder as the Upload folder picker hands it over, each
            # file with its path inside the folder, and a dropped one as the
            # entries API walks it: a Mac's litter beside the games and inside
            # .media, a hidden folder, and the covers in .media
            page.js("""window.__picked = (() => {
                const f = (path, text) => { const x = new File([text], path.split('/').pop());
                    Object.defineProperty(x, 'webkitRelativePath', { value: path }); return x; };
                return picked([f('Pick/Game.nes', 'GAME'), f('Pick/.DS_Store', 'x'), f('Pick/._Game.nes', 'x'),
                    f('Pick/.media/Game.png', 'COVER1'), f('Pick/.media/.DS_Store', 'x'),
                    f('Pick/.media/._Game.png', 'x'), f('Pick/.hidden/x.png', 'x'),
                    f('Pick/.media/.thumbs/y.png', 'x')]); })()""")
            got = page.js("[window.__picked.dirs, window.__picked.files.map((f) => f.rel + '/' + f.file.name)]")
            check(got == [['Pick', 'Pick/.media'], ['Pick/Game.nes', 'Pick/.media/Game.png']],
                  f'a picked folder keeps .media and leaves the rest hidden out: {got}')
            page.js(BATCH + "; enqueueTree(window.__picked, 'roms/NES')")
            check(page.until(batch_went('Game.nes', 'Game.png')), 'the picked folder went up: ' + page.js(JOBS))
            page.js(BATCH + """; (() => {
                const file = (name, text) => ({ name, isFile: true, isDirectory: false,
                    file: (ok) => ok(new File([text], name)) });
                const dir = (name, kids) => ({ name, isFile: false, isDirectory: true, createReader: () => {
                    let given = false;
                    return { readEntries: (ok) => { ok(given ? [] : kids); given = true; } }; } });
                const media = dir('.media', [file('Contra.png', 'COVER2'), file('.DS_Store', 'x'),
                    file('._Contra.png', 'x'), dir('.Trashes', [file('z.png', 'x')])]);
                dropped({ items: [{ webkitGetAsEntry: () => media }], files: [] }, 'roms/NES'); })()""")
            check(page.until(batch_went('Contra.png')), "a console's .media dropped onto its folder went up: " + page.js(JOBS))
            nes = card / 'Roms/NES'
            check((nes / 'Pick/Game.nes').read_bytes() == b'GAME' and
                  (nes / 'Pick/.media/Game.png').read_bytes() == b'COVER1',
                  "the picked folder's game and its cover in its .media")
            check((nes / '.media/Contra.png').read_bytes() == b'COVER2', "the dropped cover in NES's .media")
            hidden = sorted(str(p.relative_to(card)) for p in nes.rglob('*')
                            if any(part.startswith('.') and part != '.media' for part in p.relative_to(nes).parts))
            check(not hidden, f'nothing hidden but .media reached the card: {hidden}')
            page.js("fresh()")

            print('a folder of hundreds of small files, picked whole:')
            # 2026-12-11, USB File Transfer on an R36S on 1.1.1: a game's folder of
            # 2,500 small files went at two or three files a second, and the
            # browser ground to a halt. Every step of every file made the
            # page draw its whole list of uploads again, each row made anew,
            # so each file cost more the longer the queue was. Here a folder
            # of FOLDER_FILES files in folders, as the Upload folder picker
            # hands it over: each lands to the byte, and the page makes each
            # file's row once, whatever the length of the queue.
            big = base / 'big' / 'Big Game'
            sent = {}
            for i in range(FOLDER_FILES):
                f = big / ('Content', 'Data', 'Maps')[i % 3] / f'Part{i // 40:02d}' / f'Asset{i:04d}.xnb'
                f.parent.mkdir(parents=True, exist_ok=True)
                f.write_bytes(bytes([i % 251]) * (500 + i % 7 * 300))
                sent[f.relative_to(big.parent)] = f.read_bytes()
            ports = card / 'Roms/Ports'
            page.js("go('roms/Ports', 'none')")
            page.js(BATCH + """; window.__rows = 0;
                window.__rowsSeen = new MutationObserver((ms) => { for (const r of ms) for (const a of r.addedNodes)
                    if (a.nodeType === 1 && a.classList.contains('job')) __rows++; });
                __rowsSeen.observe(document.getElementById('queuelist'), { childList: true });""")
            picker = page.dt.call('Runtime.evaluate', expression="document.getElementById('folderpicker')")
            page.dt.call('DOM.setFileInputFiles', objectId=picker['result']['objectId'], files=[str(big)])
            went = page.until(f"!sending && __jobs.length === {FOLDER_FILES} && __jobs.every((j) => j.state === 'done')", 180)
            landed = {p.relative_to(ports): p.read_bytes() for p in (ports / 'Big Game').rglob('*') if p.is_file()}
            done = page.js("__jobs.filter((j) => j.state === 'done').length")
            check(went and landed == sent,
                  f'all {FOLDER_FILES} went up and each is on the card to the byte: '
                  f'{sum(landed.get(k) == v for k, v in sent.items())} of {len(sent)} on the card, {done} done')
            rows = page.js("__rowsSeen.disconnect(), __rows")
            check(rows == FOLDER_FILES, f"the page made each file's row once: {rows} rows for {FOLDER_FILES} files")
            page.js("fresh()")
            shutil.rmtree(ports / 'Big Game', ignore_errors=True)

            print('files of an exact multiple of 128 KiB, and the rest:')
            # Safari never hears the answer to a PUT of such a size, so the
            # page sends it with a trailer the handheld takes off: here, that
            # it does, for the queue and for a cover, and the card has each
            # file to the byte. Chrome hears every answer either way.
            page.js(BATCH + """; (() => {
                window.__puts = [];
                const open = XMLHttpRequest.prototype.open;
                XMLHttpRequest.prototype.open = function (m, url) { window.__puts.push(url); return open.apply(this, arguments); };
                const f = (name, n) => new File([new Uint8Array(n).map((_, i) => i * 7 % 251)], name);
                enqueue([f('k128.bin', 131072), f('k256.bin', 262144), f('k0.bin', 0), f('k1.bin', 1000)], 'roms/NES');
                window.__cover = putFile('roms/NES/.media/k128.png', f('k128.png', 131072)).then(() => 'ok', (e) => e.message);
            })()""")
            check(page.until(batch_went('k128.bin', 'k256.bin', 'k0.bin', 'k1.bin')) and page.js("window.__cover") == 'ok',
                  'they went up: ' + page.js(JOBS))
            puts = page.js("window.__puts")
            check(len(puts) == 4 and all(u.endswith('&trailer=16') == ('k1.bin' not in u) for u in puts),
                  f'the multiples of 128 KiB, an empty one too, went with the trailer, and only they: {puts}')
            pattern = bytes(i * 7 % 251 for i in range(262144))
            sizes = {name: (nes / name).read_bytes() for name in ('k128.bin', 'k256.bin', 'k0.bin', 'k1.bin')}
            check(sizes == {'k128.bin': pattern[:131072], 'k256.bin': pattern, 'k0.bin': b'', 'k1.bin': pattern[:1000]},
                  'each is on the card to the byte: ' + str({k: len(v) for k, v in sizes.items()}))
            check((nes / '.media/k128.png').read_bytes() == pattern[:131072], 'and the cover, to the byte')
            check(not list(nes.rglob('*.part')), 'no part-file is left')
            page.js("fresh()")

            print('room on the card:')
            page.js("go('roms/NES', 'none')")
            page.js("""(() => { const f = (n, s) => { const x = new File(['x'], n); Object.defineProperty(x, 'size', { value: s }); return x; };
                window.__fit = fitting([f('a.nes', 1e15), f('b.nes', 1000), f('c.nes', 2000)]); })()""")
            check(page.until("!document.getElementById('dialog').hidden"), 'a batch that does not fit is asked about')
            words = page.js("[document.getElementById('dlghead').textContent, document.getElementById('dlgyes').textContent]")
            check(words[0] == 'Not enough room on the card' and words[1] == 'Send the 2 that fit',
                  f'it offers the ones that fit: {words}')
            page.js("document.getElementById('dlgyes').click()")
            check(page.js("window.__fit.then((f) => f.map((x) => x.name).join(','))") == 'b.nes,c.nes',
                  'the files that fit, in their order')

            time_left_and_stop(page, server, card)

            print('Settings, and the update over the cable:')
            server = Server(card, web, 'usb', 'update=off')
            check(signed_in(page, server, 'settings'), 'Settings opened from its place in the address')
            # Opened straight at #settings, no folder listed yet: the card's
            # folders are in the sidebar and the chips all the same, none
            # lit, and one goes back to its games (2026-12-14: they were not
            # drawn, and the address had to be cleared to leave Settings)
            check(page.until("roots.length > 0 && "
                             "document.querySelectorAll('#places button').length === roots.length && "
                             "document.querySelectorAll('#chips button').length === roots.length && "
                             "!document.querySelector('#places .on, #chips .on')"),
                  'the card\'s folders are in the sidebar beside Settings, none lit')
            page.js("document.querySelector('#places button').click()")
            check(page.until("document.getElementById('settings').hidden && "
                             "document.querySelectorAll('#list li').length > 0 && location.hash === '#roms'"),
                  'and the first one opens its folder from there')
            check(page.until("/no release key/.test(document.getElementById('updbody').textContent)"),
                  'an image with no release key says updates are off, and why')
            server.stop()
            server = Server(card, web, 'usb', 'update=on')
            fresh(page, f'{server.origin}/#settings')
            page.until("document.readyState === 'complete' && typeof sendPin === 'function'")
            page.js("window.ZYPEROS_RELEASES = 'data:application/json,' + encodeURIComponent(" +
                    json.dumps(json.dumps(RELEASE)) + ")")
            page.js(f"sendPin({json.dumps(server.pin)})")
            check(page.until("/0\\.4\\.1 is out/.test(document.getElementById('updbody').textContent)"),
                  'the newest release is offered, with the files it takes')
            # The pack an exact 256 KiB: the update's files go with the
            # trailer too, and land without it
            page.js("upTake([new File(['zyperos-update 1\\n'], 'ZyperOS-pixel2-update.txt'), "
                    "new File([new Uint8Array(262144)], 'ZyperOS-v0.4.1-pixel2-update (1).zpk')])")
            check(page.until("/is ready/.test(document.getElementById('updbody').textContent)", 30),
                  'sent, checked and installed: ' + str(page.js("document.getElementById('updbody').innerText.split('\\n')[0]")))
            cable = card / '.userdata/pixel2/update/cable'
            check((cable / 'ZyperOS-pixel2-update.txt').is_file() and
                  (cable / 'ZyperOS-v0.4.1-pixel2-update.zpk').read_bytes() == bytes(262144),
                  'the files landed under their own names, a browser\'s "(1)" off, the 256 KiB one to the byte')
            server.stop()
            # The handheld on the Test channel: the newest release candidate
            # with its list, from the release list, as the update program
            # picks it; on Stable the list is never read
            for chan, want in (('test', '0\\.5\\.0-rc\\.10 is out'), ('on', '0\\.4\\.1 is out')):
                server = Server(card, web, 'usb', 'update=' + chan)
                fresh(page, f'{server.origin}/#settings')
                page.until("document.readyState === 'complete' && typeof sendPin === 'function'")
                page.js("window.ZYPEROS_RELEASES = 'data:application/json,' + encodeURIComponent(" +
                        json.dumps(json.dumps(RELEASE)) + ")")
                page.js("window.ZYPEROS_RELEASE_LIST = 'data:application/json,' + encodeURIComponent(" +
                        json.dumps(json.dumps(RELEASE_LIST)) + ")")
                page.js(f"sendPin({json.dumps(server.pin)})")
                check(page.until(f"/{want}/.test(document.getElementById('updbody').textContent)"),
                      ('Test: the newest release candidate, no test card, draft or kit' if chan == 'test'
                       else 'Stable: the latest release, the list not read') + ': ' +
                      str(page.js("document.getElementById('updbody').innerText.split('\\n')[0]")))
                server.stop()

            # A Brick on 0.4.1 whose system is still 0.4.0: four files, the
            # folder's and the system's. GitHub is another site, so a browser
            # ignores a link's download there and opens each as a page in the
            # tab, and links clicked for the person at once cancelled one
            # another: only the last came. Each control in step 1 is clicked
            # as a person does, the next once the file before is on the
            # computer.
            server = Server(card, web, 'usb', 'update=system')
            github = Downloads()
            got = base / 'downloads'
            got.mkdir()
            page.dt.call('Page.setDownloadBehavior', behavior='allow', downloadPath=str(got))

            def landed():
                return sorted(f.name for f in got.iterdir() if not f.name.endswith('.crdownload'))

            def until_landed(n, seconds=30):
                end = time.time() + seconds
                while time.time() < end and len(landed()) < n:
                    time.sleep(0.1)
                return len(landed()) >= n

            try:
                fresh(page, f'{server.origin}/#settings')
                page.until("document.readyState === 'complete' && typeof sendPin === 'function'")
                page.js("window.ZYPEROS_RELEASES = 'data:application/json,' + encodeURIComponent(" +
                        json.dumps(json.dumps(github.release())) + ")")
                page.js(f"sendPin({json.dumps(server.pin)})")
                check(page.until("/0\\.4\\.1 is out\\. The handheld's system is 0\\.4\\.0\\./"
                                 ".test(document.getElementById('updbody').textContent)"),
                      'a system behind its folder: the heading names the system\'s version: ' +
                      str(page.js("document.getElementById('updbody').innerText.split('\\n')[0]")))
                step1 = "document.querySelectorAll('#updbody .steps > li:first-child .i-down')"
                links = page.js(f"[...{step1}].map((a) => [a.textContent, a.href || ''])") or []
                check(links == [[n, f'{github.origin}/download/{n}'] for n in BRICK_FILES],
                      f'step 1 has a link of its own for each of the four files, in order: {links}')
                here = page.js("location.href")
                for i in range(len(links)):
                    page.js(f"{step1}[{i}].scrollIntoView({{ block: 'center' }})")
                    x, y = page.js(f"(() => {{ const b = {step1}[{i}].getBoundingClientRect();"
                                   " return [b.left + b.width / 2, b.top + b.height / 2]; })()")
                    page.dt.call('Input.dispatchMouseEvent', type='mouseMoved', x=x, y=y)
                    page.dt.call('Input.dispatchMouseEvent', type='mousePressed', x=x, y=y, button='left', clickCount=1)
                    page.dt.call('Input.dispatchMouseEvent', type='mouseReleased', x=x, y=y, button='left', clickCount=1)
                    until_landed(i + 1)
                until_landed(len(BRICK_FILES), 5)
                check(landed() == sorted(BRICK_FILES) and
                      all((got / n).read_bytes() == n.encode() for n in landed()),
                      f'each link clicked brought its own file to the computer, all four: {landed()}')
                check(page.js("location.href") == here and page.js("!!document.querySelector('#updbody .steps')"),
                      'and the page stayed where it was')
                if landed() == sorted(BRICK_FILES):
                    picker = page.dt.call('Runtime.evaluate', expression="document.getElementById('updpicker')")
                    page.dt.call('DOM.setFileInputFiles', objectId=picker['result']['objectId'],
                                 files=[str(got / n) for n in BRICK_FILES[:3]])
                    check(page.until("document.querySelectorAll('#updbody .dz .have').length === 3") and
                          not (card / '.userdata/brick/update/cable').exists(),
                          'three chosen: the zone ticks them and waits for the fourth')
                    page.dt.call('DOM.setFileInputFiles', objectId=picker['result']['objectId'],
                                 files=[str(got / BRICK_FILES[3])])
                    check(page.until("/is ready/.test(document.getElementById('updbody').textContent)", 30),
                          'the fourth chosen: sent, checked and installed')
                    cable = card / '.userdata/brick/update/cable'
                    check(all((cable / n).is_file() and (cable / n).read_bytes() == n.encode() for n in BRICK_FILES),
                          'the four files landed on the card under their own names')
            finally:
                github.close()
                server.stop()

            print('dragging moves files on the card, by mouse and by finger:')
            nes = card / 'Roms/NES'
            (nes / 'Hacks').mkdir(exist_ok=True)
            (nes / 'Set').mkdir(exist_ok=True)
            (nes / 'Set/Set.m3u').write_text('a.chd\n')
            for n in ('A Drag Me.nes', 'A Pick 1.nes', 'A Pick 2.nes', 'A Twice.nes'):
                (nes / n).write_bytes(b'x')
            (nes / 'Hacks/A Twice.nes').write_bytes(b'other')
            server = Server(card, web, 'usb', 'update=off')
            check(signed_in(page, server, 'roms/NES'), 'the page came up on NES')
            page.js("go('roms/NES', 'none')")
            page.until("cwd === 'roms/NES' && document.querySelectorAll('#list li').length > 3")

            def at(sel):
                r = page.js(f"(() => {{ const e = {sel}; if (!e) return null; const b = e.getBoundingClientRect();"
                            " return [b.left + b.width / 2, b.top + b.height / 2]; })()")
                return r

            def row(name):
                return f"[...document.querySelectorAll('#list li')].find((li) => li.querySelector('.name').textContent === {json.dumps(name)})"

            def mouse_drag(src, dst, mods=0):
                (x0, y0), (x1, y1) = at(row(src)), dst
                page.dt.call('Input.dispatchMouseEvent', type='mouseMoved', x=x0, y=y0)
                page.dt.call('Input.dispatchMouseEvent', type='mousePressed', x=x0, y=y0, button='left', clickCount=1, modifiers=mods)
                for k in range(1, 9):
                    page.dt.call('Input.dispatchMouseEvent', type='mouseMoved', x=x0 + (x1 - x0) * k / 8,
                                 y=y0 + (y1 - y0) * k / 8, button='left', buttons=1)
                page.dt.call('Input.dispatchMouseEvent', type='mouseReleased', x=x1, y=y1, button='left', clickCount=1)

            # The test's rows first among the files, so all are in the window
            page.js("scrollTo(0, 0)")
            # A mouse: a row onto a folder's row
            mouse_drag('A Drag Me.nes', at(row('Hacks')))
            check(page.until("!document.querySelector('.ghost')") and
                  page.until(f"!{row('A Drag Me.nes')}") and (nes / 'Hacks/A Drag Me.nes').is_file() and
                  not (nes / 'A Drag Me.nes').exists(), 'a row dragged onto a folder moved there')
            check(page.js("cwd") == 'roms/NES', 'and the page stayed where it was')
            # Two picked with Cmd/Ctrl, the one dragged takes the other with it
            for n in ('A Pick 1.nes', 'A Pick 2.nes'):
                x, y = at(row(n))
                page.dt.call('Input.dispatchMouseEvent', type='mousePressed', x=x, y=y, button='left', clickCount=1, modifiers=8)
                page.dt.call('Input.dispatchMouseEvent', type='mouseReleased', x=x, y=y, button='left', clickCount=1, modifiers=8)
            check(page.js("document.querySelectorAll('#list li.sel').length") == 2, 'Shift and a press pick two rows')
            mouse_drag('A Pick 1.nes', at(row('Hacks')))
            check(page.until(f"!{row('A Pick 2.nes')}") and (nes / 'Hacks/A Pick 1.nes').is_file() and
                  (nes / 'Hacks/A Pick 2.nes').is_file(), 'the picked rows went together')
            # A name already in the folder: refused, said, and both stay
            mouse_drag('A Twice.nes', at(row('Hacks')))
            check(page.until("/Twice\\.nes is already in Hacks/.test(document.getElementById('toast').textContent)"),
                  'a name already in the folder is refused and said: ' +
                  str(page.js("document.getElementById('toast').textContent")))
            check((nes / 'A Twice.nes').is_file() and (nes / 'Hacks/A Twice.nes').read_bytes() == b'other',
                  'and neither file moved')
            # A finger: held on a disc set's folder, then onto the ROMs crumb
            page.dt.call('Emulation.setTouchEmulationEnabled', enabled=True, maxTouchPoints=1)
            (x0, y0) = at(row('Set'))
            (x1, y1) = at("document.querySelector('#crumbs button[data-path=\"roms\"]')")
            page.dt.call('Input.dispatchTouchEvent', type='touchStart', touchPoints=[{'x': x0, 'y': y0}])
            lifted = held(page)
            for k in range(1, 9):
                page.dt.call('Input.dispatchTouchEvent', type='touchMove',
                             touchPoints=[{'x': x0 + (x1 - x0) * k / 8, 'y': y0 + (y1 - y0) * k / 8}])
            page.dt.call('Input.dispatchTouchEvent', type='touchEnd', touchPoints=[])
            check(lifted and page.until(f"!{row('Set')}") and (card / 'Roms/Set/Set.m3u').is_file(),
                  f"a finger held on a folder moved it whole onto a crumb above (lifted: {lifted})")
            page.until("!document.querySelector('#list li.sel')")
            # A finger held still on a row picks it, and the list is picking
            (x0, y0) = at(row('A Twice.nes'))
            page.dt.call('Input.dispatchTouchEvent', type='touchStart', touchPoints=[{'x': x0, 'y': y0}])
            lifted = held(page)
            page.dt.call('Input.dispatchTouchEvent', type='touchEnd', touchPoints=[])
            check(lifted and page.until(f"{row('A Twice.nes')}.classList.contains('sel') && "
                                        "!document.getElementById('selbar').hidden"),
                  f'a finger held still on a row picks it, and the bar comes up (lifted: {lifted})')
            page.dt.call('Emulation.setTouchEmulationEnabled', enabled=False)
            server.stop()

            print('picking several, Move to folder and delete-many (1.0.6):')
            for n in ('A Panel.nes', 'A Del 1.nes', 'A Del 2.nes'):
                (nes / n).write_bytes(b'x')
            server = Server(card, web, 'usb', 'update=off')
            check(signed_in(page, server, 'roms/NES'), 'the page came up on NES')
            page.js("go('roms/NES', 'none')")
            page.until(f"cwd === 'roms/NES' && !!{row('A Panel.nes')}")
            page.js("scrollTo(0, 0)")

            def click(sel, mods=0):
                x, y = at(sel)
                page.dt.call('Input.dispatchMouseEvent', type='mouseMoved', x=x, y=y)
                page.dt.call('Input.dispatchMouseEvent', type='mousePressed', x=x, y=y, button='left', clickCount=1, modifiers=mods)
                page.dt.call('Input.dispatchMouseEvent', type='mouseReleased', x=x, y=y, button='left', clickCount=1, modifiers=mods)

            def key(k, mods=0):
                page.dt.call('Input.dispatchKeyEvent', type='keyDown', key=k, modifiers=mods,
                             windowsVirtualKeyCode={'Escape': 27, 'a': 65, 'Delete': 46}[k])
                page.dt.call('Input.dispatchKeyEvent', type='keyUp', key=k, modifiers=mods)

            picked = "document.querySelectorAll('#list li.sel').length"
            click(row('A Panel.nes'), 4)
            check(page.js(picked) == 1 and page.js("document.getElementById('list').classList.contains('picking')"),
                  'Cmd and a press pick a row (Ctrl is a right-click on a Mac); the list is picking')
            # Picking, a press on a folder picks it rather than opening it
            click(row('Hacks'))
            check(page.until(f"{picked} === 2") and page.js("cwd") == 'roms/NES',
                  'a press on a folder picks it and does not open it')
            check(page.js("document.getElementById('selcount').textContent") == '2 selected',
                  'the bar says how many: ' + str(page.js("document.getElementById('selcount').textContent")))
            click(row('Hacks'))
            check(page.until(f"{picked} === 1"), 'and a second press puts it down')
            click("document.getElementById('selall')")
            check(page.until(f"{picked} === entries.length") and page.js("document.getElementById('selall').hidden"),
                  'Select all picks every row and goes')
            key('Escape')
            check(page.until(f"{picked} === 0 && document.getElementById('selbar').hidden"), 'Escape puts them all down')
            key('a', 4)
            check(page.until(f"{picked} === entries.length"), 'Cmd+A picks every row')
            key('Escape')
            page.until(f"{picked} === 0")

            # Move to folder: the panel opens at ROMs, which is off; NES is
            # where they are, off too; Hacks is a place to go
            click(row('A Panel.nes'), 4)
            click("document.getElementById('selmove')")
            check(page.until("!document.getElementById('movedlg').hidden && mv && mv.at === 'roms'"),
                  'Move to folder opens at the folder above, ROMs')
            check(page.js("document.getElementById('moveyes').disabled") and
                  page.js("document.getElementById('movenote').textContent") == "Games go in a console's folder.",
                  'ROMs itself is off, and says why')
            folder = lambda n: f"[...document.querySelectorAll('#movelist button')].find((b) => b.querySelector('.name').textContent === {json.dumps(n)})"
            check(page.js(f"{folder('NES')}.querySelector('.tag').textContent") == 'current folder',
                  'the folder they are in is marked')
            click(folder('NES'))
            check(page.until("mv.at === 'roms/NES'") and page.js("document.getElementById('moveyes').disabled"),
                  'in the folder they are in, the button is off')
            click(folder('Hacks'))
            check(page.until("mv.at === 'roms/NES/Hacks'") and
                  page.js("document.getElementById('moveyes').textContent") == 'Move to Hacks' and
                  not page.js("document.getElementById('moveyes').disabled"), 'a folder in it: Move to Hacks')
            click("document.querySelector('#movecrumbs button:last-of-type')")
            check(page.until("mv.at === 'roms/NES'"), 'a crumb goes back up')
            # New folder, made where the panel is and opened
            click("document.getElementById('movenew')")
            page.until("!document.getElementById('dialog').hidden")
            page.js("document.getElementById('dlgfield').value = 'Made'; document.getElementById('dlgform').requestSubmit()")
            check(page.until("mv && mv.at === 'roms/NES/Made' && !document.getElementById('movedlg').hidden") and
                  (nes / 'Made').is_dir(), 'New folder makes it there and opens it')
            click("document.getElementById('moveyes')")
            check(page.until(f"!{row('A Panel.nes')}") and (nes / 'Made/A Panel.nes').is_file() and
                  page.js("document.getElementById('movedlg').hidden"), 'Move to Made moved it there')
            check(page.until("document.getElementById('selbar').hidden"), 'and nothing is picked after')
            toast = "document.getElementById('toast')"
            check(page.until(f"{toast}.classList.contains('show') && {toast}.firstChild.textContent === 'Moved A Panel.nes to Made'")
                  and page.js(f"{toast}.querySelector('.act').textContent") == 'Undo',
                  'a notice says what moved where, with Undo: ' + str(page.js(f"{toast}.textContent")))
            click(f"{toast}.querySelector('.act')")
            check(page.until(f"!!{row('A Panel.nes')}") and (nes / 'A Panel.nes').is_file() and
                  not (nes / 'Made/A Panel.nes').exists() and
                  page.until(f"{toast}.textContent === 'Moved back.'"), 'Undo moved it back where it was')
            # Several: the notice counts them, and Undo takes each back
            click(row('A Del 1.nes'), 4)
            click(row('A Del 2.nes'), 4)
            click("document.getElementById('selmove')")
            page.until("mv && mv.at === 'roms'")
            click(folder('NES'))
            page.until("mv.at === 'roms/NES'")
            click(folder('Hacks'))
            page.until("mv.at === 'roms/NES/Hacks'")
            click("document.getElementById('moveyes')")
            check(page.until(f"{toast}.firstChild.textContent === 'Moved 2 items to Hacks'") and
                  (nes / 'Hacks/A Del 1.nes').is_file() and (nes / 'Hacks/A Del 2.nes').is_file(),
                  'two moved together: ' + str(page.js(f"{toast}.firstChild.textContent")))
            click(f"{toast}.querySelector('.act')")
            check(page.until(f"!!{row('A Del 1.nes')} && !!{row('A Del 2.nes')}") and
                  (nes / 'A Del 1.nes').is_file() and (nes / 'A Del 2.nes').is_file(), 'and Undo took both back')

            # Delete several: one question, then both go
            click(row('A Del 1.nes'), 4)
            click(row('A Del 2.nes'), 4)
            click("document.getElementById('seldel')")
            check(page.until("!document.getElementById('dialog').hidden") and
                  page.js("document.getElementById('dlghead').textContent") == 'Delete 2 items?',
                  'Delete asks once for the two: ' + str(page.js("document.getElementById('dlghead').textContent")))
            click("document.getElementById('dlgyes')")
            check(page.until(f"!{row('A Del 1.nes')} && !{row('A Del 2.nes')}") and
                  not (nes / 'A Del 1.nes').exists() and not (nes / 'A Del 2.nes').exists(), 'and both are gone')
            server.stop()

            print("a console's own folder stays where it is (1.0.6 rc.3):")
            kept = 'Console folders stay where they are, so ZyperOS can find their games.'
            server = Server(card, web, 'usb', 'update=off')
            check(signed_in(page, server), 'the page came up on ROMs')
            page.js("go('roms', 'none')")
            page.until(f"cwd === 'roms' && !!{row('NES')} && !!{row('BGM')}")
            page.js("scrollTo(0, 0)")
            got = page.js("[entries.find((e) => e.name === 'NES').console === true,"
                          " !entries.find((e) => e.name === 'BGM').console]")
            check(got == [True, True], f"the device says NES's folder is a console's and BGM's is not: {got}")
            # Its menu: Open, and the line that says why; no Rename, Move to
            # folder, Select or Delete (NES in the window: ROMs is long)
            page.js(f"{row('NES')}.scrollIntoView({{ block: 'center' }})")
            click(f"{row('NES')}.querySelector('.iconbtn')")
            page.until("!document.getElementById('menu').hidden")
            got = page.js("[[...document.querySelectorAll('#menu .item')].map((b) => b.textContent),"
                          " (document.querySelector('#menu .sub p') || {}).textContent]")
            check(got == [['Open'], kept], f"a console's folder's menu opens it and says why that is all: {got}")
            key('Escape')
            page.until("document.getElementById('menu').hidden")
            page.js(f"{row('BGM')}.scrollIntoView({{ block: 'center' }})")
            click(f"{row('BGM')}.querySelector('.iconbtn')")
            page.until("!document.getElementById('menu').hidden")
            got = page.js("[...document.querySelectorAll('#menu .item')].map((b) => b.textContent)")
            check(got == ['Open', 'Rename', 'Move to folder', 'Select', 'Delete'],
                  f"a folder at the top of ROMs that is no console's keeps every action: {got}")
            key('Escape')
            page.until("document.getElementById('menu').hidden")
            # A drag: nothing lifts, the line says why, nothing moves, and
            # the press it ends in does not open the folder
            page.js(f"{row('NES')}.scrollIntoView({{ block: 'center' }})")
            nextdoor = page.js(f"{row('NES')}.nextElementSibling.querySelector('.name').textContent")
            mouse_drag('NES', at(f"{row('NES')}.nextElementSibling"))
            check(page.until(f"{toast}.classList.contains('show') && {toast}.textContent === {json.dumps(kept)}") and
                  not page.js("document.querySelector('.ghost')") and page.js("cwd") == 'roms',
                  "a console's folder dragged says why it stays: " + str(page.js(f"{toast}.textContent")))
            check((card / 'Roms/NES').is_dir() and not (card / 'Roms' / nextdoor / 'NES').exists(),
                  f'and it stayed, not in {nextdoor}')
            page.js(f"{toast}.classList.remove('show'); {toast}.textContent = ''")
            # Picked: Cmd and a press, Select all, Cmd+A leave it out
            click(row('NES'), 4)
            check(page.until(f"{toast}.textContent === {json.dumps(kept)}") and page.js(picked) == 0,
                  "Cmd and a press on a console's folder say why and pick nothing")
            key('a', 4)
            check(page.until(f"{picked} > 0") and page.js(picked) == page.js("pickable().length") and
                  not page.js(f"{row('NES')}.classList.contains('sel')") and
                  page.js(f"{row('BGM')}.classList.contains('sel')"),
                  "Cmd+A picks every row but the consoles' folders: " + str(page.js(picked)))
            key('Escape')
            page.until(f"{picked} === 0")
            # A finger held on it: the line, and it is not picked
            page.dt.call('Emulation.setTouchEmulationEnabled', enabled=True, maxTouchPoints=1)
            (x0, y0) = at(row('NES'))
            page.dt.call('Input.dispatchTouchEvent', type='touchStart', touchPoints=[{'x': x0, 'y': y0}])
            lifted = held(page)
            page.dt.call('Input.dispatchTouchEvent', type='touchEnd', touchPoints=[])
            check(lifted and page.until(f"{toast}.textContent === {json.dumps(kept)}") and page.js(picked) == 0 and
                  page.js("document.getElementById('selbar').hidden"),
                  "a finger held on a console's folder says why and picks nothing")
            page.dt.call('Emulation.setTouchEmulationEnabled', enabled=False)
            # An old page or a script: the device refuses all three itself
            got = page.js("""(async () => { const post = async (u) => (await fetch(u, { method: 'POST',
                credentials: 'same-origin' })).status;
                return [await post('/api/move?p=roms%2FNES&to=roms%2FBGM'),
                        await post('/api/rename?p=roms%2FNES&to=Nintendo'),
                        await post('/api/delete?p=roms%2FAtomiswave')]; })()""")
            check(got == [403, 403, 403] and (card / 'Roms/NES').is_dir() and (card / 'Roms/Atomiswave').is_dir(),
                  f"the device refuses a console's folder's move, rename and delete (empty too): {got}")
            # A folder of games in a console's still moves: Hacks, by Move to
            got = page.js("""(async () => (await fetch('/api/move?p=roms%2FNES%2FHacks&to=roms%2FNES%2FMade',
                { method: 'POST', credentials: 'same-origin' })).status)()""")
            check(got == 200 and (nes / 'Made/Hacks').is_dir(), f"a folder of games in a console's still moves: {got}")
            server.stop()

            print("the page in the handheld's language:")
            server = Server(card, web, 'usb', 'update=off', 'space=88.4/119', 'lang=fr')
            check(signed_in(page, server) and
                  page.until("document.getElementById('roomline').textContent !== ''"),
                  'the page came up past the PIN, in French')
            got = page.js("""(() => ({ lang: document.documentElement.lang, title: document.title,
                name: document.querySelector('.appname').textContent,
                gate: document.querySelector('#gate .pagename').textContent,
                room: document.getElementById('roomline').textContent,
                keys: [...document.querySelectorAll('*')].flatMap((e) => [e.getAttribute('aria-label') || '',
                    e.childNodes.length === 1 && e.firstChild.nodeType === 3 ? e.textContent : ''])
                    .filter((w) => /^[a-z_]+(\\.[a-z_]+)+$/.test(w)) }))()""")
            check(got['lang'] == 'fr' and got['title'] == 'Transfert de fichiers USB' and
                  got['name'] == got['title'] and got['gate'] == got['title'],
                  f"the page's language and the cable's name: {got['lang']}, {got['title']}, {got['name']}, {got['gate']}")
            check(got['room'] == '88,3 Go libres sur 119,0 Go',
                  f"sizes the language's way: {got['room']}")
            check(not got['keys'], f"every word found its string: {got['keys']}")
            # The same server and the same browser, its cache warm with the
            # page's tagged files, opened over the other link and back: the
            # name is the link's each time, never one the browser kept
            names = "[document.title, document.querySelector('.appname').textContent, " \
                    "document.querySelector('#gate .pagename').textContent]"
            for link, name in (('wifi', 'Transfert de fichiers Wi-Fi'), ('usb', 'Transfert de fichiers USB')):
                server.say(link)
                fresh(page, f'{server.origin}/#roms')
                check(page.until(f"document.readyState === 'complete' && {names}.every((n) => n === {json.dumps(name)})"),
                      f'opened again over {link}, the page is {name}: {page.js(names)}')
            server.stop()

            print("over Wi-Fi, Wi-Fi's name:")
            server = Server(card, web, 'update=off')
            check(signed_in(page, server) and page.js(f"{names}.every((n) => n === 'Wi-Fi File Transfer')"),
                  f"the page is Wi-Fi File Transfer: {page.js(names)}")
            server.stop()

            print('one tab from one File Transfer to the next, over the other link:')
            # A tab left open on the handheld's address meets the next File
            # Transfer there: the page's next question is refused, the PIN
            # screen comes back, and after the new PIN the page goes on
            # without loading again. 1.1.1-rc.9 kept the first one's name
            # through all of it: Wi-Fi File Transfer beside a handheld that
            # said USB File Transfer, the cable's SSH line on the same page.
            relay = Relay()
            try:
                server = relay.to(Server(card, web, 'update=off'))
                check(signed_in(page, relay.at(server)) and
                      page.js(f"{names}.every((n) => n === 'Wi-Fi File Transfer')"),
                      f'the tab came up over Wi-Fi: {page.js(names)}')
                for link, name in (('usb', 'USB File Transfer'), ('wifi', 'Wi-Fi File Transfer')):
                    server.stop()
                    server = relay.to(Server(card, web, *(['usb'] if link == 'usb' else []), 'update=off'))
                    page.js(WATCH_ASKS)
                    page.js("go('roms').catch(() => {}), true")
                    gate = "!document.getElementById('gate').hidden"
                    check(page.until(gate) and page.until(ASKED) and
                          page.js(f"document.querySelector('#gate .pagename').textContent === {json.dumps(name)}"),
                          f'the next File Transfer over {link}: the PIN screen is {name}: {page.js(names)}')
                    page.js(f"sendPin({json.dumps(server.pin)})")
                    check(page.until("!document.getElementById('app').hidden && "
                                     "document.querySelectorAll('#list li').length > 0") and
                          page.js(f"{names}.every((n) => n === {json.dumps(name)})"),
                          f'past its PIN, the tab is {name}: {page.js(names)}')
                # The page left for another one, the handheld's File Transfer
                # changed meanwhile, then Back: the browser brings the page
                # back as it was (its back/forward cache), not loaded again.
                # Kept, it asks its link again (pageshow); loaded again, it
                # has it from its load.
                page.js("window.__kept = true")
                page.js(WATCH_ASKS)
                page.dt.call('Page.navigate', url='about:blank')
                page.until("location.href === 'about:blank'")
                server.stop()
                server = relay.to(Server(card, web, 'usb', 'update=off'))
                page.js('history.back(), true')
                back = page.until("location.href.startsWith('http') && document.readyState === 'complete'")
                check(back and (page.js("window.__kept !== true") or page.until(ASKED)) and
                      page.js(f"{names}.every((n) => n === 'USB File Transfer')"),
                      f"back to the page ({'kept' if back and page.js('window.__kept === true') else 'loaded again'}), "
                      f'the tab is USB File Transfer: {page.js(names)}')
                server.stop()
            finally:
                relay.close()

            print('the PIN screen: the cursor in the first box from the start:')
            server = Server(card, web, 'update=off')
            typed = "[...document.querySelectorAll('#boxes input')].map((b) => b.value).join('')"
            cursor = "[...document.querySelectorAll('#boxes input')].indexOf(document.activeElement)"
            # A handheld slow to answer, as over a weak Wi-Fi: the page's
            # first question, "is there a session?" (/api/list), held in the
            # page until the check lets it go, so the page is up well before
            # it says there is no session however slowly a loaded machine
            # draws it. A latency of 1.5 s on every request stood in for it,
            # and on a loaded machine the answer can come before the first
            # box is looked at (2026-11-24, make check's parallel run). Marked
            # once its answer has come and the page has had it: a task after
            # the answer, so the page's own handling of it, in the
            # microtasks after, is done by then.
            answered = 'window.listAnswered === true'
            page.dt.call('Page.enable')  # or the script below is never put in
            mark = page.dt.call('Page.addScriptToEvaluateOnNewDocument', source="""(() => {
                const f = window.fetch;
                let go;
                const hold = new Promise((ok) => { go = ok; });
                window.releaseList = () => go();
                window.fetch = function (u) {
                    if (!String(u).includes('/api/list') || window.listAsked) return f.apply(this, arguments);
                    window.listAsked = true;
                    const self = this, args = arguments;
                    const p = hold.then(() => f.apply(self, args));
                    const done = () => setTimeout(() => { window.listAnswered = true; }, 0);
                    p.then(done, done);
                    return p;
                };
            })()""")['identifier']

            def digit(d):
                page.dt.call('Input.dispatchKeyEvent', type='keyDown', key=d, code='Digit' + d, text=d,
                             windowsVirtualKeyCode=48 + int(d))
                page.dt.call('Input.dispatchKeyEvent', type='keyUp', key=d, code='Digit' + d,
                             windowsVirtualKeyCode=48 + int(d))
            fresh(page, f'{server.origin}/')
            page.until("typeof sendPin === 'function'")
            # The focus lands a moment after the script on a busy runner (a
            # CI part, 2026-11-21: -1 read at once): looked for while the
            # handheld's answer is held
            asked = page.until(f"window.listAsked === true && {cursor} === 0")
            check(asked and not page.js(answered),
                  f"before the handheld has answered, the first box has the cursor: {page.js(cursor)}")
            digit('4')
            digit('7')
            page.until(f"{typed} === '47'")
            page.js("releaseList()")
            ok = page.until(answered)
            check(ok and page.js(f"{typed} === '47' && {cursor} === 2"),
                  f"digits typed before it answered stay, the cursor in the third box: "
                  f"answered {ok}, {page.js(typed)!r}, box {page.js(cursor)}")
            page.dt.call('Page.removeScriptToEvaluateOnNewDocument', identifier=mark)
            page.dt.call('Page.disable')
            # A press on the page outside the boxes takes the cursor out of
            # them; the next digit still goes into the first empty box
            page.js("document.activeElement.blur()")
            digit('2')
            check(page.until(f"{typed} === '472' && {cursor} === 3"),
                  f"a digit typed with the cursor out of the boxes lands in the first empty one: "
                  f"{page.js(typed)!r}, box {page.js(cursor)}")
            server.stop()

            print('a drop in the middle of an upload: the file waits, then goes on:')
            server = Server(card, web, 'update=off')
            nes = card / 'Roms/NES'
            check(signed_in(page, server, 'roms/NES'), 'the page came up past the PIN')
            offline = lambda on, up=-1: page.dt.call('Network.emulateNetworkConditions', offline=on, latency=0,
                                                     downloadThroughput=-1, uploadThroughput=up)
            head = "document.getElementById('queuehead').textContent"
            left = "document.getElementById('queueleft').textContent"
            row = "(document.querySelector('#queuelist .p') || {}).textContent"
            shown = lambda id: f"!document.getElementById('{id}').hidden"
            # The one file of each batch below, by its job (BATCH): the queue
            # is emptied 2.5 s after it is done
            job = "__jobs[0]"
            went = f"!!{job} && {job}.state === 'done'"
            # and that clean, before the next batch: the panel's head and its
            # first row are then the next file's
            clean = "!sending && queue.length === 0"
            pattern = bytes(i * 13 % 251 for i in range(3000000))
            page.js("""(() => {
                Object.assign(RESUME, { min: 0, ask: 300, wait: 1000, stall: 3000, check: 1500 });
                window.__puts = [];
                const open = XMLHttpRequest.prototype.open;
                XMLHttpRequest.prototype.open = function (m, url) { window.__puts.push(url); return open.apply(this, arguments); };
                const d = new Uint8Array(3000000).map((_, i) => i * 13 % 251);
                window.__drop = (name) => new File([d], name, { lastModified: 1731500000000 });
            })()""")

            def cut(name):
                """The file going up slowly, and a third of the way in the
                handheld off the network, its connections gone with it
                (portal-serve's away and cut: Chrome's offline lets an upload
                on its way finish)"""
                offline(False, 262144)
                page.js(BATCH + f"; enqueue([__drop({json.dumps(name)})], 'roms/NES')")
                ok = page.until(f"{job} && {job}.loaded > 900000")
                server.say('away')
                server.say('cut')
                offline(False)
                return ok and page.until(f"{head} === 'Waiting for the handheld'")

            check(cut('Drop.bin'), 'the network gone, the file waits for the handheld: ' + str(page.js(head)))
            check(page.js(f"{left}.startsWith('Connection lost. ') && {left}.endsWith(' is kept on the handheld, "
                          f"and the rest goes when it answers.')") and
                  page.js(f"/^paused at \\d+%$/.test({row})") and page.js(shown('queuestop')),
                  'it says what is kept, the row is paused, and Stop sending is there: ' +
                  str(page.js(f"[{left}, {row}]")))
            check(page.until(shown('queuecheck')) and
                  page.js("document.getElementById('queuecheck').textContent") ==
                  f"Still no answer. Check that File Transfer is open on the handheld at {server.origin[7:]}.",
                  'after a while, the address to check: ' + str(page.js("document.getElementById('queuecheck').textContent")))
            check((nes / 'Drop.bin.part').is_file() and not (nes / 'Drop.bin').exists(),
                  'the handheld kept a part and nothing under the name')
            server.say('back')
            check(page.until(went), 'the network back, it went on: ' + page.js(JOBS))
            puts = page.js("window.__puts")
            check(len(puts) >= 2 and '&from=0' in puts[0] and '&from=0' not in puts[-1],
                  f'the second try went on from where the first stopped: {puts}')
            check((nes / 'Drop.bin').read_bytes() == pattern and not (nes / 'Drop.bin.part').exists(),
                  'on the card to the byte, and no part left')
            check(page.until(clean), 'and the panel is cleared after it: ' + page.js(JOBS))

            print('  a drop the browser does not notice: a file that stops moving waits too:')
            page.js("window.__puts.length = 0")
            offline(False, 262144)
            page.js(BATCH + "; enqueue([__drop('Still.bin')], 'roms/NES')")
            check(page.until(f"{job} && {job}.loaded > 600000"), 'it went up a while')
            server.say('away')
            # The computer's own buffers take what they can first, a few
            # seconds of it at this speed
            check(page.until(f"{head} === 'Waiting for the handheld'", 40), 'stopped moving, it waits: ' + str(page.js(head)))
            offline(False)
            server.say('back')
            check(page.until(went), 'the handheld back, it went on: ' + page.js(JOBS))
            check((nes / 'Still.bin').read_bytes() == pattern and not (nes / 'Still.bin.part').exists(),
                  'on the card to the byte, and no part left')
            check(page.until(clean), 'and the panel is cleared after it: ' + page.js(JOBS))

            print('  Stop sending:')
            page.js("RESUME.ask = 60000")
            check(cut('Stopped.bin'), 'waiting for the handheld again')
            check((nes / 'Stopped.bin.part').is_file(), 'a part kept')
            # Stopped while the handheld is still away, so nothing can go on
            # first; its DELETE waits for it to come back
            page.js("document.getElementById('queuestop').click()")
            server.say('back')
            check(page.until(f"{head} === '0 sent, 1 not sent'") and page.js(f"{row} === 'not sent'"),
                  'it stopped, and the file stayed here: ' + str(page.js(f"[{head}, {row}]")))
            check(page.until("document.getElementById('queueacts').hidden"), 'no button is left')
            # Its DELETE may wait for a connection a while: the handheld's
            # queue of them filled with the page's asks while it was away
            for _ in range(250):
                if not (nes / 'Stopped.bin.part').exists():
                    break
                time.sleep(0.1)
            check(not (nes / 'Stopped.bin.part').exists() and not (nes / 'Stopped.bin').exists(),
                  'the handheld let go of its part')
            page.js("fresh()")

            print('  ten minutes with no answer, and Try again:')
            page.js("Object.assign(RESUME, { ask: 300, giveUp: 2000 })")
            check(cut('Late.bin'), 'waiting for the handheld once more')
            # A browser may send the broken PUT again by itself, into its own
            # buffers, before it stalls: the wait counts from then
            check(page.until(f"{head} === '0 sent, 1 failed'", 40) and
                  page.js(f"/^The handheld did not answer for 10 minutes. Try again to go on from \\d+%.$/.test({left})") and
                  page.js(f"{row} === 'connection lost'") and page.js(shown('queueretry')) and
                  not page.js(shown('queuestop')),
                  'it gave up, said so, and offers Try again: ' + str(page.js(f"[{head}, {left}, {row}]")))
            server.say('back')
            page.js("window.__puts.length = 0; document.getElementById('queueretry').click()")
            check(page.until(went), 'Try again sent it: ' + page.js(JOBS))
            puts = page.js("window.__puts")
            check(puts and all('&from=0' not in u for u in puts), f'from the part the handheld kept: {puts}')
            check((nes / 'Late.bin').read_bytes() == pattern, 'on the card to the byte')
            check(page.until(clean), 'and the panel is cleared after it: ' + page.js(JOBS))

            print('  loaded again, the same file picked again:')
            check(cut('Again.bin'), 'waiting for the handheld before the page is left')
            # Left while the handheld is away, so this page cannot go on with
            # it, and opened again once it is back
            page.js("sending = false")
            page.dt.call('Page.navigate', url='about:blank')
            page.until("location.href === 'about:blank'")
            server.say('back')
            time.sleep(0.5)
            check((nes / 'Again.bin.part').is_file(), 'the part is kept')
            fresh(page, f'{server.origin}/#roms/NES')
            check(page.until("document.readyState === 'complete' && typeof enqueue === 'function' && "
                             "!document.getElementById('app').hidden"), 'the page came up again, still signed in')
            page.js(BATCH + """; (() => {
                RESUME.min = 0;
                window.__puts = [];
                const open = XMLHttpRequest.prototype.open;
                XMLHttpRequest.prototype.open = function (m, url) { window.__puts.push(url); return open.apply(this, arguments); };
                const d = new Uint8Array(3000000).map((_, i) => i * 13 % 251);
                enqueue([new File([d], 'Again.bin', { lastModified: 1731500000000 })], 'roms/NES');
            })()""")
            check(page.until(went), 'the file picked again went: ' + page.js(JOBS))
            puts = page.js("window.__puts")
            check(puts and all('&from=0' not in u for u in puts), f'it went on from the kept part: {puts}')
            check((nes / 'Again.bin').read_bytes() == pattern, 'on the card to the byte')
            offline(False)
            server.stop()

            second_card(page, card, web, base)
        finally:
            page.close()
    if failures:
        print(f'\n{failures} check(s) failed')
        return 1
    print('\nok: the page wears its art, gives each game the handheld\'s picture and video, hides dot folders, '
          'counts the room, says the time, '
          'follows the handheld\'s stop, updates over the cable, moves files by dragging, '
          'speaks its language, is named after its link, goes on after a drop '
          'and has the second card as a place of its own')
    return 0


if __name__ == '__main__':
    sys.exit(main())
