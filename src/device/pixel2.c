/* SPDX-License-Identifier: GPL-3.0-only */
/* The GKD Pixel 2: a 640x480 panel that is physically 480x640 portrait and
 * mounted turned, buttons read straight from the kernel, the RK817 codec, a
 * sysfs backlight and battery, and no radio. Its system is plastron, our own
 * Buildroot image: mainline Linux, Panfrost, SDL2 drawing through KMS.
 *
 * ZyperOS draws exactly as it does on the Brick, at 1024x768 landscape, into an
 * offscreen texture; plat_present scales that to 640x480 and turns it onto the
 * panel. Measured on this GPU 2026-10-01: a turned present holds the panel's
 * full 60 fps. The same code runs the R36S, whose 640x480 panel is not
 * turned, and QEMU's display: the canvas is the profile's (src/canvas.h),
 * and where it goes on the panel is the panel's mode's (pic, from
 * src/canvasfit.h), never a size written here.
 *
 * The display is shared with Diatom by passing DRM master:
 * device_display_release before a game presents, device_display_take when the
 * launcher has the screen back. */
#include "atomic.h"
#include "bootlock.h"
#include "bootmount.h"
#include "gadget.h"
#include "charging.h"
#include "charging_rule.h"
#include "audioout.h"
#include "clamp.h"
#include "db.h"
#include "device.h"
#include "displayback.h"
#include "fileio.h"
#include "fnswitch.h"   /* the FN switch's job: plat_mute_poll mutes while it holds Mute */
#include "hwput.h"
#include "inengine.h"   /* ie_code: the power key by the profile's table */
#include "nightkeep.h"
#include "levels.h"
#include "panelgamma.h"
#include "phonelink.h"
#include "platform.h"
#include "portmenu.h"
#include "screenfx_draw.h"
#include "spawn.h"
#include "thermal.h"
#include "wdog.h"

#include <SDL_syswm.h>

/* What tells this file's RK3326 handhelds apart, for the ones that build it
 * with their own (src/device/r36s.c): the card's folder. Their controls are
 * their profiles' tables (src/device/pixel2_input.h, r36s_input.h), which
 * the one engine reads (src/inengine.h). The Pixel 2's here. */
#ifndef RK_ID
#define RK_ID            "pixel2"
#endif
/* Whether the headphone jack's switch is read (the codec's
 * SW_HEADPHONE_INSERT): for the volume's window, the status bar's headphones
 * and Audio Output. The Pixel 2's and the R36S's are (the R36S's line active
 * low, as its own device tree has it); 0 is for one whose line cannot be
 * trusted, which then plays on the speaker's window with no headphones
 * shown. */
#ifndef RK_JACK
#define RK_JACK          1
#endif
/* A charger input of the board's own beside the RK817's, its power supply's
 * online file (RK_DC_ONLINE), or none: the cable is in when either says so.
 * The R36S charges from a DC port its device tree watches on a GPIO of its
 * own, a gpio-charger (plastron's rk3326-gameconsole-r36s-zyperos.dts), which
 * the RK817's plug-in bit does not follow. */
#ifndef RK_DC_ONLINE
#define RK_DC_ONLINE     NULL
#endif
/* Its levels' numbers: the windows of the codec's volume on the speaker and
 * the jack, and the backlight's rungs (the R36S's src/device/r36s_levels.h).
 * The Pixel 2's here. */
#ifndef RK_LEVELS_H
#define RK_LEVELS_H      "pixel2_levels.h"
#endif
/* The battery's and the charger's power supplies, their folders under
 * /sys/class/power_supply: the RK817's on the Pixel 2 and the R36S, the
 * AXP2202's on the Smart Pro S (src/device/smartpros.c) */
#ifndef RK_BATTERY
#define RK_BATTERY       "/sys/class/power_supply/battery"
#endif
#ifndef RK_CHARGER
#define RK_CHARGER       "/sys/class/power_supply/rk817-charger"
#endif
/* The backlight's folder under /sys/class/backlight, as the device tree
 * names it */
#ifndef RK_BACKLIGHT_DIR
#define RK_BACKLIGHT_DIR "/sys/class/backlight/backlight"
#endif
/* An FN switch, its EV_SW code on the input node that has it, read as the
 * Brick's side switch is (src/device/brick.c, plat_fn_switch): 1 is on, and
 * its job is MENU > System > FN Switch's (src/fnswitch.h). -1 for none, the
 * Pixel 2's and the R36S's */
#ifndef RK_FN_SW
#define RK_FN_SW         -1
#endif
/* Wi-Fi on a chip of the board's own, whose driver Wi-Fi Off takes out, as
 * the Brick's is (plastron's init.d/wpa_supplicant: radio, stop): 1. 0 for
 * a USB adapter, the Pixel 2's */
#ifndef RK_WIFI_CHIP
#define RK_WIFI_CHIP     0
#endif

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <linux/input.h>
#include "evcode_linux.h"   /* the profiles' codes, held to Linux's */
#include <signal.h>
#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/socket.h>
#include <net/if.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

const char *P_ROOT = "/mnt/SDCARD/ZyperOS";
const char *P_CARD = "/mnt/SDCARD";
const char *P_ROMS = "/mnt/SDCARD/Roms";
const char *P_USERDATA = "/mnt/SDCARD/.userdata/" RK_ID;
const char *P_SHARED = "/mnt/SDCARD/.userdata/shared";
const char *P_WEB = "/mnt/SDCARD/ZyperOS/res/web";
const char *P_FONT = "/mnt/SDCARD/ZyperOS/menu.ttf";

/* ---- the boot screen's theme ------------------------------------------------- */

/* theme.txt on the card's boot partition, PX2BOOT, the FAT one U-Boot reads
 * boot.scr and bootstate.txt from (src/boottheme.h). Mounted for the write
 * and let go: nothing else keeps it mounted, and System Update mounts it the
 * same way (update/slots.c). Written whole under another name and renamed
 * over, so a cut write leaves the old file, which boot.scr reads as it was.
 *
 * A step that fails says which and why (its errno) before the caller's own
 * line. On the R36S the first write of a start worked and every later one
 * failed (test.3, test.5): the umount was "Device or resource busy" (test.6,
 * 2026-11-29), zyperos-update confirm, at the same ten seconds, working in
 * this mount and then making it read-only (src/bootmount.h, which it no
 * longer does). So a let-go that is busy is a detach, the point free at
 * once and the partition let go when the last user is done, and a point
 * still mounted from before is let go of first: one stuck mount never stops
 * every later write. */
#define BOOT_MOUNT "/run/zyperos-boot-theme"

static int boot_theme_failed(const char *step, const char *what)
{
	fprintf(stderr, "boot theme: %s %s: %s\n", step, what, strerror(errno));
	return 0;
}

/* BOOT_MOUNT let go of: at once, or detached while something still works
 * in it */
static void boot_theme_let_go(void)
{
	int busy;

	if (!umount(BOOT_MOUNT)) return;
	busy = errno == EBUSY;
	boot_theme_failed("umount", BOOT_MOUNT);
	if (!busy) return;
	if (umount2(BOOT_MOUNT, MNT_DETACH)) boot_theme_failed("detach", BOOT_MOUNT);
	else fprintf(stderr, "boot theme: %s detached, let go of when its user is done\n", BOOT_MOUNT);
}

/* Whether BOOT_MOUNT is still a mount point (a let-go that failed before) */
static bool boot_theme_still_mounted(void)
{
	static char text[16384];
	FILE *f = fopen("/proc/mounts", "r");
	size_t got;

	if (!f) return false;
	got = fread(text, 1, sizeof text - 1, f);
	fclose(f);
	text[got] = '\0';
	return bootmount_find(text, NULL, BOOT_MOUNT, NULL, 0, NULL);
}

int plat_boot_theme(const char *text)
{
	char card[64] = "/dev/mmcblk0", dev[80], path[128], tmp[128], line[160];
	FILE *f = fopen("/etc/default/datapart", "r");
	size_t len = strlen(text);
	int fd, ok, lock;

	while (f && fgets(line, sizeof line, f)) {
		if (strncmp(line, "CARD=", 5)) continue;
		line[5 + strcspn(line + 5, "\n \t\"'")] = 0;
		if (line[5]) snprintf(card, sizeof card, "%s", line + 5);
	}
	if (f) fclose(f);
	len = strlen(card);
	snprintf(dev, sizeof dev, "%s%s1", card, len && card[len - 1] >= '0' && card[len - 1] <= '9' ? "p" : "");
	/* One writer of the partition at a time (src/bootlock.h), as
	 * zyperos-update confirm takes it from its open to its close */
	if ((lock = bootlock_take(BOOTLOCK_WAIT_MS)) < 0) {
		boot_theme_failed("lock", BOOTLOCK_PATH);
		return -1;
	}
	mkdir(BOOT_MOUNT, 0700);
	if (boot_theme_still_mounted()) {
		fprintf(stderr, "boot theme: %s still mounted from before: let go of first\n", BOOT_MOUNT);
		boot_theme_let_go();
	}
	if (mount(dev, BOOT_MOUNT, "vfat", MS_NOATIME | MS_NOSUID | MS_NODEV | MS_NOEXEC, "")) {
		boot_theme_failed("mount", dev);
		bootlock_drop(lock);
		return -1;
	}
	snprintf(path, sizeof path, "%s/theme.txt", BOOT_MOUNT);
	snprintf(tmp, sizeof tmp, "%s/theme.new", BOOT_MOUNT);
	len = strlen(text);
	/* O_CLOEXEC: a program another thread starts meanwhile never keeps it,
	 * and the mount busy with it */
	fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
	ok = fd >= 0 || boot_theme_failed("open", tmp);
	ok = ok && (write(fd, text, len) == (ssize_t)len || boot_theme_failed("write", tmp));
	ok = ok && (fsync(fd) == 0 || boot_theme_failed("fsync", tmp));
	if (fd >= 0 && close(fd) && ok) ok = boot_theme_failed("close", tmp);
	ok = ok && (rename(tmp, path) == 0 || boot_theme_failed("rename", path));
	if (!ok) unlink(tmp);
	/* The whole card's, after a big transfer as long as it takes (wdog.h) */
	wdog_hold("the card's sync");
	sync();
	wdog_release();
	boot_theme_let_go();
	bootlock_drop(lock);
	return ok ? 1 : -1;
}

/* ---- the screen ------------------------------------------------------------ */

static SDL_Window   *win;
static SDL_Renderer *ren;
static SDL_Texture  *screen_tex;       /* ZYPEROS_SCREEN_W x H, what ZyperOS draws on */
static int           panel_w, panel_h; /* the panel as it is, portrait */
/* The canvas on the panel, in the panel's pixels before the turn: the whole
 * panel for the canvas its shape makes (src/canvasfit.h) - 640x480 on the
 * Pixel 2's and the R36S's - in the panel's middle, and turned about that
 * middle onto a portrait one. Set with the panel (plat_video_init). */
static SDL_Rect      pic;
/* The panel's turn: -90 on the Pixel 2, whose 480x640 panel is mounted
 * turned; none on a landscape display, which is QEMU's (plastron's
 * qemu_defconfig, docs/qemu.md), where the same picture goes on unturned. */
static double        panel_turn = -90;
static int           drm_fd = -1;      /* SDL's, for passing the display to Diatom */
/* The panel's CRTC as SDL found it, for lighting it again after a game that
 * crashed (src/displayback.h); and whether the display is still not ours
 * after one, with when that began */
static displayback_panel px_panel;
static bool          display_lost;
static Uint32        display_lost_at;

SDL_Renderer *plat_renderer(void) { return ren; }

/* DRM master, by its ioctl from the kernel's drm.h rather than libdrm, the
 * same way the codec's controls are reached below: a number does not need a
 * library. Dropped through src/displayback.c (displayback_give). */
#define PX_DRM_IOCTL_SET_MASTER  _IO('d', 0x1e)

/* The boot animation is plastron's splash, which holds the display while it
 * plays. ZyperOS starts alongside it and never waits for it: SDL builds
 * everything without the display (SDL_KMSDRM_REQUIRE_DRM_MASTER off), and the
 * first present tells the splash to stop and takes over from it - or, when a
 * game comes first, the display let go for it (device_display_release): a
 * start straight back into the game the power went in sends that game before
 * this process has drawn anything. */
static void signal_splash(int sig)
{
	DIR *proc = opendir("/proc");
	struct dirent *e;

	while (proc && (e = readdir(proc))) {
		char path[64], comm[32] = { 0 };
		int fd;

		if (e->d_name[0] < '1' || e->d_name[0] > '9') continue;
		snprintf(path, sizeof path, "/proc/%s/comm", e->d_name);
		if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) continue;
		if (read(fd, comm, sizeof comm - 1) > 0 && !strcmp(comm, "splash\n"))
			kill(atoi(e->d_name), sig);
		close(fd);
	}
	if (proc) closedir(proc);
}

/* The splash stops on the frame it is showing and lets go of the display;
 * master being free again is the answer, so displayback_splash_take tries
 * until it is (src/displayback.h). A frame and a flip at most, and bounded,
 * so a stuck splash costs a log line and not the launcher. Told once, by the
 * first present or by a game before it, whichever comes first. */
#define SPLASH_TAKE_MS 300
static displayback_splash px_splash;
static void tell_splash(void) { signal_splash(SIGUSR1); }

/* The port menu (src/main.c, port_menu_main): over a port still starting,
 * the loading screen splash --still holds must outlive the menu, which
 * portkeys puts back for Keep Waiting (tools/portkeys.c, menu_waiting).
 * Only the boot animation is a splash to stop and end. */
extern bool g_port_menu;

/* The display's gamma table as the backlight's value asks, while this
 * process holds the display (below, after the levels) */
static bool display_held;
static void display_gamma(const char *when);
/* The first frame is up and the splash ended (plat_present): a video init
 * after it is the launcher's own again, after a game in its own process */
static bool video_shown;

static void take_from_splash(void)
{
	int told = px_splash.told, err = 0;
	int took = displayback_splash_take(&px_splash, drm_fd, g_port_menu ? NULL : tell_splash,
	                                   SPLASH_TAKE_MS, &err);

	if (took < 0)
		fprintf(stderr, "video: the display still not ours after %d ms (%s)\n",
		        SPLASH_TAKE_MS, strerror(err));
	else if (told)
		fprintf(stderr, "video: the display ours for the first frame in %d ms (the splash "
		        "let go for a game before it)\n", took);
	else
		fprintf(stderr, "video: took the display from the splash in %d ms\n", took);
	/* Before the first frame: the gamma table as the backlight's value asks
	 * (panelgamma.h) - the dimming one at the two rungs under the floor,
	 * else none, which also empties the table a splash from a system image
	 * up to 1.0.4 filled. The value is the player's, set by the splash from
	 * zybright or by plat_settings_init. With the table already right, a
	 * few ioctls; else a refresh's wait while the controller loads it. */
	display_held = true;
	display_gamma("taking the display from the splash");
	/* On the kernel's clock, beside the splash's "panel lit", so the boot
	 * from power to shelf reads off one log; and with the start's marks in
	 * /tmp/boot-times, the system's start script's (the Smart Pro S's: U-Boot's
	 * own times, the root mounted), which the log pack carries
	 * (src/device/hwfacts.h) */
	{
		struct timespec now;
		char line[64];
		int fd = open("/dev/kmsg", O_WRONLY | O_CLOEXEC), n;

		clock_gettime(CLOCK_BOOTTIME, &now);
		snprintf(line, sizeof line, "zyperos: first frame at %.3f s\n",
		         now.tv_sec + now.tv_nsec / 1e9);
		if (fd >= 0) {
			if (write(fd, line, strlen(line)) < 0) { /* not fatal */ }
			close(fd);
		}
		n = snprintf(line, sizeof line, "%.2f first frame\n", now.tv_sec + now.tv_nsec / 1e9);
		if ((fd = open("/tmp/boot-times", O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0644)) >= 0) {
			if (write(fd, line, (size_t)n) < 0) { /* not fatal */ }
			close(fd);
		}
	}
}

/* The display back after a game: master, asked for for up to max_ms, then a
 * picture on the panel's CRTC for the next flip to replace. A game that
 * crashed holds master until the kernel closes its DRM file, and takes its
 * picture off the panel as that closes (src/displayback.h). Says what it
 * did; false while master is still someone else's, *err the refusal. */
static bool take_back(unsigned max_ms, int *err)
{
	int waited = displayback_master(drm_fd, max_ms, err), lit;

	if (waited < 0) return false;
	if (waited > 0)
		fprintf(stderr, "video: the display was free %d ms after the game; took it back\n",
		        waited);
	/* Diatom set the table for its own steps; this is the backlight's value
	 * now, which a game that crashed mid-step may have left untabled */
	display_held = true;
	display_gamma("taking the display back");
	/* With no panel found (said once, at the start), nothing to light */
	lit = px_panel.crtc ? displayback_relight(drm_fd, &px_panel) : 0;
	if (lit > 0)
		fprintf(stderr, "video: the game took its picture off the panel; "
		        "put black up for the next frame to replace\n");
	else if (lit < 0)
		fprintf(stderr, "video: could not put a picture back on the panel: %s\n",
		        strerror(errno));
	return true;
}

/* A video under this frame: plat_video_under. One frame's worth, cleared by
 * the present that shows it. */
static struct {
	bool         on;
	SDL_Texture *tex;
	SDL_Rect     src;                  /* the part of tex to draw; w 0 for all of it */
	SDL_Rect     dst;                  /* in screen coordinates */
	SDL_Color    bg;
} under;

void plat_video_under(SDL_Texture *tex, const SDL_Rect *src, const SDL_Rect *dst, SDL_Color bg)
{
	SDL_BlendMode mode;

	under.on = true;
	under.tex = tex;
	under.src = src ? *src : (SDL_Rect){ 0, 0, 0, 0 };
	under.dst = dst ? *dst : (SDL_Rect){ 0, 0, 0, 0 };
	under.bg = bg;
	/* The screen clear, so the picture shows through wherever this frame
	 * draws nothing. */
	SDL_SetRenderTarget(ren, screen_tex);
	SDL_GetRenderDrawBlendMode(ren, &mode);
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
	SDL_SetRenderDrawColor(ren, 0, 0, 0, 0);
	SDL_RenderClear(ren);
	SDL_SetRenderDrawBlendMode(ren, mode);
}

/* The video picture at the panel's own size: its rectangle on the canvas
 * scaled as the canvas is (pic), and turned with it about the panel's
 * middle - so it lands exactly where the screen's own scaled picture puts it. */
static void show_under(void)
{
	const float sx = (float)pic.w / ZYPEROS_SCREEN_W, sy = (float)pic.h / ZYPEROS_SCREEN_H;
	float w = under.dst.w * sx, h = under.dst.h * sy;
	/* Its middle from the landscape picture's middle, then the panel's turn:
	 * a quarter turn counter-clockwise on the Pixel 2, (dx, dy) going to
	 * (dy, -dx); none on a landscape display (the R36S's, QEMU's). */
	float dx = (under.dst.x + under.dst.w / 2.0f) * sx - pic.w / 2.0f;
	float dy = (under.dst.y + under.dst.h / 2.0f) * sy - pic.h / 2.0f;
	float cx = panel_w / 2.0f + (panel_turn ? dy : dx);
	float cy = panel_h / 2.0f + (panel_turn ? -dx : dy);
	SDL_FRect r = { cx - w / 2, cy - h / 2, w, h };

	SDL_SetRenderDrawColor(ren, under.bg.r, under.bg.g, under.bg.b, 255);
	SDL_RenderClear(ren);
	if (under.tex)
		SDL_RenderCopyExF(ren, under.tex, under.src.w > 0 ? &under.src : NULL, &r, panel_turn,
		                  NULL, SDL_FLIP_NONE);
}

/* screen_tex at dest, the canvas scaled to it (pic) and turned onto the panel,
 * through the screens' shader when one is on (src/screenfx.h): CRT Curved's
 * bend in place of the plain copy, then the mask over it at the panel's own
 * pixels, one more pass. Off is the plain copy alone, as it always was. */
static void draw_picture(const SDL_Rect *dest, bool fx)
{
	fx = fx && sfx_on();
	if (fx && sfx_curved()) sfx_draw_curved(ren, screen_tex, dest, panel_turn);
	else SDL_RenderCopyEx(ren, screen_tex, NULL, dest, panel_turn, NULL, SDL_FLIP_NONE);
	if (fx) sfx_draw_mask(ren, dest->w, dest->h, dest, panel_turn);
}

/* The shader goes on at the panel, in show_screen: a frame read back before
 * it (a shot) is read from screen_tex, which has none */
void plat_screen_finish(void) { }
bool plat_screen_shader_in_frame(void) { return false; }
/* ZyperOS draws on screen_tex, which show_screen copies to the panel */
bool plat_screen_kept(void) { return true; }

/* Black around the picture, then the picture: the canvas scaled to pic and,
 * on the Pixel 2, a quarter turn counter-clockwise, which on this panel
 * ("Left Side Up") is the right way up - checked by eye 2026-10-01 with a
 * marker drawn top-left.
 *
 * Over a video, the screen is mostly clear (plat_video_under) and goes on top
 * of it. What was drawn into the clear texture is premultiplied by alpha -
 * SDL's blend writes color times alpha into it - so it goes over with ONE,
 * not SRC_ALPHA, or every soft edge over the picture would come out dark. */
static void show_screen(void)
{
	SDL_Rect dest = pic;

	SDL_SetRenderTarget(ren, NULL);
	if (under.on) {
		static SDL_BlendMode premul;

		if (!premul)
			premul = SDL_ComposeCustomBlendMode(
				SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
				SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
		show_under();
		SDL_SetTextureBlendMode(screen_tex, premul);
		/* A video plays as it is, at the panel's pixels: no shader */
		draw_picture(&dest, false);
		/* ...and back to opaque, as it was made (below), for every frame
		 * without a video. It was left blending: after the first MP4 video
		 * every frame went over the black with its alpha, and whatever the
		 * screen held at alpha 0 - an RGB texture's pixels, which this SDL
		 * writes so, the Shader list's picture and the paused game's - came
		 * out black until the launcher started again (2026-11-19, on the
		 * 1.1.0 test build: the Shader preview box drew black after MP4's
		 * videos) */
		SDL_SetTextureBlendMode(screen_tex, SDL_BLENDMODE_NONE);
		under.on = false;
	} else {
		SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
		SDL_RenderClear(ren);
		draw_picture(&dest, true);
	}
	SDL_RenderPresent(ren);
	SDL_SetRenderTarget(ren, screen_tex);
}

/* The draw color is put back, because ZyperOS sets it and expects it to stay.
 *
 * The first present after taking the display from the splash shows TWICE.
 * SDL's first frame on a display it did not own when it started never reaches
 * the panel: filmed on 2026-10-01, the logo went to black for exactly one
 * second, which is the shelf loop's heartbeat redraw - ZyperOS draws only when
 * something changes, so a lost first frame stayed lost until then. The frame
 * is still in screen_tex, so the second showing costs one copy, and when it
 * returns ZyperOS's picture is on glass.
 *
 * Then the splash is ended. Its logo is off the screen by then, so nothing
 * shows; and gone, it leaves SDL nothing to restore when ZyperOS exits, which
 * had put the logo back up at power-off.
 *
 * With the display not ours after a game (device_display_take gave up on its
 * bound), master is asked for once a frame, and the frame is held back until
 * it comes: SDL's flip would only be refused (EACCES), once a frame, in the
 * log. The frame stays in screen_tex and goes up the moment master does. */
void plat_present(void)
{
	Uint8 r, g, b, a;

	wdog_feed();                    /* the loop came round (wdog.h) */
	SDL_GetRenderDrawColor(ren, &r, &g, &b, &a);
	/* A video goes under the frame on the panel alone (show_screen), so a
	 * shot of it is put together as the panel shows it */
	plat_grab_frame(ren, under.on ? &(plat_under){ under.tex, under.src, under.dst, under.bg } : NULL);
	plat_overlay_present(ren);
	if (!video_shown) {
		take_from_splash();
		show_screen();
		show_screen();
		if (!g_port_menu) signal_splash(SIGTERM);
		video_shown = true;
	} else if (display_lost) {
		int err = 0;

		if (take_back(0, &err)) {
			display_lost = false;
			fprintf(stderr, "video: took the display back at a frame, %u ms after the game\n",
			        (unsigned)(SDL_GetTicks() - display_lost_at));
			show_screen();
		}
	} else {
		show_screen();
	}
	SDL_SetRenderDrawColor(ren, r, g, b, a);
}

void plat_draw_to_screen(void) { SDL_SetRenderTarget(ren, screen_tex); }

/* Every frame is drawn in screen_tex and then shown from it */
SDL_Texture *plat_shown(void) { return screen_tex; }

/* The picture as plat_save_screen writes it, drawn in a texture of the
 * panel's size and read back from there: the panel itself is not touched,
 * so pages made only to be saved (Flash Drive's, which usbdrive shows
 * later) never flash past (2026-11-11: three pages and the atlas went over
 * the panel before "One moment"). */
bool plat_save_screen_hidden(const char *path)
{
	SDL_Rect dest = pic;
	size_t n = (size_t)panel_w * (size_t)panel_h * 4;
	SDL_Texture *t = SDL_CreateTexture(ren, PLAT_TARGET_FORMAT, SDL_TEXTUREACCESS_TARGET, panel_w, panel_h);
	void *px = malloc(n);
	FILE *f;
	bool ok = false;

	if (t && px && SDL_SetRenderTarget(ren, t) == 0) {
		SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
		SDL_RenderClear(ren);
		draw_picture(&dest, true);
		if (SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_XRGB8888, px, panel_w * 4) == 0 &&
		    (f = fopen(path, "wb"))) {
			ok = fwrite(px, 1, n, f) == n;
			if (fclose(f) != 0) ok = false;
		}
	}
	free(px);
	SDL_SetRenderTarget(ren, screen_tex);
	if (t) SDL_DestroyTexture(t);
	return ok;
}

/* show_screen's picture, read back from the panel's own buffer before it is
 * presented, so the file is what the panel shows: 480x640, turned (640x480
 * on a landscape display). */
bool plat_save_screen(const char *path)
{
	SDL_Rect dest = pic;
	size_t n = (size_t)panel_w * (size_t)panel_h * 4;
	void *px = malloc(n);
	FILE *f;
	bool ok = false;

	SDL_SetRenderTarget(ren, NULL);
	SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
	SDL_RenderClear(ren);
	draw_picture(&dest, true);
	if (px && SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_XRGB8888, px, panel_w * 4) == 0 &&
	    (f = fopen(path, "wb"))) {
		ok = fwrite(px, 1, n, f) == n;
		if (fclose(f) != 0) ok = false;
	}
	free(px);
	SDL_RenderPresent(ren);
	SDL_SetRenderTarget(ren, screen_tex);
	return ok;
}

/* The still portkeys saves (src/portmenu.h): "ZPST", the width and the
 * height, then the panel's rows as it showed them. On the turned panel a
 * landscape pixel (x, y) is the panel's (y, W - 1 - x), W the landscape width,
 * as plat_save_screen turns it there, so it is turned back here; on a
 * landscape display (QEMU's) it is the picture as it is. */
SDL_Texture *plat_load_screen(const char *path)
{
	FILE *f = fopen(path, "rb");
	unsigned char hdr[8];
	uint32_t *in = NULL;
	SDL_Surface *sf = NULL;
	SDL_Texture *tex = NULL;
	int w, h, x, y;
	bool turned;

	if (!f) return NULL;
	if (fread(hdr, 1, sizeof hdr, f) != sizeof hdr || memcmp(hdr, PORT_MENU_MAGIC, 4)) goto done;
	w = hdr[4] | hdr[5] << 8;
	h = hdr[6] | hdr[7] << 8;
	if (w != panel_w || h != panel_h) {
		fprintf(stderr, "port menu: the still is %dx%d, the panel %dx%d; none\n", w, h, panel_w, panel_h);
		goto done;
	}
	turned = panel_turn != 0;
	if (!(in = malloc((size_t)w * h * 4)) || fread(in, 4, (size_t)w * h, f) != (size_t)w * h) goto done;
	if (!(sf = SDL_CreateRGBSurfaceWithFormat(0, turned ? h : w, turned ? w : h, 32,
	                                           SDL_PIXELFORMAT_ARGB8888)))
		goto done;
	for (y = 0; y < sf->h; y++) {
		uint32_t *row = (uint32_t *)((uint8_t *)sf->pixels + (size_t)y * sf->pitch);

		for (x = 0; x < sf->w; x++)
			row[x] = 0xFF000000u | (turned ? in[(size_t)(sf->w - 1 - x) * w + y]
			                               : in[(size_t)y * w + x]);
	}
	tex = SDL_CreateTextureFromSurface(ren, sf);
done:
	if (sf) SDL_FreeSurface(sf);
	free(in);
	fclose(f);
	return tex;
}

/* The thread that draws, the one plat_video_init ran on: the black frame
 * before the light goes off (plat_backlight) is drawn from it alone, since
 * the watchdog turns the light off from a thread of its own */
static pthread_t video_thread;
static bool      video_thread_known;

bool plat_video_init(void)
{
	SDL_DisplayMode mode;
	SDL_SysWMinfo info;
	SDL_RendererInfo ri;

	video_thread = pthread_self();
	video_thread_known = true;

	/* Linear, so the scale from the canvas to the panel (1024x768 to 640x480)
	 * is smooth rather than dropping every third line. */
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
	SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
	/* Batched, as SDL batches when no driver is named: naming one turns it
	 * off (SDL_CreateRenderer, for a program that may call GL itself, which
	 * this one never does). Unbatched, every SDL call was its own GL draw,
	 * set up and flushed on its own: each one-unit row of a rounded corner,
	 * each glyph. Batched, a run of fills or of one texture's copies is one
	 * draw, and the same pixels come out. */
	SDL_SetHint(SDL_HINT_RENDER_BATCHING, "1");
	/* The boot animation holds the display until the first present; see
	 * take_from_splash. */
	SDL_SetHint(SDL_HINT_KMSDRM_REQUIRE_DRM_MASTER, "0");
	if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
		fprintf(stderr, "video init: %s\n", SDL_GetError());
		return false;
	}
	if (SDL_GetDesktopDisplayMode(0, &mode) != 0) {
		fprintf(stderr, "display mode: %s\n", SDL_GetError());
		return false;
	}
	/* The window's GL is OpenGL ES 2.0's, the renderer's (opengles2, above),
	 * from the window's first load of it. SDL's KMSDRM loads the GL library
	 * when it makes the window, for the context SDL is asked for, which is
	 * desktop OpenGL 2.1 where SDL2 is built with OpenGL (plastron's, for the
	 * ports) and the system has a library for it (libglvnd's libOpenGL): the
	 * GLES2 renderer would then take the window down with its GBM device and
	 * make it again, for an ES context. Where the system has no desktop GL,
	 * SDL fell back to ES 2.0 itself, as ZyperOS always started. */
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	panel_w = mode.w;
	panel_h = mode.h;
	panel_turn = panel_h > panel_w ? -90 : 0;
	{
		/* The panel as it is seen, landscape, and the canvas on it */
		const int sw = panel_turn ? panel_h : panel_w, sh = panel_turn ? panel_w : panel_h;
		const canvasfit_box b = canvasfit_place((canvasfit_size){ ZYPEROS_SCREEN_W, ZYPEROS_SCREEN_H },
		                                        sw, sh);

		pic = (SDL_Rect){ (panel_w - b.w) / 2, (panel_h - b.h) / 2, b.w, b.h };
		fprintf(stderr, "video: the %dx%d canvas on the %dx%d panel at %dx%d\n", ZYPEROS_SCREEN_W,
		        ZYPEROS_SCREEN_H, sw, sh, b.w, b.h);
	}
	win = SDL_CreateWindow("ZyperOS", 0, 0, panel_w, panel_h,
	                       SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_SHOWN);
	if (!win) {
		fprintf(stderr, "window: %s\n", SDL_GetError());
		return false;
	}
	/* KMS draws a pointer unless told not to. */
	SDL_ShowCursor(SDL_DISABLE);
	ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (!ren) {
		fprintf(stderr, "renderer: %s\n", SDL_GetError());
		return false;
	}
	screen_tex = SDL_CreateTexture(ren, PLAT_TARGET_FORMAT, SDL_TEXTUREACCESS_TARGET,
	                               ZYPEROS_SCREEN_W, ZYPEROS_SCREEN_H);
	if (!screen_tex) {
		fprintf(stderr, "screen texture: %s\n", SDL_GetError());
		return false;
	}
	/* Onto the panel opaque, whatever its alpha says (show_screen); a
	 * video's frame alone goes over its picture blended */
	SDL_SetTextureBlendMode(screen_tex, SDL_BLENDMODE_NONE);
	SDL_SetRenderTarget(ren, screen_tex);
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

	SDL_VERSION(&info.version);
	if (SDL_GetWindowWMInfo(win, &info) && info.subsystem == SDL_SYSWM_KMSDRM)
		drm_fd = info.info.kmsdrm.drm_fd;
	else
		fprintf(stderr, "video: no DRM handle; games cannot take the display\n");
	/* The panel's CRTC, while the splash still shows on it: the one SDL
	 * picked, for lighting it again after a game that crashed */
	if (drm_fd >= 0 && displayback_find(drm_fd, &px_panel) != 0)
		fprintf(stderr, "video: found no connected panel; after a game that crashes "
		        "the screen may stay dark\n");
	/* Again after a game in its own process (src/launch_screen.c's fallback,
	 * when the resident refused the game or died in it): no splash holds the
	 * display now, so it is this process's at once, with the table the
	 * backlight's value asks for - which that game's Diatom may have left
	 * at another rung's. Without this the launcher's steps set no table
	 * until the next game in the resident. */
	if (video_shown && drm_fd >= 0 && ioctl(drm_fd, PX_DRM_IOCTL_SET_MASTER, 0) == 0) {
		display_held = true;
		display_gamma("taking the display back after a game in its own process");
	}

	if (SDL_GetRendererInfo(ren, &ri) == 0)
		fprintf(stderr, "renderer: %s, driver: %s, vsync %s, panel %dx%d\n",
		        ri.name, SDL_GetCurrentVideoDriver(),
		        (ri.flags & SDL_RENDERER_PRESENTVSYNC) ? "granted" : "DECLINED (requested)",
		        panel_w, panel_h);
	return true;
}

void plat_video_quit(void)
{
	if (screen_tex) { SDL_DestroyTexture(screen_tex); screen_tex = NULL; }
	plat_osd_forget();
	sfx_forget();
	if (ren) { SDL_DestroyRenderer(ren); ren = NULL; }
	if (win) { SDL_DestroyWindow(win); win = NULL; }
	drm_fd = -1;
	display_held = false;
	/* The black picture was made on SDL's DRM file, which closes here and
	 * takes it with it */
	memset(&px_panel, 0, sizeof px_panel);
	display_lost = false;
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

/* Diatom draws on the panel itself: the launcher waits as long as it likes */
unsigned device_game_wait(unsigned ms) { return ms; }

/* Diatom is about to present: it cannot while this process holds master, nor
 * while the boot splash does. Before this process's first present the splash
 * may still be playing - a start straight back into a game sends the game
 * before the launcher has drawn anything - and it lets go of master only when
 * told. So it is told here as the first present tells it, and the game goes
 * once it has let go (displayback_give). Without it Diatom's every frame was
 * refused until the launcher's wait for the display back after PAUSED had run
 * out, a second, and the in-game menu's first present told the splash: the
 * first picture 1.3 s late (my R36S on 1.1.1-rc.10, 3.48 s; the Pixel 2 the
 * same). */
void device_display_release(void)
{
	int err = 0;
	int took = displayback_give(&px_splash, drm_fd, g_port_menu ? NULL : tell_splash,
	                            SPLASH_TAKE_MS, &err);

	if (took >= 0)
		fprintf(stderr, "video: took the display from the splash in %d ms, for a game "
		        "before the first frame\n", took);
	else if (took == -1)
		fprintf(stderr, "video: the splash kept the display past %d ms (%s); the game "
		        "shows once it lets go\n", SPLASH_TAKE_MS, strerror(err));
	display_held = false;
}

/* Diatom has given the display back (it drops master before PAUSED and EXIT),
 * and the next plat_present flips onto the CRTC Diatom left lit. Or the game
 * crashed: Diatom said EXIT from its signal handler and holds master until it
 * has died, and its picture goes off the panel as it does (src/displayback.h).
 * Asked for for a second, which a dying process needs only a few ms of; past
 * that, at each frame (plat_present).
 *
 * Asked for only once, as it first was, a crash's refusal stood: every flip
 * after it was refused, and the shelf never reached the panel until the
 * launcher was started again (LocoRoco in PPSSPP, 2026-11-13). */
#define TAKE_BACK_MS 1000

void device_display_take(void)
{
	Uint32 t0 = SDL_GetTicks();
	int err = 0;

	if (drm_fd < 0) return;
	display_lost = !take_back(TAKE_BACK_MS, &err);
	if (display_lost) {
		display_lost_at = t0;
		fprintf(stderr, "video: could not take the display back in %d ms (%s); "
		        "trying again at each frame\n", TAKE_BACK_MS, strerror(err));
	}
}

/* ---- input ----------------------------------------------------------------- */

#define BITS_PER_LONG   (8 * (int)sizeof(long))
#define NLONGS(max)     (((max) + BITS_PER_LONG) / BITS_PER_LONG)
#define BIT_IS_SET(a,b) (((a)[(b) / BITS_PER_LONG] >> ((b) % BITS_PER_LONG)) & 1UL)

static int fd_pad = -1;     /* "gkd_pixel2_joypad": the face, d-pad, shoulders, FUNCTION */
static int pad_node = -1;   /* its N in /dev/input/eventN, for the motor (plat_rumble_buzz) */
/* The motor: the pad's own force feedback where the pad has it (the Pixel
 * 2's joypad driver runs PWM0), else a force-feedback device of its own
 * (the Smart Pro S's pwm-vibrator, whose pad is sppad's): its N, -1 for
 * none. Found by what the nodes report, as the rest */
static int motor_node = -1;
static int fd_keys = -1;    /* "gpio-keys": volume */
static int fd_power = -1;   /* "rk805 pwrkey" */
static int jack_fd = -1;    /* "rk817_int Headphones": the jack switch, for the settings */
static int mute_fd = -1;    /* the FN switch's node, where RK_FN_SW names one */
static int dbg_input;
/* The pad's sticks, where its profile has them (the R36S's): each axis
 * its profile reads, with its range and flat as the kernel gives them, told
 * to the engine (src/inengine.h), which makes their pushes buttons. The
 * Pixel 2 has none, and nothing is read. */
static void stick_probe(void)
{
	unsigned long abs[NLONGS(ABS_MAX)];
	struct input_absinfo ai;
	int code;

	memset(abs, 0, sizeof abs);
	if (fd_pad < 0 || ioctl(fd_pad, EVIOCGBIT(EV_ABS, sizeof abs), abs) < 0) return;
	for (code = 0; code <= ABS_MAX; code++) {
		if (!plat_in_wants_axis(code)) continue;
		if (!BIT_IS_SET(abs, code) || ioctl(fd_pad, EVIOCGABS(code), &ai) < 0) {
			fprintf(stderr, "input: no axis %d on the pad\n", code);
			continue;
		}
		plat_in_axis(code, ai.value, ai.minimum, ai.maximum, ai.flat);
		fprintf(stderr, "input: axis %d %d..%d, flat %d\n", code, ai.minimum, ai.maximum, ai.flat);
	}
}

/* Every input device this file wants, found by what each reports, not by
 * number: there is no udev here, and enumeration order is not a promise.
 *
 * In one pass, keeping every node it wants and closing only the ones it does
 * not. Closing an evdev descriptor waits out an RCU grace period in the kernel
 * (evdev_detach_client), 10 to 50 ms each on this device while the boot is
 * busy, and the scan this replaced - one per device, closing every node it
 * passed over - spent about 190 ms of the boot in close(), measured
 * 2026-10-02. On this device every node is one of the four, so none is
 * closed at all. */
static void input_scan(void)
{
	unsigned long keys[NLONGS(KEY_MAX)], sw[NLONGS(SW_MAX)], ff[NLONGS(FF_MAX)];
	char path[32];
	int i, fd, ff_node = -1;

	for (i = 0; i < 32; i++) {
		bool kept = true;

		snprintf(path, sizeof path, "/dev/input/event%d", i);
		if ((fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC)) < 0) continue;
		memset(keys, 0, sizeof keys);
		memset(sw, 0, sizeof sw);
		memset(ff, 0, sizeof ff);
		ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
		ioctl(fd, EVIOCGBIT(EV_SW, sizeof sw), sw);
		ioctl(fd, EVIOCGBIT(EV_FF, sizeof ff), ff);
		/* Not the pad portkeys gives your PICO-8 while it holds the
		 * joypad (tools/pkvpad.h, "ZyperOS pad for PICO-8"), which is
		 * there while the in-game menu over PICO-8 runs: its devices are
		 * named so, and the joypad is the menu's then */
		if (BIT_IS_SET(keys, BTN_SOUTH)) {
			char name[64] = "";

			ioctl(fd, EVIOCGNAME(sizeof name), name);
			if (!strncmp(name, "ZyperOS ", 8)) keys[BTN_SOUTH / BITS_PER_LONG] &= ~(1UL << (BTN_SOUTH % BITS_PER_LONG));
		}
		if      (fd_pad < 0   && BIT_IS_SET(keys, BTN_SOUTH)) {
			fd_pad = fd;
			pad_node = i;
			stick_probe();
			if (BIT_IS_SET(ff, FF_RUMBLE)) motor_node = i;
		}
		else if (fd_keys < 0  && BIT_IS_SET(keys, KEY_VOLUMEUP))        fd_keys = fd;
		else if (fd_power < 0 && BIT_IS_SET(keys, KEY_POWER))           fd_power = fd;
		else if (RK_JACK && jack_fd < 0 && BIT_IS_SET(sw, SW_HEADPHONE_INSERT)) jack_fd = fd;
		else if (RK_FN_SW >= 0 && mute_fd < 0 && BIT_IS_SET(sw, RK_FN_SW >= 0 ? RK_FN_SW : 0)) mute_fd = fd;
		else kept = false;
		if (!kept && ff_node < 0 && BIT_IS_SET(ff, FF_RUMBLE)) ff_node = i;
		if (!kept) close(fd);
	}
	/* The joypad's own motor, which a profile with none may still have (an
	 * R36S with one added: plat_has_rumble), before any other device's */
	plat_motor_found(motor_node >= 0 && motor_node == pad_node);
	if (motor_node < 0) motor_node = ff_node;
}

bool plat_input_init(void)
{
	char marker[512];

	snprintf(marker, sizeof marker, "%s/.input_debug", P_ROOT);
	dbg_input = getenv("ZYPEROS_INPUT_DEBUG") != NULL || access(marker, F_OK) == 0;
	if (fd_pad < 0 || fd_keys < 0 || fd_power < 0) input_scan();
	if (fd_pad < 0)   fprintf(stderr, "input: no gamepad found\n");
	if (fd_keys < 0)  fprintf(stderr, "input: no volume keys found\n");
	if (fd_power < 0) fprintf(stderr, "input: no power key found\n");
	return true;
}

static void drain(int fd)
{
	struct input_event ev;

	while (fd >= 0 && read(fd, &ev, sizeof ev) == (ssize_t)sizeof ev) { }
}

/* Throw away everything that queued up while a game owned the screen. */
void plat_input_flush(void)
{
	SDL_Event e;

	SDL_PumpEvents();
	while (SDL_PollEvent(&e)) { }
	drain(fd_pad);
	drain(fd_keys);
	drain(fd_power);
	plat_menu_forget();
}

/* No wait here, unlike the Brick: the keys are read straight from the kernel,
 * with no daemon or joystick layer coming up in bursts, so whatever the boot
 * produced is already queued and emptying the queues is enough. Measured
 * 2026-10-02: the Brick's 350 ms caught nothing here, power-button boots
 * included. */
void plat_input_settle(in_state *st)
{
	plat_input_flush();
	memset(st, 0, sizeof *st);
}

/* The descriptors stay open: they are display-independent. */
void plat_input_quit(void) { }

/* No hold: portkeys empties the stopped port's input queues after the menu
 * over it, this kernel having pidfds (tools/portkeys.c, port_input_flush) */
void plat_input_alone(void) { }

/* ---------- the motor: a step's buzz -------------------------------------- */

/* The motor's node, opened to write: the joypad's force feedback (PWM0, the
 * joypad driver's; diatom/port/rumble_evdev.c says how), or the motor's own
 * device (motor_node). Opened at the first buzz and kept, so a step costs
 * one upload and one write, never an open or a close (a close waits out an
 * RCU grace period, input_scan). Our effect is ours alone: Diatom's, on its
 * own descriptor, plays beside it, held still while its game is paused. */
static int rumble_fd = -1;
static int rumble_id = -1;

bool plat_rumble_buzz(float scale, int ms)
{
	struct ff_effect e;
	struct input_event ev;
	uint16_t v;
	char path[32];

	if (scale <= 0.0f || ms <= 0) return true;      /* Off: nothing to feel */
	if (rumble_fd < 0) {
		if (motor_node < 0) return false;
		snprintf(path, sizeof path, "/dev/input/event%d", motor_node);
		if ((rumble_fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC)) < 0) {
			fprintf(stderr, "rumble: %s: %s\n", path, strerror(errno));
			return false;
		}
	}
	v = scale >= 1.0f ? 0xFFFF : (uint16_t)((float)0xFFFF * scale + 0.5f);
	memset(&e, 0, sizeof e);
	e.type = FF_RUMBLE;
	e.id = (int16_t)rumble_id;
	/* The driver runs the motor from the strong one; both, as SDL sends */
	e.u.rumble.strong_magnitude = v;
	e.u.rumble.weak_magnitude = v;
	/* ff-memless ends it after this long and tells the driver 0: a buzz
	 * stops itself, whatever the launcher does next */
	e.replay.length = (uint16_t)(ms > 2000 ? 2000 : ms);
	if (ioctl(rumble_fd, EVIOCSFF, &e) < 0) {
		fprintf(stderr, "rumble: upload: %s\n", strerror(errno));
		rumble_id = -1;
		return false;
	}
	rumble_id = e.id;
	memset(&ev, 0, sizeof ev);
	ev.type = EV_FF;
	ev.code = (uint16_t)rumble_id;
	ev.value = 1;
	return write(rumble_fd, &ev, sizeof ev) == (ssize_t)sizeof ev;
}

/* The lights on the side are plastron's gauge's: the launcher only signals it,
 * SIGUSR1 to flash the level and SIGHUP to read MENU > Side Lights again. */
static void signal_gauge(int sig)
{
	DIR *d = opendir("/proc");
	struct dirent *e;

	if (!d) return;
	while ((e = readdir(d))) {
		char path[48], comm[32];
		ssize_t n;
		int fd;

		if (e->d_name[0] < '1' || e->d_name[0] > '9') continue;
		snprintf(path, sizeof path, "/proc/%.16s/comm", e->d_name);
		if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) continue;
		n = read(fd, comm, sizeof comm - 1);
		close(fd);
		if (n <= 0) continue;
		comm[n] = '\0';
		if (!strcmp(comm, "gauge\n")) {
			kill((pid_t)atoi(e->d_name), sig);
			break;
		}
	}
	closedir(d);
}

/* L2 and R2 together flash the battery level on the side lights, where the
 * profile says so (battery_chord: the Pixel 2's); the engine says when.
 * Seen here only outside a game, since in one Diatom has the pad (and on
 * GBA they are mGBA's turbo shoulders), and what a game left queued is
 * thrown away unread. */
static void ask_gauge(void) { signal_gauge(SIGUSR1); }

static void poll_fd(int fd, in_state *st)
{
	struct input_event ev;

	while (fd >= 0 && read(fd, &ev, sizeof ev) == (ssize_t)sizeof ev) {
		if (ev.type == EV_ABS && fd == fd_pad) {
			plat_in_abs(ev.code, ev.value);
		} else if (ev.type == EV_SYN && ev.code == SYN_REPORT) {
			plat_in_sync(st);
		} else if (ev.type == EV_KEY) {
			if (dbg_input) fprintf(stderr, "[in] code=%d val=%d\n", ev.code, ev.value);
			plat_in_key(st, ev.code, ev.value);
		}
	}
	/* The sticks taken as a whole at each read, a report cut short too */
	plat_in_sync(st);
}

void plat_input_wait(unsigned ms)
{
	struct pollfd p[3];
	nfds_t n = 0;

	if (fd_pad >= 0)   p[n++] = (struct pollfd){ .fd = fd_pad,   .events = POLLIN };
	if (fd_keys >= 0)  p[n++] = (struct pollfd){ .fd = fd_keys,  .events = POLLIN };
	if (fd_power >= 0) p[n++] = (struct pollfd){ .fd = fd_power, .events = POLLIN };
	/* POWER held in Hold mode: woken for the pill's next segment and the
	 * hold's end, which no event marks; and the work behind every screen
	 * (the downloads' lanes, plat_on_input_wait) has its step */
	wdog_feed();
	ms = plat_input_wait_hook(plat_power_wait(ms));
	if (!n) { SDL_Delay(ms); return; }
	/* A signal ends it early too, which is what a stop should do */
	poll(p, n, (int)ms);
}

static void backlight_watch(void);

void plat_input_poll(in_state *st)
{
	SDL_Event e;

	wdog_feed();
	backlight_watch();
	memset(st->pressed, 0, sizeof st->pressed);
	st->presses = 0;
	st->power_tap = false;
	if (plat_terminating()) st->quit_requested = true;
	plat_in_battery(ask_gauge);
	plat_in_begin(st);
	/* Whoever pumps input owns the volume; see the Brick's file. */
	plat_audio_jack_poll();
#if RK_FN_SW >= 0
	/* And the FN switch, for the same reason and on the same frame: its job
	 * (src/fnswitch.h), the mute among them, which is plat_mute_poll's */
	fns_poll(true);
#endif
	while (SDL_PollEvent(&e))
		if (e.type == SDL_QUIT) st->quit_requested = true;
	poll_fd(fd_pad, st);
	poll_fd(fd_keys, st);
	poll_fd(fd_power, st);
	plat_power_poll(st);
	plat_menu_after(st);
}

/* The turn-off from the power key's queue, while a game or a program owns the
 * screen: a press, or a hold done, as MENU > Power Button says
 * (src/powerhold.h), on the same state as the screens' input, so a hold
 * begun on one side ends on the other */
bool device_power_pressed(void)
{
	struct input_event ev;
	bool pressed = false;

	while (fd_power >= 0 && read(fd_power, &ev, sizeof ev) == (ssize_t)sizeof ev)
		if (ev.type == EV_KEY && ie_code(plat_profile(), ev.code) == IN_POWER && ev.value != 2 &&
		    plat_power_event(ev.value == 1))
			pressed = true;
	return plat_power_due() || pressed;
}

/* ---- volume and brightness ------------------------------------------------- */

/* The codec's controls by ioctl on /dev/snd/controlC0, the kernel's struct
 * vendored as the Brick's file does it (see there for why). */
struct px_ctl_elem_id {
	unsigned int  numid;
	int           iface;
	unsigned int  device;
	unsigned int  subdevice;
	unsigned char name[44];
	unsigned int  index;
};
struct px_aes_iec958 {
	unsigned char status[24], subcode[147], pad, dig_subframe[4];
};
struct px_ctl_elem_value {
	struct px_ctl_elem_id id;
	unsigned int indirect: 1;
	union {
		union { long value[128]; long *value_ptr; } integer;
		union { long long value[64]; long long *value_ptr; } integer64;
		union { unsigned int item[128]; unsigned int *item_ptr; } enumerated;
		union { unsigned char data[512]; unsigned char *data_ptr; } bytes;
		struct px_aes_iec958 iec958;
	} value;
	unsigned char reserved[128];
};
#define PX_CTL_ELEM_WRITE _IOWR('U', 0x13, struct px_ctl_elem_value)

/* And for making a control: the integer case of the info struct, its union at
 * full size for the same reason, and the TLV header alone, since the request
 * number holds the header's size and not the data's. */
struct px_ctl_elem_info {
	struct px_ctl_elem_id id;
	int           type;
	unsigned int  access;
	unsigned int  count;
	int           owner;
	union {
		struct { long min, max, step; } integer;
		unsigned char reserved[128];
	} value;
	unsigned char reserved[64];
};
struct px_ctl_tlv {
	unsigned int numid;
	unsigned int length;
	unsigned int tlv[];
};
#define PX_CTL_ELEM_INFO  _IOWR('U', 0x11, struct px_ctl_elem_info)
#define PX_CTL_ELEM_ADD   _IOWR('U', 0x17, struct px_ctl_elem_info)
#define PX_CTL_TLV_WRITE  _IOWR('U', 0x1b, struct px_ctl_tlv)
#define PX_CTL_ELEM_UNLOCK _IOW('U', 0x15, struct px_ctl_elem_id)

/* The levels' numbers - the codec's windows, the DAC's, the backlight's
 * rungs - and why each is what it is: src/device/pixel2_levels.h, shared with
 * tools/portkeys.c, which keeps these keys while a port runs, or the one
 * RK_LEVELS_H names (above) */
#include RK_LEVELS_H
#include "pixel2_backlight.h"
_Static_assert(VOL_MAX == PLAT_VOL_MAX, "the levels header vs PLAT_VOL_MAX");
_Static_assert(BRIGHT_MAX == PLAT_BRIGHT_MAX, "bright_ladder vs PLAT_BRIGHT_MAX");

/* The backlight's files, its level kept while off, and the lock the
 * watchdog's thread shares (plat_backlight, below) */
static px2bl           backlight = PX2BL_INIT(RK_BACKLIGHT_DIR);
static pthread_mutex_t backlight_mx = PTHREAD_MUTEX_INITIALIZER;

static unsigned backlight_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (unsigned)(t.tv_sec * 1000u + t.tv_nsec / 1000000);
}

static int backlight_level_now(void)
{
	int raw;

	pthread_mutex_lock(&backlight_mx);
	raw = px2bl_level_now(&backlight);
	pthread_mutex_unlock(&backlight_mx);
	return raw;
}

static void backlight_level(int raw)
{
	pthread_mutex_lock(&backlight_mx);
	px2bl_level(&backlight, raw);
	pthread_mutex_unlock(&backlight_mx);
}

/* The light, while off: what its files read (px2bl_watch), from each look at
 * the buttons */
static void backlight_watch(void)
{
	pthread_mutex_lock(&backlight_mx);
	px2bl_watch(&backlight, backlight_ms(), stderr);
	pthread_mutex_unlock(&backlight_mx);
}

static int mixer_fd = -1;
static int cur_vol = -1, cur_bright = -1;
static int jack_was = -1;

static void write_file(const char *path, const char *text)
{
	int fd = open(path, O_WRONLY | O_CLOEXEC);

	if (fd < 0) return;
	if (write(fd, text, strlen(text)) < 0) { /* best effort */ }
	close(fd);
}

static int read_int(const char *path)
{
	char buf[16];

	return file_head(path, buf, sizeof buf) > 0 ? atoi(buf) : -1;
}

/* Found by input_scan with the buttons, which plat_input_init runs first. */
static void jack_open(void)
{
	if (!RK_JACK) return;
	if (jack_fd < 0) input_scan();
	if (jack_fd < 0) fprintf(stderr, "settings: no headphone jack input node\n");
}

static int jack_present(void)
{
	unsigned long bits[NLONGS(SW_MAX)];

	if (jack_fd < 0) return 0;
	memset(bits, 0, sizeof bits);
	if (ioctl(jack_fd, EVIOCGSW(sizeof bits), bits) < 0) return 0;
	return BIT_IS_SET(bits, SW_HEADPHONE_INSERT) ? 1 : 0;
}

static void ctl_write(const char *name, long raw)
{
	struct px_ctl_elem_value c;

	if (mixer_fd < 0) return;
	memset(&c, 0, sizeof c);
	c.id.iface = 2;                                 /* SNDRV_CTL_ELEM_IFACE_MIXER */
	snprintf((char *)c.id.name, sizeof c.id.name, "%s", name);
	/* Both channels: one written alone reads as a balance problem. */
	c.value.integer.value[0] = raw;
	c.value.integer.value[1] = raw;
	if (ioctl(mixer_fd, PX_CTL_ELEM_WRITE, &c) < 0)
		fprintf(stderr, "settings: mixer rejected '%s' = %ld\n", name, raw);
}

#if RK_FN_SW >= 0
static int muted = -1;      /* the FN switch's Mute: 1 muted, 0 not, -1 not read yet */
#endif

static void apply_volume(int v)
{
	int hp = jack_present();
#if RK_FN_SW >= 0
	/* The switch cuts as level 0 does, on every route that applies a
	 * level, as the Brick's does (src/device/brick.c, apply_volume) */
	long raw = px2_gain_raw(muted == 1 ? 0 : v, hp);
#else
	long raw = px2_gain_raw(v, hp);
#endif

	jack_was = hp;
	cur_vol = v;
	ctl_write(GAIN_CTL, raw);
	ctl_write(USB_CTL, px2_usb_raw(v));
}

/* alsa-lib makes the USB control itself the first time something plays
 * through a DAC, at 0 dB, the loudest there is. Made here first, before MP4
 * or a game can play, it is kept as it is, at the player's level. It has to
 * be the shape alsa-lib checks for, or it is replaced: two channels, 0-255,
 * and a dB scale. A control added by hand stays until the next boot, so a
 * restart finds it there. */
static void usb_volume_create(void)
{
	struct px_ctl_elem_info info;
	unsigned int tlv[6];

	if (mixer_fd < 0) return;
	memset(&info, 0, sizeof info);
	info.id.iface = 2;                              /* SNDRV_CTL_ELEM_IFACE_MIXER */
	snprintf((char *)info.id.name, sizeof info.id.name, "%s", USB_CTL);
	if (ioctl(mixer_fd, PX_CTL_ELEM_INFO, &info) == 0) return;
	info.type   = 2;                                /* SNDRV_CTL_ELEM_TYPE_INTEGER */
	info.access = 0x3 | 0x20;                       /* READWRITE, TLV_WRITE */
	info.count  = 2;
	info.owner  = 1;                                /* one element, on adding */
	info.value.integer.max = USB_RAW_MAX;
	if (ioctl(mixer_fd, PX_CTL_ELEM_ADD, &info) < 0) {
		fprintf(stderr, "settings: could not add '%s'\n", USB_CTL);
		return;
	}
	tlv[0] = info.id.numid;
	tlv[1] = 4 * sizeof tlv[0];
	tlv[2] = 1;                                     /* SNDRV_CTL_TLVT_DB_SCALE */
	tlv[3] = 2 * sizeof tlv[0];
	tlv[4] = (unsigned int)USB_DB_MIN;
	tlv[5] = USB_DB_STEP;
	if (ioctl(mixer_fd, PX_CTL_TLV_WRITE, tlv) < 0)
		fprintf(stderr, "settings: no dB scale for '%s'\n", USB_CTL);
	/* The kernel locks a control added by hand to whoever added it, for as
	 * long as they hold the card open, and this holds it open for good: a
	 * game's volume presses, written by Diatom, were refused until the menu
	 * had the launcher write the level (seen 2026-10-05). */
	if (ioctl(mixer_fd, PX_CTL_ELEM_UNLOCK, &info.id) < 0)
		fprintf(stderr, "settings: could not unlock '%s'\n", USB_CTL);
	/* Added at 0, silence: the middle until a level is known. */
	ctl_write(USB_CTL, px2_usb_raw(VOL_MAX / 2));
}

/* MENU > Display > Screen Colors as the table carries them (panelgamma.h),
 * Standard until plat_settings_init reads the saved ones */
static panelgamma_color screen_color;

/* The table for the backlight's value now and the Screen Colors
 * (panelgamma.h): the dimming one at 9 and 13, none from 17 up in Standard.
 * Only while this process holds the display - at the start the splash still
 * does, and take_from_splash sets it then. */
static void display_gamma(const char *when)
{
	int raw, n;

	if (drm_fd < 0 || !display_held || (raw = backlight_level_now()) < 0) return;
	n = panelgamma_apply_color(drm_fd, raw, &screen_color);
	if (n > 0)
		fprintf(stderr, "video: the display's gamma table set for brightness %d, %s\n",
		        raw, when);
	else if (n < 0)
		fprintf(stderr, "video: could not set the display's gamma table for brightness %d, "
		        "%s\n", raw, when);
}

/* The kept colors (night 0) and Night Mode as kept, with its nights about
 * now (src/nightmode.h): what the file says. Night Warmth's list shows its
 * cursor's warmth meanwhile (night_preview), which nothing else sees. */
static panelgamma_color screen_kept;
static night_cfg        night_kept;
static panelgamma_night night_sched;
static int              night_preview;
static time_t           night_looked, night_planned;

/* The colors and Night Mode for the other two writers, Diatom and portkeys,
 * which read the file each time they take the display (panelgamma.h), and
 * look at the nights in it once a second: the kept ones only, never a
 * preview */
static void screen_colors_share(void)
{
	if (panelgamma_screen_write(PANELGAMMA_COLOR_FILE, &screen_kept, &night_sched) != 0)
		fprintf(stderr, "settings: could not write %s\n", PANELGAMMA_COLOR_FILE);
}

/* The warmth on the display at `now`: the list's cursor's, or the kept
 * Night Mode's */
static int night_now(time_t now)
{
	return night_preview > 0 ? night_preview : night_preview < 0 ? 0
	     : panelgamma_night_at(&night_sched, (long long)now);
}

/* Night Mode's nights about `now` in this zone, and the file written again
 * when they are not the ones it has (or always, with `force`) */
static void night_plan(time_t now, bool force)
{
	panelgamma_night s;

	night_schedule(&night_kept, now, &s);
	night_planned = now;
	if (!force && !memcmp(&s, &night_sched, sizeof s)) return;
	night_sched = s;
	screen_colors_share();
}

/* Saturation: the BCSH block's knob on each of the PX30's two display
 * controllers (plastron's kernel patch 9-px2-px30-vop-bcsh-saturation),
 * 256 the picture as drawn: 5% a step, 128 (half) at -10 to 384 (one and a
 * half) at +10. The panel's is the VOP-B; the VOP-L, where it is bound (not
 * on the Pixel 2, seen 2026-11-16), takes the same value in its own units.
 * Kept by the kernel for every program after. A register write: no blink. */
#define SCREEN_SATURATION_FILE "/sys/devices/platform/ff460000.vop/saturation"
#define SCREEN_SATURATION_LIT  "/sys/devices/platform/ff470000.vop/saturation"
static int screen_saturation_on = 0;   /* the step on the knob now */

bool plat_screen_saturation_here(void)
{
	return access(SCREEN_SATURATION_FILE, W_OK) == 0;
}

static void screen_saturation_apply(int step)
{
	char text[8];

	step = clampi(step, -SCREEN_COLORS_RANGE, SCREEN_COLORS_RANGE);
	if (step == screen_saturation_on || access(SCREEN_SATURATION_FILE, W_OK) != 0) return;
	snprintf(text, sizeof text, "%d\n", 256 + 256 * 5 * step / 100);
	write_file(SCREEN_SATURATION_FILE, text);
	write_file(SCREEN_SATURATION_LIT, text);
	screen_saturation_on = step;
}

/* The table wanted, and when one was last loaded: a load waits out
 * SCREEN_COLORS_GAP_MS after the last (platform.h) */
static panelgamma_color screen_want;
static bool screen_held;
static Uint32 screen_loaded_at;

static void screen_colors_load(void)
{
	screen_color = screen_want;
	screen_held = false;
	screen_loaded_at = SDL_GetTicks();
	display_gamma("Screen Colors");
}

void plat_screen_colors_tick(bool now)
{
	if (screen_held && (now || SDL_GetTicks() - screen_loaded_at >= SCREEN_COLORS_GAP_MS))
		screen_colors_load();
}

void plat_screen_colors(const screen_colors *c, bool keep)
{
	panelgamma_color want = { c->temp, c->tint, c->contrast, c->gamma, 0, 0 };

	panelgamma_color_clamp(&want);
	if (keep) {
		screen_kept = want;
		screen_colors_share();
	}
	screen_saturation_apply(c->saturation);
	want.night = night_now(time(NULL));
	want.lift = screen_want.lift;   /* the brightness boost's, kept across */
	screen_want = want;
	screen_held = memcmp(&want, &screen_color, sizeof want) != 0;
	plat_screen_colors_tick(false);
}

/* The brightness boost's lift (src/levels.c, DESIGN.md 11.6): on the
 * display's table with the player's colors, at once - the step's one-frame
 * blink on the Pixel 2, none on the Brick, whose table loads at vblank */
void plat_brightness_lift(int lift)
{
	if (lift < 0) lift = 0;
	if (lift > PANELGAMMA_LIFT_MAX) lift = PANELGAMMA_LIFT_MAX;
	if (screen_want.lift == lift) return;
	screen_want.lift = lift;
	screen_held = memcmp(&screen_want, &screen_color, sizeof screen_want) != 0;
	plat_screen_colors_tick(true);
}

/* The warmth wanted now on the display, loaded at once (`at_once`: a kept
 * change, or the hour) or after the gap (the list's cursor running) */
static void night_want(bool at_once)
{
	screen_want.night = night_now(time(NULL));
	screen_held = memcmp(&screen_want, &screen_color, sizeof screen_want) != 0;
	plat_screen_colors_tick(at_once);
}

void plat_night(const struct night_cfg *n)
{
	night_kept = *n;
	night_cfg_clamp(&night_kept);
	night_preview = 0;
	night_plan(time(NULL), true);
	night_want(true);
	fprintf(stderr, "night: Night Mode %s, warmth %d, %02d:%02d to %02d:%02d\n",
	        night_mode_id(night_kept.mode), night_kept.warmth, night_kept.from / 60,
	        night_kept.from % 60, night_kept.until / 60, night_kept.until % 60);
}

void plat_night_preview(int warmth)
{
	night_preview = warmth < 0 ? -1 : warmth > PANELGAMMA_NIGHT_MAX ? PANELGAMMA_NIGHT_MAX : warmth;
	night_want(false);
}

bool plat_night_tick(void)
{
	time_t now = time(NULL);
	int w;

	if (now == night_looked) return false;
	night_looked = now;
	/* The nights again each minute, at once when the clock went back or
	 * the first night in the file ended: a zone chosen in Date & Time, the
	 * time set by hand, and the next night written for the other two */
	if (now - night_planned >= 60 || now < night_planned ||
	    (night_sched.n > 0 && (long long)now >= night_sched.until[0]))
		night_plan(now, false);
	w = night_now(now);
	if (w == screen_want.night) return false;
	night_want(true);
	fprintf(stderr, "night: Night Mode %s\n", w ? "on" : "off");
	return true;
}

static void apply_brightness(int b)
{
	cur_bright = b;
	backlight_level(bright_ladder[b]);
	display_gamma("a brightness step");
}

static void levels_save(void)
{
	db_set_int(db_dev(), "volume", cur_vol);
	db_set_int(db_dev(), "brightness", cur_bright);
}

void plat_settings_init(void)
{
	int v, b, raw;

	mixer_fd = open("/dev/snd/controlC0", O_RDWR | O_CLOEXEC);
	if (mixer_fd < 0) fprintf(stderr, "settings: no /dev/snd/controlC0\n");
	jack_open();

	/* The player's last choice wins, as on the Brick; failing that, whatever
	 * the panel is already at, to the nearest rung. */
	v = db_get_int(db_dev(), "volume", -1);
	b = db_get_int(db_dev(), "brightness", -1);
	/* A position kept before 1.0.6 is on the old ladder, 17 at the bottom:
	 * moved once to the new rung nearest its light, or every player would
	 * start 1.0.6 two rungs darker, under the floor. "brightness_ladder" says
	 * the kept position is on this one, so it moves only the once. Only
	 * where the levels header has 1.0.5's ladder (LADDER_105): a handheld
	 * that never ran 1.0.5 has none. */
#ifdef LADDER_105
	if (db_get_int(db_dev(), "brightness_ladder", 0) < 2) {
		if (b >= 0) {
			int to = px2_bright_from_105(b);

			fprintf(stderr, "settings: brightness kept as rung %d of 1.0.5's ladder (%d); "
			        "now rung %d (%d)\n", b, bright_ladder_105[clampi(b, 0, BRIGHT_MAX)],
			        to, bright_ladder[to]);
			b = to;
			db_set_int(db_dev(), "brightness", b);
		}
		db_set_int(db_dev(), "brightness_ladder", 2);
	}
#endif
	/* 0 is a launcher stopped with the light off (plat_backlight), no rung */
	if (b < 0 && (raw = read_int(BACKLIGHT)) > 0) {
		int i;

		b = 0;
		for (i = 1; i <= BRIGHT_MAX; i++)
			if (abs(bright_ladder[i] - raw) < abs(bright_ladder[b] - raw)) b = i;
	}
	cur_vol    = v >= 0 ? clampi(v, 0, VOL_MAX)    : -1;
	cur_bright = b >= 0 ? clampi(b, 0, BRIGHT_MAX) : BRIGHT_MAX / 2;
	/* Screen Colors before the first table: written to the file even when
	 * Standard, so a launcher started again in the same boot leaves no
	 * older line for Diatom to read */
	screen_color.temp = db_get_int(db_dev(), "screen_temp", 0);
	screen_color.tint = db_get_int(db_dev(), "screen_tint", 0);
	screen_color.contrast = db_get_int(db_dev(), "screen_contrast", 0);
	screen_color.gamma = db_get_int(db_dev(), "screen_gamma", 0);
	panelgamma_color_clamp(&screen_color);
	screen_kept = screen_color;
	/* Night Mode's, and the file with both, before the first table */
	night_kept = night_load();
	night_plan(time(NULL), true);
	screen_color.night = night_now(time(NULL));
	screen_want = screen_color;
	/* Written whatever the knob holds: a launcher started again keeps
	 * nothing of the last one's (screen_saturation_on starts at 0) */
	screen_saturation_on = SCREEN_COLORS_RANGE + 1;
	screen_saturation_apply(db_get_int(db_dev(), "screen_saturation", 0));
	usb_volume_create();
	if (cur_vol >= 0) apply_volume(cur_vol);
	apply_brightness(cur_bright);
	/* Lit, whatever the launcher before this one left: it turns the light off
	 * for MP4's lock and for the shelf on the charger (src/chargedark.h),
	 * and one killed in either kept the panel dark until the next boot. */
	plat_backlight(true, "start");
}

/*
 * Black on the panel before the light goes off (plat_backlight, below).
 * r00zxx's Pixel 2 kept MP4's lock screen up at its lowest light on
 * 1.1.1-rc.4, with bl_power 4 and brightness 0 both written
 * (pixel2_backlight.h says what is known), where mine goes black. The panel
 * kept its last frame, the lock screen, and whatever still lit it showed it.
 * A black frame first leaves a light that stays faintly on nothing to show:
 * this panel is black where its pixels are. Only from the drawing thread
 * with the display ours, and only as it goes dark. The screens that light it
 * again draw their frame first (MP4's lock and the shelf's lock), or show
 * black for the pass before their next frame (the charger's, File
 * Transfer's). The level is untouched, so what the light comes back to is
 * the player's, as before.
 */
static void show_black(void)
{
	SDL_Texture *target = SDL_GetRenderTarget(ren);
	Uint8 r, g, b, a;

	SDL_GetRenderDrawColor(ren, &r, &g, &b, &a);
	SDL_SetRenderTarget(ren, NULL);
	SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
	SDL_RenderClear(ren);
	SDL_RenderPresent(ren);
	SDL_SetRenderTarget(ren, target);
	SDL_SetRenderDrawColor(ren, r, g, b, a);
}

/* Off and back on at the same level: bl_power, the backlight's own switch,
 * and the brightness at 0 with it, the level kept to come back to
 * (src/device/pixel2_backlight.h, which says why both). MP4's pocket lock,
 * the shelf's dark screen on the charger (src/chargedark.h), and the rest.
 *
 * Each change is said in the log, at CLOCK_MONOTONIC ms and with who asked,
 * with what the backlight says back, or why the write failed. Two testers'
 * Pixel 2s (1.1.0, 1.1.1-rc.1 and rc.3) kept the light on where the
 * launcher had turned it off: MP4's lock showed its clock stopped, and the
 * shelf on the charger never went dark and took the next press to light
 * it, which then did nothing else. rc.3's lines said bl_power read 4 after
 * the write, but not when, so they could not tell a light that never went
 * off from one a press lit again. The watchdog calls this from its own
 * thread, hence the lock (backlight_mx, above). */
static long ram_switches(void);
static void clocks_line(bool dark);
static bool ram_for_sound;   /* the DDR held for the launcher's sound (plat_sound_clocks) */

void plat_backlight(bool on, const char *why)
{
	bool lit;

	pthread_mutex_lock(&backlight_mx);
	lit = backlight.lit != 0;
	pthread_mutex_unlock(&backlight_mx);
	if (!on && lit && ren && video_shown && display_held && !display_lost &&
	    video_thread_known && pthread_equal(pthread_self(), video_thread))
		show_black();
	pthread_mutex_lock(&backlight_mx);
	px2bl_set(&backlight, on, why, backlight_ms(), stderr);
	pthread_mutex_unlock(&backlight_mx);
	if (on != lit) clocks_line(!on);
}

/* The clocks as the light goes off and comes on again, for a crackle on a
 * USB DAC that comes back more often while MP4's lock is dark (r00zxx,
 * 1.1.1-rc.7, after plat_sound_clocks held the DDR for the launcher's sound).
 * Both locks follow that rule in the dark (aout_apply, mp4_screen_poll, each
 * pass), so the DDR should not switch there; the one thing the dark changes
 * is that nothing is drawn and MP4's bars stop, so the CPU, under plastron's
 * ondemand (S01governor), falls to its lowest step. A dark spell's two lines
 * say which moved: the DDR's switches, the CPU's clock and its switches. */
#define CPUFREQ "/sys/devices/system/cpu/cpu0/cpufreq/"

static void clocks_line(bool dark)
{
	char buf[32];
	long cpu_switches = file_head(CPUFREQ "stats/total_trans", buf, sizeof buf) > 0
	                    ? strtol(buf, NULL, 10) : -1;
	int cpu = read_int(CPUFREQ "scaling_cur_freq");

	fprintf(stderr, "clocks: %s, %ld DDR switches so far, the CPU at %d MHz, %ld CPU switches "
	        "so far, the DDR %s for sound on a USB DAC\n", dark ? "dark" : "lit", ram_switches(),
	        cpu > 0 ? cpu / 1000 : -1, cpu_switches, ram_for_sound ? "held" : "not held");
}

void plat_backlight_dim(bool dim)
{
	if (cur_bright < 0) return;
	/* Dim is the backlight's floor, and a rung under it stays as it is: its
	 * table is already on the display, and the floor would be brighter */
	backlight_level(dim && bright_ladder[cur_bright] > PANELGAMMA_FLOOR ? PANELGAMMA_FLOOR
	                                                                    : bright_ladder[cur_bright]);
}

void plat_display_plain(void)
{
	int n;

	if (drm_fd < 0 || !display_held) return;
	/* Saturation too: the program after this one sees the panel plain */
	screen_saturation_apply(0);
	n = panelgamma_clear(drm_fd);
	if (n > 0)
		fprintf(stderr, "video: the display's gamma table emptied for the program after this one\n");
	else if (n < 0)
		fprintf(stderr, "video: could not empty the display's gamma table\n");
}

/* The windows differ by jack, so the level is re-applied when a plug goes in
 * or out, as on the Brick. Each change of the kernel's switch is said in the
 * log, the first reading too: the headphones mark, the volume's window and
 * Audio Output all follow this one switch, and nothing else said what it
 * read (the R36S's test.8 showed no mark with headphones in, and its log
 * could not tell whether the switch ever moved). */
void plat_audio_jack_poll(void)
{
	static int said = -1;
	int hp = jack_present();

	if (jack_fd >= 0 && hp != said) {
		fprintf(stderr, "audio: headphone jack %s (the kernel's switch)\n", hp ? "in" : "out");
		said = hp;
	}
	if (!aout_should_reapply(jack_was, hp != 0, cur_vol >= 0)) return;
	/* A plug in or out closes the volume boost: the new output starts at
	 * the top without it (src/levels.c), the first poll aside */
	if (jack_was >= 0) levels_output_changed();
	apply_volume(cur_vol);
}

bool plat_headphones_present(void) { return jack_present() != 0; }

/* The RK817 is card 0, so a card 1 that has a USB id is a USB-C DAC: plastron's
 * usbrole makes the port a host when one is plugged in, and the kernel's USB
 * audio driver adds it. One stat, asked each time the output is decided. */
bool plat_usb_audio_present(void)
{
	return access("/proc/asound/card1/usbid", F_OK) == 0;
}

/* Files over the USB cable: plastron gives usb0 this handheld's own address
 * (plat_cable_id, cableid.h) and hands the computer the one beside it
 * (S40usbgadget), so the screen shows the same thing every time, cable in
 * or not. Whether a computer is there is left to the
 * screen's browser row: the USB controller went on saying "configured" with
 * the cable pulled (2026-10-05), and the row already says it.
 *
 * Not while the port is a host, which usbrole makes it for a Wi-Fi adapter or
 * a DAC: the one port can't be on a computer's cable then. With an adapter,
 * files go over the air instead, Over The Hare as on the Brick. One small
 * read of the role switch, asked as menus are built. */
#include "usbport.h"     /* the port's policy: plat_usb_port */

#define CABLE_ADDR (plat_cable_id()->addr)
#define USB_ROLE   "/sys/class/usb_role/ff300000.usb-role-switch/role"

bool plat_cable_link(char *addr, size_t n)
{
	char role[16] = "";
	int fd = open(USB_ROLE, O_RDONLY | O_CLOEXEC);

	if (fd >= 0) {
		if (read(fd, role, sizeof role - 1) < 0) role[0] = '\0';
		close(fd);
	}
	/* A port that is a host by default (usbport.h) is a computer's cable
	 * whenever nothing is plugged into it: File Transfer holds it then */
	if (!strncmp(role, "host", 4) && !(plat_usb_port()->host_default && usbport_free())) return false;
	if (addr && n) snprintf(addr, n, "%s", CABLE_ADDR);
	return true;
}

const char *plat_cable_addr(void) { return CABLE_ADDR; }

/* What is on the port, from the PHY's extcon (phy-rockchip-inno-usb2): its
 * charger detection marks a computer's port SDP or CDP and a wall charger
 * DCP, with or without the gadget bound, and USB-HOST is the ID pin of a host
 * cable. Every extcon's "state" is read, lines like "SDP=1". */
static void link_setup(void);

usb_peer plat_usb_peer(void)
{
	DIR *d;
	struct dirent *e;
	bool host = false, data = false, dcp = false;
	char in[8] = "";
	int fd;

	/* The link's work, at every look at the port: a job that ended said,
	 * what was asked started (gadget.h) */
	link_setup();
	gadget_pump();
	/* A port with a policy of its own says what is on it (usbport.h) */
	if (plat_usb_port()->peer) return usbport_peer();

	/* No power coming in is nothing on the port, whatever the extcon still
	 * says: the RK817's input answers on its own interrupt, at once, where
	 * the PHY's detection runs on a timer and could keep a quick replug's
	 * old answer, so a cable out and in again within a second looked like
	 * one plug (2026-11-05) */
	if ((fd = open(RK_CHARGER "/online", O_RDONLY | O_CLOEXEC)) >= 0) {
		if (read(fd, in, sizeof in - 1) < 0) in[0] = '\0';
		close(fd);
		if (in[0] == '0') return USB_PEER_NONE;
	}
	if (!(d = opendir("/sys/class/extcon"))) return USB_PEER_NONE;
	while ((e = readdir(d))) {
		char path[300], buf[256];
		ssize_t got;
		int fd;

		if (e->d_name[0] == '.') continue;
		snprintf(path, sizeof path, "/sys/class/extcon/%s/state", e->d_name);
		if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) continue;
		got = read(fd, buf, sizeof buf - 1);
		close(fd);
		if (got <= 0) continue;
		buf[got] = '\0';
		if (strstr(buf, "USB-HOST=1")) host = true;
		if (strstr(buf, "SDP=1") || strstr(buf, "CDP=1")) data = true;
		if (strstr(buf, "DCP=1")) dcp = true;
	}
	closedir(d);
	if (host) return USB_PEER_NONE;
	if (data) return USB_PEER_COMPUTER;
	return dcp ? USB_PEER_CHARGER : USB_PEER_NONE;
}

/* The gadget plastron's S40usbgadget makes, bound to the controller by
 * writing its name into UDC, and let go by writing nothing. S40usbgadget
 * binds it at boot only in Developer Mode (usblink.h). */
#define GADGET_UDC "/sys/kernel/config/usb_gadget/px2/UDC"
/* The computer's address on the link, the one udhcpd gives (cableid.h) */
#define CABLE_PEER (plat_cable_id()->peer)
/* The cable's udhcpd is the one started on this file (S40usbgadget's, or
 * cable_netdev_up's), which tools/cableid writes at boot; the hotspot's runs
 * on its own (src/hotspot.c) */
#define CABLE_DHCPD_CONF CABLEID_UDHCPD_CONF
/* S40usbgadget's mark that it bound the gadget and set usb0 up itself, in
 * Developer Mode, at boot: that standing answer, the launcher's own request
 * aside, is the only one that lets the Link Cable's joiner put usb0's
 * address back (plat_cable_join). Let go with the link (plat_usb_link(0)). */
#define DEV_BIND_MARK "/run/usbgadget-developer"

static bool dhcpd_running(void);
static pid_t cable_dhcpd_pid(void);

/* usb0 up, with its own address's /30 and udhcpd, as S40usbgadget does at
 * boot. The kernel registers NCM's usb0 only when the gadget is first
 * bound, so on a release image, which binds nothing at boot, S40usbgadget's
 * "ip link set usb0 up", address and udhcpd all failed: no usb0 yet. Bound
 * later for File Transfer, usb0 came up down, with no address, so NCM never
 * told the computer it was connected (a Mac's en8 "inactive", the steps'
 * "no driver" hint). Only what is missing is done: an address already there
 * is left alone, never flushed. */
/* Whether cable_netdev_up has work: usb0 down, or up with no address. Two
 * small reads, for the main thread (the work is the network thread's). */
static bool netdev_missing(void)
{
	char buf[32];
	unsigned long flags = 0;
	struct ifreq ifr;
	int fd;
	ssize_t got;
	bool has;

	if ((fd = open("/sys/class/net/usb0/flags", O_RDONLY | O_CLOEXEC)) < 0) return false;
	got = read(fd, buf, sizeof buf - 1);
	close(fd);
	if (got > 0) { buf[got] = '\0'; flags = strtoul(buf, NULL, 16); }
	if (!(flags & 1)) return true;             /* IFF_UP */
	if ((fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0)) < 0) return false;
	memset(&ifr, 0, sizeof ifr);
	snprintf(ifr.ifr_name, sizeof ifr.ifr_name, "usb0");
	ifr.ifr_addr.sa_family = AF_INET;
	has = ioctl(fd, SIOCGIFADDR, &ifr) == 0;
	close(fd);
	return !has;
}

static bool cable_joining(void);

static void cable_netdev_up(void)
{
	char buf[32];
	unsigned long flags = 0;
	int fd;
	ssize_t got;

	/* The Link Cable's joiner: its own address left off (plat_cable_join) */
	if (cable_joining()) {
		fprintf(stderr, "usb: usb0's address left off: the Link Cable joins over the cable\n");
		return;
	}
	if ((fd = open("/sys/class/net/usb0/flags", O_RDONLY | O_CLOEXEC)) < 0) return;
	got = read(fd, buf, sizeof buf - 1);
	close(fd);
	if (got > 0) { buf[got] = '\0'; flags = strtoul(buf, NULL, 16); }
	if (!(flags & 1)) {                        /* IFF_UP */
		char *argv[] = { "/sbin/ip", "link", "set", "usb0", "up", NULL };

		fprintf(stderr, "usb: usb0 was down, up (%d)\n", spawn_capture(argv, NULL, 0, 3));
	}
	if ((fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0)) >= 0) {
		struct ifreq ifr;
		bool has;

		memset(&ifr, 0, sizeof ifr);
		snprintf(ifr.ifr_name, sizeof ifr.ifr_name, "usb0");
		ifr.ifr_addr.sa_family = AF_INET;
		has = ioctl(fd, SIOCGIFADDR, &ifr) == 0;
		close(fd);
		if (!has) {
			char cidr[32];
			char *argv[] = { "/sbin/ip", "addr", "add", cidr, "brd", "+", "dev", "usb0", NULL };

			snprintf(cidr, sizeof cidr, "%s/" CABLEID_PREFIX, CABLE_ADDR);
			fprintf(stderr, "usb: usb0 had no address, %s (%d)\n", cidr, spawn_capture(argv, NULL, 0, 3));
		}
	}
	if (!dhcpd_running() && access(CABLE_DHCPD_CONF, R_OK) == 0) {
		char *argv[] = { "/usr/sbin/udhcpd", CABLE_DHCPD_CONF, NULL };

		fprintf(stderr, "usb: udhcpd started for the cable (%d)\n", spawn_capture(argv, NULL, 0, 3));
	}
}

/* The cable's network, brought up off the main thread: cable_netdev_up's ip
 * and udhcpd (spawn_capture, up to 3 s each) after a new bind and whenever
 * plat_cable_sense finds something missing, and udhcpd started again when it
 * died; and taken down when the launcher lets the link go (NET_DOWN). A
 * thread that takes each ask once; asks while it works are one more turn,
 * not one each, and of up and down the last asked wins. */
enum { NET_UP = 1, NET_DHCPD = 2, NET_DROP = 4, NET_DOWN = 8 };
static pthread_mutex_t net_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  net_cv = PTHREAD_COND_INITIALIZER;
static unsigned        net_asked;
static bool            net_thread;
static bool            net_joining;   /* plat_cable_join's, under net_mx */
static bool            net_dropped;   /* cable_addr_drop took the address off, under net_mx */

static bool cable_joining(void)
{
	bool j;

	pthread_mutex_lock(&net_mx);
	j = net_joining;
	pthread_mutex_unlock(&net_mx);
	return j;
}

/* usb0 is there and up (IFF_UP) */
static bool usb0_up(void)
{
	char buf[32];
	int fd = open("/sys/class/net/usb0/flags", O_RDONLY | O_CLOEXEC);
	ssize_t got;

	if (fd < 0) return false;
	got = read(fd, buf, sizeof buf - 1);
	close(fd);
	if (got <= 0) return false;
	buf[got] = '\0';
	return strtoul(buf, NULL, 16) & 1;
}

/* usb0's own address taken off, for the Link Cable's joiner
 * (plat_cable_join): the gadget's netdev stays registered after any bind
 * since the start, and its address with it, link down or not, so the kernel
 * keeps it a local address. Each handheld's is its own (cableid.h), so the
 * other one's is a different one but for a shared block, about once in
 * 16,256 pairs: then the joiner's hello to it would be delivered here. Off
 * while it joins, either way: nothing on this end's gadget is for the join. */
static void cable_addr_drop(void)
{
	struct ifreq ifr;
	char have[INET_ADDRSTRLEN] = "";
	int fd, r;

	if (!cable_joining()) return;            /* the join ended before its turn */
	if (access("/sys/class/net/usb0", F_OK) != 0) {
		fprintf(stderr, "usb: no usb0 here: no cable address in the Link Cable's way\n");
		return;
	}
	if ((fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0)) >= 0) {
		memset(&ifr, 0, sizeof ifr);
		snprintf(ifr.ifr_name, sizeof ifr.ifr_name, "usb0");
		ifr.ifr_addr.sa_family = AF_INET;
		if (ioctl(fd, SIOCGIFADDR, &ifr) == 0)
			inet_ntop(AF_INET, &((struct sockaddr_in *)&ifr.ifr_addr)->sin_addr, have, sizeof have);
		close(fd);
	}
	if (strcmp(have, CABLE_ADDR)) {
		fprintf(stderr, "usb: usb0 has %s: no cable address in the Link Cable's way\n", have[0] ? have : "no address");
		return;
	}
	{
		char cidr[32];
		char *argv[] = { "/sbin/ip", "addr", "del", cidr, "dev", "usb0", NULL };
		bool live = usb0_up();

		snprintf(cidr, sizeof cidr, "%s/" CABLEID_PREFIX, CABLE_ADDR);
		r = spawn_capture(argv, NULL, 0, 3);
		fprintf(stderr, "usb: usb0's %s off while the Link Cable joins over the cable (%d)\n", CABLE_ADDR, r);
		/* put back after (plat_cable_join): only a live link's (usb0 up
		 * with it), never an address left on a usb0 that was down */
		pthread_mutex_lock(&net_mx);
		net_dropped = live;
		pthread_mutex_unlock(&net_mx);
	}
}

/* The cable's network undone: usb0 down, its address off and the cable's
 * udhcpd stopped, when the link is let go (plat_usb_link(0): the screen
 * closed, Charge Only, the cable out). usb0 stays registered after its
 * first bind, so without this the next computer's power, at which usbrole
 * binds the gadget (FED_GADGET), found it up with udhcpd answering: the
 * handheld reachable with no answer. Down, the gadget's network queues no
 * receive at all (u_ether's gether_connect starts it only for a running
 * netdev), so nothing the computer sends reaches the handheld, and the IPv6
 * link-local address goes; with no address left on it, nothing can bring a
 * past answer's network back (cable_addr_drop marks only a live one). The
 * next answer's bring-up (cable_netdev_up) makes all three again. */
static void cable_netdev_down(void)
{
	struct ifreq ifr;
	char have[INET_ADDRSTRLEN] = "";
	pid_t pid;
	int fd;

	if (access("/sys/class/net/usb0", F_OK) != 0) return;
	if (usb0_up()) {
		char *argv[] = { "/sbin/ip", "link", "set", "usb0", "down", NULL };

		fprintf(stderr, "usb: usb0 down, the link let go: nothing on the handheld reachable over the cable (%d)\n",
		        spawn_capture(argv, NULL, 0, 3));
	}
	if ((fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0)) >= 0) {
		memset(&ifr, 0, sizeof ifr);
		snprintf(ifr.ifr_name, sizeof ifr.ifr_name, "usb0");
		ifr.ifr_addr.sa_family = AF_INET;
		if (ioctl(fd, SIOCGIFADDR, &ifr) == 0)
			inet_ntop(AF_INET, &((struct sockaddr_in *)&ifr.ifr_addr)->sin_addr, have, sizeof have);
		close(fd);
	}
	if (!strcmp(have, CABLE_ADDR)) {
		char cidr[32];
		char *argv[] = { "/sbin/ip", "addr", "del", cidr, "dev", "usb0", NULL };

		snprintf(cidr, sizeof cidr, "%s/" CABLEID_PREFIX, CABLE_ADDR);
		fprintf(stderr, "usb: usb0's %s off with the link (%d)\n", CABLE_ADDR, spawn_capture(argv, NULL, 0, 3));
	}
	if ((pid = cable_dhcpd_pid()) > 0 && kill(pid, SIGTERM) == 0)
		fprintf(stderr, "usb: the cable's udhcpd stopped with the link (%d)\n", (int)pid);
}

static void dhcpd_again(void)
{
	if (!dhcpd_running() && access(CABLE_DHCPD_CONF, R_OK) == 0) {
		char *argv[] = { "/usr/sbin/udhcpd", CABLE_DHCPD_CONF, NULL };

		fprintf(stderr, "usb: udhcpd was not running, started again (%d)\n",
		        spawn_capture(argv, NULL, 0, 3));
	}
}

static void *net_run(void *arg)
{
	(void)arg;
	pthread_mutex_lock(&net_mx);
	for (;;) {
		unsigned what;

		while (!net_asked) pthread_cond_wait(&net_cv, &net_mx);
		what = net_asked;
		net_asked = 0;
		pthread_mutex_unlock(&net_mx);
		if (what & NET_DROP) cable_addr_drop();
		if (what & NET_DOWN) cable_netdev_down();
		if (what & NET_UP) cable_netdev_up();
		if (what & NET_DHCPD) dhcpd_again();
		pthread_mutex_lock(&net_mx);
	}
	return NULL;
}

static void net_ask(unsigned what)
{
	pthread_mutex_lock(&net_mx);
	if (!net_thread) {
		pthread_t t;

		net_thread = pthread_create(&t, NULL, net_run, NULL) == 0;
		if (net_thread) pthread_detach(t);
	}
	/* up or down, the last asked: the other one not done after it */
	if (what & NET_DOWN) net_asked &= ~(unsigned)(NET_UP | NET_DHCPD);
	if (what & (NET_UP | NET_DHCPD)) net_asked &= ~(unsigned)NET_DOWN;
	net_asked |= what;
	pthread_cond_signal(&net_cv);
	pthread_mutex_unlock(&net_mx);
	if (!net_thread) {                       /* no thread: here, as before */
		if (what & NET_DROP) cable_addr_drop();
		if (what & NET_DOWN) cable_netdev_down();
		if (what & NET_UP) cable_netdev_up();
		if (what & NET_DHCPD) dhcpd_again();
	}
}

/* A bind of the launcher's own: its network, while the launcher still wants
 * the link (gadget_ours: asked off before the bind ended, nothing) */
static void after_bind(void)
{
	if (gadget_ours()) net_ask(NET_UP);
}

/* The gadget's link (gadget.h): asked for and never waited on; its writes
 * in hwput's child */
static void link_setup(void)
{
	static bool done;

	if (done) return;
	done = true;
	gadget_init(&(gadget_cfg){ NULL, "/sys/class/udc", GADGET_UDC, NULL, "usb0", CABLE_PEER, true,
	                           after_bind, plat_now_ms, NULL });
}

/* A gadget usbrole bound at the computer's power (plastron's
 * /etc/default/usbrole, FED_GADGET, so that another handheld that powers
 * this one can tell it is one) is bound with usb0 down: no address, no
 * udhcpd, nothing on the handheld reachable over it, until the player's
 * answer. That answer is the launcher's own request (1: File Transfer,
 * Developer (SSH), the Link Cable's host end; gadget_ours): asked to be on
 * and found on, with no bind of ours for after_bind to finish, the link's
 * usb0 address and udhcpd come up here, only what is missing
 * (cable_netdev_up). Bound by anything else, nothing comes up. */
bool plat_usb_link(int op)
{
	bool on;

	link_setup();
	on = gadget_link(op);
	if (op == 1 && on && gadget_idle() && netdev_missing()) net_ask(NET_UP);
	/* let go: usb0 down, its address off and udhcpd stopped
	 * (cable_netdev_down), so a gadget usbrole binds at the next computer's
	 * power finds no network of a past answer; Developer Mode's boot bind,
	 * if it was that, is let go with it (DEV_BIND_MARK) */
	if (op == 0) {
		net_ask(NET_DOWN);
		unlink(DEV_BIND_MARK);
	}
	return on;
}

int plat_usb_configured(void)
{
	link_setup();
	gadget_pump();
	return gadget_configured();
}

/* File Transfer's steps over the cable (linksteps.h), from the device's own
 * files: the controller's state, usb0's carrier, which comes on when the
 * computer's network driver selects NCM's data interface (a Windows computer
 * with no driver for it takes the device, "configured", and never does), and
 * the neighbour table. udhcpd gives the computer the address beside the
 * handheld's (CABLE_PEER; the computer's side of the link has the
 * handheld's own fixed MAC address, so it is the same one every plug), and a
 * datagram to it makes the kernel ask for it by ARP:
 * a computer that took the address answers, whatever its firewall says. */

/* udhcpd, which S40usbgadget starts at boot, is the computer's only way to
 * an address: one that died leaves every computer on the cable without one
 * until a restart. Looked for by name in /proc. */
/* The cable's udhcpd: a udhcpd whose last argument is CABLE_DHCPD_CONF (the
 * hotspot's has its own file). Its process id, 0 for none, -1 when /proc
 * cannot be read. */
static pid_t cable_dhcpd_pid(void)
{
	DIR *d = opendir("/proc");
	struct dirent *e;
	pid_t found = 0;

	if (!d) return -1;
	while (!found && (e = readdir(d))) {
		char path[300], comm[32] = "", cmd[256];
		int fd;
		ssize_t got;

		if (e->d_name[0] < '1' || e->d_name[0] > '9') continue;
		snprintf(path, sizeof path, "/proc/%s/comm", e->d_name);
		if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) continue;
		got = read(fd, comm, sizeof comm - 1);
		close(fd);
		if (got > 0) comm[got] = '\0';
		if (strncmp(comm, "udhcpd\n", 7)) continue;
		/* its arguments, each ended by a 0: the last one names the file */
		snprintf(path, sizeof path, "/proc/%s/cmdline", e->d_name);
		if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) continue;
		got = read(fd, cmd, sizeof cmd - 1);
		close(fd);
		if (got <= 0) continue;
		cmd[got] = '\0';
		while (got > 0 && cmd[got - 1] == '\0') got--;
		while (got > 0 && cmd[got - 1] != '\0') got--;
		if (!strcmp(cmd + got, CABLE_DHCPD_CONF)) found = (pid_t)atoi(e->d_name);
	}
	closedir(d);
	return found;
}

static bool dhcpd_running(void)
{
	return cable_dhcpd_pid() != 0;       /* -1, cannot tell: leave it */
}

static bool read_small(const char *path, char *buf, size_t n)
{
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	ssize_t got;

	if (fd < 0) return false;
	got = read(fd, buf, n - 1);
	close(fd);
	if (got < 0) got = 0;
	buf[got] = '\0';
	return got > 0;
}

bool plat_cable_sense(link_sense *o)
{
	static unsigned asked_at, dhcpd_at, netdev_at;
	char buf[2048];
	DIR *d;
	struct dirent *e;
	unsigned now = plat_now_ms();

	memset(o, 0, sizeof *o);
	o->computer = plat_usb_peer() == USB_PEER_COMPUTER;
	/* A computer whose port took the sink side gives no power, so the PHY
	 * sees no computer: usbrole says something waits for power */
	if (!o->computer) {
		usb_power p;

		o->waits = plat_usb_power(&p) && usbpower_waits(&p);
	}
	if (o->computer && (d = opendir("/sys/class/udc"))) {
		while ((e = readdir(d))) {
			char path[300];

			if (e->d_name[0] == '.') continue;
			snprintf(path, sizeof path, "/sys/class/udc/%s/state", e->d_name);
			if (read_small(path, buf, sizeof buf) && link_udc_configured(buf)) o->configured = true;
		}
		closedir(d);
	}
	/* The link this launcher asked for (gadget_ours) with usb0 down, its
	 * bring-up failed or not done yet: brought up here too, every 2 s at
	 * most. A gadget bound by anything else (usbrole at a computer's power)
	 * is not the player's answer: its usb0 stays down. */
	if (o->configured && gadget_ours() && (!netdev_at || now - netdev_at >= 2000u)) {
		netdev_at = now ? now : 1;
		if (netdev_missing()) net_ask(NET_UP);
	}
	o->carrier = o->configured &&
	             read_small("/sys/class/net/usb0/carrier", buf, sizeof buf) && buf[0] == '1';
	if (!o->carrier) return true;
	o->address = read_small("/proc/net/arp", buf, sizeof buf) &&
	             link_arp_complete(buf, "usb0", NULL, 0);
	/* No address yet: udhcpd started again if it is gone, every 5 s at
	 * most, on the launcher's own link only */
	if (!o->address && gadget_ours() && (!dhcpd_at || now - dhcpd_at >= 5000u)) {
		dhcpd_at = now ? now : 1;
		net_ask(NET_DHCPD);
	}
	if (!o->address && (!asked_at || now - asked_at >= 1000u)) {
		int fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);

		asked_at = now ? now : 1;
		if (fd >= 0) {
			struct sockaddr_in to;

			memset(&to, 0, sizeof to);
			to.sin_family = AF_INET;
			to.sin_port = htons(9);                /* discard */
			inet_pton(AF_INET, CABLE_PEER, &to.sin_addr);
			setsockopt(fd, SOL_SOCKET, SO_BINDTODEVICE, "usb0", 5);
			if (sendto(fd, "", 0, MSG_DONTWAIT, (struct sockaddr *)&to, sizeof to) < 0) { }
			close(fd);
		}
	}
	return true;
}

/* plastron's usbrole and what the port powers (usbhost.c, shared) */
#include "usbhost.c"

/* The Link Cable's joiner (usbpeer.h): usb0's own address off, and kept off,
 * while it joins; back after only where the drop took it off a live link
 * (net_dropped) that has an answer behind it: the launcher's own request
 * (gadget_ours) or Developer Mode's boot bind (DEV_BIND_MARK). A gadget
 * bound by anything else had no address, and gets none. */
void plat_cable_join(bool on)
{
	bool back;

	pthread_mutex_lock(&net_mx);
	net_joining = on;
	back = !on && net_dropped;
	if (!on) net_dropped = false;
	pthread_mutex_unlock(&net_mx);
	if (on) {
		net_ask(NET_DROP);
	} else if (back && (gadget_ours() || access(DEV_BIND_MARK, F_OK) == 0)) {
		fprintf(stderr, "usb: the Link Cable joins no more: usb0's address back\n");
		net_ask(NET_UP);
	}
}

/* The USB controller lets go of the cable and takes it again, so the computer
 * sees a new device plugged in, when the link needs it (cablefresh.h). Seen
 * 2026-10-08: the Mac dropped the Pixel as if unplugged while the controller
 * here went on saying "configured" and never offered itself again; a restart
 * was the only way back. Made every time File Transfer opened, it hung the
 * controller once over a link in use (2026-11-21), so only now when the
 * computer does not answer over it, or it is not whole. */
void plat_cable_reconnect(void)
{
	link_setup();
	gadget_fresh();
}

#if RK_FN_SW >= 0
/* The FN switch (RK_FN_SW), read as the Brick's side switch is
 * (src/device/brick.c says why the switch's place, not its events): its
 * state on its node (EVIOCGSW), which says where it points at any time, at
 * the start too. 1 on, 0 off, -1 where its node is not found */
int plat_fn_switch(void)
{
	unsigned long bits[NLONGS(SW_MAX)];

	if (!plat_has_fn_switch() || mute_fd < 0) return -1;
	memset(bits, 0, sizeof bits);
	if (ioctl(mute_fd, EVIOCGSW(sizeof bits), bits) < 0) return -1;
	return BIT_IS_SET(bits, RK_FN_SW) ? 1 : 0;
}

/* The switch muting is its job holding (src/fnswitch.h): on, with FN Switch
 * on Mute. Out of a game this side is the only writer, and applies its level
 * with the cut; during one Diatom owns the level, so this side cuts at once
 * and tells Diatom, whose SETMUTE makes the cut stick (the Brick's reasons,
 * the same two steps). */
bool plat_mute_poll(bool own_volume)
{
	int now;

	if (!plat_has_fn_switch()) return false;
	now = fns_mute_held() ? 1 : 0;
	if (now == muted) return false;
	muted = now;
	fprintf(stderr, "settings: the FN switch's mute %s\n", now ? "on" : "off");
	if (own_volume) {
		if (cur_vol >= 0) apply_volume(cur_vol);
		return true;
	}
	plat_resident_tell("SETMUTE\ton=%d", muted == 1 ? 1 : 0);
	if (muted == 1) ctl_write(GAIN_CTL, 0);
	return true;
}

bool plat_muted(void) { return muted == 1; }

/* What this side knew of the switch was formed while it drove; a game just
 * did, so it is read again, as the jack is */
void device_levels_forget(void) { jack_was = -1; muted = -1; }
#else
/* No FN switch on this device. */
bool plat_mute_poll(bool own_volume) { (void)own_volume; return false; }
bool plat_muted(void) { return false; }

void device_levels_forget(void) { jack_was = -1; }
#endif

int plat_volume_get(void)     { return cur_vol; }
int plat_brightness_get(void) { return cur_bright; }

/* A press of a level key: the bar on the screen, and the level on the side
 * lights, at an end of the scale too, as the bar is */
static void say_level(bool volume, int val, int max)
{
	char line[48];

	side_lights_level_line(line, sizeof line, volume, val, max);
	plat_side_lights_say(line);
}

void plat_volume_nudge(int delta)
{
	if (mixer_fd < 0) return;
	apply_volume(clampi((cur_vol < 0 ? 0 : cur_vol) + delta, 0, VOL_MAX));
	levels_save();
	plat_osd_show(2, cur_vol, VOL_MAX);
	say_level(true, cur_vol, VOL_MAX);
}

void plat_brightness_nudge(int delta)
{
	apply_brightness(clampi(cur_bright + delta, 0, BRIGHT_MAX));
	levels_save();
	plat_osd_show(1, cur_bright, BRIGHT_MAX);
	say_level(false, cur_bright, BRIGHT_MAX);
}

void plat_volume_set_pct(int pct)
{
	if (mixer_fd < 0) return;
	apply_volume(clampi((pct * VOL_MAX + 50) / 100, 0, VOL_MAX));
	levels_save();
}

int plat_brightness_raw(int level)
{
	return level >= 0 && level <= BRIGHT_MAX ? bright_ladder[level] : -1;
}

void plat_brightness_set(int level)
{
	apply_brightness(clampi(level, 0, BRIGHT_MAX));
	levels_save();
}

#if RK_WIFI_CHIP
/* A radio on the board (RK_WIFI_CHIP), as the Brick's: Wi-Fi Off takes the
 * chip's driver out (plastron's init.d/wpa_supplicant stop), and wlan0 goes
 * with it, so no wlan0 is only the radio off. The hotspot's radio, with no
 * supplicant: on is the same script's radio, the chip's modules and wlan0 up,
 * a child followed each frame and never waited on, bound by RADIO_S; off its
 * stop. The Brick's file says each step's reason (src/device/brick.c,
 * plat_wifi_radio_on). */
#define WIFI_SCRIPT "/etc/init.d/wpa_supplicant"
#define RADIO_S     20
static long     g_radio_pid;   /* the script bringing the chip on, while it runs */
static unsigned g_radio_t0;
static int      g_radio_on;    /* its answer once it ended: 1 on, -1 not; 0 before */

bool plat_has_wifi(void) { return true; }

static int radio_ended(int rc)
{
	g_radio_pid = 0;
	if (rc != 0 || access("/sys/class/net/wlan0", F_OK) != 0) {
		fprintf(stderr, "wifi: the radio did not come on for the hotspot (%d)\n", rc);
		return g_radio_on = -1;
	}
	fprintf(stderr, "wifi: the radio on for the hotspot, no supplicant, in %u ms\n",
	        plat_now_ms() - g_radio_t0);
	return g_radio_on = 1;
}

int plat_wifi_radio_on(void)
{
	char *argv[] = { (char *)WIFI_SCRIPT, (char *)"radio", NULL };
	int rc = -1;

	if (g_radio_on) return g_radio_on;
	if (!g_radio_pid) {
		g_radio_t0 = plat_now_ms();
		g_radio_pid = spawn_child(argv);
		if (g_radio_pid <= 0) return radio_ended(-1);
		return 0;
	}
	if (spawn_ended(g_radio_pid, &rc)) return radio_ended(rc);
	if (plat_now_ms() - g_radio_t0 < RADIO_S * 1000u) return 0;
	kill((pid_t)g_radio_pid, SIGKILL);
	waitpid((pid_t)g_radio_pid, NULL, 0);
	return radio_ended(-2);
}

void plat_wifi_radio_off(void)
{
	char *argv[] = { (char *)WIFI_SCRIPT, (char *)"stop", NULL };

	/* An on still going ends first, within its bound */
	while (g_radio_pid > 0 && g_radio_on == 0) {
		struct timespec nap = { 0, 20 * 1000000L };

		if (plat_wifi_radio_on() != 0) break;
		nanosleep(&nap, NULL);
	}
	g_radio_on = 0;
	spawn_capture(argv, NULL, 0, RADIO_S);
}
#else
/* No radio on the board. Wi-Fi is a USB adapter, there while one is plugged
 * in: plastron loads its driver then (usbrole), and wlan0 is the sign. Asked
 * as menus are built, and one access() is all it costs. No Bluetooth. */
bool plat_has_wifi(void)      { return access("/sys/class/net/wlan0", F_OK) == 0; }
/* The adapter's wlan0 stays as the supplicant goes: nothing to power, and
 * nothing to wait for */
int  plat_wifi_radio_on(void)  { return plat_has_wifi() ? 1 : -1; }
void plat_wifi_radio_off(void) { }
#endif
/* Bluetooth, the GPU's shaders, one speaker, brightness on FUNCTION with a
 * volume key (key_event), the side lights and Player 2: its profile's
 * (src/device/pixel2_profile.c). */

/* MENU > Side Lights: one line on the card, in the file plastron's gauge reads
 * at boot and again on SIGHUP (package/gauge/src/gauge.c; the line's words,
 * src/sidelights.h). Replaced whole (src/atomic.h), so the gauge never reads
 * half a line; a missing file is every part on both sides. */
#define SIDE_LIGHTS_FILE "/mnt/SDCARD/.userdata/" RK_ID "/side-lights"

side_lights plat_side_lights(void)
{
	char text[SIDE_LIGHTS_LINE_MAX] = "";
	int fd = open(SIDE_LIGHTS_FILE, O_RDONLY | O_CLOEXEC);
	ssize_t n;

	if (fd < 0) return LIGHTS_DEFAULT;
	n = read(fd, text, sizeof text - 1);
	close(fd);
	text[n > 0 ? n : 0] = '\0';
	return side_lights_parse(text);
}

void plat_side_lights_set(side_lights on)
{
	char line[SIDE_LIGHTS_LINE_MAX];
	FILE *f = atomic_open(SIDE_LIGHTS_FILE, 0644);

	if (!f) return;
	side_lights_line(on, line, sizeof line);
	fprintf(f, "%s\n", line);
	if (atomic_commit(f, SIDE_LIGHTS_FILE)) signal_gauge(SIGHUP);
}

/* The gauge's FIFO, which it makes at its start (src/sidelights.h) */
void plat_side_lights_say(const char *line) { side_lights_say_to(SIDE_LIGHTS_FIFO, line); }

/* The DDR's ceiling, which under plastron's performance governor is its rate:
 * 328 MHz, the slower of its two working rates, or 0, no ceiling (1056 MHz).
 * The same file Diatom sets for a game's power profile and gives back at 0
 * when the game ends. 194 MHz saved only 8 mW more than 328 on an idle shelf,
 * and a switch takes about 1.5 ms (2026-11-04).
 *
 * Never slowed on a card with the file steady-memory in its .userdata/pixel2,
 * or with steady-memory.txt on its boot partition, PX2BOOT, which a player
 * can make from any computer before the first start (plastron's zyperos.init
 * turns it into /run/zyperos-steady-memory at each start). Diatom's
 * port/pixel2.c reads the same two for a game's ceilings. Each
 * switch stops the DDR while the display reads it, at any moment of its
 * scan: plastron's DMC driver asks BL31 for no wait for the vertical blank,
 * as Rockchip's own kernel does. One Pixel 2 froze in the menus, where the
 * idle shelf above switched every few seconds (1,429 switches in 45 min of
 * use on another, 2026-11-15), and not in a game held at one rate. Off by
 * default: a still shelf drew 17 mA more from the battery at 1056 MHz
 * (2026-11-15), as 69 mW did in 2026-11-04's measure. */
/* The write on a thread of its own. plastron's DMC driver switches the DDR
 * in the display's vertical blank (9-px2-px30-dmc-vblank.patch), so a write
 * waits for it, up to a frame (16.6 ms each, measured 2026-11-15, where a
 * switch took 1.5 ms), and the press that wakes a still shelf would wait
 * with it. The latest wish wins; one waiting is all there is. At exit the
 * last one is waited for (ram_settle, up to 200 ms): the launcher's own
 * last word is the full rate (main.c), and a port that runs after it must
 * not start at 328 MHz. */
#define DMC_MAX "/sys/class/devfreq/dmc/max_freq"
static pthread_mutex_t ram_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  ram_cv = PTHREAD_COND_INITIALIZER;
static const char     *ram_want, *ram_done;
static bool            ram_thread_up;

static void *ram_writer(void *unused)
{
	(void)unused;
	pthread_mutex_lock(&ram_mx);
	for (;;) {
		const char *v;

		while (ram_want == ram_done) pthread_cond_wait(&ram_cv, &ram_mx);
		v = ram_want;
		pthread_mutex_unlock(&ram_mx);
		write_file(DMC_MAX, v);
		pthread_mutex_lock(&ram_mx);
		ram_done = v;
		pthread_cond_broadcast(&ram_cv);
	}
	return NULL;
}

static void ram_settle(void)
{
	struct timespec until;

	clock_gettime(CLOCK_REALTIME, &until);
	until.tv_nsec += 200 * 1000000L;
	if (until.tv_nsec >= 1000000000L) { until.tv_sec++; until.tv_nsec -= 1000000000L; }
	pthread_mutex_lock(&ram_mx);
	while (ram_want != ram_done)
		if (pthread_cond_timedwait(&ram_cv, &ram_mx, &until)) break;
	pthread_mutex_unlock(&ram_mx);
}

/* The two values, one string each: the writer tells a new wish from the last
 * by its pointer */
static const char RAM_SLOW[] = "328000000", RAM_FULL[] = "0";

/* What the ceiling is made of: the screen still (plat_ram_idle) and the
 * launcher's sound on a USB DAC (plat_sound_clocks, below) */
static bool ram_still;

static void ram_apply(void)
{
	char steady[512];
	const char *v;
	pthread_t t;

	snprintf(steady, sizeof steady, "%s/steady-memory", P_USERDATA);
	v = ram_still && !ram_for_sound && access(steady, F_OK) != 0 &&
	    access("/run/zyperos-steady-memory", F_OK) != 0 ? RAM_SLOW : RAM_FULL;
	pthread_mutex_lock(&ram_mx);
	if (!ram_thread_up && pthread_create(&t, NULL, ram_writer, NULL) == 0) {
		pthread_detach(t);
		ram_thread_up = true;
		atexit(ram_settle);
	}
	if (ram_thread_up) {
		ram_want = v;
		pthread_cond_broadcast(&ram_cv);
	}
	pthread_mutex_unlock(&ram_mx);
	/* No thread: the write here, as before */
	if (!ram_thread_up) write_file(DMC_MAX, v);
}

void plat_ram_idle(bool idle)
{
	ram_still = idle;
	ram_apply();
}

/* The DDR's switches so far (devfreq's trans_stat, its last line), for the
 * log; -1 when it does not say */
static long ram_switches(void)
{
	char line[256];
	long n = -1;
	FILE *f = fopen("/sys/class/devfreq/dmc/trans_stat", "re");

	if (!f) return -1;
	while (fgets(line, sizeof line, f))
		if (!strncmp(line, "Total transition", 16) && strchr(line, ':'))
			n = strtol(strchr(line, ':') + 1, NULL, 10);
	fclose(f);
	return n;
}

/* With the DDR held for the sound (below), a USB DAC still twirled a
 * little, more while MP4's lock is dark: #559's lines showed the DDR still
 * in every dark spell and the CPU at 600 MHz, switching about every second
 * and a half under ondemand. So while the launcher's sound plays on a USB
 * DAC the CPU's floor is held at 1008 MHz, its middle step (ondemand still
 * rises above it), and goes back with the DDR's hold. With it the twirl
 * all but went (test builds 1.1.1-dac.1 and dac.2). Diatom writes only the
 * ceiling (scaling_max_freq), so a game's profiles are untouched, and the
 * battery it costs is only while music plays on a USB DAC. */
#define CPU_FLOOR_FOR_SOUND "1008000"
static char cpu_floor_was[16];

static void cpu_floor_for_sound(bool hold)
{
	char buf[16];
	int cur;

	if (hold) {
		if (!cpu_floor_was[0] && file_head(CPUFREQ "scaling_min_freq", buf, sizeof buf) > 0) {
			buf[strcspn(buf, "\n")] = '\0';
			snprintf(cpu_floor_was, sizeof cpu_floor_was, "%s", buf);
		}
		write_file(CPUFREQ "scaling_min_freq", CPU_FLOOR_FOR_SOUND);
	} else if (cpu_floor_was[0]) {
		write_file(CPUFREQ "scaling_min_freq", cpu_floor_was);
	}
	cur = read_int(CPUFREQ "scaling_cur_freq");
	fprintf(stderr, "clocks: the CPU's floor %s, %s kHz (the CPU at %d MHz, %s CPU switches so far)\n",
	        hold ? "held while sound plays on the USB DAC" : "back",
	        hold ? CPU_FLOOR_FOR_SOUND : (cpu_floor_was[0] ? cpu_floor_was : "?"),
	        cur > 0 ? cur / 1000 : -1,
	        file_head(CPUFREQ "stats/total_trans", buf, sizeof buf) > 0 ? strtok(buf, "\n") : "?");
}

/* MP4's music and the menu's on a USB DAC crackled where every game played
 * clean through the same DAC, worse "when I do anything with the console"
 * (Nindzusek on 1.1.0 with three DACs, faintly on headphones too; r00zxx on
 * 1.1.1-rc.4, after MP4's own buffer went to 200 ms and its writer to a
 * real-time priority, #509). What a game does that the shelf does not: it
 * holds the DDR at one rate from its start to its end (Diatom's power
 * profiles, diatom/port/pixel2.c). The shelf and the menus move it to 328
 * MHz after 2 s with nothing pressed and back at the next press (above), and
 * each switch stops the DDR for about 1.5 ms (2026-11-04) while BL31 changes
 * its rate in the vertical blank, and the USB controller's DMA waits it out
 * with everything else that reads memory: a DAC fed an isochronous packet
 * every millisecond gets a gap, which no buffer on our side covers.
 *
 * So while the launcher's sound plays and a USB DAC is in, the DDR stays at
 * its full rate, as in a game, and the shelf's ceiling comes back when the
 * sound stops or the DAC goes. Only with a DAC: on the speaker and the jack,
 * the codec's, testers heard it faintly if at all, and the menu's music plays
 * by default, so holding it there would take the still shelf's saving (69 mW,
 * 2026-11-04) from nearly everyone. Each change is a line, with the DDR's
 * switches so far, so a log tells whether a crackle came with a switch. */
void plat_sound_clocks(bool playing)
{
	/* Not on a DDR with no devfreq. This file is the R36S's too, whose DMC
	 * has one step: the hold there changes nothing */
	bool hold = playing && plat_usb_audio_present() && access(DMC_MAX, F_OK) == 0;

	if (hold == ram_for_sound) return;
	ram_for_sound = hold;
	fprintf(stderr, "memory: %s (%ld DDR switches so far)\n",
	        hold ? "held at its full rate while sound plays on the USB DAC"
	             : "free to slow again, no sound on a USB DAC",
	        ram_switches());
	ram_apply();
	cpu_floor_for_sound(hold);
}

/* ---- the chip's temperature ---- */

/* The RK3326's two sensors, the zones its profile names (px30.dtsi's
 * soc-thermal, the CPU's, and gpu-thermal). Both slow their part at 70 and
 * 85 C and power the handheld off at 115 C (critical, an orderly power-off:
 * see src/heat.h). Found by type, so a kernel that numbers its zones
 * differently is still read right; a zone not there is left out
 * (src/thermal.h). */
#define FAKE_TEMP "/tmp/zyperos_fake_temp"

bool plat_chip_temp(int *mc)
{
	int v = read_int(FAKE_TEMP);

	if (v >= 0) {
		*mc = v < 1000 ? v * 1000 : v;
		return true;
	}
	if ((v = thermal_max_c(plat_profile()->thermal_zones, NULL)) < 0) return false;
	*mc = v * 1000;
	return true;
}

/* ---- charging ---- */

#define RK817_ONLINE RK_CHARGER "/online"

/* The cable: 1 in, 0 out, -1 unreadable. The RK817's input, or the board's
 * own charger input where it has one (RK_DC_ONLINE): in when either says so. */
static int charger_online(void)
{
	int v = read_int(RK817_ONLINE);
	const char *dc = RK_DC_ONLINE;
	int d;

	if (!dc) return v;
	d = read_int(dc);
	if (d == 1 || v == 1) return 1;
	return v == 0 || d == 0 ? 0 : -1;
}

/* What a charger is, from the USB PHY's BC1.2 answer, which plastron's DT
 * hands the charger as an extcon (leds-charging, 2026-11-05): DCP a wall
 * charger, SDP or CDP a computer. rk817-charger's own usb_type is no help: it
 * says DCP whatever is plugged in. */
static ch_kind charge_kind(void)
{
	char path[64], buf[256];
	int i, fd;
	ssize_t n;

	for (i = 0; i < 4; i++) {
		snprintf(path, sizeof path, "/sys/class/extcon/extcon%d/state", i);
		if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) continue;
		n = read(fd, buf, sizeof buf - 1);
		close(fd);
		buf[n > 0 ? n : 0] = '\0';
		if (strstr(buf, "DCP=1")) return CH_WALL;
		if (strstr(buf, "SDP=1") || strstr(buf, "CDP=1")) return CH_COMPUTER;
	}
	return CH_UNKNOWN;
}

bool plat_charge_read(ch_reading *r)
{
	char line[64] = "", st[16] = "";
	int fd = open("/tmp/zyperos_fake_charge", O_RDONLY | O_CLOEXEC), v;
	ssize_t n;

	if (fd >= 0) {
		n = read(fd, line, sizeof line - 1);
		close(fd);
		line[n > 0 ? n : 0] = '\0';
		if (ch_fake_parse(line, r)) return true;
	}
	memset(r, 0, sizeof *r);
	if ((v = read_int(RK_BATTERY "/capacity")) < 0) return false;
	r->pct = v;
	/* Into the battery positive: rk817_charger says Discharging below 0 */
	v = read_int(RK_BATTERY "/current_avg");
	/* -1 is read_int's no answer, and a current of -1 uA is none either */
	r->ma_known = v != -1;
	r->ma = r->ma_known ? v / 1000 : 0;
	r->mv = read_int(RK_BATTERY "/voltage_avg") / 1000;
	v = read_int(RK_BATTERY "/charge_now");
	r->now_mah = v >= 0 ? v / 1000 : -1;
	v = read_int(RK_BATTERY "/charge_full");
	r->full_mah = v > 0 ? v / 1000 : -1;
	r->online = charger_online() == 1;
	if ((fd = open(RK_BATTERY "/status", O_RDONLY | O_CLOEXEC)) >= 0) {
		n = read(fd, st, sizeof st - 1);
		close(fd);
		st[n > 0 ? n : 0] = '\0';
		r->full = !strncmp(st, "Full", 4);
		/* plastron's rk817 says so while the charge limit holds it, and
		 * only with its own input in: a board's own charger input alone
		 * (RK_DC_ONLINE) is no limit's hold */
		r->held = read_int(RK817_ONLINE) == 1 && !strncmp(st, "Not charging", 12);
	}
	r->kind = r->online ? charge_kind() : CH_UNKNOWN;
	return true;
}

/* MENU > Charge Limit: plastron's rk817 driver's end threshold, where it
 * stops charging, and its start threshold, CHARGE_LIMIT_GAP under it, where
 * it charges again: 80% holds between 78 and 80%. Or the fake gauge's file.
 * The driver puts the start 2 under the end itself (RK817_CHARGE_LIMIT_GAP
 * in plastron's 9-px2-rk817-charge-limit.patch says why 2 is safe for the
 * battery), but a system from before that puts it 5 under, 75 to 80%, so
 * the launcher writes the start too. plastron's `make charge-limit-check`
 * holds the two numbers equal. */
#define CHARGE_LIMIT      RK_BATTERY "/charge_control_end_threshold"
#define CHARGE_START      RK_BATTERY "/charge_control_start_threshold"
#define CHARGE_LIMIT_GAP  2
#define CHARGE_LIMIT_FAKE "/tmp/zyperos_fake_charge_limit"

bool plat_charge_limit_supported(void)
{
	return access(CHARGE_LIMIT, W_OK) == 0 || access("/tmp/zyperos_fake_charge", F_OK) == 0;
}

void plat_charge_limit_set(int pct)
{
	char v[8];

	if (pct < 50 || pct > 100) pct = 100;
	snprintf(v, sizeof v, "%d\n", pct);
	if (access(CHARGE_LIMIT, W_OK) == 0) {
		write_file(CHARGE_LIMIT, v);
		/* After the end: the driver checks the start against it, and
		 * writing the end moves the start too. 100 is no limit, with no
		 * start to keep. */
		if (pct < 100) {
			snprintf(v, sizeof v, "%d\n", pct - CHARGE_LIMIT_GAP);
			write_file(CHARGE_START, v);
		}
	} else if (access("/tmp/zyperos_fake_charge", F_OK) == 0) {
		/* write_file is for sysfs, which has the file already */
		FILE *f = fopen(CHARGE_LIMIT_FAKE, "w");

		if (f) {
			fputs(v, f);
			fclose(f);
		}
	}
}

/* ---- battery ---- */

/* A level written to /tmp/zyperos_fake_batt stands in for the gauge, off the
 * charger, for testing the low and empty battery: written from a shell, so it
 * can change while a game runs, and gone at power-off. */
const char *plat_battery_info_path(void)
{
	/* ZYPEROS_BATTERY_DIR stands in for the gauge's folder: a host shot's
	 * About with a battery in it (tools/i18n-shots.py's BATTERY_DIRS) */
	const char *dir = getenv("ZYPEROS_BATTERY_DIR");

	return dir && *dir ? dir : RK_BATTERY;
}

bool plat_battery(int *pct, bool *charging)
{
	int fake = read_int("/tmp/zyperos_fake_batt");
	char st[32] = { 0 };
	FILE *s;
	int v;

	if (charging) *charging = false;
	if (fake >= 0) {
		if (pct) *pct = fake;
		return true;
	}
	if (pct) {
		if ((v = read_int(RK_BATTERY "/capacity")) < 0) return false;
		*pct = v;
	}
	if (charging) {
		/* The cable, not the battery's status (src/charging_rule.h):
		 * rk817_charger says Discharging on the cable with a full battery,
		 * and Auto Off powered a plugged-in device down, twice on
		 * 2026-11-04. */
		v = charger_online();
		if (v == 0 || v == 1) {
			*charging = charging_from(v, NULL);
			return true;
		}
		/* The status is read only where online gives no answer: an
		 * explicit zero wins over one that still says Charging or Full. */
		if ((s = fopen(RK_BATTERY "/status", "r"))) {
			bool read = fgets(st, sizeof st, s) != NULL;
			if (read) *charging = charging_from(v, st);
			fclose(s);
			if (read) return true;
		}
	}
	return pct != NULL;
}
