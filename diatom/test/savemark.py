"""The save mark (src/statefile.h): the game's battery save as the card has it
when a state is written, the file's last 24 bytes, end to end against the stub
core with battery RAM it carries in its states (STUBCORE_SAVE), as Gambatte's
are. The launcher resumes a game from its auto state only while the save is
the one in the mark (ZyperOS's src/resumesave.h), so the way out must never
count as a change: the save is written first and the state after it.

  - a game that saved: the mark is the .srm written on the way out;
  - resumed and saved again: the mark follows the new .srm;
  - resumed with nothing saved: the .srm as it was, and the mark with it;
  - a game with no battery: the mark says there was no save;
  - started with --saves (the launcher without its resident Diatom), the
    save and its mark in that folder, as with RUN saves=;
  - a state with the mark still loads (the resume goes on from its frame);
  - and why the launcher needs it: a save put in after the state, resumed
    anyway, is lost under the state's old RAM (what main did).

Needs build/desktop (diatom and stubcore.so) and SKIPS without it, as
check-rtc does. SDL's dummy drivers: no window, no sound.

    python3 test/savemark.py
"""
import os, shutil, struct, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = f"{ROOT}/build/desktop/diatom"
STUB = f"{ROOT}/build/desktop/stubcore.so"
if not (os.path.exists(BIN) and os.path.exists(STUB)):
    print("skipped: no build/desktop/diatom and stubcore.so (make; make stub)")
    sys.exit(0)

TMP = tempfile.mkdtemp(prefix="diatom-savemark-")
fails = []


def check(name, ok, got=None):
    print(("  ok   " if ok else "  FAIL ") + name + ("" if ok else f"\n         got  {got}"))
    if not ok:
        fails.append(name)


def rom(stem):
    path = f"{TMP}/{stem}.gbc"
    open(path, "wb").write(b"\0" * 32768)
    return path


GAME = rom("Pocket Monsters")
PLAIN = rom("Tetris")


def run(game, frames, battery=True, write=None, resume=False, saves=None):
    st = os.path.splitext(game)[0] + ".auto.state"
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_RENDER_DRIVER="software", SDL_AUDIODRIVER="dummy")
    for k in ("STUBCORE_SAVE", "STUBCORE_SAVE_WRITE", "STUBCORE_RTC"):
        env.pop(k, None)
    if battery:
        env["STUBCORE_SAVE"] = "256"
    if write:
        env["STUBCORE_SAVE_WRITE"] = write
    args = [BIN, "--core", STUB, "--rom", game, "--save", TMP, "--system", TMP,
            "--frames", str(frames), "--state-on-exit", st]
    if resume:
        args += ["--load-state", st]
    if saves:
        args += ["--saves", saves]
    p = subprocess.run(args, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                       text=True, errors="replace", timeout=60)
    return st, p.stdout + p.stderr


def mark(st):
    data = open(st, "rb").read() if os.path.exists(st) else b""
    if len(data) < 24 or data[-24:-20] != b"DSRM":
        return None
    flags, size, mtime = struct.unpack("<IQq", data[-20:])
    return flags, size, mtime


def card(srm):
    if not os.path.exists(srm):
        return (1, 0, 0)
    s = os.stat(srm)
    return (3, s.st_size, int(s.st_mtime))


SRM = f"{TMP}/Pocket Monsters.srm"

print("the save mark, the battery save a state goes with:")
try:
    st, _ = run(GAME, 30, write="5:7")
    check("a game that saved: the mark is the .srm written on the way out",
          os.path.exists(SRM) and mark(st) == card(SRM), (mark(st), card(SRM)))

    st, log = run(GAME, 30, write="40:9", resume=True)
    check("resumed and saved again: the mark follows the new .srm",
          open(SRM, "rb").read() == b"\x09" * 256 and mark(st) == card(SRM), (mark(st), card(SRM)))
    check("a state with the mark still loads (its frame went on)", "no usable state" not in log,
          log[-300:])

    before = card(SRM)
    st, _ = run(GAME, 20, resume=True)
    check("resumed with nothing saved: the .srm as it was, and the mark with it",
          card(SRM) == before and mark(st) == before, (mark(st), before, card(SRM)))

    st, _ = run(PLAIN, 10, battery=False)
    check("a game with no battery: the mark says there was no save",
          mark(st) == (1, 0, 0), mark(st))

    # The launcher started without its resident Diatom: the game's save in
    # the folder it is handed (--saves, as RUN saves=), where the launcher
    # checks it, never --save's
    SYS = f"{TMP}/Game Boy Color"
    os.makedirs(SYS, exist_ok=True)
    gold = rom("Pokemon Gold")
    st, _ = run(gold, 30, write="5:3", saves=SYS)
    check("--saves: the save written in the folder handed over, the mark that file's",
          os.path.exists(f"{SYS}/Pokemon Gold.srm") and not os.path.exists(f"{TMP}/Pokemon Gold.srm")
          and mark(st) == card(f"{SYS}/Pokemon Gold.srm"), (mark(st), card(f"{SYS}/Pokemon Gold.srm")))

    # Why the launcher reads the mark: a save put in after the state, and the
    # state resumed anyway, is lost under the state's old RAM
    open(SRM, "wb").write(b"\x42" * 256)
    os.utime(SRM, (1797000000, 1797000000))
    st0 = mark(st := os.path.splitext(GAME)[0] + ".auto.state")
    check("a save put in after the state is not the one in its mark",
          st0 is not None and st0 != card(SRM), (st0, card(SRM)))
    run(GAME, 10, resume=True)
    check("(resumed anyway, as main did, the state's old RAM goes over it)",
          open(SRM, "rb").read() == b"\x09" * 256, open(SRM, "rb").read()[:4])
finally:
    shutil.rmtree(TMP, ignore_errors=True)

if fails:
    print(f"\n{len(fails)} savemark check(s) failed")
    sys.exit(1)
print("\nok: every state says which battery save it goes with, the way out never a change")
