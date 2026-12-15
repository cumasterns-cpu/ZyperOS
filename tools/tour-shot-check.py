#!/usr/bin/env python3
"""The tutorial as the launcher draws it, and the start that shows it.

    make check-tour-shots

tools/tour-check.c holds the tutorial's steps and Zyper's moves as numbers;
neither sees what src/tourdraw.c and src/main.c make of them, which is where
a second Zyper lands on the screen, a bubble runs into "START: skip", or the
first start forgets the tutorial. So this shoots the host build headless
(--tour) and reads the pixels back, in both themes:

  - a step waiting for its press has no Zyper in the corner and no check;
  - its reward has him there (his ears' pink) and the accent check disc;
  - a wrong press has him there with his tongue in, and his bubble;
  - the longest answer, "That's SELECT. Try VOL+ or VOL-.", keeps clear of
    "START: skip" at its right;
  - the power step's Zyper is the stage's while it waits, a wrong press
    there gets its bubble and no second Zyper, and its reward has the
    corner's and none on the stage: one Zyper at a time;
  - the finish inherits that corner Zyper, draws him during his exit, and
    then draws only the large hello;
  - on the Pixel 2 (--fn-volume) each lesson's handheld has its key lit on
    the side of it the key is on, the shoulders its note names (L1/R1 in
    Move Around, L2/R2 in Music) lit on its top, tilted back to show it, and
    no others, and MENU's three dots three on the key, each read where the
    drawing puts that key in that pose (--tour-ids, below), it stays in its
    kept texture's box in every frame of every
    turn (--handheld-box tour), the lesson block is the host's moved
    TOURDEV_SHIFT right, its words keep the screen's inset from the right
    edge, Zyper's corner and bubble keep their place, and the welcome and
    the finish are the host's, pixel for pixel;
  - on the Brick (--device brick) its own handheld, its key lit on the side
    it is on, turned round to its back (no glass showing) for the lessons
    that light its shoulders on the back ledge, inside its own kept box in
    every frame of every turn, and the block moved as the Pixel 2's;
  - on the R36S (--device r36s) its own handheld the same way, its volume
    rocker on the right and POWER on the left; on the R36S Plus
    (--device r36splus) its own, longer one, the column in the middle of
    its taller canvas; on the Smart Pro (--device smartpro) its own in the
    column a 16:9 canvas widens; on the R36H (--device r36h) its own
    landscape one, each lesson's keys lit where the drawing puts them and
    no other key, its MENU the MENU Button's R3; on the TrimUI Brick Pro
    (--device brickpro) its own the same way, its shoulders from the back;
    and a handheld in config/handhelds with a model of its own and no row
    in HANDHELD fails;
  - the choices after the lessons (Theme, Home Screen, Sounds, Menu Music)
    ring and name the focused choice alone and nothing else, put the
    reward's check on the kept one, show the home screen previews (Light at
    the left and Dark at the right in Theme, whatever the screen's theme),
    and are the same on the Pixel 2 as on the host (the Brick's chords): no
    handheld, nothing moved;

and it starts the launcher itself, headless, on a fresh database, where the
tutorial must be drawn before the shelf (tour_run says "tour: the first
start's, on the screen" on stderr once it has presented a frame), and
again after `--set tour.done=1`, where the shelf's first frame must come and
no tutorial.

The card is a scratch tree under build-native/tour-shot-check, as check-zyper
makes one. It needs the launcher built, which needs SDL2, and skips cleanly
without it. The PNGs are read by check-zyper's reader, the standard library
alone.

Exits non-zero and says what failed.
"""
import importlib.util
import os
import re
import select
import shutil
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
D = os.path.join(ROOT, "build-native", "tour-shot-check")
BIN = os.path.join(ROOT, "build-native", "zyperos")

_spec = importlib.util.spec_from_file_location("zyper_check",
                                               os.path.join(ROOT, "tools", "zyper-check.py"))
zc = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(zc)
sys.path.insert(0, os.path.join(ROOT, "tools"))
from handhelds import ids  # noqa: E402

EAR, TONGUE = zc.EAR, zc.TONGUE
ACCENT = (190, 242, 60)                       # **accent**, both themes
TEXT = {"light": (26, 28, 26), "dark": (228, 226, 216)}         # **text**
TEXT_DIM = {"light": (90, 93, 90), "dark": (150, 153, 152)}     # **text-dim**
TEXT_SOFT = {"light": (61, 64, 62), "dark": (195, 195, 186)}    # **text-soft**: a button hint's word

CORNER = (20, 580, 172, 768)    # Zyper's corner, his hop and his bubble's start
STAGE = (172, 84, 852, 424)     # the stage
BUBBLE = (168, 600, 1000, 720)  # his bubble beside him, one line or two
LEGEND = (600, 700, 1024, 750)  # START's hint, "(START) skip"
CHECK = (852, 59)               # inside the check disc, above its tick
HELLO = (100, 180, 440, 570)    # the finish's large Zyper, away from the corner
GROUND = {"light": (230, 228, 218), "dark": (17, 19, 16)}         # **ground**

fails = 0


def ck(cond, what):
    global fails
    if not cond:
        print("  FAIL", what)
        fails += 1


def env():
    return dict(os.environ, ZYPEROS_HEADLESS="1", SDL_VIDEODRIVER="dummy",
                SDL_RENDER_DRIVER="software", ZYPEROS_ROOT=os.path.join(D, "root"),
                ZYPEROS_CARD=D, ZYPEROS_ROMS=os.path.join(D, "Roms"),
                ZYPEROS_USERDATA=os.path.join(D, "userdata"),
                ZYPEROS_SHARED=os.path.join(D, "shared"), ZYPEROS_WEB=D,
                ZYPEROS_FONT=os.path.join(ROOT, "res", "fonts", "menu.ttf"))


def shot(name, *args):
    path = os.path.join(D, name + ".png")
    with open(os.path.join(D, "log"), "a") as log:
        st = subprocess.call([BIN, "--shot", path] + list(args), env=env(), cwd=ROOT,
                             stdout=log, stderr=log)
    if st != 0 or not os.path.isfile(path):
        ck(False, "%s: the shot failed (exit %d), see %s" % (name, st, os.path.join(D, "log")))
        return None
    return zc.load(path, 1536)   # every row: a canvas is at most 1536 high (src/canvasfit.h's CANVAS_H_MAX)


def count(img, col, box):
    return zc.count(img, col, box)


def xs(img, col, box):
    """The x of every pixel of `col` in `box`."""
    return [x for y in range(box[1], box[3]) for x in range(box[0], box[2])
            if zc.px(img, x, y) == col]


def first_start():
    """Start the launcher with no --shot and read stderr until it says which
    came first, the tutorial or the shelf; then stop it."""
    p = subprocess.Popen([BIN], env=env(), cwd=ROOT, stdout=subprocess.DEVNULL,
                         stderr=subprocess.PIPE)
    seen = None
    t0 = time.time()
    buf = b""
    try:
        while time.time() - t0 < 15 and seen is None:
            ready, _, _ = select.select([p.stderr], [], [], 0.1)
            if not ready:
                if p.poll() is not None:
                    break
                continue
            chunk = os.read(p.stderr.fileno(), 4096)
            if not chunk:
                break
            buf += chunk
            if b"tour: the first start's, on the screen" in buf:
                seen = "tour"
            elif b"first frame" in buf:
                seen = "shelf"
    finally:
        p.kill()
        p.wait()
    with open(os.path.join(D, "log"), "ab") as log:
        log.write(buf)
    return seen


# The handheld beside each lesson, on the Pixel 2 (--fn-volume): DESIGN.md 11.10
# and src/tourdevice.h. Its column is left of the moved stage; a lesson's key
# is lit in **accent** on the side of the column it is on.
SHIFT = 104                     # TOURDEV_SHIFT
COLUMN_L = (0, 82, 138, 442)    # the column's halves about the handheld's middle
COLUMN_R = (138, 82, 276, 442)
ON_ACCENT = (17, 19, 16)                                         # **on-accent**
MENU_DOT = {"light": (61, 64, 62), "dark": (150, 153, 152)}      # text-soft, text-dim
INSET = 24                      # **inset**: text from every screen edge
WORDS = (1024 - INSET, 480, 1024, 660)  # right of the title, line and note
LIT_SIDE = {"move": "lr", "a": "r", "b": "r", "y": "r", "x": "r", "menu": "r",
            "quit": "R", "lock": "lr", "unlock": "lr",
            "select": "lr", "vol": "l", "bright": "lr", "power": "r"}
# The shoulders on the top edge, L1/R1 outside and L2/R2 inside: the ones a
# lesson's note names stand up lit (Move Around's L1/R1 and Music's L2/R2
# tilted back to show the top, the lock's L2 facing front with MENU a tab).
SHOULDERS = ("l1", "r1", "l2", "r2")
LIT_SHOULDERS = {"move": ("l1", "r1"), "select": ("l2", "r2"), "lock": ("l2",)}


def places(name, *args, right=COLUMN_R[2]):
    """Where the drawing puts each key of the handheld in a pose: the same
    shot with --tour-ids, which draws each key's own face in a color of its
    own (said on stderr, "TOUR-ID: l2 047df8"), MENU's dots in one each and
    the rest of the handheld, the rings over everything, in one more. So a
    key's pixels are where its face shows in that frame, turned, hidden
    behind the body or under a neighbour's ring as the frame has it, from
    the drawing's own camera: no box measured off an old one. Name: its
    pixels in the handheld's column (to x `right` on the 4:3 block, wider
    where a 16:9 canvas widens it), where the block is on the shot's canvas
    (down)."""
    path = os.path.join(D, name + ".png")
    p = subprocess.run([BIN, "--shot", path, "--tour-ids"] + list(args), env=env(), cwd=ROOT,
                       stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    err = p.stderr.decode("utf-8", "replace")
    with open(os.path.join(D, "log"), "a") as log:
        log.write(err)
    color = {}
    for line in err.splitlines():
        if line.startswith("TOUR-ID: "):
            key, rgb = line.split()[1:3]
            color[tuple(bytes.fromhex(rgb))] = key
    if p.returncode != 0 or not os.path.isfile(path) or not color:
        ck(False, "%s: the shot of the keys' places failed (exit %d), see %s"
           % (name, p.returncode, os.path.join(D, "log")))
        return None
    img, out = zc.load(path, 1536), {}
    _, y0, x1, y1 = down((0, COLUMN_L[1], right, COLUMN_L[3]), img)
    for y in range(y0, y1):
        for x in range(0, x1):
            key = color.get(zc.px(img, x, y))
            if key:
                out.setdefault(key, []).append((x, y))
    return out


def shifted_same(p2, brick, box):
    """How many pixels of `box` on the Brick are not where the Pixel 2 has
    them, SHIFT to the right; every fourth pixel each way."""
    return sum(1 for y in range(box[1], box[3], 4) for x in range(box[0], box[2], 4)
               if zc.px(p2, x + SHIFT, y) != zc.px(brick, x, y))


def handheld_box(*device):
    """--handheld-box tour: the handheld measured in every lesson and every
    frame of the turn into it against its kept texture's box"""
    path = os.path.join(D, "box.png")
    p = subprocess.run([BIN, "--shot", path, "--theme", "light", *device, "--handheld-box", "tour"],
                       env=env(), cwd=ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    err = p.stderr.decode("utf-8", "replace")
    with open(os.path.join(D, "log"), "a") as log:
        log.write(err)
    out = [l for l in err.splitlines() if l.startswith("HANDHELD-BOX:")]
    for l in out[:5]:
        print("  " + l)
    measured = [l for l in err.splitlines() if l.startswith("handheld-box:") and "measured" in l]
    n = int(measured[-1].split(" and ")[1].split()[0]) if measured else 0
    ck(p.returncode == 0 and not out and n >= 400,
       "the tutorial's handheld%s stays in its kept box: %d poses out of %d measured"
       % (" (%s)" % " ".join(device) if device else "", len(out), n))


def pixel2():
    print("on the Pixel 2: the handheld beside each lesson, its key lit on the side it is "
          "on, the lesson block moved right and the rest where it was")
    handheld_box()
    # Each lesson's pose, the same in both themes: where its keys are
    where = {}
    for step in LIT_SIDE:
        where[step] = places("p2-%s-ids" % step, "--fn-volume", "--tour", step, "2000")
    for th in ("light", "dark"):
        for step, side in LIT_SIDE.items():
            img = shot("p2-%s-%s" % (step, th), "--theme", th, "--fn-volume", "--tour", step, "2000")
            if img is None or where[step] is None:
                continue
            left, right = count(img, ACCENT, COLUMN_L), count(img, ACCENT, COLUMN_R)
            # "R": the right at least, where the turn to MENU's side brings
            # the face's lit key (Leave a Game's X) to the middle
            ck(right > 30 if side == "R" else ("l" in side) == (left > 30) and ("r" in side) == (right > 30),
               "%s %s: the lit key is on the %s of the handheld (lit pixels left %d, right %d)"
               % (th, step, {"l": "left", "r": "right", "R": "right", "lr": "both sides"}[side], left, right))
            # The shoulders its note names stand up lit over the top edge,
            # and no others (Move Around's L1/R1, Music's L2/R2): **accent**
            # where each one's own face shows
            lit = {k: sum(1 for x, y in where[step].get(k, ()) if zc.px(img, x, y) == ACCENT)
                   for k in SHOULDERS}
            want = LIT_SHOULDERS.get(step, ())
            ck(all((lit[k] > 20) == (k in want) for k in SHOULDERS),
               "%s %s: lit shoulders %s (accent pixels %s)"
               % (th, step, "/".join(want).upper() or "none", lit))
            # Moved right, a line wider than the stage (Music's) stays the
            # inset from the edge: nothing but the ground there.
            ground = zc.px(img, 1023, WORDS[1] - 10)
            near = sum(1 for y in range(WORDS[1], WORDS[3]) for x in range(WORDS[0], WORDS[2])
                       if zc.px(img, x, y) != ground)
            ck(near == 0, "%s %s: the lesson's words keep the inset from the right edge "
               "(%d pixels in it)" % (th, step, near))
        # MENU's three dots read as three, lit (the Settings lesson) and at
        # rest (Power), in both themes: down the key's middle, the column
        # through its middle dot, from the key's top to its bottom there
        for step, dot in (("menu", ON_ACCENT), ("power", MENU_DOT[th])):
            img = shot("p2-%s-%s" % (step, th), "--theme", th, "--fn-volume", "--tour", step, "2000")
            at = where[step]
            if img is None or at is None:
                continue
            mid = at.get("menu-dot-middle", [])
            if not mid:
                ck(False, "%s %s: MENU's middle dot drawn on the handheld" % (th, step))
                continue
            x = round(sum(p[0] for p in mid) / len(mid))
            key = [p[1] for k in ("menu", "menu-dot-low", "menu-dot-middle", "menu-dot-high")
                   for p in at.get(k, ()) if p[0] == x]
            down = [zc.px(img, x, y) == dot for y in range(min(key), max(key) + 1)]
            runs = sum(1 for i, d in enumerate(down) if d and (i == 0 or not down[i - 1]))
            ck(runs == 3, "%s %s: MENU on the handheld shows its three dots (%d)"
               % (th, step, runs))
        # The same step, the host's way (the Brick's chords, its borrowed
        # handheld not shown beside F1 and F2) and the Pixel 2's: the stage
        # and what plays on it, the glyph and the words, moved and otherwise
        # the same; the host has no handheld.
        for step in ("menu", "power"):
            brick = shot("brick-%s-%s" % (step, th), "--theme", th, "--tour", step, "2000")
            p2 = shot("p2-%s-%s" % (step, th), "--theme", th, "--fn-volume", "--tour", step, "2000")
            if None in (brick, p2):
                continue
            ck(count(brick, ACCENT, (0, 82, 172, 442)) == 0,
               "%s %s: the host has no handheld at the left" % (th, step))
            off = shifted_same(p2, brick, (STAGE[0], 20, STAGE[2] - 4, 660))
            ck(off == 0, "%s %s: the lesson block is the host's moved %d right (%d pixels "
               "differ)" % (th, step, SHIFT, off))
        # Zyper's corner, his bubble and START: skip stay where they were.
        done = shot("p2-a-done-" + th, "--theme", th, "--fn-volume", "--tour", "a", "4000", "300")
        longest = shot("p2-vol-wrong-" + th, "--theme", th, "--fn-volume", "--tour", "vol",
                       "3000", "--tour-wrong", "select", "420")
        if None not in (done, longest):
            ck(count(done, EAR, CORNER) > 40, "%s: the Pixel 2's reward has Zyper in the corner" % th)
            bub, leg = xs(longest, TEXT[th], BUBBLE), xs(longest, TEXT_SOFT[th], LEGEND)
            ck(bub and leg and max(bub) + 8 <= min(leg),
               "%s: on the Pixel 2 the longest answer stays clear of START: skip" % th)
        # Not on the welcome or the finish: those are the host's, pixel for pixel.
        for step in ("welcome", "finish"):
            brick = shot("brick-%s-%s" % (step, th), "--theme", th, "--tour", step, "2000")
            p2 = shot("p2-%s-%s" % (step, th), "--theme", th, "--fn-volume", "--tour", step, "2000")
            if None not in (brick, p2):
                off = sum(1 for y in range(0, 768, 4) for x in range(0, 1024, 4)
                          if zc.px(p2, x, y) != zc.px(brick, x, y))
                ck(off == 0, "%s %s: no handheld and nothing moved (%d pixels differ)"
                   % (th, step, off))


# --device (src/device/profile.h): the tutorial reads only a device's chords
# and its drawing, so wearing the Pixel 2's profile draws its lessons as
# --fn-volume does
def devices():
    for step in ("move", "menu", "bright"):
        a = shot("dev-pixel2-%s" % step, "--theme", "light", "--device", "pixel2", "--tour", step, "2000")
        b = shot("was-pixel2-%s" % step, "--theme", "light", "--fn-volume", "--tour", step, "2000")
        if None in (a, b):
            continue
        off = sum(1 for y in range(0, 768, 2) for x in range(0, 1024, 2)
                  if zc.px(a, x, y) != zc.px(b, x, y))
        ck(off == 0, "--device pixel2 %s: the lesson as before (%d pixels differ)" % (step, off))
    # The G350, drawn by the Brick's and the R36S's art: its handheld inside
    # its kept box in every frame of every turn too
    handheld_box("--device", "g350")


# The Brick (--device brick), its own handheld: the key a lesson lights on
# the side of the column it shows on - the shoulders, on its back ledge,
# from the back, turned round, where L1 and L2 are at the right - and the
# glass only from the front. Its F1 and F2 one ring, MENU the bottom row's.
BRICK_LIT_SIDE = {"move": "l", "a": "r", "b": "r", "y": "r", "x": "r", "menu": "l",
                  "quit": "lr", "lock": "c", "unlock": "c",
                  "select": "c", "vol": "l", "bright": "lr", "power": "r"}
# The lessons whose keys are on the back ledge and the front (the d-pad with
# L1/R1, SELECT with L2/R2): front first, held there at 2000 ms, then round to
# the back (td_swing: the turn in, hold-spin, spin), held on it at 4000 ms
# with both shoulders lit
BRICK_SPIN = ("move", "select")
BRICK_BACK_MS = "4000"
GLASS = (17, 19, 16)            # **ink**, Beard's glass


def smartpro():
    print("on the Smart Pro: its own handheld in the column a 16:9 canvas widens, every pose in "
          "its kept box, the lit key on its side")
    handheld_box("--device", "smartpro")
    # The column from the canvas's left edge to the lesson block's, split at
    # the handheld's middle: 0, 310 and 620 on a canvas 1368 wide; the 4:3
    # block's 138 and 448 moved as the block is (down)
    for th in ("light", "dark"):
        for step, side in SMARTPRO_LIT_SIDE.items():
            img = shot("sp-%s-%s" % (step, th), "--theme", th, "--device", "smartpro", "--tour", step, "2000")
            if img is None:
                continue
            mid = down((138, 82, 448, 442), img)
            col_l, col_r = (0, mid[1], mid[0], mid[3]), mid
            left, right = count(img, ACCENT, col_l), count(img, ACCENT, col_r)
            ck(("l" in side) == (left > 30) and ("r" in side) == (right > 30),
               "smartpro %s %s: the lit key is on the %s of the handheld (lit pixels left %d, right %d)"
               % (th, step, {"l": "left", "r": "right", "lr": "both sides"}[side], left, right))


# Where each lesson's lit keys are on the Smart Pro: the d-pad and L/R both
# ends, A B X Y and START's lesson's SELECT at the right, MENU at the left,
# the volume keys right of the middle, POWER left of it
SMARTPRO_LIT_SIDE = {"move": "lr", "a": "r", "y": "r", "menu": "l", "quit": "lr", "lock": "l", "unlock": "r",
                     "vol": "r", "power": "l"}


def brick():
    print("on the Brick: its own handheld beside each lesson, its key lit where it is, "
          "the front first and the shoulders from the back where a lesson has both, the block "
          "moved as the Pixel 2's")
    handheld_box("--device", "brick")
    for th in ("light", "dark"):
        own = {}
        for step, side in BRICK_LIT_SIDE.items():
            img = own[step] = shot("brick-own-%s-%s" % (step, th), "--theme", th, "--device", "brick",
                                   "--tour", step, "2000")
            if img is None:
                continue
            left, right = count(img, ACCENT, COLUMN_L), count(img, ACCENT, COLUMN_R)
            # "c": a centre key (SELECT, on the middle line), lit on either half
            ck(left + right > 30 if side == "c" else
               ("l" in side) == (left > 30) and ("r" in side) == (right > 30),
               "brick %s %s: the lit key is on the %s of the handheld (lit pixels left %d, right %d)"
               % (th, step, {"l": "left", "r": "right", "lr": "both sides", "c": "middle"}[side],
                  left, right))
            if th == "light":
                glass = count(img, GLASS, (0, 82, 276, 442))
                ck(glass >= 400, "brick %s: facing front or a side, the glass showing (%d glass "
                   "pixels)" % (step, glass))
        for step in BRICK_SPIN:
            img = shot("brick-back-%s-%s" % (step, th), "--theme", th, "--device", "brick",
                       "--tour", step, BRICK_BACK_MS)
            if img is None:
                continue
            left, right = count(img, ACCENT, COLUMN_L), count(img, ACCENT, COLUMN_R)
            ck(left > 30 and right > 30, "brick %s %s at %s ms: turned to its back, both shoulders "
               "lit (lit pixels left %d, right %d)" % (th, step, BRICK_BACK_MS, left, right))
            if th == "light":
                glass = count(img, GLASS, (0, 82, 276, 442))
                ck(glass < 400, "brick %s at %s ms: turned round to its back, no glass (%d glass "
                   "pixels)" % (step, BRICK_BACK_MS, glass))
        # The block moved as for the Pixel 2: the host's own (no handheld)
        # moved TOURDEV_SHIFT right. MENU's lesson is not: its key is the
        # Brick's, the word on it (src/ds/button.h, from its profile's table), where the
        # host draws the Pixel 2's three dots, so there it must differ
        for step in ("menu", "power"):
            host = shot("brick-%s-%s" % (step, th), "--theme", th, "--tour", step, "2000")
            if None in (own[step], host):
                continue
            off = shifted_same(own[step], host, (STAGE[0], 20, STAGE[2] - 4, 660))
            if step == "menu":
                ck(off > 0, "brick %s menu: MENU is the word on the Brick's key, not the host's "
                   "three dots (%d pixels differ)" % (th, off))
            else:
                ck(off == 0, "brick %s %s: the lesson block is the host's moved %d right (%d pixels "
                   "differ)" % (th, step, SHIFT, off))


# The R36S (--device r36s), its own handheld: the Brick's kind of body, the
# volume rocker on the right and POWER on the left (the Brick's the other way
# round), FN (its MENU) in the middle of the front, the shoulders on its back
# ledge. Brightness lights FN and the rocker: the right half at least. The
# d-pad's lesson lights L1 and R1 too, whose paddles stand out past the
# back, so R1's edge shows on the right: the left half is judged alone.
R36S_LIT_SIDE = {"move": "L", "a": "r", "b": "r", "y": "r", "x": "r", "menu": "c",
                 "quit": "cr", "lock": "c", "unlock": "c",
                 "select": "c", "vol": "r", "bright": "cr", "power": "l"}


def down(box, img):
    """`box` on the 4:3 block moved where the block is on the shot's canvas
    (src/canvas.h's canvas_col_x and canvas_row_y), as the tutorial's stage
    and its handheld move: right on a wider canvas (the Smart Pro's 1624,
    the R36S Plus's 1056, the Brick Pro's 1184), down on a taller one"""
    bpp, rows = img
    dx = (len(rows[0]) // bpp - 1024) // 2
    dy = (len(rows) - 768) // 2
    return (box[0] + dx, box[1] + dy, box[2] + dx, box[3] + dy)


def r36s():
    print("on the R36S: its own handheld beside each lesson, its key lit where it is, "
          "the shoulders from the back")
    slab_lessons("r36s", R36S_LIT_SIDE)


def r36splus():
    """The R36S Plus's own handheld: the R36S's layout, longer, on a canvas
    1024 high"""
    print("on the R36S Plus: its own handheld beside each lesson, its key lit where it is, "
          "the shoulders from the back")
    slab_lessons("r36splus", R36S_LIT_SIDE)


def rgb20s():
    """The Powkiddy RGB20S's own handheld: the R36S's kind of body with its
    own layout (the sticks under the glass, FN a pill under SELECT and START,
    the d-pad and A B X Y low), the volume rocker on the right and POWER on
    the left, the shoulders side by side on its back's ridge: each lesson's
    key on the R36S's side of the column"""
    print("on the Powkiddy RGB20S: its own handheld beside each lesson, its key lit where it is, "
          "the shoulders from the back")
    slab_lessons("rgb20s", R36S_LIT_SIDE)


# The BatleXP G350 (--device g350, src/device/g350_model.c), its own
# handheld: upright, the d-pad left and A B X Y right under the glass, the
# round M (its MENU) in the middle level with X, SELECT and START either side
# of the middle below, the volume rocker on the left side and POWER on the
# right, the shoulders on its back ledge. Leave a Game lights M and X, the
# lock M, Brightness M and the rocker: the left half at least.
G350_LIT_SIDE = {"move": "l", "a": "r", "b": "r", "y": "r", "x": "r", "menu": "c",
                 "quit": "cr", "lock": "c", "unlock": "c",
                 "select": "c", "vol": "l", "bright": "cl", "power": "r"}


def g350():
    print("on the G350: its own handheld beside each lesson, its key lit where it is, "
          "the shoulders from the back")
    slab_lessons("g350", G350_LIT_SIDE)


def slab_lessons(dev, lit_side):
    """A handheld with the shoulders on its back ledge (the R36S's kind):
    each lesson's key lit on the side of the column it is on, the glass from
    the front, and the shoulders' lessons turned round to the back, both lit.
    A side: "l", "r" or "lr" those halves and no other; "c" a key in the
    middle, lit on either half; "cr" and "cl" a middle key and one on that
    side, that half lit at least; "L" the left half judged alone. The boxes
    are the 4:3 block's, moved down on a taller canvas."""
    handheld_box("--device", dev)
    for th in ("light", "dark"):
        for step, side in lit_side.items():
            img = shot("%s-own-%s-%s" % (dev, step, th), "--theme", th, "--device", dev,
                       "--tour", step, "2000")
            if img is None:
                continue
            left, right = count(img, ACCENT, down(COLUMN_L, img)), count(img, ACCENT, down(COLUMN_R, img))
            ck(left + right > 30 if side == "c" else right > 30 if side == "cr" else
               left > 30 if side in ("cl", "L") else
               ("l" in side) == (left > 30) and ("r" in side) == (right > 30),
               "%s %s %s: the lit key is on the %s of the handheld (lit pixels left %d, right %d)"
               % (dev, th, step, {"l": "left", "r": "right", "lr": "both sides", "c": "middle",
                                  "cr": "middle and right", "cl": "middle and left", "L": "left"}[side],
                  left, right))
            if th == "light":
                glass = count(img, GLASS, down((0, 82, 276, 442), img))
                ck(glass >= 400, "%s %s: facing front or a side, the glass showing (%d glass "
                   "pixels)" % (dev, step, glass))
        for step in BRICK_SPIN:
            img = shot("%s-back-%s-%s" % (dev, step, th), "--theme", th, "--device", dev,
                       "--tour", step, BRICK_BACK_MS)
            if img is None:
                continue
            left, right = count(img, ACCENT, down(COLUMN_L, img)), count(img, ACCENT, down(COLUMN_R, img))
            ck(left > 30 and right > 30, "%s %s %s at %s ms: turned to its back, both shoulders "
               "lit (lit pixels left %d, right %d)" % (dev, th, step, BRICK_BACK_MS, left, right))


def accent_runs(img, box, gap=12):
    """The x spans of **accent** in `box`, runs closer than `gap` joined."""
    cols = sorted({x for y in range(box[1], box[3]) for x in range(box[0], box[2])
                   if zc.px(img, x, y) == ACCENT})
    runs = []
    for x in cols:
        if runs and x - runs[-1][1] <= gap:
            runs[-1][1] = x
        else:
            runs.append([x, x])
    return runs


# Leave a Game's glyphs, MENU (FN on the R36S), a comma and X: the check in
# small on each one's top-left corner as its press counts, in the band over
# the glyphs' tops, right of the handheld's column
QUIT_CHECKS = (300, 383, 1000, 413)


def quit_checks():
    print("Leave a Game: MENU's check as it counts, and X's too as it lands, on every handheld")
    for dev in ids():   # every handheld in config/handhelds
        for th in ("light", "dark"):
            wait = shot("quit-wait-%s-%s" % (dev, th), "--theme", th, "--device", dev,
                        "--tour", "quit", "2000")
            menu = shot("quit-menu-%s-%s" % (dev, th), "--theme", th, "--device", dev,
                        "--tour", "quit", "2000", "--tour-held", "1000")
            done = shot("quit-done-%s-%s" % (dev, th), "--theme", th, "--device", dev,
                        "--tour", "quit", "4000", "300")
            if None in (wait, menu, done):
                continue
            # the stage keeps to the canvas's right: on a wide one (the
            # Smart Pro's 1624, src/canvas.h) it is that much further right;
            # and to its middle: on a tall one (the R36S Plus's 1056) half
            # the added height lower
            bpp, rows = done
            dx = len(rows[0]) // bpp - 1024
            dy = (len(rows) - 768) // 2
            box = (QUIT_CHECKS[0] + dx, QUIT_CHECKS[1] + dy, QUIT_CHECKS[2] + dx, QUIT_CHECKS[3] + dy)
            w, m, d = (accent_runs(i, box) for i in (wait, menu, done))
            ck(not w, "%s %s: no glyph's check while Leave a Game waits (%s)" % (dev, th, w))
            ck(len(m) == 1, "%s %s: MENU counted, one check, MENU's (%s)" % (dev, th, m))
            ck(len(d) == 2 and m and d[0] == m[0],
               "%s %s: X landed, its check beside MENU's, both there (%s)" % (dev, th, d))
            ck(count(done, ACCENT, (852 + dx, 40 + dy, 1000 + dx, 130 + dy)) > 1000,
               "%s %s: and the reward's check disc, at the stage's top right" % (dev, th))


# The choices, as src/tourdraw.c lays them out: two 380 x 285 at y 96, 56
# apart; three (Home Screen) 272 x 204, 32 apart, on the two's middle line;
# or four 180 x 180 tiles at y 130, 32 apart; a name 48 under each.
def choice_box(n, i):
    if n == 3:
        return ((1024 - (3 * 272 + 2 * 32)) // 2 + i * 304, 136, 272, 204)
    if n > 2:
        x0 = (1024 - (n * 180 + (n - 1) * 32)) // 2
        return (x0 + i * 212, 130, 180, 180)
    return (104 + i * 436, 96, 380, 285)


CHOICE_N = {"theme": 2, "home": 3, "sounds": 4, "music": 2}


def ring_px(img, b):
    """Accent pixels in the band 10 to 16 above a choice, where its ring is."""
    x, y, w, h = b
    return count(img, ACCENT, (x, y - 16, x + w, y - 10))


def pill_px(img, b):
    x, y, w, h = b
    cx, cy = x + w // 2, y + h + 48
    return count(img, ACCENT, (cx - 30, cy - 20, cx + 30, cy + 20))


def choices():
    print("the choices: the focused one ringed and named, the kept one checked, the "
          "previews, and the Pixel 2 the Brick's")
    for th in ("light", "dark"):
        for step, n in CHOICE_N.items():
            for pick in range(n):
                img = shot("c-%s-%d-%s" % (step, pick, th), "--theme", th, "--tour", step,
                           "2000", "--tour-music", "--tour-pick", str(pick))
                p2 = shot("c-%s-%d-%s-p2" % (step, pick, th), "--theme", th, "--tour", step,
                          "2000", "--tour-music", "--tour-pick", str(pick), "--fn-volume")
                if None in (img, p2):
                    continue
                for i in range(n):
                    b = choice_box(n, i)
                    ring, pill = ring_px(img, b), pill_px(img, b)
                    if i == pick:
                        ck(ring > b[2] and pill > 400, "%s %s: choice %d looked at is ringed "
                           "and its name on the pill (%d, %d)" % (th, step, i, ring, pill))
                    else:
                        ck(ring == 0 and pill == 0, "%s %s: choice %d not looked at has no ring "
                           "and no pill (%d, %d)" % (th, step, i, ring, pill))
                ck(zc.px(img, *CHECK) != ACCENT and count(img, EAR, CORNER) == 0,
                   "%s %s: no check and no Zyper while it waits" % (th, step))
                off = sum(1 for y in range(0, 768, 4) for x in range(0, 1024, 4)
                          if zc.px(p2, x, y) != zc.px(img, x, y))
                ck(off == 0, "%s %s: the Pixel 2's is the host's, no handheld (%d pixels "
                   "differ)" % (th, step, off))
        # Theme: the home screen in Light at the left and in Dark at the right,
        # whatever the screen is in; Home Screen in the screen's theme
        img = shot("c-theme-%s" % th, "--theme", th, "--tour", "theme", "2000", "--tour-music")
        home = shot("c-home-%s" % th, "--theme", th, "--tour", "home", "2000", "--tour-music")
        if None not in (img, home):
            for i, want in enumerate(("light", "dark")):
                x, y, w, h = choice_box(2, i)
                ck(zc.px(img, x + w // 2, y + 40) == GROUND[want],
                   "%s theme: preview %d is the home screen in %s" % (th, i, want))
            for i in range(3):
                x, y, w, h = choice_box(3, i)
                ck(zc.px(home, x + w // 2, y + 30) == GROUND[th],
                   "%s home: preview %d is the home screen in the screen's theme" % (th, i))
            # Spotlight, Gallery and Grid differ, each from the next
            for i in range(2):
                a, b = choice_box(3, i), choice_box(3, i + 1)
                ck(any(zc.px(home, a[0] + dx, a[1] + dy) != zc.px(home, b[0] + dx, b[1] + dy)
                       for dy in range(40, 180, 4) for dx in range(20, 250, 20)),
                   "%s home: preview %d and %d differ" % (th, i, i + 1))
        # The reward: the check on the kept one, and Zyper up with "Saved!"
        done = shot("c-sounds-done-%s" % th, "--theme", th, "--tour", "sounds", "3000", "400",
                    "--tour-music", "--tour-pick", "2")
        if done is not None:
            x, y, w, h = choice_box(4, 2)
            ck(zc.px(done, x + w, y - 25) == ACCENT and zc.px(done, *CHECK) != ACCENT,
               "%s sounds: the reward's check is on the kept one" % th)
            ck(count(done, EAR, CORNER) > 40 and count(done, TEXT[th], BUBBLE) > 1000,
               "%s sounds: and Zyper is up with his bubble" % th)


# Each handheld's own drawing in the lessons, by its id: a row for every
# handheld in config/handhelds whose profile has a model of its own (its
# .model, not borrowed: as check-model asks); one with a model and no row
# fails, never passes unlooked at
# The R36H (--device r36h, src/device/r36h_model.c), its own landscape
# handheld: the d-pad and the left stick left of the glass, A B X Y and the
# right stick right of it, SELECT and START in the top corners, and the
# shoulders, POWER and the volume keys on its top edge, which a lesson tilts
# into view. No MENU key: its MENU is the MENU Button's first choice, R3
# (src/menubutton.h). Each lesson's keys, by name, lit where the drawing puts
# them (--tour-ids) and no other: **accent** or the ring's **accent-ink** on
# the key's own face. The top edge's keys are too small to fill with accent;
# their ring's ink is on them.
R36H_LIT = {"move": ("dpad", "l3", "l1", "r1"), "a": ("a",), "b": ("b",), "y": ("y",), "x": ("x",),
            "menu": ("r3",), "quit": ("x", "r3"), "lock": ("l2", "r3"), "unlock": ("select", "start"),
            "select": ("select", "l2", "r2"), "vol": ("voldn", "volup"),
            "bright": ("voldn", "volup", "r3"), "power": ("power",)}
ACCENT_INK = {"light": (71, 107, 0), "dark": (190, 242, 60)}    # **accent-ink**


def lit_keys(dev, lit, ms="2000", front=True, right=COLUMN_R[2]):
    """Each lesson's keys on `dev`, by name, lit where the drawing puts them
    `ms` into it (--tour-ids) and no other: **accent** or the ring's
    **accent-ink** on the key's own face. Facing front, the glass shows;
    turned round to the back (front False), none does. The column to x
    `right`, wider on a 16:9 canvas."""
    where = {step: places("%s-%s-%s-ids" % (dev, step, ms), "--device", dev, "--tour", step, ms, right=right)
             for step in lit}
    for th in ("light", "dark"):
        for step, want in lit.items():
            img = shot("%s-own-%s-%s-%s" % (dev, step, ms, th), "--theme", th, "--device", dev, "--tour", step, ms)
            if img is None or where[step] is None:
                continue
            on = {k: n for k, n in ((k, sum(1 for x, y in at if zc.px(img, x, y) in (ACCENT, ACCENT_INK[th])))
                                    for k, at in where[step].items() if k != "rest") if n > 5}
            ck(sorted(on) == sorted(want) and all(k in where[step] for k in want),
               "%s %s %s at %s ms: lit %s and no other key (lit pixels %s)"
               % (dev, th, step, ms, "/".join(want).upper(), on))
            if th == "light":
                glass = count(img, GLASS, down((0, 82, right, 442), img))
                ck((glass >= 400) == front, "%s %s at %s ms: %s (%d glass pixels)"
                   % (dev, step, ms, "facing front, the glass showing" if front else
                      "turned round to its back, no glass", glass))


def r36h():
    print("on the R36H: its own handheld beside each lesson, each lesson's keys lit where the "
          "drawing puts them, and no other")
    handheld_box("--device", "r36h")
    lit_keys("r36h", R36H_LIT)


# The TrimUI Brick Pro (--device brickpro, src/device/brickpro_model.c), its
# own handheld on the Brick's slab: the Brick's face (the d-pad, A B X Y, F1
# and F2, MENU, SELECT and START), the left stick below the d-pad moving as
# it, the volume keys and HOME on its left side, POWER on its right, the
# shoulders on its back ledge. Each lesson's keys lit where the drawing puts
# them and no other, the front at 2000 ms, then the shoulders' lessons
# turned round to the back.
BRICKPRO_LIT = {"move": ("dpad", "l3"), "a": ("a",), "b": ("b",), "y": ("y",), "x": ("x",),
                "menu": ("menu",), "quit": ("x", "menu"), "lock": ("menu",), "unlock": ("select", "start"),
                "select": ("select",), "vol": ("voldn", "volup"), "bright": ("f1", "f2"),
                "power": ("power",)}
BRICKPRO_BACK = {"move": ("l1", "r1"), "select": ("l2", "r2")}


def brickpro():
    print("on the Brick Pro: its own handheld beside each lesson, each lesson's keys lit where the "
          "drawing puts them, and no other, the shoulders from the back")
    handheld_box("--device", "brickpro")
    lit_keys("brickpro", BRICKPRO_LIT)
    lit_keys("brickpro", BRICKPRO_BACK, BRICK_BACK_MS, front=False)


# The TrimUI Smart Pro S (--device smartpros, src/device/smartpros_model.c),
# the Smart Pro's body in the column a 16:9 canvas widens (to the lesson
# block's left edge, 448 on the block): its sticks are keys, L3 and R3, the left one lit with the
# d-pad it moves as, and HOME stands on its top edge beside POWER. Each
# lesson's keys, by name, lit where the drawing puts them and no other.
SMARTPROS_LIT = {"move": ("dpad", "l3", "l1", "r1"), "a": ("a",), "b": ("b",), "y": ("y",), "x": ("x",),
                 "menu": ("menu",), "quit": ("x", "menu"), "lock": ("l2", "menu"), "unlock": ("select", "start"),
                 "select": ("select", "l2", "r2"), "vol": ("voldn", "volup"),
                 "bright": ("voldn", "volup", "menu"), "power": ("power",), "sticks": ("l3",)}


def smartpros():
    print("on the Smart Pro S: its own handheld in the column a 16:9 canvas widens, every pose in its "
          "kept box, each lesson's keys lit where the drawing puts them, and no other")
    handheld_box("--device", "smartpros")
    lit_keys("smartpros", SMARTPROS_LIT, right=448)


HANDHELD = {"pixel2": lambda: (pixel2(), devices()), "brick": brick, "smartpro": smartpro, "r36s": r36s,
            "g350": g350, "r36splus": r36splus, "r36h": r36h, "rgb20s": rgb20s, "brickpro": brickpro, "smartpros": smartpros}


def has_model(dev):
    with open(os.path.join(ROOT, "src", "device", dev + "_profile.c"), encoding="utf-8") as f:
        text = f.read()
    return (re.search(r"^\s*\.model\s*=\s*&td_model_\w+", text, re.M) is not None and
            re.search(r"^\s*\.model_borrowed\s*=\s*true", text, re.M) is None)


def each_handheld():
    for dev in ids():
        if dev in HANDHELD:
            HANDHELD[dev]()
        elif has_model(dev):
            ck(False, "%s (config/handhelds) has a model of its own (src/device/%s_profile.c) and no row in "
               "tools/tour-shot-check.py's HANDHELD: give it its lessons' lit sides" % (dev, dev))


def main():
    if subprocess.call(["pkg-config", "--exists", "sdl2", "SDL2_image", "SDL2_ttf"],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) != 0:
        print("skipped: no SDL2 here to build the launcher with")
        return 0
    if not os.access(BIN, os.X_OK):
        print("FAIL no build-native/zyperos: make native first", file=sys.stderr)
        return 1

    shutil.rmtree(D, ignore_errors=True)
    for sub in ("root", "Roms/Game Boy", "userdata", "shared"):
        os.makedirs(os.path.join(D, sub))
    shutil.copy(os.path.join(ROOT, "config", "systems.cfg"), os.path.join(D, "root"))
    open(os.path.join(D, "Roms", "Game Boy", "Tetris.gb"), "w").close()
    os.makedirs(os.path.join(D, "root", "res"))
    os.symlink(os.path.join(ROOT, "res", "tour"), os.path.join(D, "root", "res", "tour"))

    print("Zyper only for the reward and a wrong press, one at a time, the check, "
          "and his bubble clear of START: skip")
    for th in ("light", "dark"):
        wait = shot("a-wait-" + th, "--theme", th, "--tour", "a", "2000")
        done = shot("a-done-" + th, "--theme", th, "--tour", "a", "4000", "300")
        wrong = shot("y-wrong-" + th, "--theme", th, "--tour", "y", "3000",
                     "--tour-wrong", "x", "420")
        longest = shot("vol-wrong-" + th, "--theme", th, "--tour", "vol", "3000",
                       "--tour-wrong", "select", "420")
        pwait = shot("power-wait-" + th, "--theme", th, "--tour", "power", "1800")
        pwrong = shot("power-wrong-" + th, "--theme", th, "--tour", "power", "1800",
                      "--tour-wrong", "a", "420")
        pdone = shot("power-done-" + th, "--theme", th, "--tour", "power", "4000", "300")
        fstart = shot("finish-start-" + th, "--theme", th, "--tour", "finish", "0")
        fleave = shot("finish-leave-" + th, "--theme", th, "--tour", "finish", "70")
        fhello = shot("finish-hello-" + th, "--theme", th, "--tour", "finish", "500")
        if None in (wait, done, wrong, longest, pwait, pwrong, pdone, fstart, fleave, fhello):
            continue
        ck(count(wait, EAR, CORNER) == 0, "%s: no Zyper while a step waits" % th)
        ck(zc.px(wait, *CHECK) != ACCENT, "%s: no check while a step waits" % th)
        ck(count(done, EAR, CORNER) > 40, "%s: Zyper in the corner for the reward" % th)
        ck(zc.px(done, *CHECK) == ACCENT, "%s: the reward's check disc" % th)
        ck(count(wrong, EAR, CORNER) > 40 and count(wrong, TONGUE, CORNER) == 0,
           "%s: a wrong press has him up with his tongue in" % th)
        ck(count(wrong, TEXT[th], BUBBLE) > 2000, "%s: and his bubble" % th)
        bub, leg = xs(longest, TEXT[th], BUBBLE), xs(longest, TEXT_SOFT[th], LEGEND)
        ck(bub and leg and max(bub) + 8 <= min(leg),
           "%s: the longest answer ends at %s, clear of START: skip at %s"
           % (th, max(bub) if bub else None, min(leg) if leg else None))
        ck(count(pwait, EAR, CORNER) == 0 and count(pwait, EAR, STAGE) > 20,
           "%s: the power step's Zyper is the stage's" % th)
        ck(count(pwrong, EAR, CORNER) == 0 and count(pwrong, TEXT[th], BUBBLE) > 2000,
           "%s: a wrong press there gets its bubble and no second Zyper" % th)
        ck(count(pdone, EAR, CORNER) > 40 and count(pdone, EAR, STAGE) == 0,
           "%s: its reward has the corner's Zyper and none on the stage" % th)
        ck(count(fstart, EAR, CORNER) > 40 and count(fstart, EAR, HELLO) == 0,
           "%s: the finish starts with the reward's corner Zyper alone" % th)
        ck(count(fleave, EAR, CORNER) > 40 and count(fleave, EAR, HELLO) == 0,
           "%s: the corner Zyper remains visible during his exit" % th)
        ck(count(fhello, EAR, CORNER) == 0 and count(fhello, EAR, HELLO) > 200,
           "%s: the large hello follows the corner's exit, one Zyper at a time" % th)

    print("the first start shows the tutorial, and not once tour.done is set")
    ck(first_start() == "tour", "a fresh database starts with the tutorial")
    with open(os.path.join(D, "log"), "a") as log:
        st = subprocess.call([BIN, "--set", "tour.done=1"], env=env(), cwd=ROOT,
                             stdout=log, stderr=log)
    ck(st == 0, "--set tour.done=1 is a setting it knows")
    ck(first_start() == "shelf", "with tour.done set, the shelf comes first")

    each_handheld()
    quit_checks()
    choices()

    if fails:
        print("\n%d tutorial shot check(s) FAILED; the shots are in %s" % (fails, D))
        return 1
    print("ok: the tutorial draws one Zyper, for the reward and a wrong press, hands him "
          "over to the finish, draws its check and its bubble clear of the legend, "
          "and the first start shows it once")
    return 0


if __name__ == "__main__":
    sys.exit(main())
