#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""make check-smartpros-boot: the TrimUI Smart Pro S's boot loader, as its
boot ROM reads it from the card, with DRAM values that mainline's A523
driver brings up.

The A523's boot ROM looks for an eGON boot image 8 KiB into the card, where
a GPT's entries are, and then 128 KiB in: SPL, then U-Boot's FIT (BL31,
U-Boot, its device tree), board/smartpros/bootloader/u-boot-sunxi-with-spl.bin
as make smartpros-bootloader builds it. SPL sets the DRAM up before anything
lights: when that fails, the handheld stays dark, as if it had not turned on.

1. The defconfig (u-boot patch 0001): LPDDR4 at the driver's 1200 MHz with
   the values mainline's own A523 boards have (radxa-cubie-a5e_defconfig,
   avaota-a1_defconfig), with which its driver finds a TG5050's 1 GiB and
   boots; none of the values in TrimUI's boot0 header (its dram_para: TPR2,
   TPR6, TPR10, TPR11, TPR12), with which the same driver fails the board's
   DRAM test ("DRAM test failure", 0 MiB) and SPL stops (1.1.2-rc.2's card).
2. The committed boot loader: an SPL the boot ROM takes (eGON.BT0, its
   checksum, within the A523's SPL room); its DRAM values as compiled, the
   driver's struct dram_para in its data and TPR11 and TPR12 as the code
   builds them, are the ones above and none of boot0's; U-Boot's FIT where
   SPL reads it when the boot ROM started it from 128 KiB.
3. genimage.cfg: the boot loader 128 KiB into a GPT card, the boot partition
   after it.
4. With SMARTPROS_IMG=<image> (.img or .img.xz): that image's boot area,
   as the boot ROM reads it (a protective MBR and a GPT whose entries end
   before 128 KiB, no eGON image at 8 KiB, the boot loader at 128 KiB inside
   no partition), and its boot loader is the committed one.
5. The check fails on boot0's values: the defconfig with them, and the
   committed SPL with them in its struct or in its code.
6. The kernel takes the initramfs the boot script hands it: boot-slot.cmd
   loads the slot's initramfs.cpio.gz and boots rdinit=/rdinit (rootswitch,
   which mounts the slot's root), and the kernel's config has
   BLK_DEV_INITRD, which TrimUI's own config, where this one started, has
   not. Without it the kernel skips the initramfs, finds no root= and
   panics ("VFS: Unable to mount root fs"), restarting 10 s later, the
   panel dark: 1.1.2-rc.2's card. With SMARTPROS_IMG, slot a's kernel on the
   image's boot partition has the initramfs's code (its "Initramfs unpacking
   failed" line, there with BLK_DEV_INITRD alone); the defconfig without it
   fails.
7. The pin controllers probe with the tree's GPIO hogs: gpiochip_add_data()
   sets a gpio-hog line up itself, through the pin controller's GPIO ranges,
   and the BSP's pinctrl-sunxi.c adds those only after it returns, so with a
   hog in the tree its probe defers for good, and nothing on its pins
   probes: no SD host, no microSD, no root. With a hog in the board's dts, a
   kernel patch has pinctrl-sunxi.c add its ranges from the chip's
   of_gpio_ranges_fallback (gpiolib calls it before the hogs) and no longer
   after gpiochip_add_data(); the patches without it fail.

Host Python, no device."""
import lzma
import os
import re
import struct
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
BOARD = os.path.join(ROOT, 'plastron', 'buildroot', 'board', 'smartpros')
PATCH = os.path.join(BOARD, 'u-boot', 'patches', '0001-trimui-smartpros-board.patch')
BIN = os.path.join(BOARD, 'bootloader', 'u-boot-sunxi-with-spl.bin')
GENIMAGE = os.path.join(BOARD, 'genimage.cfg')
KCONFIG = os.path.join(BOARD, 'linux', 'smartpros_defconfig')
BOOTSLOT = os.path.join(BOARD, 'boot-slot.cmd')
UNPACK = b'Initramfs unpacking failed'
DTS = os.path.join(BOARD, 'dts', 'sun55iw3p1-trimui-smartpros.dts')
KPATCHES = os.path.join(BOARD, 'linux', 'patches')
PINCTRL = 'bsp/drivers/pinctrl/pinctrl-sunxi.c'

# Mainline's A523 boards' LPDDR4 values (radxa-cubie-a5e_defconfig,
# avaota-a1_defconfig); TPR2 at its default, 0
DRAM = {
    'DX_ODT': 0x07070707, 'DX_DRI': 0x0d0d0d0d, 'CA_DRI': 0x0e0e,
    'ODT_EN': 0x84848484, 'TPR0': 0x80808080, 'TPR1': 0x06060606,
    'TPR6': 0x38000000, 'TPR10': 0x802f3333, 'TPR11': 0xc7c5c4c2,
    'TPR12': 0x3533302f,
}
# TrimUI's boot0 header (firmware 1.0.1's dram_para, sys_config.fex's
# [dram_para]) where it differs from them
BOOT0 = {
    'TPR2': 0x1f090503, 'TPR6': 0x3a000000, 'TPR10': 0x862f3333,
    'TPR11': 0xc0c0bbbf, 'TPR12': 0x35352f31,
}
LPDDR4 = 8  # enum sunxi_dram_type
STAMP = 0x5f0a6c39  # eGON's checksum stamp
SPL_ROOM = 0xc000  # 0x44000 to SPL_MAX_SIZE's end (0x44060 + 0xbfa0)
RAW_SECTOR = 0x40  # SYS_MMCSD_RAW_MODE_U_BOOT_SECTOR, sunxi's

fails = 0


def check(ok, what):
    global fails
    print('  %s %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        fails += 1
    return ok


def defconfig_lines(patch_text):
    out = []
    on = False
    for line in patch_text.splitlines():
        if line == '+++ b/configs/trimui-smartpros_defconfig':
            on = True
            continue
        if on and line.startswith('@@'):
            continue
        if on and line.startswith('+'):
            out.append(line[1:])
            continue
        if on:
            break
    return out


def defconfig_problems(lines):
    """What is wrong with the defconfig's DRAM lines, [] when nothing"""
    got = {}
    for line in lines:
        m = re.match(r'CONFIG_DRAM_SUNXI_(\w+)=(0x[0-9a-fA-F]+)$', line)
        if m:
            got[m.group(1)] = int(m.group(2), 16)
    bad = []
    for k, v in DRAM.items():
        if got.get(k) != v:
            bad.append('%s %s, not 0x%08x' % (k, hex(got[k]) if k in got else 'unset', v))
    for k in got:
        if k not in DRAM:
            bad.append('%s set (0x%x)' % (k, got[k]))
    if 'CONFIG_DRAM_CLK' in ''.join(lines) and 'CONFIG_DRAM_CLK=1200' not in lines:
        bad.append('DRAM_CLK not the driver\'s 1200')
    for t in ('DDR3', 'DDR4', 'LPDDR3'):
        if 'CONFIG_SUNXI_DRAM_A523_%s=y' % t in lines:
            bad.append('memory type %s, not LPDDR4' % t)
    return bad


def egon(spl):
    """(length, checksum ok) of an eGON.BT0 image, None when it is not one"""
    if len(spl) < 32 or spl[4:12] != b'eGON.BT0':
        return None
    stored, length = struct.unpack_from('<II', spl, 12)
    if length % 4 or length > len(spl):
        return (length, False)
    words = list(struct.unpack_from('<%dI' % (length // 4), spl))
    words[3] = STAMP
    return (length, sum(words) & 0xffffffff == stored)


def built_constants(code):
    """32-bit values the code holds: aligned words, and the halves of every
    constant a MOVZ/MOVN/MOVK run builds in a register (A64)"""
    vals = set()
    regs = {}
    for off in range(0, len(code) - 3, 4):
        ins, = struct.unpack_from('<I', code, off)
        vals.add(ins)
        op = ins & 0x7f800000
        if op not in (0x52800000, 0x12800000, 0x72800000):
            continue
        sf = ins >> 31
        hw = (ins >> 21) & 3
        imm = (ins >> 5) & 0xffff
        rd = ins & 31
        mask = (1 << (64 if sf else 32)) - 1
        if op == 0x52800000:  # MOVZ
            v = imm << (16 * hw)
        elif op == 0x12800000:  # MOVN
            v = ~(imm << (16 * hw)) & mask
        else:  # MOVK
            v = (regs.get(rd, 0) & ~(0xffff << (16 * hw))) | (imm << (16 * hw))
        regs[rd] = v & mask
        vals.add(v & 0xffffffff)
        vals.add((v >> 32) & 0xffffffff)
    return vals


def spl_problems(spl):
    """What is wrong with an SPL's DRAM values, [] when nothing"""
    bad = []
    want = struct.pack('<9I', LPDDR4, DRAM['DX_ODT'], DRAM['DX_DRI'], DRAM['CA_DRI'],
                       DRAM['TPR0'], DRAM['TPR1'], 0, DRAM['TPR6'], DRAM['TPR10'])
    if spl.count(want) != 1:
        bad.append('its struct dram_para is not LPDDR4 with the A523 boards\' values')
    old = struct.pack('<9I', LPDDR4, DRAM['DX_ODT'], DRAM['DX_DRI'], DRAM['CA_DRI'],
                      DRAM['TPR0'], DRAM['TPR1'], BOOT0['TPR2'], BOOT0['TPR6'], BOOT0['TPR10'])
    if old in spl:
        bad.append('its struct dram_para has boot0\'s TPR2, TPR6 and TPR10')
    consts = built_constants(spl)
    for k in ('TPR11', 'TPR12', 'ODT_EN'):
        if DRAM[k] not in consts:
            bad.append('its code never builds %s 0x%08x' % (k, DRAM[k]))
    for k in ('TPR11', 'TPR12'):
        if BOOT0[k] in consts:
            bad.append('its code builds boot0\'s %s 0x%08x' % (k, BOOT0[k]))
    return bad


def fit_offset(spl_len):
    """Where SPL reads the FIT, from the boot loader's start, when the boot
    ROM started it from 128 KiB: board_spl_mmc_get_uboot_raw_sector() (patch
    0002) adds 120 KiB to max(RAW_SECTOR, SPL's sectors), and
    SYS_MMCSD_RAW_MODE_U_BOOT_DATA_PART_OFFSET adds sunxi's 8 KiB"""
    return (max(RAW_SECTOR, spl_len // 512) + (128 - 8) * 2 + 16) * 512 - 128 * 1024


def initrd_problems(kconfig, bootslot):
    probs = []
    if 'rdinit=/rdinit' in bootslot and 'initramfs.cpio.gz' in bootslot:
        if not re.search(r'^CONFIG_BLK_DEV_INITRD=y$', kconfig, re.M):
            probs.append('boot-slot.cmd boots rdinit=/rdinit, the defconfig has no CONFIG_BLK_DEV_INITRD=y')
        if re.search(r'^# CONFIG_RD_GZIP is not set$', kconfig, re.M):
            probs.append('the initramfs is gzip, the defconfig turns CONFIG_RD_GZIP off')
    return probs


def hog_problems(dts, patches):
    """patches: {name: text} of the kernel's patches"""
    if not re.search(r'^\s*gpio-hog;', dts, re.M):
        return []
    for text in patches.values():
        hunks = text.split('+++ b/')[1:]
        for h in hunks:
            if h.startswith(PINCTRL + '\n') and \
               re.search(r'^\+\s*pctl->chip->of_gpio_ranges_fallback = \w+;$', h, re.M) and \
               re.search(r'^-\s*ret = gpiochip_add_pin_range\(pctl->chip,', h, re.M):
                return []
    return ['the dts has gpio-hog lines, and no kernel patch has %s add its GPIO ranges from '
            'of_gpio_ranges_fallback (before the hogs) instead of after gpiochip_add_data()' % PINCTRL]


def fat_file(part, path):
    """A file's bytes from a FAT16 partition's image, by its 8.3 path, or None"""
    bps, = struct.unpack_from('<H', part, 11)
    spc = part[13]
    res, = struct.unpack_from('<H', part, 14)
    nfats = part[16]
    nroot, = struct.unpack_from('<H', part, 17)
    fatsz, = struct.unpack_from('<H', part, 22)
    if not bps or not spc or not fatsz:
        return None
    fat = part[res * bps:(res + fatsz) * bps]
    root = (res + nfats * fatsz) * bps
    data = root + nroot * 32
    csize = spc * bps

    def chain(c):
        out = []
        while 2 <= c < 0xfff8 and len(out) < 0x10000:
            out.append(part[data + (c - 2) * csize:data + (c - 1) * csize])
            c, = struct.unpack_from('<H', fat, c * 2)
        return b''.join(out)

    d = part[root:data]
    names = path.strip('/').split('/')
    for i, n in enumerate(names):
        base, _, ext = n.upper().partition('.')
        want = (base.ljust(8) + ext.ljust(3)).encode()
        hit = None
        for off in range(0, len(d) - 31, 32):
            e = d[off:off + 32]
            if e[0] == 0:
                break
            if e[0] == 0xe5 or e[11] == 0x0f:
                continue
            if e[:11] == want:
                hit = e
                break
        if hit is None:
            return None
        clus, = struct.unpack_from('<H', hit, 26)
        size, = struct.unpack_from('<I', hit, 28)
        d = chain(clus)
        if i == len(names) - 1:
            return d[:size]
    return None


def check_image_kernel(path):
    name = os.path.basename(path)
    opener = lzma.open if path.endswith('.xz') else open
    with opener(path, 'rb') as f:
        head = f.read(1 << 20)
        ent_lba, = struct.unpack_from('<Q', head, 512 + 72)
        start, end = struct.unpack_from('<QQ', head, ent_lba * 512 + 32)
        f.seek(start * 512)
        part = f.read((end - start + 1) * 512)
    image = fat_file(part, '/a/Image')
    check(image is not None and len(image) > 1 << 20, '%s: slot a\'s kernel on the boot partition read' % name)
    check(image is not None and UNPACK in image,
          '%s: slot a\'s kernel takes an initramfs (BLK_DEV_INITRD)' % name)


def check_image(path, blob):
    if path.endswith('.xz'):
        with lzma.open(path) as f:
            head = f.read(4 << 20)
    else:
        with open(path, 'rb') as f:
            head = f.read(4 << 20)
    name = os.path.basename(path)
    check(len(head) >= 128 * 1024 + len(blob), '%s: its first 4 MiB read' % name)
    check(head[510:512] == b'\x55\xaa' and head[450] == 0xee,
          '%s: a protective MBR' % name)
    gpt = head[512:604]
    ok = gpt[:8] == b'EFI PART'
    if ok:
        first_usable, = struct.unpack_from('<Q', gpt, 40)
        ent_lba, n_ent, ent_size = struct.unpack_from('<QII', gpt, 72)
        ok = ent_lba * 512 + n_ent * ent_size <= 128 * 1024
        check(ok, '%s: a GPT whose entries end before 128 KiB (LBA %d, %d x %d)' %
              (name, ent_lba, n_ent, ent_size))
        check(first_usable * 512 >= 128 * 1024 + len(blob),
              '%s: no partition before the boot loader\'s end (first usable LBA %d)' %
              (name, first_usable))
    else:
        check(False, '%s: a GPT' % name)
    check(head[8192 + 4:8192 + 12] != b'eGON.BT0',
          '%s: no eGON image at 8 KiB, so the boot ROM reads 128 KiB' % name)
    area = head[128 * 1024:128 * 1024 + len(blob)]
    e = egon(area)
    check(e is not None and e[1], '%s: an eGON SPL at 128 KiB whose checksum the boot ROM takes' % name)
    probs = spl_problems(area[:e[0]] if e else area[:SPL_ROOM])
    check(not probs, '%s: its SPL\'s DRAM values are the A523 boards\'%s' %
          (name, '' if not probs else ': ' + '; '.join(probs)))
    check(area == blob, '%s: its boot loader is the committed one, byte for byte' % name)


def main():
    print('check-smartpros-boot: the Smart Pro S\'s boot loader and its DRAM values')
    with open(PATCH) as f:
        patch = f.read()
    lines = defconfig_lines(patch)
    check('CONFIG_MACH_SUN55I_A523=y' in lines and lines, 'patch 0001 adds trimui-smartpros_defconfig')
    probs = defconfig_problems(lines)
    check(not probs, 'its DRAM: LPDDR4 at 1200 MHz with mainline\'s A523 boards\' values%s' %
          ('' if not probs else ': ' + '; '.join(probs)))

    with open(BIN, 'rb') as f:
        blob = f.read()
    e = egon(blob)
    check(e is not None and e[1], 'the committed SPL is an eGON.BT0 image with a good checksum')
    spl_len = e[0] if e else 0
    check(0 < spl_len <= SPL_ROOM, 'it fits the A523\'s SPL room (%d of %d bytes)' % (spl_len, SPL_ROOM))
    spl = blob[:spl_len]
    probs = spl_problems(spl)
    check(not probs, 'its DRAM values, as compiled, are the A523 boards\', none of boot0\'s%s' %
          ('' if not probs else ': ' + '; '.join(probs)))
    fo = fit_offset(spl_len)
    fit_ok = blob[fo:fo + 4] == b'\xd0\x0d\xfe\xed'
    if fit_ok:
        size, = struct.unpack_from('>I', blob, fo + 4)
        fit_ok = fo + size <= len(blob)
    check(fit_ok, 'U-Boot\'s FIT is where SPL reads it from a 128 KiB start (0x%x in)' % fo)

    with open(GENIMAGE) as f:
        gi = f.read()
    m = re.search(r'partition u-boot \{([^}]*)\}', gi)
    ub = m.group(1) if m else ''
    check('partition-table-type = "gpt"' in gi and 'offset = 128K' in ub and
          'in-partition-table = false' in ub and 'image = "u-boot-sunxi-with-spl.bin"' in ub,
          'genimage.cfg: the boot loader 128 KiB into a GPT card, in no partition')
    m = re.search(r'partition boot \{([^}]*)\}', gi)
    bo = re.search(r'offset = (\d+)M', m.group(1)) if m else None
    check(bo is not None and int(bo.group(1)) << 20 >= 128 * 1024 + len(blob),
          'genimage.cfg: the boot partition after the boot loader\'s end')

    # 5. boot0's values have to fail
    old = patch
    for k, v in BOOT0.items():
        if k == 'TPR2':
            continue
        old = old.replace('+CONFIG_DRAM_SUNXI_%s=0x%08x' % (k, DRAM[k]), '+CONFIG_DRAM_SUNXI_%s=0x%08x' % (k, v))
    check(defconfig_problems(defconfig_lines(old)) != [], 'the defconfig with boot0\'s values fails')
    mutated = bytearray(spl)
    new = struct.pack('<9I', LPDDR4, DRAM['DX_ODT'], DRAM['DX_DRI'], DRAM['CA_DRI'],
                      DRAM['TPR0'], DRAM['TPR1'], 0, DRAM['TPR6'], DRAM['TPR10'])
    i = bytes(mutated).find(new)
    if i >= 0:
        mutated[i:i + len(new)] = struct.pack('<9I', LPDDR4, DRAM['DX_ODT'], DRAM['DX_DRI'],
                                              DRAM['CA_DRI'], DRAM['TPR0'], DRAM['TPR1'],
                                              BOOT0['TPR2'], BOOT0['TPR6'], BOOT0['TPR10'])
    check(i >= 0 and spl_problems(bytes(mutated)) != [], 'the SPL with boot0\'s TPR2, TPR6 and TPR10 in its struct fails')
    halves = {}
    for k in ('TPR11', 'TPR12'):
        halves[DRAM[k] & 0xffff] = BOOT0[k] & 0xffff
        halves[DRAM[k] >> 16] = BOOT0[k] >> 16
    mutated = bytearray(spl)
    n = 0
    for off in range(0, len(mutated) - 3, 4):
        ins, = struct.unpack_from('<I', mutated, off)
        if ins & 0x7f800000 in (0x52800000, 0x72800000) and (ins >> 5) & 0xffff in halves:
            ins = (ins & ~(0xffff << 5)) | (halves[(ins >> 5) & 0xffff] << 5)
            struct.pack_into('<I', mutated, off, ins)
            n += 1
    check(n >= 4 and spl_problems(bytes(mutated)) != [],
          'the SPL with boot0\'s TPR11 and TPR12 in its code fails (%d instructions changed)' % n)

    # 6. The kernel takes the boot script's initramfs
    with open(KCONFIG) as f:
        kconfig = f.read()
    with open(BOOTSLOT) as f:
        bootslot = f.read()
    probs = initrd_problems(kconfig, bootslot)
    check(not probs, 'the kernel takes the initramfs boot-slot.cmd boots (rdinit=/rdinit)%s' %
          ('' if not probs else ': ' + '; '.join(probs)))
    check(initrd_problems(kconfig.replace('CONFIG_BLK_DEV_INITRD=y\n', ''), bootslot) != [],
          'the defconfig without CONFIG_BLK_DEV_INITRD=y fails')

    # 7. The pin controllers probe with the tree's GPIO hogs
    with open(DTS) as f:
        dts = f.read()
    patches = {}
    for name in sorted(os.listdir(KPATCHES)):
        if name.endswith('.patch'):
            with open(os.path.join(KPATCHES, name)) as f:
                patches[name] = f.read()
    probs = hog_problems(dts, patches)
    check(not probs, 'the pin controllers probe with the dts\'s GPIO hogs%s' %
          ('' if not probs else ': ' + '; '.join(probs)))
    check(hog_problems(dts, {n: t for n, t in patches.items() if PINCTRL not in t}) != [] or
          not re.search(r'^\s*gpio-hog;', dts, re.M),
          'the patches without that pinctrl-sunxi.c change fail')

    img = os.environ.get('SMARTPROS_IMG', '')
    if img:
        check_image(img, blob)
        check_image_kernel(img)

    if fails:
        print('check-smartpros-boot: %d failed' % fails)
        sys.exit(1)
    print('check-smartpros-boot: all passed')


if __name__ == '__main__':
    main()
