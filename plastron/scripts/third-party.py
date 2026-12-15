#!/usr/bin/env python3
"""Every package in a plastron image, with its version, license and where it
comes from, as Markdown: from Buildroot's own manifest of the image
(legal-info/manifest.csv), so the list is the build's, not a hand-kept one.

usage: third-party.py MANIFEST DEVICE [LIB32_MANIFEST]
       (DEVICE: a handheld's ZyperOS id; LIB32_MANIFEST: the manifest of
       its 32-bit libraries' build, package/lib32, whose packages are in
       the image too, each listed as "<package> (32-bit)")

The handheld's name is its flavor's NAME (buildroot/board/<board>/
<flavor>.flavor, scripts/flavor.sh).

make third-party writes it to buildroot/board/<board>/third-party-packages.md
from the last release build; make release stops when the committed list no
longer matches its build."""
import csv
import glob
import os
import sys

BOARDS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "buildroot", "board")


def device_name(device):
    """NAME from the flavor whose DEVICE is this one (scripts/flavor.sh)"""
    for path in sorted(glob.glob(os.path.join(BOARDS, "*", "*.flavor"))):
        facts = {}
        with open(path) as f:
            for line in f:
                key, eq, value = line.rstrip("\n").partition("=")
                if eq and not key.startswith("#"):
                    facts[key] = value
        if facts.get("DEVICE") == device:
            return facts["NAME"]
    sys.exit(f"third-party.py: no buildroot/board/*/*.flavor has DEVICE={device}")

# Where the packages built from local folders come from, by their site
LOCAL = {
    # the longer prefix first: matched in this order
    "/zyperos/diatom": "Diatom, https://github.com/tarikbc/ZyperOS (diatom/)",
    "/zyperos": "ZyperOS, https://github.com/tarikbc/ZyperOS",
    "/brick-gpu": "Imagination Technologies: closed, not in the image or its release; ZyperOS Installer gets each player's own copy (see THIRD-PARTY.md)",
    "/brick-xr829": "XRadio: closed, not in the image or its release; ZyperOS Installer gets each player's own copy (see THIRD-PARTY.md)",
    "/work/brick-kernel/images": "plastron's build of the Brick's kernel (see THIRD-PARTY.md)",
    "/work/smartpro-kernel/images": "plastron's build of the Smart Pro's kernel, the Brick's with its own patches (see THIRD-PARTY.md)",
    "/smartpros-gpu": "Arm: closed, not in the image or its release; ZyperOS Installer gets each player's own copy (see THIRD-PARTY.md)",
    "/smartpros-aic": "AICSemi's, as linux-firmware has it at c46910a, aic/aic8800d80 (see THIRD-PARTY.md)",
    "/work/smartpros-kernel/images": "plastron's build of the Smart Pro S's kernel (see THIRD-PARTY.md)",
}


def origin(site):
    for prefix, name in LOCAL.items():
        if site.startswith(prefix):
            return name
    if site.startswith("/src/"):
        return "plastron, https://github.com/ericreinsmidt/plastron"
    return site


def main():
    manifest, device = sys.argv[1], sys.argv[2]
    with open(manifest, newline="") as f:
        rows = list(csv.DictReader(f))
    if len(sys.argv) > 3:
        with open(sys.argv[3], newline="") as f:
            for r in csv.DictReader(f):
                r["PACKAGE"] += " (32-bit)"
                rows.append(r)
    print(f"# Packages in plastron's {device_name(device)} image")
    print()
    print("Made from Buildroot's manifest of a release build by")
    print("`scripts/third-party.py`. A release's sources tar carries each one's")
    print("license text and source; `THIRD-PARTY.md` says more about the kernel,")
    print("the boot loader and the closed parts.")
    print()
    print("| Package | Version | License | From |")
    print("|---|---|---|---|")
    for r in sorted(rows, key=lambda r: r["PACKAGE"]):
        version = "from its repository" if r["VERSION"] == "local" else r["VERSION"]
        cells = [r["PACKAGE"], version, r["LICENSE"], origin(r["SOURCE SITE"])]
        print("| " + " | ".join(c.replace("|", "/") for c in cells) + " |")


main()
