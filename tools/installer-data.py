#!/usr/bin/env python3
"""ZyperOS Installer's shared data: what both installers know of the handhelds.

    python3 tools/installer-data.py           write it (make installer-data)
    python3 tools/installer-data.py --check   fail if the app's copy is not
                                              what this writes

Writes android/app/src/main/assets/installer-data.json, which the Android app
reads from its assets, from what is already the truth in this repository:

  installer/src-tauri/src/cards.rs     the handhelds the installer offers, in
                                       their order, which has boards to pick,
                                       whose images list closed files, and
                                       where an update starts (its boot
                                       loader)
  config/handhelds, config/devices     which image carries a handheld ("id
                                       image"), and the images a release has
  src/device/<id>_profile.c            each one's name and boot label
  installer/src-tauri/src/carried.rs   how a card names a handheld another's
                                       image carries (the Brick Pro)
  installer/src-tauri/src/install.rs   the partition an update ends with
  installer/src-tauri/src/r36s.rs      the R36S's boards, clone boards and
                                       panels, the handhelds a board names (the
                                       R36H), a board's own parts (the
                                       RGB20S's, the R36XX's), and its boot
                                       file
  installer/src-tauri/src/closed.rs    where an image keeps its closed files'
                                       lists, and the files of the images
                                       from before their sums (1.0.6-1.1.0)
  installer/src-tauri/src/release.rs   the repository, and its sums' file
  plastron's package/usbdrive          what a handheld's Flash Drive says it
                                       is (its SCSI inquiry's vendor)

The desktop installer's cargo tests hold the same file to its own tables
(cards.rs, r36s.rs, closed.rs, install.rs), so the two cannot drift: change a
table there, then run this. Standard library only.
"""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = "android/app/src/main/assets/installer-data.json"
SRC = "installer/src-tauri/src"


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as f:
        return f.read()


def ids(path):
    return [l.split("#", 1)[0].strip() for l in read(path).splitlines() if l.split("#", 1)[0].strip()]


def one(pattern, text, what):
    m = re.search(pattern, text, re.S | re.M)
    if not m:
        raise SystemExit("installer-data: no %s" % what)
    return m.group(1)


def strings(body):
    return re.findall(r'"([^"]*)"', body)


def number(expr):
    """A Rust integer constant: 32 * 1024, 16 << 20, 2."""
    m = re.fullmatch(r"\s*(\d+)\s*(?:(\*|<<)\s*(\d+)\s*)?", expr)
    if not m:
        raise SystemExit("installer-data: not a number this reads: %s" % expr)
    a = int(m.group(1))
    if m.group(2) == "*":
        return a * int(m.group(3))
    if m.group(2) == "<<":
        return a << int(m.group(3))
    return a


def rust_const(text, name):
    return one(r"^(?:pub )?const %s: [^=]+= ([^;]+);" % re.escape(name), text, "const " + name)


def carriers():
    """Each handheld of config/handhelds, and the one whose image carries it
    (itself for one with an image of its own)"""
    out = {}
    for l in read("config/handhelds").splitlines():
        words = l.split("#", 1)[0].split()
        if words:
            out[words[0]] = words[1] if len(words) > 1 else words[0]
    return out


def handhelds():
    released = set(ids("config/devices"))
    image_of = carriers()
    cards = read(SRC + "/cards.rs")
    # cards.rs's DEVICES: the handhelds the installer offers, in the page's
    # order, which have boards to pick, whose images list closed files, and
    # where an update starts. A handheld config/handhelds has and DEVICES
    # hasn't (the R36S Plus, the R36H) is one of the R36S's boards. The cargo
    # tests hold each row's closed and boot_loader_at to its image's build
    # and card layout (plastron's defconfig and genimage.cfg)
    specs = re.findall(r'Spec \{\s*id: "([a-z0-9]+)",(.*?)\n    \}', one(r"pub static DEVICES: [^=]+= \[(.*?)\n\];", cards, "DEVICES"), re.S)
    picks = {d: "boards: &[]" not in body for d, body in specs}
    board_ids = [b["id"] for b in r36s()["boards"]]
    out = []
    for d, body in specs:
        if d not in image_of:
            raise SystemExit("installer-data: %s is in cards.rs's DEVICES and not in config/handhelds" % d)
        image = image_of[d]
        profile = read("src/device/%s_profile.c" % d)
        field = lambda n: one(r'^\s*\.%s = "([^"]*)"' % n, profile, "%s's .%s" % (d, n))
        row = lambda n: one(r"^\s*%s: ([^,]+),$" % n, body, "%s's %s in cards.rs" % (d, n))
        closed = {"true": True, "false": False}.get(row("closed"))
        if closed is None:
            raise SystemExit("installer-data: %s's closed in cards.rs is not true or false" % d)
        out.append({
            "id": d,
            "name": field("name"),
            "boot_label": field("boot_label"),
            # A release carries its image: its own, or the one that carries it
            "released": image in released,
            # Its images list closed files its card needs (closed.rs)
            "closed": closed,
            # Where an update of its card starts, in bytes: its boot loader
            "update_skip": number(row("boot_loader_at")),
            "boards": "boards: &[]" not in body,
            "carried_by": "" if image == d else image,
            # A handheld on an image whose boards are picked is its board
            # there, by its id (carried.rs's board_of): the RGB20S's
            "board": d if image != d and picks.get(image) else None,
        })
        if out[-1]["board"] and out[-1]["board"] not in board_ids:
            raise SystemExit("installer-data: %s rides on %s's image and is no board of its" % (d, image))
    return out


def carried():
    t = read(SRC + "/carried.rs")
    tree = one(r'format!\("([^"]*\{id\}[^"]*)"\)', t, "carried.rs's tree")
    return {
        "boot_txt": strings(rust_const(t, "BRICK_BOOT_TXT"))[0],
        "key": strings(rust_const(t, "KEY"))[0].rstrip("="),
        "tree": tree,
    }


def r36s():
    t = read(SRC + "/r36s.rs")
    table = one(r"pub const BOARDS: \[Board; \d+\] = \[(.*?)\n\];", t, "r36s.rs's BOARDS")
    rows = []
    for line in table.splitlines():
        line = line.strip()
        m = re.fullmatch(r'Board \{ id: NOT_SURE, name: "([^"]*)", group: "([a-z]+)", panel: None, clone: None, tested: false, handheld: None, parts: None \},', line)
        if m:
            rows.append({"id": one(r'^pub const NOT_SURE: &str = "([^"]+)";', t, "NOT_SURE"), "name": m.group(1),
                         "group": m.group(2), "panel": None, "clone": None, "tested": False, "handheld": None,
                         "parts": None})
            continue
        m = re.fullmatch(r'board\("([^"]+)", "([^"]+)", "([a-z]+)", "([^"]+)"\),', line)
        if m:
            rows.append({"id": m.group(1), "name": m.group(2), "group": m.group(3), "panel": m.group(4),
                         "clone": None, "tested": False, "handheld": None, "parts": None})
            continue
        # A board of a handheld the R36S's card runs beside it (the R36H's):
        # its panel, and the handheld its zy_handheld= line names
        m = re.fullmatch(r'carried\("([^"]+)", "([^"]+)", "([^"]+)", "([^"]+)"\),', line)
        if m:
            rows.append({"id": m.group(1), "name": m.group(2), "group": "common", "panel": m.group(3),
                         "clone": None, "tested": False, "handheld": m.group(4), "parts": None})
            continue
        # A board with parts of its own (the R36XX's, the RGB20S's): its
        # panel, and the parts its zy_board= line names
        m = re.fullmatch(r'own_parts\("([^"]+)", "([^"]+)", "([a-z]+)", "([^"]+)", "([^"]+)"\),', line)
        if m:
            rows.append({"id": m.group(1), "name": m.group(2), "group": m.group(3), "panel": m.group(4),
                         "clone": None, "tested": False, "handheld": None, "parts": m.group(5)})
            continue
        m = re.fullmatch(r'clone\("([^"]+)", "([^"]+)", (true|false)\),', line)
        if m:
            rows.append({"id": m.group(1), "name": m.group(2), "group": "clone", "panel": None,
                         "clone": m.group(1), "tested": m.group(3) == "true", "handheld": None, "parts": None})
            continue
        if line and not line.startswith("//"):
            raise SystemExit("installer-data: a line of r36s.rs's BOARDS this does not read: " + line)
    return {
        "boot_txt": strings(rust_const(t, "BOOT_TXT"))[0],
        "default_panel": strings(rust_const(t, "DEFAULT_PANEL"))[0],
        "panels": strings(rust_const(t, "PANELS")),
        "clones": strings(rust_const(t, "CLONES")),
        "handhelds": strings(rust_const(t, "HANDHELDS")),
        "board_parts": strings(rust_const(t, "BOARD_PARTS")),
        # A motor its owner added to a genuine board (r36s.rs, MOTOR, motor_fits)
        "motor": strings(rust_const(t, "MOTOR"))[0],
        "boards": rows,
    }


def closed():
    t = read(SRC + "/closed.rs")
    before = one(r"const BEFORE_SUMS: \[\(&str, &str, &str\); \d+\] = \[(.*?)\n\];", t, "closed.rs's BEFORE_SUMS")
    rows = [{"name": n, "path": p, "sha256": s}
            for n, p, s in re.findall(r'\("([^"]+)", "([^"]+)", "([0-9a-f]{64})"\),', before)]
    if len(rows) != len(re.findall(r"^\s*\(", before, re.M)):
        raise SystemExit("installer-data: a line of closed.rs's BEFORE_SUMS this does not read")
    return {
        "lists": strings(rust_const(t, "LISTS")),
        "suffix": ".list",
        "folder": strings(rust_const(t, "FOLDER"))[0],
        # ROOT counts from 0 there: the partition, counted from 1
        "root_partition": number(rust_const(t, "ROOT")) + 1,
        "max_bytes": number(rust_const(t, "MAX_BYTES")),
        "sdk": strings(rust_const(t, "SDK"))[0],
        "before_sums": rows,
    }


def data():
    install = read(SRC + "/install.rs")
    release = read(SRC + "/release.rs")
    inquiry = read("plastron/buildroot/package/usbdrive/src/inquiry.h")
    return {
        "generated": "tools/installer-data.py writes this file (make installer-data): edit the sources it "
                     "names, never here",
        "release": {
            "repo": strings(rust_const(release, "REPO"))[0],
            "sums": strings(rust_const(release, "SUMS"))[0],
        },
        "handhelds": handhelds(),
        # The partition an update ends with, counted from 1: the root
        "update_through": number(rust_const(install, "ROOT")),
        "carried": carried(),
        "r36s": r36s(),
        "closed": closed(),
        "flash_drive_vendor": one(r'^#define INQUIRY_VENDOR\s+"([^"]+)"', inquiry, "INQUIRY_VENDOR"),
    }


def text():
    return json.dumps(data(), indent=2, ensure_ascii=False) + "\n"


def main():
    want = text()
    path = os.path.join(ROOT, OUT)
    have = None
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            have = f.read()
    if "--check" in sys.argv[1:]:
        if have != want:
            print("  FAIL %s is not what tools/installer-data.py writes: run `make installer-data`" % OUT)
            sys.exit(1)
        print("installer-data: the Android app's data is the handhelds', the boards', the updates' and the closed files' as the repository has them")
        return
    if have != want:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8") as f:
            f.write(want)
        print("wrote", OUT)


if __name__ == "__main__":
    main()
