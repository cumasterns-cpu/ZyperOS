/* rootswitch: the TrimUI Brick's whole initramfs.
 *
 * The boot script (board/brick/boot-slot.cmd) loads the slot's
 * initramfs.cpio.gz and runs /rdinit; this is that /rdinit. It mounts the
 * root partition the boot script names for the slot it boots
 * (zyperos.root=/dev/mmcblk0p2 or p4), or, on a line without it, the card's
 * GPT partition named plastron-root, squashfs, read-only, and hands over to
 * its /sbin/init, which runs plastron's Brick system from there. No shell and
 * no BusyBox: built static (package/brick-rootswitch), packed by
 * board/brick/post-image.sh.
 *
 * A new root comes the same way: put on the games partition as
 * .dev/root-update.squashfs, with a file named root-update on the boot
 * partition for the boot script to see, which then adds rootupdate=1 to the
 * kernel's command line, when slot a boots. This writes it over the root
 * partition first, checks it, and removes both. A write cut short leaves
 * both, to start over at the next boot. The SoC's watchdog runs all the
 * while, so the write pets it (rootwrite.h).
 */
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

#include "cmdline.h"
#include "rootwrite.h"

#ifdef ZYMARK
#include <sys/mman.h>
/* A test build only (-DZYMARK=<address>): how far rootswitch got, in a
 * register that keeps it over a restart and a power-off, for a handheld with
 * no console (the Smart Pro S's RTC general-purpose word 6, 0x07090118),
 * through /dev/mem: 0x5253 ("RS"), the step, the wait for the root in 100 ms
 * units. 1 started, 2 the root's device there (5: found by its GPT name
 * instead), 3 mounted, 4 handing over to /sbin/init; e1 no root device (and
 * the SD hosts' state in word 5, zysd), e2 no mount, e3 no switch, e4 no
 * init */
static void zyword(unsigned long addr, uint32_t value)
{
	int fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
	volatile uint32_t *p;

	if (fd < 0)
		return;
	p = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, addr & ~4095UL);
	close(fd);
	if (p == MAP_FAILED)
		return;
	p[(addr & 4095) / 4] = value;
	munmap((void *)p, 4096);
}

static void zymark(unsigned step, unsigned waited_ms)
{
	zyword(ZYMARK, 0x52530000u | (step & 0xff) << 8 |
	       (waited_ms / 100 > 255 ? 255 : waited_ms / 100));
}

static int zy_exists(const char *path)
{
	struct stat info;

	return stat(path, &info) == 0;
}

/* Entries in a folder whose name starts with prefix ("" for all) */
static int zy_count(const char *folder, const char *prefix)
{
	DIR *dir = opendir(folder);
	struct dirent *entry;
	int n = 0;

	if (!dir)
		return 0;
	while ((entry = readdir(dir)))
		if (entry->d_name[0] != '.' && !strncmp(entry->d_name, prefix, strlen(prefix)))
			n++;
	closedir(dir);
	return n;
}

static int zy_regulator(const char *name)
{
	DIR *dir = opendir("/sys/class/regulator");
	struct dirent *entry;
	int found = 0;

	if (!dir)
		return 0;
	while (!found && (entry = readdir(dir))) {
		char path[300], line[64] = "";
		FILE *f;

		snprintf(path, sizeof path, "/sys/class/regulator/%s/name", entry->d_name);
		if ((f = fopen(path, "r"))) {
			if (fgets(line, sizeof line, f) && !strncmp(line, name, strlen(name)) &&
			    (line[strlen(name)] == '\n' || !line[strlen(name)]))
				found = 1;
			fclose(f);
		}
	}
	closedir(dir);
	return found;
}

/*
 * When no root came: the SD hosts' state, in the RTC's general-purpose word
 * 5 (ZYMARK - 4), 0xc5 then: bits 0-2 mmc_host mmc0-mmc2 there, 3-5 a card
 * on each, 6 mmcblk0, 7 4020000.sdmmc (the microSD's host) bound to its
 * driver, 8 a regulator named axp2202-cldo3, 9 the host's platform device
 * there, 10-14 the block devices (up to 31), 15 a regulator named sd-3v3,
 * 16-22 the regulators (up to 127), 23 the main pin controller
 * (2000000.pinctrl, both SD hosts' pins) bound to its driver
 */
static void zysd(void)
{
	uint32_t v = 0xc5000000u;
	char path[64], card[16];
	int h, n;

	for (h = 0; h < 3; h++) {
		snprintf(path, sizeof path, "/sys/class/mmc_host/mmc%d", h);
		snprintf(card, sizeof card, "mmc%d:", h);
		if (zy_exists(path))
			v |= 1u << h;
		if (zy_count(path, card))
			v |= 1u << (3 + h);
	}
	if (zy_exists("/sys/block/mmcblk0"))
		v |= 1u << 6;
	if (zy_exists("/sys/bus/platform/devices/4020000.sdmmc/driver"))
		v |= 1u << 7;
	if (zy_regulator("axp2202-cldo3"))
		v |= 1u << 8;
	if (zy_exists("/sys/bus/platform/devices/4020000.sdmmc"))
		v |= 1u << 9;
	n = zy_count("/sys/class/block", "");
	v |= (uint32_t)(n > 31 ? 31 : n) << 10;
	if (zy_regulator("sd-3v3"))
		v |= 1u << 15;
	n = zy_count("/sys/class/regulator", "");
	v |= (uint32_t)(n > 127 ? 127 : n) << 16;
	if (zy_exists("/sys/bus/platform/devices/2000000.pinctrl/driver"))
		v |= 1u << 23;
	zyword(ZYMARK - 4, v);
}
#else
#define zymark(step, waited_ms) do { } while (0)
#define zysd() do { } while (0)
#endif

#define ROOT_LABEL "plastron-root"
#define GAMES_LABEL "zyperos"
#define BOOT_LABEL "boot"
#define UPDATE "/games/.dev/root-update.squashfs"
#define MARKER "/boot/root-update"
#define WATCHDOG "/dev/watchdog"

/* The watchdog while a root update has it, open until the exec of the
 * root's init closes it (rootwrite.h); -1 otherwise */
static int g_watchdog = -1;

static void say(const char *message)
{
	int fd = open("/dev/kmsg", O_WRONLY);

	if (fd >= 0) {
		dprintf(fd, "rootswitch: %s\n", message);
		close(fd);
	}
}

/* The watchdog, opened for a root update to pet: the open keeps it running,
 * with the 16 s its probe gave it. Without one the update goes on unpetted,
 * as it did before, and says so */
static int watchdog_take(void)
{
	g_watchdog = open(WATCHDOG, O_WRONLY | O_CLOEXEC);
	if (g_watchdog < 0)
		say("root update: no " WATCHDOG " to pet while it writes");
	return g_watchdog;
}

/* The partition's device name, from its uevent's PARTNAME (GPT names) */
static int find_partition(const char *label, char *device, size_t size)
{
	DIR *dir = opendir("/sys/class/block");
	struct dirent *entry;
	int found = 0;

	if (!dir)
		return 0;
	while (!found && (entry = readdir(dir))) {
		char path[300], line[128];
		FILE *uevent;

		snprintf(path, sizeof path, "/sys/class/block/%s/uevent", entry->d_name);
		uevent = fopen(path, "r");
		if (!uevent)
			continue;
		while (fgets(line, sizeof line, uevent)) {
			if (strncmp(line, "PARTNAME=", 9) == 0 &&
			    strncmp(line + 9, label, strlen(label)) == 0 &&
			    strcmp(line + 9 + strlen(label), "\n") == 0) {
				snprintf(device, size, "/dev/%s", entry->d_name);
				found = 1;
				break;
			}
		}
		fclose(uevent);
	}
	closedir(dir);
	return found;
}

/* The new root, if one is waiting: checked as a squashfs that fits the root
 * partition, written, read back, then removed with the boot partition's
 * marker */
static void root_update(const char *device)
{
	char games[300], boot[300], path[300], line[64], message[200];
	unsigned char super[48];
	unsigned long long sectors = 0, used = 0;
	struct stat info;
	FILE *size;
	int update, i, ok = 0;

	if (!find_partition(GAMES_LABEL, games, sizeof games) ||
	    !find_partition(BOOT_LABEL, boot, sizeof boot)) {
		say("root update: no games or boot partition");
		return;
	}
	mkdir("/games", 0755);
	mkdir("/boot", 0755);
	if (mount(games, "/games", "exfat", 0, NULL) != 0) {
		say("root update: can't mount the games partition");
		return;
	}
	snprintf(path, sizeof path, "/sys/class/block/%s/size", strrchr(device, '/') + 1);
	size = fopen(path, "r");
	if (size) {
		if (fgets(line, sizeof line, size))
			sectors = strtoull(line, NULL, 10);
		fclose(size);
	}

	update = open(UPDATE, O_RDONLY);
	if (update < 0) {
		say("root update: no " UPDATE);
	} else if (fstat(update, &info) != 0 ||
		   pread(update, super, sizeof super, 0) != sizeof super ||
		   memcmp(super, "hsqs", 4) != 0) {
		say("root update: not a squashfs, left as it is");
	} else {
		/* bytes_used, little-endian at 40 in the superblock */
		for (i = 7; i >= 0; i--)
			used = used << 8 | super[40 + i];
		if (used > (unsigned long long)info.st_size ||
		    (unsigned long long)info.st_size > sectors * 512) {
			say("root update: doesn't fit the root partition, left as it is");
		} else if (write_root(update, info.st_size, device, watchdog_take()) != 0) {
			say("root update: write failed, trying again next boot");
			close(update);
			umount("/games");
			return;
		} else {
			snprintf(message, sizeof message, "root update: %lld bytes written and checked",
				 (long long)info.st_size);
			say(message);
			ok = 1;
		}
		close(update);
	}
	if (ok)
		unlink(UPDATE);
	umount("/games");

	/* The marker goes either way, done or nothing to do, so the boot script
	 * stops asking */
	if (mount(boot, "/boot", "vfat", 0, NULL) == 0) {
		unlink(MARKER);
		umount("/boot");
	}
	sync();
}

/* The kernel's command line into line, "" when it can't be read */
static void read_cmdline(char *line, size_t size)
{
	ssize_t n = -1;
	int fd;

	line[0] = 0;
	mkdir("/proc", 0755);
	if (mount("proc", "/proc", "proc", 0, NULL) != 0)
		return;
	fd = open("/proc/cmdline", O_RDONLY);
	if (fd >= 0) {
		n = read(fd, line, size - 1);
		close(fd);
	}
	umount("/proc");
	if (n > 0)
		line[n] = 0;
}

int main(void)
{
	static char cmdline[2048];
	char device[300];
	struct stat info;
	int i, fd, named;

	mkdir("/dev", 0755);
	mkdir("/sys", 0755);
	mkdir("/root", 0755);
	mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);
	mount("sysfs", "/sys", "sysfs", 0, NULL);
	fd = open("/dev/console", O_RDWR);
	if (fd >= 0) {
		dup2(fd, 0);
		dup2(fd, 1);
		dup2(fd, 2);
		if (fd > 2)
			close(fd);
	}

	zymark(1, 0);
	read_cmdline(cmdline, sizeof cmdline);
	named = root_from_cmdline(cmdline, device, sizeof device);
	/*
	 * The card is probed alongside the rest of the boot, and comes when its
	 * host and its card are up: within 3 s on the Brick; up to 20 s, as a
	 * board's card may come later (a host whose probe waits on the PMIC's
	 * regulators, a UHS card's tuning). The wait ends as soon as it is there.
	 * Where the boot script names a device that does not come, the slot's
	 * root is also taken by its GPT name (plastron-root, or plastron-root-b
	 * for partition 4), on whichever device the card came as
	 */
	{
		const char *label = named && device[strlen(device) - 1] == '4' ?
				    ROOT_LABEL "-b" : ROOT_LABEL;
		char other[300];

		for (i = 0; i < 4000; i++) {
			if (named ? stat(device, &info) == 0 : find_partition(ROOT_LABEL, device, sizeof device))
				break;
			if (named && find_partition(label, other, sizeof other)) {
				char said[700];

				snprintf(said, sizeof said, "%s did not come; the partition named %s is %s",
					 device, label, other);
				say(said);
				snprintf(device, sizeof device, "%s", other);
				zymark(5, i * 5);
				break;
			}
			usleep(5000);
		}
	}
	if (i == 4000) {
		zysd();
		zymark(0xe1, i * 5);
		say(named ? "no root partition where the boot script says, after 20 s" :
			    "no partition named " ROOT_LABEL ", after 20 s");
		for (;;)
			pause();
	}
	zymark(2, i * 5);
	if (i >= 600) {
		char late[96];

		snprintf(late, sizeof late, "the root partition came after %d ms", i * 5);
		say(late);
	}
	if (update_from_cmdline(cmdline))
		root_update(device);
	umount("/sys");
	/* squashfs, read-only: half the bytes to read, the boot's files packed
	 * together at its front (board/brick/squashfs-sort.txt) */
	if (mount(device, "/root", "squashfs", MS_RDONLY, NULL) != 0) {
		zymark(0xe2, i * 5);
		say("can't mount the root partition");
		for (;;)
			pause();
	}

	zymark(3, i * 5);
	/* /dev comes along; then the new root takes the place of this one */
	mount("/dev", "/root/dev", NULL, MS_MOVE, NULL);
	if (chdir("/root") != 0 || mount(".", "/", NULL, MS_MOVE, NULL) != 0 ||
	    chroot(".") != 0 || chdir("/") != 0) {
		zymark(0xe3, i * 5);
		say("can't switch to the root partition");
		for (;;)
			pause();
	}
	zymark(4, i * 5);
	execl("/sbin/init", "init", (char *)NULL);
	zymark(0xe4, i * 5);
	say("no /sbin/init on the root partition");
	for (;;)
		pause();
}
