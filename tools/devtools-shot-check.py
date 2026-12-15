#!/usr/bin/env python3
"""Developer Tools drawn as every handheld draws it, in both themes.

    make check-devtools-shots
    python3 tools/devtools-shot-check.py --keep DIR    and keeps the frames

Each handheld (config/handhelds), each theme: the groups' list on each
tab and every page, in its states (src/devtools_screen.h, devtools_shot): Buttons and
Input and its test under way (a few keys in its log, A and R1 lit, B's ring
part full), GPIO and one line's facts, Hardware Check and its walk, Screen,
Sound, Power and USB, Clocks, Memory and Card, Network, Logs on three of its
sources, Design System's four sections and the Zyper gallery's last rows, Glyphs, 3D Model and a key lit, and
Text in English and German's wide strings alone. The pages read a stand-in
sysfs and procfs (sysroot below, ZYPEROS_DEVTOOLS_ROOT). On a wide canvas
the readout stands beside the rows, on the others over them. Every frame is drawn (the launcher says nothing is cut:
"devtools: cut: ..." where a word did not fit its place, src/
devtools_screen.c's fits), the test is a frame of its own, the two themes
differ, and Buttons and Input's test is each handheld's own 3D model, its
keys pressed and turned to R1. And MENU > About, opened on its last row: Developer Tools is
there with Developer Mode on, and the tab is the one without it once it is
off (src/sys_menu.h, PM_DEVTOOLS).

Its words are English only and in no res/strings file, so check-i18n-shots
does not shoot it in every language; this does, in English.
"""
import argparse
import os
import shutil
import sqlite3
import subprocess
import sys
import tempfile
from contextlib import closing
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BIN = ROOT / "build-native" / "zyperos"
sys.path.insert(0, str(ROOT / "tools"))
from handhelds import ids  # noqa: E402

SHOTS = ["list", "list-output", "list-hardware", "list-system", "list-design",
         "buttons", "buttons-test", "gpio", "gpio-line",
         "hwcheck", "hwcheck-walk", "screen", "sound",
         "power", "clocks", "memory",
         "network", "logs", "logs-dmesg", "logs-restart",
         "design", "design-type", "design-motion", "design-zyper", "design-zyper-end", "glyphs", "model", "model-lit",
         "text", "text-wide"]
# Pairs drawn from the same page in two states, which must differ
PAIRS = [("list", "list-output"), ("list-output", "list-hardware"), ("list-hardware", "list-system"),
         ("list-system", "list-design"), ("buttons", "buttons-test"), ("gpio", "gpio-line"), ("hwcheck", "hwcheck-walk"),
         ("logs", "logs-dmesg"), ("logs", "logs-restart"), ("design", "design-type"),
         ("design-type", "design-motion"), ("design-motion", "design-zyper"), ("design-zyper", "design-zyper-end"),
         ("model", "model-lit"),
         ("text", "text-wide")]
# Handhelds whose canvas is wider than 4:3: the readout beside the rows
WIDE = {"smartpro", "smartpros"}
fails = 0


def ck(cond, what):
    global fails
    if not cond:
        print("  FAIL", what)
        fails += 1


def card(d):
    for sub in ("root", "Roms/Game Boy", "userdata", "shared"):
        (d / sub).mkdir(parents=True, exist_ok=True)
    shutil.copy(ROOT / "config" / "systems.cfg", d / "root")
    (d / "Roms/Game Boy/Tetris.gb").touch()


def put(root, rel, text):
    f = root / rel.lstrip("/")
    f.parent.mkdir(parents=True, exist_ok=True)
    f.write_text(text)


def sysroot(d):
    """A handheld's sysfs and procfs as the pages read them, for a computer
    (ZYPEROS_DEVTOOLS_ROOT, src/devtools_page.h's dt_path): a battery and a
    USB charger, the CPU's and two devfreq clocks, three RGB lights, the
    thermal zones every profile names, the three USB 5 V regulators, a
    gadget, a few processes and the kernel's log"""
    r = d / "sys-root"
    B = "/sys/class/power_supply/battery/"
    for k, v in {"type": "Battery", "status": "Discharging", "capacity": "82", "voltage_now": "3912000",
                 "current_now": "-412000", "charge_full": "3500000", "temp": "312"}.items():
        put(r, B + k, v + "\n")
    U = "/sys/class/power_supply/usb/"
    for k, v in {"type": "USB", "online": "1", "usb_type": "Unknown SDP [DCP] CDP", "voltage_now": "5020000"}.items():
        put(r, U + k, v + "\n")
    C = "/sys/devices/system/cpu/cpufreq/policy0/"
    put(r, C + "scaling_cur_freq", "1296000\n")
    put(r, C + "scaling_available_frequencies", "408000 600000 816000 1008000 1200000 1296000 1416000 1512000 \n")
    put(r, C + "scaling_governor", "schedutil\n")
    put(r, C + "stats/total_trans", "4821\n")
    for name, cur, steps, gov in (("ff400000.gpu", 400000000, "200000000 300000000 400000000 480000000", "simple_ondemand"),
                                  ("dmc", 786000000, "328000000 528000000 666000000 786000000", "dmc_ondemand")):
        D = "/sys/class/devfreq/%s/" % name
        put(r, D + "cur_freq", "%d\n" % cur)
        put(r, D + "available_frequencies", steps + "\n")
        put(r, D + "governor", gov + "\n")
    for i in range(3):
        for c in "rgb":
            put(r, "/sys/class/leds/sunxi_led%d%s/brightness" % (i, c), "0\n")
            put(r, "/sys/class/leds/sunxi_led%d%s/max_brightness" % (i, c), "255\n")
    for i, (z, t) in enumerate((("soc-thermal", 47300), ("gpu-thermal", 45100), ("cpu_thermal_zone", 48900),
                                ("gpu_thermal_zone", 44000))):
        put(r, "/sys/class/thermal/thermal_zone%d/type" % i, z + "\n")
        put(r, "/sys/class/thermal/thermal_zone%d/temp" % i, "%d\n" % t)
    for i, name in enumerate(("otg_switch", "vcc_host", "axp2202-drivevbus")):
        put(r, "/sys/class/regulator/regulator.%d/name" % i, name + "\n")
        put(r, "/sys/class/regulator/regulator.%d/state" % i, "disabled\n")
    put(r, "/sys/class/usb_role/usb-role-switch/role", "device\n")
    put(r, "/sys/class/udc/ff300000.usb/state", "configured\n")
    put(r, "/sys/bus/usb/devices/usb1/product", "EHCI Host Controller\n")
    put(r, "/proc/meminfo", "MemTotal:        1013540 kB\nMemFree:          402112 kB\n"
        "MemAvailable:     611204 kB\nCached:           187440 kB\n")
    for pid, name, rss in ((412, "zyperos", 61240), (388, "wpa_supplicant", 5120), (1, "init", 1480),
                           (301, "dropbear", 2216), (77, "kworker/0:1", 0)):
        put(r, "/proc/%d/status" % pid, "Name:\t%s\nState:\tS (sleeping)\n%s" %
            (name, "VmRSS:\t%8d kB\n" % rss if rss else ""))
    put(r, "/proc/mounts", "/dev/mmcblk0p3 %s exfat rw 0 0\n" % d)
    # the Network page's Gateway and DNS rows: a default route over wlan0
    put(r, "/proc/net/route", "Iface\tDestination\tGateway \tFlags\tRefCnt\tUse\tMetric\tMask\t\tMTU\tWindow\tIRTT\n"
        "wlan0\t00000000\t0101A8C0\t0003\t0\t0\t0\t00000000\t0\t0\t0\n"
        "wlan0\t0001A8C0\t00000000\t0001\t0\t0\t0\t00FFFFFF\t0\t0\t0\n")
    put(r, "/etc/resolv.conf", "# from the network\nnameserver 192.168.1.1\nnameserver 1.1.1.1\n")
    put(r, "/kmsg.txt", "".join("[%8.6f] %s\n" % (i * 0.37, l) for i, l in enumerate((
        "Booting Linux on physical CPU 0x0", "Machine model: handheld", "rockchip-drm display-subsystem: bound",
        "panel: mode 640x480@60", "mmc0: new high speed SDXC card at address aaaa", "rk817-battery: capacity 82",
        "dwc2 ff300000.usb: bound driver configfs-gadget", "rtw_8723cs: firmware loaded", "EXT4-fs: mounted",
        "zyperos: launcher up"))))
    logs = d / "userdata" / "logs"
    logs.mkdir(parents=True, exist_ok=True)
    (logs / "zyperos.log").write_text("".join("10:%02d:%02d %s\n" % (i // 60, i % 60, l) for i, l in enumerate((
        "zyperos: 1.1.1 on this handheld", "menu: open", "uisound: route default", "wifi: off",
        "devtools: open", "library: 412 games", "menu: About", "gauge: 82%", "devtools: page power",
        "error: a sample line in the warning color") * 3)))
    (d / "userdata" / "lastboot.txt").write_text("stage=L1\nreason=watchdog\nkernel_time=812.4\n"
                                                 "time=2026-12-10 21:14:05\nversion=1.1.1\ndevice=handheld\n"
                                                 "last=rcu: INFO: rcu_sched self-detected stall on CPU\n")
    return r


def devmode(d, on):
    with closing(sqlite3.connect(d / "userdata" / "zyperos.db")) as db, db:
        db.execute("CREATE TABLE IF NOT EXISTS settings(key TEXT PRIMARY KEY NOT NULL,value TEXT NOT NULL)")
        if on:
            db.execute("INSERT OR REPLACE INTO settings(key,value) VALUES('devmode','1')")
        else:
            db.execute("DELETE FROM settings WHERE key='devmode'")


def env(d):
    return dict(os.environ, ZYPEROS_HEADLESS="1", SDL_VIDEODRIVER="dummy", SDL_RENDER_DRIVER="software",
                ZYPEROS_DEVTOOLS_ROOT=str(d / "sys-root"),
                ZYPEROS_ROOT=str(d / "root"), ZYPEROS_CARD=str(d), ZYPEROS_ROMS=str(d / "Roms"),
                ZYPEROS_USERDATA=str(d / "userdata"), ZYPEROS_SHARED=str(d / "shared"), ZYPEROS_WEB=str(d),
                ZYPEROS_FONT=str(ROOT / "res" / "fonts" / "menu.ttf"))


def shot(d, out, name, *args):
    path = out / (name + ".png")
    r = subprocess.run([str(BIN), "--shot", str(path), "--status", "10:08 wifi=off batt=82", *args],
                       env=env(d), cwd=ROOT, text=True, errors="replace",
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    lines = r.stdout.splitlines()
    cut = [l for l in lines if l.startswith(("devtools: cut:", "--devtools:", "i18n: "))]
    ck(r.returncode == 0 and path.is_file(), "%s: the shot failed (exit %d)" % (name, r.returncode))
    ck(not cut, "%s: %s" % (name, "; ".join(cut)))
    shot.layout = next((l.split()[-1] for l in lines if l.startswith("devtools: layout ")), None)
    return path.read_bytes() if path.is_file() else None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--keep", type=Path, help="keep the frames in DIR/<device>/")
    ap.add_argument("--device", action="append", help="this handheld only (more than once for more)")
    args = ap.parse_args()
    if subprocess.call(["pkg-config", "--exists", "sdl2", "SDL2_ttf", "SDL2_image"],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL):
        print("skipped: no SDL2 for Developer Tools' shots")
        return 0
    if not BIN.is_file():
        print("FAIL no build-native/zyperos: make native first")
        return 1
    tmp = Path(tempfile.mkdtemp(prefix="zyperos-devtools-shots-"))
    try:
        d = tmp / "card"
        card(d)
        sysroot(d)
        for dev in args.device or ids():
            out = (args.keep.resolve() / dev) if args.keep else tmp / dev
            out.mkdir(parents=True, exist_ok=True)
            print("%s:" % dev)
            frames = {}
            for theme in ("light", "dark"):
                devmode(d, True)
                for s in SHOTS:
                    frames[(s, theme)] = shot(d, out, "%s-%s" % (s, theme), "--device", dev, "--theme", theme,
                                              "--devtools", s)
                    if s == "power":
                        # the readout beside the rows on a wide canvas alone
                        want = "wide" if dev in WIDE else "stacked"
                        ck(shot.layout == want, "%s %s: the page's layout is %s, not %s" % (dev, theme, shot.layout, want))
                # MENU > About on its last row: Developer Tools with
                # Developer Mode on, Show Tutorial the last without it
                on = shot(d, out, "menu-about-on-%s" % theme, "--device", dev, "--theme", theme,
                          "--menu-tab", "5", "--menu", "Developer Tools")
                devmode(d, False)
                off = shot(d, out, "menu-about-off-%s" % theme, "--device", dev, "--theme", theme,
                           "--menu-tab", "5", "--menu", "0")
                ck(on is not None and off is not None and on != off,
                   "%s %s: About's tab is the same with Developer Mode on and off" % (dev, theme))
                for x, y in PAIRS:
                    ck(frames[(x, theme)] != frames[(y, theme)], "%s %s: %s draws as %s" % (dev, theme, y, x))
            for s in SHOTS:
                ck(frames[(s, "light")] != frames[(s, "dark")], "%s %s: the same in both themes" % (dev, s))
            print("  %d frames%s" % (len(frames) + 4, (" in " + str(out)) if args.keep else ""))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if fails:
        print("check-devtools-shots: %d failure%s" % (fails, "" if fails == 1 else "s"))
        return 1
    print("check-devtools-shots: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
