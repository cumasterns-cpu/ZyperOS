"""The TrimUI Smart Pro's device tree (board/smartpro/dts), written from the
Brick's (board/brick/dts) and TrimUI's own Smart Pro tree, taking from
TrimUI's only the values where the two boards differ: the battery, the USB
input's Type-C detection, the headphone detect case, the panel's mode, fb0
and its turn, the G2D that turns it, the CPU's trip points, and the serial
ports of its buttons' two halves (uart3, uart4). One line of the Brick's it
leaves
out, as TrimUI's has none: the LEDs' 5 V pin (led_power_gpio, PD11), which
on the Smart Pro is also its pads' 5 V, held by the start script. The
LEDs' level limit (led_max_level) it keeps, and it names the one LED whose
channels are active low (led_active_low, LED 0). TrimUI's
tree is the builder's own copy, never in this repository: its sunxi.fex
from the firmware image, decompiled and sorted (dtc -s -I dtb -O dts).

  python3 scripts/make-smartpro-dts.py \
      buildroot/board/brick/dts/sun50iw10p1-trimui-brick.dts \
      SMARTPRO-sorted.dts buildroot/board/smartpro/dts/sun50iw10p1-trimui-smartpro.dts
"""
import re,sys
brick=open(sys.argv[1]).read(); sp=open(sys.argv[2]).read()
L=r"\n\t+(?:[\w]+: )?"
def node(text, name):
    m=re.search(L+re.escape(name)+r" \{", text)
    assert m, name
    i=m.end(); depth=1
    while depth:
        c=text[i]
        if c=="{": depth+=1
        elif c=="}": depth-=1
        i+=1
    return m.start(), i
def props(text, name):
    a,b=node(text, name)
    return dict(re.findall(r"^\t+([\w,#.+-]+) = (.*);$", text[a:b], flags=re.M))
out=brick
def set_in(name, changes, drop=(), add=()):
    global out
    a,b=node(out, name); seg=out[a:b]
    for k,v in changes.items():
        pat=re.compile(r"^(\t+)%s = [^;]*;$" % re.escape(k), re.M)
        assert len(pat.findall(seg))==1,(name,k,len(pat.findall(seg)))
        seg=pat.sub(lambda m: "%s%s = %s;" % (m.group(1),k,v), seg)
    for k in drop:
        pat=re.compile(r"^\t+%s = [^;]*;\n" % re.escape(k), re.M)
        assert len(pat.findall(seg))==1,(name,k)
        seg=pat.sub("", seg)
    for anchor,line in add:
        pat=re.compile(r"^(\t+)%s = [^;]*;$" % re.escape(anchor), re.M)
        m=pat.search(seg); assert m,(name,anchor)
        seg=seg[:m.end()]+"\n%s%s;" % (m.group(1),line)+seg[m.end():]
    out=out[:a]+seg+out[b:]
spb=props(sp,"bat-power-supply"); brb=props(brick,"bat-power-supply")
ch={k:v for k,v in spb.items() if k.startswith("pmu_") and k in brb and brb[k]!=v}
extra=[k for k in spb if k.startswith("pmu_") and k not in brb]
assert not extra, extra
dropped=[k for k in brb if k.startswith("pmu_") and k not in spb]
set_in("bat-power-supply", ch, drop=dropped)
print("battery:", len(ch), "values; dropped", dropped)
set_in("usb_power_supply", {"pmu_usb_typec_used": "<0x00>"})
set_in("sound@0", {"hp_detect_case": "<0x00>"})
# The Brick's comment says why its own is 1; the Smart Pro's is TrimUI's 0,
# which reads each plug right on one: moroboshi69's checklist (ZyperOS's
# Discord, 2026-11-30), the speakers with the jack empty, headphones alone
# with them in, the speakers again when they came out
a,b=node(out,"sound@0")
pat=re.compile(r"^(\t+)/\* 1, the codec's high detect mode.*?\*/\n", re.M | re.S)
seg,n=pat.subn(lambda m: (
    "%s/* 0, TrimUI's: on a Smart Pro each plug reads right at 0 (the Brick's\n"
    "%s * is 1), heard by a tester: the speakers with the jack empty,\n"
    "%s * headphones alone with them in, the speakers again when they came\n"
    "%s * out (moroboshi69, 2026-11-30) */\n") % ((m.group(1),) * 4), out[a:b])
assert n==1, ("sound@0 comment", n)
out=out[:a]+seg+out[b:]
spl=props(sp,"lcd0@01c0c000"); brl=props(brick,"lcd0@01c0c000")
lch={k:v for k,v in spl.items() if k.startswith("lcd_") and k in brl and brl[k]!=v}
print("panel:", lch)
set_in("lcd0@01c0c000", lch)
set_in("disp@06000000", {"fb0_width": "<0x500>", "fb0_height": "<0x2d0>"},
       add=[("fb0_height", "disp_rotation_used = <0x01>"), ("disp_rotation_used", "degree0 = <0x03>")])
# The G2D's own node, which the Brick's tree left out (its landscape panel
# needs no turn) and fb0's turn needs: TrimUI's, after lcd0 where it was, with
# the Brick's labels for its clock and its IOMMU (phandles 0x0f and 0x26 in
# both trees)
g=props(sp,"g2d@06480000")
assert g["clocks"]=="<0x0f>" and g["iommus"].startswith("<0x26 ") and g["phandle"]=="<0x194>", g
assert "g2d@" not in out and "phandle = <0x194>;" not in out
a,b=node(out,"lcd0@01c0c000"); b+=1
assert out[b-1]==";"
out=(out[:b]+"\n\n\t\tg2d: g2d@06480000 {\n"
     +"".join("\t\t\t%s = %s;\n" % kv for kv in (
         ("compatible", g["compatible"]), ("reg", g["reg"]), ("interrupts", g["interrupts"]),
         ("clocks", "<&clk_g2d>"), ("iommus", "<&mmu_aw"+g["iommus"][5:]),
         ("status", g["status"]), ("phandle", g["phandle"])))
     +"\t\t};"+out[b:])
print("g2d:", g["reg"], g["interrupts"], g["iommus"])
# The two serial ports of the halves' controllers, uart3 (PD15, the right
# half) and uart4 (PD19, the left), which the Brick's tree left out (its
# buttons are GPIOs, PD15 and PD19 among them) and sppad reads as /dev/ttyS3
# and /dev/ttyS4: TrimUI's nodes, after uart1, with the Brick's labels for
# their clocks and pins (the same phandles in both trees), and their serialN
# aliases, without which Allwinner's driver gives a port no line and fails
# its probe (of_alias_get_id in sw_uart_probe)
after="uart@05000400"
for n,base,irq,clk,pins in ((3,"05000c00","0x03","0x31","0x32"),(4,"05001000","0x04","0x34","0x35")):
    u=props(sp,"uart@"+base)
    sleep="0x%02x" % (int(pins,16)+1)
    want={"reg": "<0x00 0x%x 0x00 0x400>" % int(base,16), "interrupts": "<0x00 %s 0x04>" % irq,
          "clocks": "<%s>" % clk, "pinctrl-0": "<%s>" % pins, "pinctrl-1": "<%s>" % sleep,
          "status": '"okay"', "uart%d_port" % n: "<0x%02x>" % n, "uart%d_type" % n: "<0x04>"}
    assert all(u[k]==v for k,v in want.items()), (n,u)
    # The Brick's labels name the same clock and pins as TrimUI's phandles
    for name,ph in (("uart%d" % n, clk), ("uart%d@0" % n, pins), ("uart%d@1" % n, sleep)):
        x,y=node(out,name); assert "phandle = <%s>;" % ph in out[x:y], (name,ph)
    assert "uart@"+base not in out and "phandle = %s;" % u["phandle"] not in out
    x,y=node(out,after); y+=1
    assert out[y-1]==";"
    out=(out[:y]+"\n\n\t\tuart%d: uart@%s {\n" % (n,base)
         +"".join("\t\t\t%s = %s;\n" % kv for kv in (
             ("compatible", u["compatible"]), ("device_type", u["device_type"]), ("reg", u["reg"]),
             ("interrupts", u["interrupts"]), ("clocks", "<&clk_uart%d>" % n),
             ("pinctrl-names", '"default\\0sleep"'),
             ("pinctrl-0", "<&uart%d_pins_a>" % n), ("pinctrl-1", "<&uart%d_pins_b>" % n),
             ("uart%d_port" % n, u["uart%d_port" % n]), ("uart%d_type" % n, u["uart%d_type" % n]),
             ("status", u["status"]), ("phandle", u["phandle"])))
         +"\t\t};"+out[y:])
    after="uart@"+base
    x,y=node(out,"aliases")
    m=list(re.finditer(r"^(\t+)serial\d = [^;]*;$", out[x:y], flags=re.M))[-1]
    path="/soc@03000000/uart@"+base
    out=out[:x+m.end()]+'\n%sserial%d = "%s\\0%s";' % (m.group(1),n,path,path)+out[x+m.end():]
    print("uart%d:" % n, u["reg"], u["interrupts"], u["phandle"])
for name in ("trip-point@0","trip-point@1","cpu_crit@0"):
    v=props(sp,name)["temperature"]; set_in(name, {"temperature": v}); print(name, v)
# PD11 (gpio 107). The Brick's tree hands it to the LED driver as the LEDs'
# 5 V (led_power_gpio, kernel patch 0046: the driver takes it at probe and
# drives it low while no LED is lit). On the Smart Pro PD11 is also the 5 V
# of the two pad controllers, and TrimUI's tree gives it to no node: its
# start script drives it high from userspace ("PD11 pull high for VCC-5v",
# /usr/trimui/bin/runtrimui.sh), as ours does before sppad
# (rootfs-overlay/etc/init.d/brick). With the Brick's line the driver would
# take the pin first, sppad's export would fail, and the pads would have no
# power whenever the LEDs are dark. So the Smart Pro's ledc is TrimUI's,
# without the pin, and keeps the Brick's level limit (led_max_level, 60):
# TrimUI's kernel holds its LEDs to 60 in code ("tg5040 limit brightness
# 60", its led_anim help), not in its tree. And its LED 0, the light at the
# bottom centre, is active low (led_active_low, kernel patch 0064): each
# channel lit 255 less than its number, cyan for red and magenta for green
# while the rings showed the colour sent (a tester's photos, ZyperOS's
# Discord, 2026-12-14). TrimUI's tree has no such line: its firmware only
# ever shows that LED white
a,b=node(sp,"ledc@0x05018000")
assert "led_power_gpio" not in sp[a:b] and "led_max_level" not in sp[a:b], "TrimUI's ledc names PD11"
a,b=node(out,"ledc@0x05018000")
pat=re.compile(r"^(\t+)/\*\n(?:\t+ \*[^\n]*\n)*?\t+ \*/\n\t+led_power_gpio = <0x6b>;\n(\t+led_max_level = <0x3c>;\n)", re.M)
seg,n=pat.subn(lambda m: (
    "%s/*\n"
    "%s * The brightest a channel is sent, TrimUI's own limit (kernel\n"
    "%s * patch 0046). No led_power_gpio: the LEDs' 5 V, PD11, is also\n"
    "%s * the pads', which the start script holds high\n"
    "%s */\n") % ((m.group(1),) * 5) + m.group(2) + (
    "%s/*\n"
    "%s * LED 0, the light at the bottom centre, is active low: each\n"
    "%s * channel lights 255 less than its number (kernel patch 0064)\n"
    "%s */\n"
    "%sled_active_low = <0x00>;\n") % ((m.group(1),) * 5), out[a:b]); assert n==1, ("ledc", n)
out=out[:a]+seg+out[b:]
assert "led_power_gpio = " not in out
print("ledc: no led_power_gpio (PD11 is the start script's), led_max_level 60, LED 0 active low")
head='''/*
 * The TrimUI Smart Pro (Allwinner A133P): its device tree, as source.
 *
 * The Brick's (board/brick/dts/sun50iw10p1-trimui-brick.dts), which TrimUI's
 * own Smart Pro tree matches in nearly every node, with the Smart Pro's
 * values where TrimUI's tree for it (firmware 1.1.1) has others: the
 * panel's mode (720x1280 at 69 MHz, four lanes), fb0 at 1280x720 turned onto
 * it by the G2D (disp_rotation_used, degree0 3 = 270 degrees, as TrimUI's
 * kernel turns it) and the G2D's own node, its battery (5000 mAh and its own
 * table), no Type-C detection on the USB input, the CPU's trip points (70,
 * 80, 110 C) and the headphone detect case. Its buttons and sticks are two
 * serial halves on uart3 and uart4 (PD15, PD19), read from userspace
 * (ZyperOS's sppad).
 * Their 5 V is PD11 (gpio 107), which the start script drives high, as
 * TrimUI's does: so the LED controller here, as in TrimUI's tree, has no
 * led_power_gpio, which the Brick's gives it for its LEDs. Its LED 0, the
 * light at the bottom centre, is active low (led_active_low).
 * Written by plastron's scripts/make-smartpro-dts.py from the Brick's.
 *
 * What follows is the Brick's note on how its tree was made.
 */
'''
open(sys.argv[3],"w").write(head+out)
