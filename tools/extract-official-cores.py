#!/usr/bin/env python3
"""Extract cores + core asset dirs from official ZyperOS brick update pack.

Usage: extract-official-cores.py <brick-update.txt> <update.zpk> <vendor-dir>
Manifest line: file <sha256> <size> <offset> <stored> <g|r> <path>
Only cores/*.so, scummvm/, ppsspp/, freej2me/, openbor/ are taken,
into vendor/cores/, vendor/scummvm/ etc. (mk/payload.sh layout).
Each file's sha256 is verified against the manifest.
"""
import gzip, hashlib, os, sys

txt, zpk, vendor = sys.argv[1], sys.argv[2], sys.argv[3]
keep = ("cores/", "scummvm/", "ppsspp/", "freej2me/", "openbor/")
n = 0
with open(zpk, "rb") as pack:
    for line in open(txt, encoding="utf-8"):
        p = line.split()
        if len(p) < 7 or p[0] != "file":
            continue
        sha, size, off, stored, method, path = p[1], int(p[2]), int(p[3]), int(p[4]), p[5], p[6]
        if not path.startswith(keep):
            continue
        if path.startswith("cores/") and not path.endswith("_libretro.so"):
            continue
        pack.seek(off)
        raw = pack.read(stored)
        data = gzip.decompress(raw) if method == "g" else raw
        assert len(data) == size, path
        assert hashlib.sha256(data).hexdigest() == sha, path
        dest = os.path.join(vendor, path)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest, "wb") as f:
            f.write(data)
        n += 1
print(f"extracted {n} files into {vendor}")
