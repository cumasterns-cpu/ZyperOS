/* SPDX-License-Identifier: GPL-3.0-only */
/* The TrimUI Brick (TG3040): the display, the buttons that arrive on three
 * different devices, the LEDs, the codec, the panel backlight, the battery,
 * and where things live on its card. Everything here is what makes a Brick a
 * Brick; the rest of ZyperOS reaches it through platform.h and device.h. */
#include "gadget.h"
#include "charging.h"
#include "charging_rule.h"
#include "atomic.h"
#include "bootlock.h"
#include "bootmount.h"
#include "audioout.h"
#include "clamp.h"
#include "db.h"
#include "device.h"
#include "fileio.h"
#include "linkowner.h"
#include "linksteps.h"
#include "fnswitch.h"   /* the FN switch's job: plat_mute_poll mutes while it holds Mute */
#include "nightkeep.h"
#include "levels.h"
#include "panelgamma.h"
#include "panelgamma_sunxi.h"
#include "sunxi_layer.h"
#include "portmenu.h"   /* plat_load_screen: the still's form */
#include "platform.h"
#include "screenfx_draw.h"
#include "inengine.h"   /* ie_code: the power key by the profile's table */
#include "thermal.h"
#include "wdog.h"
#include "keymap.h"
#include "spawn.h"     /* plat_wifi_radio_on: the Wi-Fi script */
#include "stickcal.h"  /* plat_stick_gains: the host's stand-in reader */
#ifdef ZYPEROS_DESK
#include "desk.h"
#include "deskcable.h"
#include "usbport.h"   /* plat_usb_port: the worn profile's port */
#endif
#include "usbdrive_pics.h"   /* plat_save_screen_hidden: usbdrive's pictures' size */

/* The Brick's own hardware: a device build's alone (mk/cross.mk). The host
 * build (mk/native.mk, ZYPEROS_DESK) takes the host's half beside it on
 * Linux as on a Mac, since a Linux computer has none of the Brick's pins,
 * panel, codec or input devices either: its shots and checks never read that
 * computer's own GPIOs, sysfs, thermal zones or input devices, where a Mac's
 * read nothing. With __linux__ alone choosing it, the Linux host ran this
 * half, and its shots were not the Mac's (2026-12-03: the mute switch, Screen
 * Colors' Saturation and the Sticks row). */
#if defined(__linux__) && !defined(ZYPEROS_DESK)
#define BRICK_HW 1
#endif

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#ifdef BRICK_HW
#include <linux/input.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include "evcode_linux.h"   /* the profiles' codes, held to Linux's */
#include <sys/ioctl.h>
#include <sys/wait.h>
#endif
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static SDL_Window *win;
static SDL_Renderer *ren;
/* A panel of another size than the canvas (src/canvas.h): the Smart Pro's
 * 1280x720 under its 1624x912 canvas, the Brick Pro's 1024x768 under its
 * 1184x888. The canvas is drawn into screen_tex,
 * at its own size, and plat_present scales it onto the whole panel
 * (screen_dst). NULL where the panel is the canvas (the Brick's 1024x768,
 * the host's desktop): the window is the screen, as it always was. */
static SDL_Texture *screen_tex;
static SDL_Rect     screen_dst;
/* A video picture under the screen for the next present (plat_video_under),
 * where the screen is screen_tex */
static struct { bool on, has_src; SDL_Texture *tex; SDL_Rect src, dst; SDL_Color bg; } under;

#define BITS_PER_LONG   (8 * (int)sizeof(long))
#define NLONGS(max)     (((max) + BITS_PER_LONG) / BITS_PER_LONG)
#define BIT_IS_SET(a,b) (((a)[(b) / BITS_PER_LONG] >> ((b) % BITS_PER_LONG)) & 1UL)

static int fd_pad = -1;     /* "Brick Gamepad": every button, the volume keys too */
static int fd_keys = -1;    /* "sunxi-keyboard": declares the volume keys, never sends them */
static int fd_power = -1;   /* "axp2202-pek" */
static int jack_fd = -1;    /* "audiocodec sunxi Audio Jack": the jack switch, for the settings */

/* ZYPEROS_INPUT_DEBUG=1 logs raw evdev codes, so one press tells you exactly
 * which device a control arrives on. */
static int dbg_input;

const char *P_ROOT = "/mnt/SDCARD/ZyperOS";
const char *P_CARD = "/mnt/SDCARD";
const char *P_ROMS = "/mnt/SDCARD/Roms";
/* The card folder of the device built for: the Brick's own, or the Smart
 * Pro's, which runs this platform layer too (mk/cross.mk) */
#ifndef ZYPEROS_DEVICE_ID
#define ZYPEROS_DEVICE_ID "brick"
#endif
const char *P_USERDATA = "/mnt/SDCARD/.userdata/" ZYPEROS_DEVICE_ID;

/* ---- the boot screen's theme ---- */

/* theme.txt on the card's boot partition (src/boottheme.h), which U-Boot's
 * boot.scr reads (plastron's board/zyperos/bootstate.cmd) and puts on the
 * kernel's line for the splash (splash-fb.c's theme_light). The Brick's start
 * keeps the partition mounted read-only at /boot for good (plastron's
 * init.d/brick: the closed files the system links to), and the same device
 * mounted a second time with other flags is refused, so it is made writable
 * where it is for the write, and read-only again after, as System Update does
 * (update/slots.c). Never at the same moment as System Update's confirm,
 * which writes bootstate.txt at the same ten seconds into a start
 * (src/shelf_draw.c) and would make /boot read-only under this write: the
 * two take the boot partition's lock (src/bootlock.h). Without /boot (a
 * system that never mounted it), mounted at BOOT_RUN for the write and let go
 * of, as the Pixel 2 does. Written whole under another name and renamed over,
 * so a cut write leaves the old file, which boot.scr reads as it was. A step
 * that fails says which and why. The Smart Pro's system is the Brick's, its
 * boot partition the same partition 1 at /boot. */
#define BOOT_DEV "/dev/mmcblk0p1"
#define BOOT_RUN "/run/zyperos-boot-theme"

#ifdef BRICK_HW
static int boot_theme_failed(const char *step, const char *what)
{
	fprintf(stderr, "boot theme: %s %s: %s\n", step, what, strerror(errno));
	return 0;
}

/* Where BOOT_DEV is mounted, into dir, and whether read-only: false when it
 * is not mounted (src/bootmount.h, the finder System Update uses too) */
static bool boot_mounted(char *dir, size_t n, bool *ro)
{
	static char text[16384];
	FILE *f = fopen("/proc/mounts", "r");
	size_t got;
	int r = 0;

	if (!f) return false;
	got = fread(text, 1, sizeof text - 1, f);
	fclose(f);
	text[got] = '\0';
	if (!bootmount_find(text, BOOT_DEV, NULL, dir, n, &r)) return false;
	*ro = r != 0;
	return true;
}
#endif

int plat_boot_theme(const char *text)
{
#ifdef BRICK_HW
	const unsigned long flags = MS_NOATIME | MS_NOSUID | MS_NODEV;
	char dir[256], path[320], tmp[320];
	size_t len = strlen(text);
	bool ro = false, remounted = false, mounted = false;
	int lock, fd, ok;

	/* A computer, or a system with no card's boot partition */
	if (access(BOOT_DEV, F_OK) != 0) return 0;
	if ((lock = bootlock_take(BOOTLOCK_WAIT_MS)) < 0) {
		boot_theme_failed("lock", BOOTLOCK_PATH);
		return -1;
	}
	if (boot_mounted(dir, sizeof dir, &ro)) {
		if (ro) {
			if (mount(BOOT_DEV, dir, "vfat", MS_REMOUNT | flags, "")) {
				boot_theme_failed("remount read-write", dir);
				bootlock_drop(lock);
				return -1;
			}
			remounted = true;
		}
	} else {
		mkdir(BOOT_RUN, 0700);
		if (mount(BOOT_DEV, BOOT_RUN, "vfat", flags | MS_NOEXEC, "")) {
			boot_theme_failed("mount", BOOT_DEV);
			bootlock_drop(lock);
			return -1;
		}
		snprintf(dir, sizeof dir, "%s", BOOT_RUN);
		mounted = true;
	}
	snprintf(path, sizeof path, "%s/theme.txt", dir);
	snprintf(tmp, sizeof tmp, "%s/theme.new", dir);
	/* O_CLOEXEC: a program another thread starts meanwhile never keeps it,
	 * and the read-only remount busy with it */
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
	if (remounted && mount(BOOT_DEV, dir, "vfat", MS_REMOUNT | MS_RDONLY | flags, ""))
		boot_theme_failed("remount read-only", dir);
	if (mounted && umount(BOOT_RUN)) {
		boot_theme_failed("umount", BOOT_RUN);
		if (umount2(BOOT_RUN, MNT_DETACH)) boot_theme_failed("detach", BOOT_RUN);
	}
	bootlock_drop(lock);
	return ok ? 1 : -1;
#else
	(void)text;
	return 0;
#endif
}
const char *P_SHARED = "/mnt/SDCARD/.userdata/shared";
/* Over The Hare's page. On the card rather than in the binary so it can be
 * restyled with a text editor and a reload, which is the whole argument for
 * a file-transfer feature existing at all. */
const char *P_WEB = "/mnt/SDCARD/ZyperOS/res/web";

const char *P_FONT = "/mnt/SDCARD/ZyperOS/menu.ttf";

SDL_Renderer *plat_renderer(void) { return ren; }

/* `sig` to every process whose name is `name` ("splash", "gauge"): by name,
 * as nothing here knows their pids; none running is nothing to tell */
static void signal_named(const char *name, int sig)
{
	DIR *proc = opendir("/proc");
	struct dirent *e;
	char want[32];

	snprintf(want, sizeof want, "%s\n", name);
	while (proc && (e = readdir(proc))) {
		char path[64], comm[32] = { 0 };
		int fd;

		if (e->d_name[0] < '1' || e->d_name[0] > '9') continue;
		snprintf(path, sizeof path, "/proc/%s/comm", e->d_name);
		if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) continue;
		if (read(fd, comm, sizeof comm - 1) > 0 && !strcmp(comm, want))
			kill(atoi(e->d_name), sig);
		close(fd);
	}
	if (proc) closedir(proc);
}

/* The boot animation is plastron's splash, drawing into the framebuffer's
 * last page until ZyperOS draws. EGL's setup moves the screen to an empty page
 * before ZyperOS has drawn anything, which the splash puts back; so it is told
 * when the next move is ZyperOS's first frame, with a SIGUSR1, as on the
 * Pixel 2. */
static void signal_splash(int sig) { signal_named("splash", sig); }

/* The screens' shader is on this frame already (plat_screen_finish) */
static bool fx_done;

/* CRT Curved's frame: while the screens' shader bends, ZyperOS draws into
 * this texture of the screen's size instead of the window, and the bend
 * draws it onto the window (plat_screen_finish), as the Pixel 2 bends its
 * screen_tex. Reading the window back instead (sfx_bend_target) stalls a
 * GPU that draws in tiles, the Brick's PowerVR, for a whole frame's pixels
 * every frame. Made the first time the curve is on; while it is off ZyperOS
 * draws straight into the window as before, so a frame without the curve
 * costs what it did. */
static SDL_Texture *bend_tex;

static bool bending(void) { return sfx_on() && sfx_curved(); }

/* The window, as a render target: the window itself, screen_tex on a panel
 * of another shape (show_scaled), or in the host's desk mode the texture its
 * screen is drawn into, which goes to the window at present
 * (src/device/desk.h) */
static SDL_Texture *window_target(void)
{
#ifdef ZYPEROS_DESK
	if (desk_on()) return desk_screen();
#endif
	return screen_tex;
}

/* Where ZyperOS's frame goes: bend_tex while the curve is on, else the
 * window (also when bend_tex cannot be made: the bend reads back then) */
static SDL_Texture *screen_target(void)
{
	if (!bending()) return window_target();
	if (!bend_tex) {
		bend_tex = SDL_CreateTexture(ren, PLAT_TARGET_FORMAT, SDL_TEXTUREACCESS_TARGET,
		                             ZYPEROS_SCREEN_W, ZYPEROS_SCREEN_H);
		if (bend_tex) SDL_SetTextureBlendMode(bend_tex, SDL_BLENDMODE_NONE);
		else fprintf(stderr, "screens' shader: no texture for the curve (%s); "
		             "it reads the screen back\n", SDL_GetError());
	}
	return bend_tex;
}

/* The shader on the frame where it is: CRT Curved's bend draws bend_tex
 * onto the window (or, the frame it came on, which went to the window,
 * reads it back and draws it again), then the mask multiplies it. The
 * Brick's own rows offer none of the old screens (plat_gpu_shaders), so on
 * the Brick this is Off and nothing until they do; the host, which shows
 * the Pixel 2's screens, has them. */
void plat_screen_finish(void)
{
	SDL_Rect all = { 0, 0, ZYPEROS_SCREEN_W, ZYPEROS_SCREEN_H };
	bool in_tex = bend_tex && SDL_GetRenderTarget(ren) == bend_tex;

	if (in_tex && !bending()) {
		/* The curve went off with this frame in bend_tex: the frame as it is */
		SDL_SetRenderTarget(ren, window_target());
		SDL_RenderCopy(ren, bend_tex, NULL, &all);
		in_tex = false;
	}
	if (fx_done || !sfx_on()) return;
	fx_done = true;
	if (sfx_curved()) {
		if (in_tex) {
			Uint8 cr, cg, cb, ca;

			SDL_SetRenderTarget(ren, window_target());
			SDL_GetRenderDrawColor(ren, &cr, &cg, &cb, &ca);
			SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
			SDL_RenderClear(ren);
			SDL_SetRenderDrawColor(ren, cr, cg, cb, ca);
			sfx_draw_curved(ren, bend_tex, &all, 0.0);
		} else {
			sfx_bend_target(ren, ZYPEROS_SCREEN_W, ZYPEROS_SCREEN_H);
		}
	}
	sfx_draw_mask(ren, ZYPEROS_SCREEN_W, ZYPEROS_SCREEN_H, &all, 0.0);
}

bool plat_screen_shader_in_frame(void) { return sfx_on(); }

/* The canvas onto a panel of another size: the video under it if there is
 * one (at the panel's own resolution, its rectangle scaled as the canvas
 * is), then the canvas, the screens' shader on it already. Over a video the
 * canvas went into a clear texture, which SDL's blend premultiplied, so it
 * goes over with ONE; with none it is copied as it is, alpha ignored, as the
 * Brick's window shows it. */
static void show_scaled(void)
{
	SDL_SetRenderTarget(ren, NULL);
	SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
	SDL_RenderClear(ren);
	if (under.on) {
		static SDL_BlendMode premul;
		float sx = (float)screen_dst.w / ZYPEROS_SCREEN_W, sy = (float)screen_dst.h / ZYPEROS_SCREEN_H;
		SDL_FRect r = { screen_dst.x + under.dst.x * sx, screen_dst.y + under.dst.y * sy,
		                under.dst.w * sx, under.dst.h * sy };
		SDL_Rect bg = screen_dst;

		if (!premul)
			premul = SDL_ComposeCustomBlendMode(
				SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
				SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
		SDL_SetRenderDrawColor(ren, under.bg.r, under.bg.g, under.bg.b, 255);
		SDL_RenderFillRect(ren, &bg);
		if (under.tex) SDL_RenderCopyF(ren, under.tex, under.has_src ? &under.src : NULL, &r);
		SDL_SetTextureBlendMode(screen_tex, premul);
		under.on = false;
	} else {
		SDL_SetTextureBlendMode(screen_tex, SDL_BLENDMODE_NONE);
	}
	SDL_RenderCopy(ren, screen_tex, NULL, &screen_dst);
	SDL_RenderPresent(ren);
	SDL_SetRenderTarget(ren, screen_tex);
}

/* Kept only in the host's desk mode, which draws on its screen texture
 * (window_target). The Brick draws on the window, whose back buffer after
 * SDL_RenderPresent is one of fb0's pages as Imagination's EGL left it,
 * not the frame just shown. bend_tex would keep it, but while it is in use
 * the shader is in the frame, and no frame is drawn over the last then. */
bool plat_screen_kept(void)
{
#ifdef ZYPEROS_DESK
	return desk_on();
#else
	return false;
#endif
}

/* The Brick's panel is the screen, so drawing to the screen is drawing to the
 * window (on a panel of another size than the canvas, show_scaled). The first present tells
 * the splash first, and goes on the kernel's clock beside the splash's own
 * lines, so the boot from power to shelf reads off one log, as on the
 * Pixel 2. The draw color is put back, as ZyperOS expects it to stay. */
void plat_present(void)
{
	static bool shown;
	Uint8 r, g, b, a;

	/* A video under a scaled canvas goes under it on the panel alone
	 * (show_scaled), so a shot of it is put together as the panel shows it;
	 * on the Brick's own panel and under the curve the picture is in the
	 * frame already */
	plat_grab_frame(ren, under.on ? &(plat_under){ under.tex, under.src, under.dst, under.bg } : NULL);
	wdog_feed();                    /* the loop came round (wdog.h) */
	plat_overlay_present(ren);
	plat_screen_finish();
	if (!shown) {
		signal_splash(SIGUSR1);
#ifdef BRICK_HW
		struct timespec now;
		char line[64];
		int fd;

		clock_gettime(CLOCK_BOOTTIME, &now);
		snprintf(line, sizeof line, "zyperos: first frame at %.3f s\n",
		         now.tv_sec + now.tv_nsec / 1e9);
		if ((fd = open("/dev/kmsg", O_WRONLY | O_CLOEXEC)) >= 0) {
			if (write(fd, line, strlen(line)) < 0) { /* not fatal */ }
			close(fd);
		}
#endif
		shown = true;
	}
#ifdef ZYPEROS_DESK
	if (desk_on()) desk_present(ren);
	else
#endif
	if (screen_tex) {
		SDL_GetRenderDrawColor(ren, &r, &g, &b, &a);
		show_scaled();
		SDL_SetRenderDrawColor(ren, r, g, b, a);
	} else {
		SDL_RenderPresent(ren);
	}
	fx_done = false;
	/* The next frame into bend_tex while the curve is on */
	if (bending()) SDL_SetRenderTarget(ren, screen_target());
}
/* The window, or screen_tex on a panel of another size, or bend_tex */
void plat_draw_to_screen(void) { SDL_SetRenderTarget(ren, screen_target()); }

/* The texture the window's frame is kept in where there is one: the desk's
 * screen, screen_tex on a panel of another size (the curve's frame is
 * drawn onto it). The Brick's own panel is drawn straight into: NULL */
SDL_Texture *plat_shown(void) { return window_target(); }

/* The Brick's screen is its panel: the picture goes straight into the frame,
 * and what is drawn after it lands on top of it. On a panel of another size
 * the picture waits for the present (show_scaled), at the panel's own
 * pixels, and the screen is cleared to nothing, so it shows through wherever
 * this frame draws nothing; under CRT Curved it goes into the frame as on the
 * Brick, so the curve bends it with the rest. */
void plat_video_under(SDL_Texture *tex, const SDL_Rect *src, const SDL_Rect *dst, SDL_Color bg)
{
	SDL_BlendMode mode;

	if (!screen_tex || bending()) {
		SDL_SetRenderDrawColor(ren, bg.r, bg.g, bg.b, 255);
		SDL_RenderClear(ren);
		if (tex) SDL_RenderCopy(ren, tex, src, dst);
		return;
	}
	under.on = true;
	under.tex = tex;
	under.has_src = src != NULL;
	under.src = src ? *src : (SDL_Rect){ 0, 0, 0, 0 };
	under.dst = dst ? *dst : (SDL_Rect){ 0, 0, 0, 0 };
	under.bg = bg;
	SDL_SetRenderTarget(ren, screen_tex);
	SDL_GetRenderDrawBlendMode(ren, &mode);
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
	SDL_SetRenderDrawColor(ren, 0, 0, 0, 0);
	SDL_RenderClear(ren);
	SDL_SetRenderDrawBlendMode(ren, mode);
}

/* No splash --still to hold a picture while a port loads (the Brick's
 * splash-fb has none; sd/brick/device.sh's HAS_PORT_STILL) */
bool plat_save_screen(const char *path) { (void)path; return false; }

#ifdef BRICK_HW
/* Flash Drive's pictures for usbdrive (src/usbdrive_screen.c): the frame
 * just drawn, never shown, read back and made 480 rows at the canvas's
 * shape (src/usbdrive_pics.h), 640x480 on a 4:3 one and 854x480 on the
 * Smart Pro's 1624x912, the size usbdrive's atlas is laid out in, landscape
 * (the Brick's panel is not turned), as raw XRGB8888. usbdrive's page on
 * the Brick (plastron's package/usbdrive/src/panel_fb.c) scales it up to
 * the panel again. Each picture is the average of the frame pixels under
 * it (1.6 x 1.6 on a canvas 768 high, 1.9 on the Smart Pro's), two taps a
 * way, so text keeps its weight. A few frames at Flash Drive's start: a
 * read back here costs nothing a game would see. */
/* usbdrive's pictures' size: src/usbdrive_pics.h's UD_SAVE_W and
 * UD_SAVE_H, the units its atlas is written in (a file's format, not a
 * place on this screen) */
#define SAVE_W UD_SAVE_W
#define SAVE_H UD_SAVE_H
bool plat_save_screen_hidden(const char *path)
{
	const int w = ZYPEROS_SCREEN_W, h = ZYPEROS_SCREEN_H;
	uint32_t *in = malloc((size_t)w * h * 4), *out = malloc((size_t)SAVE_W * SAVE_H * 4);
	bool ok = false;
	FILE *f;
	int x, y;

	if (in && out && SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_XRGB8888, in, w * 4) == 0) {
		for (y = 0; y < SAVE_H; y++) {
			/* The source rows the picture's row covers: its two edges */
			int y0 = y * h / SAVE_H, y1 = ((y + 1) * h - 1) / SAVE_H;

			for (x = 0; x < SAVE_W; x++) {
				int x0 = x * w / SAVE_W, x1 = ((x + 1) * w - 1) / SAVE_W;
				uint32_t a = in[(size_t)y0 * w + x0], b = in[(size_t)y0 * w + x1];
				uint32_t c = in[(size_t)y1 * w + x0], d = in[(size_t)y1 * w + x1];
				uint32_t v = 0;
				int k;

				for (k = 0; k < 24; k += 8)
					v |= (((a >> k & 255) + (b >> k & 255) + (c >> k & 255) + (d >> k & 255) + 2) / 4) << k;
				out[(size_t)y * SAVE_W + x] = v;
			}
		}
		if ((f = fopen(path, "wb"))) {
			ok = fwrite(out, 4, (size_t)SAVE_W * SAVE_H, f) == (size_t)SAVE_W * SAVE_H;
			if (fclose(f) != 0) ok = false;
		}
	}
	free(in);
	free(out);
	return ok;
}
#else
/* The host has no usbdrive to leave pictures for */
bool plat_save_screen_hidden(const char *path) { (void)path; return false; }
#endif
/* The panel as it is seen, landscape (the Smart Pro's kernel turns its
 * 720x1280 panel into a 1280x720 framebuffer): fb0's page, which the window
 * fills and a port draws */
static void panel_seen(int *w, int *h)
{
	const device_profile *p = plat_profile();

	*w = p->screen.turn % 180 ? p->screen.panel_h : p->screen.panel_w;
	*h = p->screen.turn % 180 ? p->screen.panel_w : p->screen.panel_h;
}

/* The still portkeys keeps under the in-game menu over a port
 * (src/portmenu.h, tools/pkfb.h): "ZPST", the width and the height, then the
 * panel's rows as fb0's page held them, XRGB8888. A page is the panel as it
 * is seen (panel_seen), landscape and never turned back: the Brick's is the
 * canvas, the Smart Pro's 1280x720 under its 1624x912 canvas, which the menu
 * draws it over whole (paused_backdrop) as it draws its own pages; its alpha,
 * which the page's bytes leave as the GPU wrote it, made opaque. A still of
 * another size is no page of this panel's and has none. */
SDL_Texture *plat_load_screen(const char *path)
{
	FILE *f = fopen(path, "rb");
	unsigned char hdr[8];
	uint32_t *px = NULL;
	SDL_Surface *sf = NULL;
	SDL_Texture *tex = NULL;
	size_t i, n;
	int w, h, pw, ph;

	if (!f) return NULL;
	if (fread(hdr, 1, sizeof hdr, f) != sizeof hdr || memcmp(hdr, PORT_MENU_MAGIC, 4)) goto done;
	w = hdr[4] | hdr[5] << 8;
	h = hdr[6] | hdr[7] << 8;
	panel_seen(&pw, &ph);
	if (w != pw || h != ph) {
		fprintf(stderr, "port menu: the still is %dx%d, the panel %dx%d; none\n", w, h, pw, ph);
		goto done;
	}
	n = (size_t)w * (size_t)h;
	if (!(sf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888))) goto done;
	if (sf->pitch != w * 4 && !(px = malloc(n * 4))) goto done;
	if (fread(px ? px : sf->pixels, 4, n, f) != n) goto done;
	for (i = 0; i < (size_t)h; i++) {
		uint32_t *row = (uint32_t *)((uint8_t *)sf->pixels + i * (size_t)sf->pitch);
		size_t x;

		if (px) memcpy(row, px + i * (size_t)w, (size_t)w * 4);
		for (x = 0; x < (size_t)w; x++) row[x] |= 0xFF000000u;
	}
	tex = SDL_CreateTextureFromSurface(ren, sf);
done:
	if (sf) SDL_FreeSurface(sf);
	free(px);
	fclose(f);
	return tex;
}

bool plat_video_init(void)
{
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
#ifdef BRICK_HW
	SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengl");
	/* plastron loads the GPU's display driver while ZyperOS starts rather than
	 * before it, as nothing needs it until here: so this waits for it, which
	 * it normally doesn't have to. Only where it is plastron's module, which
	 * shows in /sys/module once loaded; 2 s at most. */
	if (access("/usr/lib/brick/dc_sunxi.ko", F_OK) == 0) {
		unsigned t0 = plat_now_ms(), waited;

		while (access("/sys/module/dc_sunxi", F_OK) != 0 && plat_now_ms() - t0 < 2000)
			usleep(2000);
		waited = plat_now_ms() - t0;
		if (waited >= 2)
			fprintf(stderr, "video: waited %u ms for the GPU's display driver\n", waited);
	}
#endif
	if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
		fprintf(stderr, "video init: %s\n", SDL_GetError());
		return false;
	}
	SDL_ShowCursor(SDL_DISABLE);
	/* A host build run by a check or for a shot (ZYPEROS_HEADLESS set, with
	 * SDL_VIDEODRIVER=dummy) puts no window on the desktop of whoever is using
	 * the computer: the window is hidden and the software renderer draws it,
	 * which needs no OpenGL. SDL's offscreen driver would do as well but gives
	 * every window OpenGL by default and fails without an EGL library; dummy
	 * has no GL at all. The checks draw in software anyway. */
	bool headless = getenv("ZYPEROS_HEADLESS") != NULL;
#ifdef ZYPEROS_DESK
	/* A window on a computer: desk mode, the handheld's panel at a zoom */
	if (!headless && desk_on()) {
		if (!desk_video_init(&win, &ren)) return false;
		SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
		SDL_RendererInfo info;
		if (SDL_GetRendererInfo(ren, &info) == 0)
			fprintf(stderr, "renderer: %s, driver: %s, vsync %s\n", info.name, SDL_GetCurrentVideoDriver(),
			        (info.flags & SDL_RENDERER_PRESENTVSYNC) ? "granted" : "DECLINED (requested)");
		return true;
	}
#endif
	/* The panel as it is seen (panel_seen): the canvas itself where it is
	 * the panel's size, else the canvas scaled onto it (show_scaled). A
	 * shot's hidden window is the canvas: the shot is the canvas's pixels. */
	int pw, ph;
	panel_seen(&pw, &ph);
	bool scaled = !headless && (pw != ZYPEROS_SCREEN_W || ph != ZYPEROS_SCREEN_H);
	int ww = scaled ? pw : ZYPEROS_SCREEN_W;
	int wh = scaled ? ph : ZYPEROS_SCREEN_H;

	win = SDL_CreateWindow("ZyperOS", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, ww, wh,
	                       headless ? SDL_WINDOW_HIDDEN : SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
	if (!win) {
		fprintf(stderr, "window: %s\n", SDL_GetError());
		return false;
	}
	ren = SDL_CreateRenderer(win, -1, headless ? SDL_RENDERER_SOFTWARE
	                                           : SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (!ren) {
		fprintf(stderr, "renderer: %s\n", SDL_GetError());
		return false;
	}
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
	if (scaled) {
		screen_tex = SDL_CreateTexture(ren, PLAT_TARGET_FORMAT, SDL_TEXTUREACCESS_TARGET,
		                               ZYPEROS_SCREEN_W, ZYPEROS_SCREEN_H);
		if (!screen_tex) {
			fprintf(stderr, "screen texture: %s\n", SDL_GetError());
			return false;
		}
		screen_dst = (SDL_Rect){ 0, 0, ww, wh };
		SDL_SetRenderTarget(ren, screen_tex);
		fprintf(stderr, "video: the %dx%d canvas scaled onto a %dx%d panel\n",
		        ZYPEROS_SCREEN_W, ZYPEROS_SCREEN_H, ww, wh);
	}
	/* Whether vsync was GRANTED, not whether it was asked for. PRESENTVSYNC
	 * is a request the driver may decline in silence, and the shelf loop has
	 * no delay in it - so a declined request is not a slower animation, it is
	 * an uncapped loop presenting mid-scanout. This line existed and read
	 * info.name only, which is how the request came to be talked about as if
	 * it were the result. */
	SDL_RendererInfo info;
	if (SDL_GetRendererInfo(ren, &info) == 0)
		fprintf(stderr, "renderer: %s, driver: %s, vsync %s\n",
		        info.name, SDL_GetCurrentVideoDriver(),
		        (info.flags & SDL_RENDERER_PRESENTVSYNC) ? "granted"
		                                                 : "DECLINED (requested)");
	/* The cube turns two offscreen faces, so this is load-bearing rather than
	 * informational: without it the vertical shelves have nothing to draw. */
	if (SDL_GetRendererInfo(ren, &info) == 0)
		fprintf(stderr, "renderer: render-to-texture %s\n",
		        (info.flags & SDL_RENDERER_TARGETTEXTURE) ? "available"
		                                                  : "MISSING");
	return true;
}

void plat_video_quit(void)
{
	plat_osd_forget();
	sfx_forget();
	if (bend_tex) { SDL_DestroyTexture(bend_tex); bend_tex = NULL; }
if (screen_tex) { SDL_DestroyTexture(screen_tex); screen_tex = NULL; }
	under.on = false;
#ifdef ZYPEROS_DESK
	desk_video_quit();
#endif
	if (ren) { SDL_DestroyRenderer(ren); ren = NULL; }
	if (win) { SDL_DestroyWindow(win); win = NULL; }
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

#ifdef BRICK_HW
/* Every input device this file wants, found by what each reports, not by
 * number, in one pass, as pixel2.c finds the Pixel 2's: there is no udev, and
 * enumeration order is not a promise. Every node is kept but the ones not
 * wanted, as closing one waits out an RCU grace period in the kernel. */
static void input_scan(void)
{
	unsigned long keys[NLONGS(KEY_MAX)], sw[NLONGS(SW_MAX)];
	char path[32];
	int i, fd;

	for (i = 0; i < 32; i++) {
		bool kept = true;

		snprintf(path, sizeof path, "/dev/input/event%d", i);
		if ((fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC)) < 0) continue;
		memset(keys, 0, sizeof keys);
		memset(sw, 0, sizeof sw);
		ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
		ioctl(fd, EVIOCGBIT(EV_SW, sizeof sw), sw);
		if (fd_pad < 0 && BIT_IS_SET(keys, BTN_SOUTH)) {
			int code;

			fd_pad = fd;
			/* The sticks its profile reads (the Smart Pro's two), told to
			 * the engine (src/inengine.h); the Brick's pad has none */
			for (code = 0; code <= ABS_MAX; code++) {
				struct input_absinfo ax;

				if (!plat_in_wants_axis(code) || ioctl(fd, EVIOCGABS(code), &ax) != 0) continue;
				plat_in_axis(code, ax.value, ax.minimum, ax.maximum, ax.flat);
				fprintf(stderr, "input: axis %d %d..%d, flat %d\n", code, ax.minimum, ax.maximum, ax.flat);
			}
		} else if (fd_keys < 0  && BIT_IS_SET(keys, KEY_VOLUMEUP))        fd_keys = fd;
		else if (fd_power < 0 && BIT_IS_SET(keys, KEY_POWER))           fd_power = fd;
		else if (jack_fd < 0  && BIT_IS_SET(sw, SW_HEADPHONE_INSERT))   jack_fd = fd;
		else kept = false;
		if (!kept) close(fd);
	}
}
#endif

bool plat_input_init(void)
{
	char marker[512];
	snprintf(marker, sizeof marker, "%s/.input_debug", P_ROOT);
	dbg_input = getenv("ZYPEROS_INPUT_DEBUG") != NULL || access(marker, F_OK) == 0;
#ifdef BRICK_HW
	if (fd_pad < 0 || fd_keys < 0 || fd_power < 0) input_scan();
	if (fd_pad < 0)   fprintf(stderr, "input: no gamepad found\n");
	if (fd_keys < 0)  fprintf(stderr, "input: no volume keys found\n");
	if (fd_power < 0) fprintf(stderr, "input: no power key found\n");
#endif
	return true;
}

/* Throw away everything that queued up while a game owned the screen. */
void plat_input_flush(void)
{
	SDL_Event e;
#ifdef ZYPEROS_DESK
	/* Desk mode keeps what is not a stale press: its socket's commands, the
	 * window closed, a controller plugged in */
	if (desk_on()) desk_flush();
	else
#endif
	{
		SDL_PumpEvents();
		while (SDL_PollEvent(&e)) { }
	}
#ifdef BRICK_HW
	{
		struct input_event ev;
		int fds[3], i;
		fds[0] = fd_power; fds[1] = fd_keys; fds[2] = fd_pad;
		for (i = 0; i < 3; i++)
			while (fds[i] >= 0 &&
			       read(fds[i], &ev, sizeof ev) == (ssize_t)sizeof ev) { }
	}
#endif
	plat_menu_forget();
}

/* No wait, as on the Pixel 2: the keys are read straight from the kernel, and
 * a boot on plastron makes no input noise (three recorded 2026-10-12: a plain
 * one, power held, buttons pressed, had nothing but the presses themselves),
 * so emptying the queues is enough. The 350 ms this replaces waited out
 * TrimUI's input daemon. */
void plat_input_settle(in_state *st)
{
	plat_input_flush();
	memset(st, 0, sizeof *st);
}

/* The descriptors stay open: they are display-independent. */
void plat_input_quit(void) { }

/* The in-game menu over a stopped port: the pad, the volume keys and POWER
 * held by this process alone (EVIOCGRAB, the kernel's own way to have a
 * device's events to oneself), as long as it runs. On the Pixel 2 portkeys
 * empties the port's queues of the menu's presses after it, through copies
 * of the port's own files (pidfd_getfd), which this 4.9 kernel has not
 * (pidfds came in 5.3, pidfd_getfd in 5.6): held here, the stopped port's
 * queues get none of them, the A that chose Continue included. The kernel
 * lets go as the process ends, crashed or not. Never on a computer: desk
 * mode reads the computer's own keys there. */
void plat_input_alone(void)
{
#ifdef BRICK_HW
	const int fds[3] = { fd_pad, fd_keys, fd_power };
	int i, held = 0;

	for (i = 0; i < 3; i++)
		if (fds[i] >= 0 && ioctl(fds[i], EVIOCGRAB, 1) == 0) held++;
	fprintf(stderr, "input: %d of the buttons' devices held for the menu over the port\n", held);
#endif
}

/* The rumble motor's buzz, for a Rumble row's step: PH3 (GPIO 227) on the
 * AXP2202's BLDO3 rail, which testers' Bricks buzzed from kit
 * v1.0.7-kit.1's Hardware Check. The same duty cycle as a game's
 * (diatom/port/brick_motor.h: the pin is on or off, so a level is part of
 * each 20 ms), run by a thread of its own so the page never waits, and the
 * buzz ends by itself. The rail is read once and never written. In a game
 * Diatom's port drives the pin; the launcher only buzzes over a paused one,
 * which Diatom holds still. */
#ifdef BRICK_HW
#include <pthread.h>
#include "../../diatom/port/brick_motor.h"

#define MOTOR_VALUE "/sys/class/gpio/gpio227/value"

static pthread_mutex_t motor_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  motor_cv = PTHREAD_COND_INITIALIZER;
static bm_motor        motor;
static int             motor_fd = -1;
static int             motor_state;     /* 0 not tried, 1 ready, -1 none */

static unsigned motor_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (unsigned)((uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u);
}

static int motor_put(const char *path, const char *text)
{
	FILE *f = fopen(path, "w");
	int ok;

	if (!f) return -1;
	ok = fputs(text, f) >= 0 ? 0 : -1;
	if (fclose(f) != 0) ok = -1;
	return ok;
}

static void motor_get(const char *path, char *out, size_t n)
{
	FILE *f = fopen(path, "r");

	out[0] = 0;
	if (f) {
		if (!fgets(out, (int)n, f)) out[0] = 0;
		fclose(f);
	}
	out[strcspn(out, "\n")] = 0;
}

/* BLDO3's microvolts when it is on, 0 when off, -1 when there is none */
static long motor_rail(void)
{
	DIR *d = opendir("/sys/class/regulator");
	struct dirent *e;
	long uv = -1;

	while (d && (e = readdir(d))) {
		char path[300], v[48];

		if (e->d_name[0] == '.') continue;
		snprintf(path, sizeof path, "/sys/class/regulator/%s/name", e->d_name);
		motor_get(path, v, sizeof v);
		if (strcmp(v, "axp2202-bldo3")) continue;
		snprintf(path, sizeof path, "/sys/class/regulator/%s/state", e->d_name);
		motor_get(path, v, sizeof v);
		uv = 0;
		if (!strcmp(v, "enabled")) {
			snprintf(path, sizeof path, "/sys/class/regulator/%s/microvolts", e->d_name);
			motor_get(path, v, sizeof v);
			uv = atol(v);
		}
		break;
	}
	if (d) closedir(d);
	return uv;
}

static void *motor_main(void *arg)
{
	bool high = false;

	(void)arg;
	pthread_mutex_lock(&motor_mx);
	for (;;) {
		unsigned now = motor_ms(), wake;
		bool want = bm_pin(&motor, now);
		struct timespec ts;

		wake = bm_wake(&motor, now);
		if (want != high) {
			pthread_mutex_unlock(&motor_mx);
			if (pwrite(motor_fd, want ? "1" : "0", 1, 0) != 1) { /* said at the open */ }
			pthread_mutex_lock(&motor_mx);
			high = want;
			continue;
		}
		if (wake == BM_NEVER) {
			pthread_cond_wait(&motor_cv, &motor_mx);
			continue;
		}
		clock_gettime(CLOCK_REALTIME, &ts);
		ts.tv_sec  += wake / 1000u;
		ts.tv_nsec += (long)(wake % 1000u) * 1000000L;
		if (ts.tv_nsec >= 1000000000L) { ts.tv_sec++; ts.tv_nsec -= 1000000000L; }
		pthread_cond_timedwait(&motor_cv, &motor_mx, &ts);
	}
	return NULL;
}

/* Once: the rail on, the pin an output that starts low, the thread */
static bool motor_ready(void)
{
	long uv;
	pthread_t t;

	if (motor_state) return motor_state > 0;
	motor_state = -1;
	if ((uv = motor_rail()) <= 0) {
		fprintf(stderr, "rumble: no buzz: axp2202-bldo3 %s\n", uv < 0 ? "not found" : "off");
		return false;
	}
	if (access(MOTOR_VALUE, F_OK) != 0) motor_put("/sys/class/gpio/export", "227");
	if (motor_put("/sys/class/gpio/gpio227/direction", "low") != 0 ||
	    (motor_fd = open(MOTOR_VALUE, O_WRONLY | O_CLOEXEC)) < 0) {
		fprintf(stderr, "rumble: no buzz: gpio227 would not be an output\n");
		return false;
	}
	bm_init(&motor);
	if (pthread_create(&t, NULL, motor_main, NULL) != 0) {
		close(motor_fd);
		motor_fd = -1;
		return false;
	}
	pthread_detach(t);
	fprintf(stderr, "rumble: PH3 (gpio227) at %ld uV for the buzz\n", uv);
	motor_state = 1;
	return true;
}

/* The pin low after a game, whoever drove it last: a Diatom that crashed
 * with its motor on leaves PH3 high, and nothing else would set it low.
 * Only a pin already an output: never exported here, never made one. */
static void motor_safe(void)
{
	char dir[16];

	motor_get("/sys/class/gpio/gpio227/direction", dir, sizeof dir);
	if (!strcmp(dir, "out")) motor_put(MOTOR_VALUE, "0");
}
#endif

bool plat_rumble_buzz(float scale, int ms)
{
#ifdef BRICK_HW
	if (!plat_has_rumble()) return false;
	if (scale <= 0.0f || ms <= 0) return true;      /* Off: nothing to feel */
	if (!motor_ready()) return false;
	pthread_mutex_lock(&motor_mx);
	bm_buzz(&motor, bm_duty(0xFFFF, 0xFFFF, scale), (unsigned)ms, motor_ms());
	pthread_cond_signal(&motor_cv);
	pthread_mutex_unlock(&motor_mx);
	return true;
#else
	(void)scale;
	(void)ms;
	return false;
#endif
}

static void poll_fd(int fd, in_state *st)
{
#ifdef BRICK_HW
	struct input_event ev;

	/* Every button, MENU and the volume keys too, through the profile's
	 * table and the one engine (src/inengine.h): MENU held opens nothing
	 * until it is let go, a button under it MENU's chord, and on the Smart
	 * Pro the volume keys under it brightness, the Brick's F1 and F2 keys
	 * of their own. The Brick's MENU skipped the chord rule until 1.1.1-rc.1
	 * (#496) when each device file did its own. */
	while (fd >= 0 && read(fd, &ev, sizeof ev) == (ssize_t)sizeof ev) {
		if (ev.type == EV_ABS && fd == fd_pad) {
			plat_in_abs(ev.code, ev.value);
		} else if (ev.type == EV_SYN && ev.code == SYN_REPORT) {
			plat_in_sync(st);
		} else if (ev.type == EV_KEY) {
			if (dbg_input) fprintf(stderr, "[in] fd=%d code=%d val=%d\n", fd, ev.code, ev.value);
			plat_in_key(st, ev.code, ev.value);
		}
	}
	plat_in_sync(st);
#else
	(void)fd; (void)st;
#endif
}

/* A keyboard is the buttons by src/device/keymap.h's one map, the host's desk
 * mode's and the Simulator's: every button the launcher reads has a key, so a
 * keyboard can go wherever the handheld can, out of the tutorial too
 * (docs/building.md lists them) */
static in_button map_key(SDL_Scancode sc) { return keymap_button(sc); }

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
	if (!n) {
#ifdef ZYPEROS_DESK
		/* No input file on a computer: woken by an event (a key, the
		 * mouse, desk mode's socket), not after the whole wait */
		desk_wait(ms);
#else
		SDL_Delay(ms);
#endif
		return;
	}
	/* A signal ends it early too, which is what a stop should do */
	poll(p, n, (int)ms);
}

/* L2 and R2 together flash the battery's level on the LEDs, where the
 * profile says so (battery_chord: the Brick's and the Smart Pro's); the
 * engine says when, outside a game only, as on the Pixel 2. The LEDs are
 * plastron's gauge's: SIGUSR1 asks it. */
static void ask_gauge(void)
{
#ifndef ZYPEROS_DESK
	signal_named("gauge", SIGUSR1);
#endif
}

void plat_input_poll(in_state *st)
{
	wdog_feed();                    /* the loop came round (wdog.h) */
	memset(st->pressed, 0, sizeof st->pressed);
	st->presses = 0;
	st->power_tap = false;
	if (plat_terminating()) st->quit_requested = true;
	/* The jack, checked here because this is the one thing every screen does
	 * once a frame - and, more to the point, the one thing the launcher stops
	 * doing while a game runs, since it is blocked in plat_resident_wait. That
	 * is exactly the ownership boundary the level needs: whoever is pumping
	 * input owns the volume, so the launcher must not re-apply a level over
	 * Diatom's while Diatom holds it. Diatom polls the same switch on its own
	 * side for the same reason. */
	plat_in_battery(ask_gauge);
	plat_in_begin(st);
	plat_audio_jack_poll();
	/* And the FN switch, for the same reason and on the same frame: its job
	 * (src/fnswitch.h), the mute among them, which is plat_mute_poll's. */
	fns_poll(true);
	SDL_Event e;
#ifdef ZYPEROS_DESK
	if (desk_on()) desk_poll_begin(st);
#endif
	while (SDL_PollEvent(&e)) {
#ifdef ZYPEROS_DESK
		if (e.type != SDL_QUIT && desk_on() && desk_event(&e, st)) continue;
#endif
		switch (e.type) {
		case SDL_QUIT:
			st->quit_requested = true;
			break;
		case SDL_KEYDOWN:
		case SDL_KEYUP:
			if (e.key.repeat) break;
			plat_key(st, map_key(e.key.keysym.scancode), e.type == SDL_KEYDOWN);
			break;
		}
	}
	poll_fd(fd_pad, st);
	poll_fd(fd_keys, st);
	poll_fd(fd_power, st);
	plat_power_poll(st);
	plat_menu_after(st);
}

/* The launcher and Diatom take turns on one framebuffer here, so there is
 * nothing to hand over. The display's gamma table is the kernel's for both,
 * set again on the way back all the same: a game's Diatom sets it at a
 * night's start or end, and a game that ended mid-change may have left
 * another one. */
#ifdef BRICK_HW
static void display_gamma(const char *when);
static void screen_colors_init(void);
/* A game has the display (device_display_release to device_display_take):
 * its table is Diatom's then, which the launcher tells to read the file
 * again (SETSCREEN, src/fnswitch.h's Night Mode over a game), and the
 * launcher's newest goes on at the take, as the Pixel 2's display_held */
static bool display_lent;
#endif
/* In the host's desk mode the window shows Diatom's frames while a game
 * runs (src/device/desk.h); on the Brick, the display's table left to the
 * game. */
void device_display_release(void)
{
#ifdef ZYPEROS_DESK
	if (desk_on()) desk_game_begin();
#endif
#ifdef BRICK_HW
	display_lent = true;
#endif
}
unsigned device_game_wait(unsigned ms)
{
#ifdef ZYPEROS_DESK
	if (desk_on()) return desk_game_wait(ms);
#endif
	return ms;
}
void device_display_take(void)
{
#ifdef ZYPEROS_DESK
	if (desk_on()) desk_game_end();
#endif
#ifdef BRICK_HW
	display_lent = false;
	display_gamma("taking the display back");
	motor_safe();
#endif
}

/* The power key's queue, drained: true if a press was in it. The launcher
 * watches power this way while a child or a game owns the screen, which is
 * the one control that always has to work. */
bool device_power_pressed(void)
{
	bool pressed = false;
#ifdef ZYPEROS_DESK
	/* The keyboard's P, the bar's POWER, the window closed: desk mode's */
	if (desk_on()) {
		int edge;

		while ((edge = desk_power_edge()) >= 0)
			if (plat_power_event(edge == 1)) pressed = true;
	}
#endif
#ifdef BRICK_HW
	struct input_event ev;

	while (fd_power >= 0 && read(fd_power, &ev, sizeof ev) == (ssize_t)sizeof ev)
		if (ev.type == EV_KEY && ie_code(plat_profile(), ev.code) == IN_POWER && ev.value != 2 &&
		    plat_power_event(ev.value == 1))
			pressed = true;
#endif
	/* A hold done, as MENU > Power Button on Hold asks (src/powerhold.h) */
	return plat_power_due() || pressed;
}

/* ---- volume and brightness, straight at the hardware ----------------------
 *
 * ZyperOS's own code, against the same two device interfaces the emulator uses.
 * It replaced a third-party settings library, which bought three things beyond
 * independence:
 *
 *   - The scales MATCH. Diatom drives volume as 21 positions and brightness
 *     as a 12-rung ladder; libmsettings used 0-20 and 0-10. Every level
 *     crossing the socket had to be rescaled, and a rescale is where an
 *     off-by-one hides. Both sides now speak the same ladder and the
 *     conversion is the identity.
 *   - Settings persist in ZyperOS's own file rather than the stock firmware's
 *     /mnt/UDISK/system.json, which is TrimUI's state and not ours to own.
 *   - One fewer binary on the card.
 *
 * The device facts here were measured, not guessed, and two of them are traps:
 *
 *   `digital volume` (0-63) is the speaker level and is INVERTED - 0 is
 *   loudest, 63 is quietest - while the driver's own metadata advertises the
 *   opposite. It also declares mute=0, so its minimum is maximum attenuation
 *   (about -74 dB) rather than silence; the speaker switch carries the last
 *   step.
 *
 *   `Headphone Volume` is NOT a speaker level. Raising it routes audio to the
 *   jack and mutes the speakers. It stays at zero.
 *
 * The backlight has no /sys/class/backlight on this device; it is the
 * Allwinner disp2 engine, addressed with plain command numbers (not _IOWR) and
 * an unsigned long[4] argument block. */

/* The mute switch said in the log as it changes, and once at the start:
 * "no sound" with the switch down looked like a fault from a log that said
 * nothing of it (#482). Its own memory, not `muted`, which a game's handover
 * forgets, so a game ending says nothing new. */
static int mute_said = -1;

static void mute_say(int now)
{
	if (now == mute_said) return;
	mute_said = now;
	fprintf(stderr, "brick: mute switch %s\n", now ? "on" : "off");
}

#ifdef BRICK_HW
#include <sys/ioctl.h>

/* From the kernel UAPI (sound/asound.h), vendored rather than depended on.
 * Only the integer case is needed; the union is declared at full size because
 * its size is what _IOWR bakes into the request number, and a wrong layout
 * produces a wrong request number rather than a failed call. */
struct pl_ctl_elem_id {
	unsigned int  numid;
	int           iface;
	unsigned int  device;
	unsigned int  subdevice;
	unsigned char name[44];
	unsigned int  index;
};
struct pl_aes_iec958 {
	unsigned char status[24], subcode[147], pad, dig_subframe[4];
};
struct pl_ctl_elem_value {
	struct pl_ctl_elem_id id;
	unsigned int indirect: 1;
	union {
		union { long value[128]; long *value_ptr; } integer;
		union { long long value[64]; long long *value_ptr; } integer64;
		union { unsigned int item[128]; unsigned int *item_ptr; } enumerated;
		union { unsigned char data[512]; unsigned char *data_ptr; } bytes;
		struct pl_aes_iec958 iec958;
	} value;
	unsigned char reserved[128];
};
#define PL_CTL_ELEM_READ   _IOWR('U', 0x12, struct pl_ctl_elem_value)
#define PL_CTL_ELEM_WRITE  _IOWR('U', 0x13, struct pl_ctl_elem_value)

/* The codec's controls, the speakers' and the jack's windows and the
 * display engine's rungs - and why each is what it is: src/device/
 * brick_levels.h, as the Pixel 2's are in pixel2_levels.h. */
#include "brick_levels.h"
_Static_assert(VOL_MAX == PLAT_VOL_MAX, "brick_levels.h vs PLAT_VOL_MAX");

#define DISP_LCD_SET_BRIGHTNESS 0x102
#define DISP_LCD_GET_BRIGHTNESS 0x103

/* The table (brick_levels.h) is the definition; platform.h only publishes its
 * extent. If they ever disagree this stops the build rather than shipping a
 * rescale that is quietly off by a rung, which is the bug that put the
 * maximum in a header. */
_Static_assert(BRIGHT_MAX == PLAT_BRIGHT_MAX, "bright_ladder vs PLAT_BRIGHT_MAX");

static int mixer_fd = -1, disp_fd = -1;
static int cur_vol = -1, cur_bright = -1;

static int ctl_io(const char *name, long *val, int write)
{
	struct pl_ctl_elem_value v;

	if (mixer_fd < 0) return -1;
	memset(&v, 0, sizeof v);
	v.id.iface = 2;                                 /* SNDRV_CTL_ELEM_IFACE_MIXER */
	snprintf((char *)v.id.name, sizeof v.id.name, "%s", name);
	if (write) {
		v.value.integer.value[0] = *val;
		return ioctl(mixer_fd, PL_CTL_ELEM_WRITE, &v);
	}
	if (ioctl(mixer_fd, PL_CTL_ELEM_READ, &v) < 0) return -1;
	*val = v.value.integer.value[0];
	return 0;
}

/* Every nudge of the rocker lands here, including while a game is running, so
 * what this costs is a frame-budget question rather than a tidiness one.
 * Measured on the card 2026-09-05: the atomic_open/atomic_commit this replaces
 * was 3.03 ms median with a 9.27 ms tail, against a 16.7 ms frame. The two
 * writes below are 0.48 ms each with a 0.59 ms tail. */
static void levels_save(void)
{
	db_set_int(db_dev(), "volume", cur_vol);
	db_set_int(db_dev(), "brightness", cur_bright);
}

/* Write a control and complain if it does not land. Discarding this return is
 * what cost the project 18 dB for its whole life; see mixer_defaults(). */
static void ctl_set(const char *name, long val)
{
	if (ctl_io(name, &val, 1) < 0)
		fprintf(stderr, "settings: mixer rejected '%s' = %ld\n", name, val);
}

/* Codec-wide state that the volume keys do not own, set once at init.
 *
 * HP_CTL is 0-7 at 6 dB a step and is INVERTED, exactly like GAIN_CTL above:
 * 0 is loudest, 7 is near silence. The driver's TLV claims the opposite
 * (dBscale-min=-42 dB, step +6 dB) and is wrong in the same way it is wrong
 * about GAIN_CTL, so the metadata cannot be trusted on this codec at all.
 *
 * Despite its name it is not the jack. SPEAKER_CTL drives the speaker off the
 * headphone stage, so this control gates everything the device plays. Diatom's
 * port carried a comment insisting that raising it rerouted output to the jack
 * and muted the speakers - what actually happens is that raising it attenuates
 * the speaker, which sounds identical and is not the same thing. Settled by
 * ear on 2026-08-31: at 7 the speaker is barely audible, at 0 it is loud.
 *
 * This write already existed, in apply_volume, spelled "Headphone" - a control
 * this codec does not have. PL_CTL_ELEM_WRITE matches names exactly, the
 * return was thrown away, and so every sound the device ever made came out
 * 18 dB down while the source read as though it were setting this to zero.
 *
 * SWAP_CTL at 1 crosses the channels. The stock hook clears it
 * (runtrimui-original.sh: `tinymix set 1 0`) and so does NextUI; we never did,
 * so left and right have been backwards the entire time. It is an enumerated
 * control rather than an integer, but the value union overlaps and we only
 * ever write item 0, so the integer path reaches it.
 *
 * HP_CTL stays at 0 for both outputs. The jack was calibrated on 2026-09-02 and
 * the answer was not this control: 9.3 dB was wanted at the ceiling and this
 * steps in sixes, and it attenuates the speaker as well, so it cannot be moved
 * for the jack alone. The headphone case is handled by its own window on
 * GAIN_CTL instead - see HP_RAW_TOP. The one exception is the cut, in
 * apply_volume.
 *
 * HPSW_CTL on, always. With it and SPEAKER_CTL both off the codec stops taking
 * samples (see apply_volume), so the cut, which turns SPEAKER_CTL off, is only
 * safe while this one is on. TrimUI's system left it on; plastron's comes up
 * with it off, and there every mute and every level 0 stopped the sound
 * device instead of silencing it: MP4's clock stood still until the cut came
 * off (found 2026-10-16). The speaker runs off this stage too, and with it
 * off after being on the speaker was weak. */
static void mixer_defaults(void)
{
	if (mixer_fd < 0) return;
	ctl_set(HPSW_CTL, 1);
	ctl_set(HP_CTL, 0);
	ctl_set(SWAP_CTL, 0);
}

/* Is there a plug in the headphone jack?
 *
 * SW_HEADPHONE_INSERT on the codec's own input node. This device exposes the
 * state nowhere else: there is no ALSA jack kcontrol among its seventeen
 * controls and nothing under /sys for it, so the only way to ask is EVIOCGSW,
 * which is why this opens an input device rather than reading a file.
 *
 * Found by capability rather than by number, by input_scan with the rest: the
 * cost of the wrong node is a volume ladder silently calibrated for the wrong
 * output. */
static int jack_present(void)
{
	unsigned long bits[NLONGS(SW_MAX)];

	if (jack_fd < 0) return 0;
	memset(bits, 0, sizeof bits);
	if (ioctl(jack_fd, EVIOCGSW(sizeof bits), bits) < 0) return 0;
	return BIT_IS_SET(bits, SW_HEADPHONE_INSERT) ? 1 : 0;
}

static int jack_was = -1;         /* last state acted on; -1 = never asked */

/* THE MUTE SWITCH, and why it is read here rather than as an input event.
 *
 * Measured 2026-09-16 by watching every input device and every exported GPIO
 * while the switch was flipped. It reports two ways: as EV_SW code 1 on
 * /dev/input/event3, and as this pin. The pin is the one worth reading,
 * because an event only arrives on a CHANGE - it says nothing about which way
 * the switch is pointing at boot, after a resume, or after the launcher
 * restarts, which is exactly when a physical control and the software can
 * disagree. A file that always holds the truth cannot drift.
 *
 * DOWN, which reads 1, is muted. Eric's call: "off" is what the position says,
 * and on a mute switch that labels the sound. Since MENU > System > FN Switch
 * it is the FN switch, down (1) is on, and its job is chosen there
 * (src/fnswitch.h): mute is one of them, the one it ships with. The Smart
 * Pro's switch on its bottom edge is the same pin (TrimUI's own start script
 * exports it as its "DIP Switch PH19").
 *
 * Opened once and pread, not opened per poll: this runs from plat_input_poll,
 * which every screen calls once a frame. */
#define MUTE_GPIO "/sys/class/gpio/gpio243/value"
static int mute_fd = -1;
/* Tri-state: -1 means "not known", which is not the same as "not muted".
 *
 * The switch can be flipped DURING a game, when Diatom owns the codec and this
 * side is blocked in plat_resident_wait seeing nothing. Coming back with a
 * remembered position, the poll below compares the hardware against it, finds
 * them equal and returns without re-applying - so the launcher would play at
 * full volume with the switch down. Exactly the fault jack_forget exists to
 * prevent, and found by reading its comment. */
static int muted = -1;

/* The FN switch's position (plat_fn_switch): 1 down, 0 up, -1 where the pin
 * cannot be read or the handheld has no switch */
int plat_fn_switch(void)
{
	char c = 0;

	if (!plat_has_fn_switch()) return -1;
	if (mute_fd < 0) mute_fd = open(MUTE_GPIO, O_RDONLY | O_CLOEXEC);
	if (mute_fd < 0) return -1;
	if (pread(mute_fd, &c, 1, 0) != 1) return -1;
	return c == '1' ? 1 : 0;
}

static void apply_volume(int v)
{
	int hp = jack_present();
	bool cut = v == 0 || muted == 1;
	long raw = cut ? GAIN_RAW_MAX
	         : aout_level_to_raw(v, VOL_MAX,
	                             hp ? HP_RAW_TOP : SPK_RAW_TOP,
	                             hp ? HP_RAW_BOTTOM : SPK_RAW_BOTTOM);
	long quiet = cut ? HP_CTL_QUIET : 0;
	long on = !cut;

	jack_was = hp;
	cur_vol = v;
	/* Zero has to cut the path, not merely attenuate it - and so does the
	 * switch, which is why it lands here rather than beside the callers: every
	 * route that re-applies a level (a nudge, a jack coming out) passes
	 * through this line and honors the switch for free.
	 *
	 * SPEAKER_CTL cuts the speaker only, so with headphones in the switch and
	 * level 0 both left them playing until 2026-09-30. They are cut by level
	 * instead: GAIN_CTL and HP_CTL both at their quiet ends, about -116 dB and
	 * silent by ear that day. Not "Headphone Switch", tried the same day: with
	 * it and SPEAKER_CTL both off the codec stops taking samples (hw_ptr stood
	 * still), and whatever waits on its stream waits until one comes back on -
	 * a game froze switching to a headset until the mute came off. */
	ctl_io(GAIN_CTL, &raw, 1);
	ctl_io(HP_CTL, &quiet, 1);
	ctl_io(SPEAKER_CTL, &on, 1);
}

/* Re-apply if the plug went in or came out since the last time.
 *
 * Without this a level only moves to the right ladder at the next volume press,
 * so plugging in mid-game leaves the old register in place - which is precisely
 * the moment the difference is 9 dB and being worn on your head. Cheap enough
 * to call from a periodic path: one ioctl on an already-open fd, and it writes
 * nothing unless the state actually changed. */
bool plat_headphones_present(void) { return jack_present() != 0; }

/* The Brick's port can play through a USB-C DAC once it is a host, but nothing
 * on the board tells it a device is plugged in, and switching it to host by
 * hand risks supplying power into a charger: not worth a board. 2026-10-05. */
bool plat_usb_audio_present(void) { return false; }

/* Files over the USB cable while a computer has the Brick on it, Down To The
 * Wire as on the Pixel 2, and over Wi-Fi by Over The Hare otherwise.
 *
 * The cable's link (plat_cable_link: File Transfer's address, and whether
 * the computer is still there) is the network the computer brought up: its
 * carrier, which a charger never brings. The controller's own state is no
 * use here, as it says "configured" from the first computer on, through
 * unplugs and chargers; plastron's usbgadget drops the link whenever the
 * cable loses power. plastron gives usb0 this handheld's own address
 * (plat_cable_id, cableid.h). Two small reads.
 *
 * The way (plat_cable_way: MENU's row and the screen it opens) is the
 * computer, not that carrier: NCM's carrier comes on only when the
 * computer's driver selects its data interface (f_ncm.c's ncm_set_alt), a
 * while after the computer took the Brick (Windows installs its driver the
 * first time), and never while usb0 is down. Picked by the carrier, File
 * Transfer opened from MENU with a computer on the cable as Wi-Fi File
 * Transfer, with no word about the cable, and its page offered no box art. */
#define CABLE_ADDR (plat_cable_id()->addr)
#define CABLE_PEER (plat_cable_id()->peer)   /* the computer, from udhcpd (usbgadget) */
#define CABLE_UDC  "/sys/class/udc/5100000.udc-controller"

/* usb0 up, its address and the computer's udhcpd, when the launcher binds
 * the link; down when it lets go (brick_cablenet.c) */
#include "brick_cablenet.c"

static bool file_starts(const char *path, const char *word)
{
	char buf[32] = "";
	int fd = open(path, O_RDONLY | O_CLOEXEC);

	if (fd < 0) return false;
	if (read(fd, buf, sizeof buf - 1) < 0) buf[0] = '\0';
	close(fd);
	return strncmp(buf, word, strlen(word)) == 0;
}

bool plat_cable_link(char *addr, size_t n)
{
	if (!file_starts("/sys/class/net/usb0/carrier", "1") ||
	    !file_starts("/sys/class/power_supply/axp2202-usb/online", "1"))
		return false;
	if (addr && n) snprintf(addr, n, "%s", CABLE_ADDR);
	return true;
}

/* A computer on the cable, as this plug's probe found it (plat_usb_peer):
 * File Transfer opens over the cable and waits for its link there, its
 * steps saying how far it is (plat_cable_sense) */
bool plat_cable_way(char *addr, size_t n)
{
#ifdef ZYPEROS_DESK
	if (deskcable_on()) return deskcable_link(addr, n);
#endif
	if (plat_usb_peer() != USB_PEER_COMPUTER) return false;
	if (addr && n) snprintf(addr, n, "%s", CABLE_ADDR);
	return true;
}

const char *plat_cable_addr(void)
{
	return CABLE_ADDR;
}

/* The cable as on the Pixel 2 (src/usblink.h): charging only until asked.
 * ZyperOS asks once a plug when a computer is on the cable, and the link is
 * bound for File Transfer or Developer, or the card handed over for Flash
 * Drive.
 *
 * One program alone writes this USB controller: plastron's usbrole, which the
 * board's defaults give the gadget (LINK_GADGET), the AXP2202's USB input and
 * no role switch. It follows the cable's power all the time, a game's too,
 * so Developer Mode's link comes back after a replug with no launcher; and
 * it tells a computer from a charger at each plug. That is the Brick's own
 * problem: the AXP2202's BC1.2 reads a computer's port as a dedicated
 * charger (plastron's kernel patch 0029, measured on a Mac's USB-A port), and
 * its Type-C CC says nothing either through a USB-A cable. The one tell is
 * the computer: it resets the bus and configures a device it sees, which a
 * charger never does. So usbrole binds the gadget at each plug for up to
 * 3 s, and a reset or a configuration in that time is a computer, left
 * bound until the player answers (Charge Only lets it go); none is a
 * charger, and it lets go. Its state line says which (peer=).
 *
 * Here, every bind, unbind and fresh link is a request to it (gadget.h,
 * with an owner; linkowner.h): this side never writes the gadget's UDC file
 * or soft_connect. Two writers, each following the cable's power on its own
 * clock, met inside each other's writes (2026-12-05: a Brick froze as the
 * cable went back in). */
#define CABLE_OWNER "/run/usbrole"

static int      peer_was = LINKOWNER_NONE;
static unsigned peer_plug;
static bool link_on;          /* what usblink set: plat_usb_link's answer */

/* A bind that ended (gadget.h): its network, when it is the link usblink
 * asked for (usb0 stays down otherwise, nothing on the handheld reachable) */
static void after_bind(void)
{
	if (link_on) cablenet_ask(CN_UP);
}

/* The link's work in the background (gadget.h): requests to the owner,
 * never waited on */
static void link_setup(void)
{
	static bool done;

	if (done) return;
	done = true;
	gadget_init(&(gadget_cfg){ CABLE_UDC, NULL, NULL, NULL, "usb0", CABLE_PEER, false,
	                           after_bind, plat_now_ms, CABLE_OWNER });
}

usb_peer plat_usb_peer(void)
{
	linkowner_state st;
	int peer;

	/* The link's work, at every look at the port (gadget.h) */
	link_setup();
	gadget_pump();
	peer = linkowner_read(CABLE_OWNER, &st) ? st.peer : LINKOWNER_NONE;
	if (peer != peer_was || (peer != LINKOWNER_NONE && st.plug != peer_plug)) {
		if (peer == LINKOWNER_COMPUTER)
			fprintf(stderr, "usb: a computer on the cable (plug %u)\n", st.plug);
		else if (peer == LINKOWNER_CHARGER)
			fprintf(stderr, "usb: a charger on the cable (plug %u)\n", st.plug);
		else if (peer == LINKOWNER_NONE && peer_was == LINKOWNER_COMPUTER)
			fprintf(stderr, "usb: the cable came out\n");
		peer_was = peer;
		peer_plug = peer != LINKOWNER_NONE ? st.plug : 0;
	}
	return peer == LINKOWNER_COMPUTER ? USB_PEER_COMPUTER
	     : peer == LINKOWNER_CHARGER ? USB_PEER_CHARGER : USB_PEER_NONE;
}

/* Developer Mode, for the owner: it keeps the link of a computer's plug
 * bound with no launcher (a game's replug) while this says 1 */
void plat_usb_developer(bool on)
{
	if (!linkowner_dev(CABLE_OWNER, on))
		fprintf(stderr, "usb: Developer Mode not told to the link's owner (%s)\n", strerror(errno));
}

/* usblink's link: -1 asks, 0 lets it go (charging only), 1 binds it, 2 a
 * fresh one (off and on). The answer is the link as it will be once the
 * work asked is done (gadget.h), which says its end in the log. */
bool plat_usb_link(int op)
{
	link_setup();
	if (op < 0) return link_on;
	link_on = gadget_link(op);
	/* Asked on and found on (the probe left the gadget bound for the
	 * question), with no bind of its own for after_bind to finish, or with
	 * some other job on its way: the network here, only what is missing.
	 * A bind on its way asks again at its end (after_bind), and finds
	 * nothing left to do; a usb0 not registered yet is its first bind's. */
	if (op == 1 && link_on && cablenet_missing()) cablenet_ask(CN_UP);
	/* Let go: usb0 down and the cable's udhcpd stopped, so the next plug's
	 * probe finds no network of a past answer */
	if (op == 0) cablenet_ask(CN_DOWN);
	return link_on;
}

/* The controller's state says nothing here (CABLE_UDC's comment) */
int plat_usb_configured(void)
{
	return -1;
}

/* File Transfer's steps over the cable (linksteps.h), from the Brick's own
 * files: the computer this plug's probe found; the controller's state, read
 * only then (CABLE_UDC's comment: through unplugs and chargers it says
 * "configured" with no computer there); usb0's carrier, which comes on when
 * the computer's network driver selects NCM's data interface; and the
 * neighbour table. udhcpd gives the computer CABLE_PEER, and a datagram to
 * it makes the kernel ask for it by ARP (cablenet_nudge). */
bool plat_cable_sense(link_sense *o)
{
	static unsigned asked_at;
	unsigned now;

#ifdef ZYPEROS_DESK
	if (deskcable_on()) return deskcable_sense(o);
#endif
	now = plat_now_ms();
	memset(o, 0, sizeof *o);
	o->computer = plat_usb_peer() == USB_PEER_COMPUTER;
	o->configured = o->computer && file_starts(CABLE_UDC "/state", "configured");
	o->carrier = o->configured && file_starts("/sys/class/net/usb0/carrier", "1");
	if (!o->carrier) return true;
	o->address = cablenet_peer_known();
	if (!o->address && (!asked_at || now - asked_at >= 1000u)) {
		asked_at = now ? now : 1;
		cablenet_nudge();
	}
	return true;
}
/* plastron's usbrole, which makes the port a host for what wants power on
 * the AXP2202's Type-C logic's word, and what the port then powers: a
 * phone's tethering, an iPhone, the Link Cable's other handheld (usbhost.c,
 * shared with the Pixel 2's) */
#include "usbhost.c"

/* The Link Cable's joiner (usbpeer.h): usb0's address taken off while it
 * joins, where it is up (Developer Mode's boot bind, a File Transfer before):
 * down, as the link let go takes it (brick_cablenet.c's cn_net_down), the
 * kernel keeps no local route to it, so should the other one's cable
 * network be the same block (cableid.h), the hello and the game's
 * connection still leave the handheld. Back up after only where the join
 * took it down. */
static bool cable_join_took;

void plat_cable_join(bool on)
{
	link_setup();
	if (on && !cable_join_took && cn_there() && cn_up()) {
		cable_join_took = true;
		fprintf(stderr, "usb: usb0 down while the Link Cable joins over the cable\n");
		cablenet_ask(CN_DOWN);
	} else if (!on && cable_join_took) {
		cable_join_took = false;
		fprintf(stderr, "usb: the Link Cable joins no more: usb0 up again\n");
		cablenet_ask(CN_UP);
	}
}

/* The controller lets go of the cable and takes it again, so the computer
 * sees the Brick plugged in afresh, when the link needs it (cablefresh.h):
 * the Pixel 2's computer once dropped it while the controller went on saying
 * "configured" (2026-10-08). Its state says nothing here ("configured" from
 * the first computer on), so only the carrier and the computer's answer
 * count. */
void plat_cable_reconnect(void)
{
	link_setup();
	gadget_fresh();
}

/* The switch, checked wherever the jack is and for the same reason: this is
 * the one thing every screen does once a frame.
 *
 * It mutes the LAUNCHER's audio only. While a game runs the launcher is
 * blocked in plat_resident_wait and Diatom owns the codec - it must, or the
 * two would fight over one control - so the switch reaches a game by being
 * told to it, not by both of them reading the same pin. Deciding what a
 * physical control MEANS is the launcher's job; being quiet when asked is the
 * emulator's. */
bool plat_mute_poll(bool own_volume)
{
	int now;

	/* The switch muting is its job holding (src/fnswitch.h): the switch on
	 * with FN Switch on Mute. With another job, or none, the switch never
	 * mutes; a handheld with no switch has nothing to say */
	if (!plat_has_fn_switch()) return false;
	now = fns_mute_held() ? 1 : 0;
	if (now == muted) return false;
	muted = now;
	mute_say(now);
	/* Out of a game this side is the only writer. Diatom used to be told here
	 * too, and it answered by applying its own level - which out of a game is
	 * -1, unknown - so every unmute switched the speaker back off a moment
	 * after this side turned it on, and with headphones in wrote a gain past
	 * the register's end that wrapped around to full volume. Found
	 * 2026-09-30. It needs no telling here: every RUN sends the switch's
	 * state before the game starts. */
	if (own_volume) {
		if (cur_vol >= 0) apply_volume(cur_vol);
		return true;
	}
	/* DURING A GAME, ONLY THE CUT - never this side's level.
	 *
	 * apply_volume would write GAIN_CTL from cur_vol, which is this side's
	 * idea of the volume and is stale the moment Diatom takes over: the
	 * player can change it in-game and only Diatom knows where it ended up.
	 * Re-applying it here is the exact fault the comment above plat_input_poll
	 * warns about, arriving by a new road.
	 *
	 * Turning the speaker back ON is safe even if Diatom sits at level 0,
	 * because it attenuates as well as switching - its own comment puts the
	 * control's minimum near -74 dB - so the worst case is a path opened onto
	 * something already inaudible, and Diatom's own next write settles it.
	 *
	 * This side cuts because it is immediate: 100 ms, the resident loop's
	 * period. The SETMUTE is what makes the cut STICK, since Diatom writes
	 * the same controls whenever it applies a level. Neither alone is
	 * enough - one is fast and one is durable. */
	plat_resident_tell("SETMUTE\ton=%d", muted == 1 ? 1 : 0);
	{
		long on = (muted != 1);

		ctl_io(SPEAKER_CTL, &on, 1);
		/* And the headphones, by level as in apply_volume - the cut only.
		 * Coming back, the level is Diatom's, and the SETMUTE above has it
		 * put its own back. */
		if (!on) {
			long raw = GAIN_RAW_MAX, quiet = HP_CTL_QUIET;

			ctl_io(GAIN_CTL, &raw, 1);
			ctl_io(HP_CTL, &quiet, 1);
		}
	}
	return true;
}

bool plat_muted(void) { return muted == 1; }

/* Whatever this side remembers about the switch was formed while it was
 * driving; a game just was. Called where jack_forget is, and for its reason. */
static void mute_forget(void) { muted = -1; }

void plat_audio_jack_poll(void)
{
	if (!aout_should_reapply(jack_was, jack_present() != 0, cur_vol >= 0))
		return;
	/* A plug in or out closes the volume boost: the new output starts at
	 * the top without it (src/levels.c), the first poll aside */
	if (jack_was >= 0) levels_output_changed();
	apply_volume(cur_vol);
}

/* Forget which way the jack was, so the next poll re-applies whatever the
 * hardware says now instead of trusting a memory formed before a handover. */
static void jack_forget(void) { jack_was = -1; }

static void apply_brightness(int b)
{
	unsigned long a[4] = { 0, 0, 0, 0 };

	cur_bright = b;
	if (disp_fd < 0) return;
	a[1] = bright_ladder[b];
	ioctl(disp_fd, DISP_LCD_SET_BRIGHTNESS, a);
}

/* /dev/disp's ioctl as src/sunxi_layer.h takes it */
static int disp_ioctl(int fd, unsigned long request, void *arg)
{
	return ioctl(fd, request, arg);
}

void plat_settings_init(void)
{
	int v = -1, b = -1;

	mixer_fd = open("/dev/snd/controlC0", O_RDWR);
	disp_fd  = open("/dev/disp", O_RDWR);
	if (mixer_fd < 0) fprintf(stderr, "settings: no /dev/snd/controlC0\n");
	if (disp_fd  < 0) fprintf(stderr, "settings: no /dev/disp\n");
	/* The display engine's layer portkeys puts its overlay on over a port
	 * (src/sunxi_layer.h) off: a frame a portkeys killed with it up left
	 * there, which the engine would keep over everything after, as the
	 * Pixel 2's launcher hides the cursor frame one leaves there */
	if (disp_fd >= 0 && sunxi_layer_clear(disp_fd, disp_ioctl) < 0)
		fprintf(stderr, "settings: the overlay's layer cannot be turned off (%s)\n", strerror(errno));
	mixer_defaults();
	if (jack_fd < 0) input_scan();
	if (jack_fd < 0) fprintf(stderr, "settings: no headphone jack input node; "
	                                 "volume will use the speaker ladder\n");

	/* The player's last choice, and it wins. The two-tier lookup this
	 * replaces - a saved level, then a shipped default - is one key each,
	 * because seeding writes the default once and a nudge overwrites it. Same
	 * outcome, and it can no longer get the precedence wrong: the config used
	 * to be reapplied over the saved level at every boot, which put it ahead
	 * of the player. */
	v = db_get_int(db_dev(), "volume", -1);
	b = db_get_int(db_dev(), "brightness", -1);

	/* Both are stored in the units this code uses - a rung each - so there is
	 * no conversion here and no way for one key to mean two things. */

	/* Last, whatever the panel is already at, so the launcher's first OSD
	 * tells the truth even with nothing configured anywhere - launch.sh set a
	 * brightness before this process existed. Nearest rung, because the panel
	 * reports raw values and only the ladder has rungs. */
	if (b < 0 && disp_fd >= 0) {
		int raw = ioctl(disp_fd, DISP_LCD_GET_BRIGHTNESS, (unsigned long[4]){ 0, 0, 0, 0 });
		int i;
		if (raw >= 0) {
			b = 0;
			for (i = 1; i <= BRIGHT_MAX; i++)
				if (abs(bright_ladder[i] - raw) < abs(bright_ladder[b] - raw)) b = i;
		}
	}
	cur_vol    = v >= 0 ? clampi(v, 0, VOL_MAX)    : -1;
	cur_bright = b >= 0 ? clampi(b, 0, BRIGHT_MAX) : BRIGHT_MAX / 2;
	if (cur_vol >= 0) apply_volume(cur_vol);
	apply_brightness(cur_bright);
	screen_colors_init();
}

/* The disp2 engine's LCD commands, beside SET/GET_BRIGHTNESS in the vendor's
 * sunxi_display2.h: 0x104 lights the backlight, 0x105 puts it out. Screen 0
 * in the first word, as for brightness. Watched on the device both ways. */
#define DISP_LCD_BACKLIGHT_ENABLE  0x104
#define DISP_LCD_BACKLIGHT_DISABLE 0x105

void plat_backlight(bool on, const char *why)
{
	unsigned long a[4] = { 0, 0, 0, 0 };

	(void)why;
#ifdef ZYPEROS_DESK
	desk_note_backlight(on);
#endif
	if (disp_fd < 0) return;
	ioctl(disp_fd, on ? DISP_LCD_BACKLIGHT_ENABLE : DISP_LCD_BACKLIGHT_DISABLE, a);
}

void plat_backlight_dim(bool dim)
{
	unsigned long a[4] = { 0, 0, 0, 0 };

#ifdef ZYPEROS_DESK
	desk_note_dim(dim);
#endif
	if (disp_fd < 0 || cur_bright < 0) return;
	a[1] = bright_ladder[dim ? 0 : cur_bright];
	ioctl(disp_fd, DISP_LCD_SET_BRIGHTNESS, a);
}

/* ---- Screen Colors and Night Mode ---- */

/* MENU > Display > Screen Colors and Night Mode on the display's own gamma
 * table (src/panelgamma_sunxi.h), which the panel's every frame goes
 * through: the launcher's, a game's and anything after, at no cost to any
 * of them. The same keeping as the Pixel 2's (src/device/pixel2.c), with
 * nothing under a floor: the Brick's rungs are its backlight's own. */

/* What is on the display now, Standard until plat_settings_init reads the
 * saved ones */
static panelgamma_color screen_color;

static void display_gamma(const char *when)
{
	if (disp_fd < 0 || display_lent) return;
	if (panelgamma_sunxi_apply(disp_fd, &screen_color) == 0)
		fprintf(stderr, "video: the display's gamma table %s, %s\n",
		        panelgamma_color_standard(&screen_color) ? "off" : "set", when);
	else
		fprintf(stderr, "video: could not set the display's gamma table, %s\n", when);
}

/* The kept colors (night 0) and Night Mode as kept, with its nights about
 * now (src/nightmode.h): what the file says. Night Warmth's list shows its
 * cursor's warmth meanwhile (night_preview), which nothing else sees. */
static panelgamma_color screen_kept;
static night_cfg        night_kept;
static panelgamma_night night_sched;
static int              night_preview;
static time_t           night_looked, night_planned;

/* The colors and Night Mode for Diatom, which reads the file each time it
 * takes the display (panelgamma.h) and looks at the nights in it once a
 * second over a game: the kept ones only, never a preview */
static void screen_colors_share(void)
{
	if (panelgamma_screen_write(PANELGAMMA_COLOR_FILE, &screen_kept, &night_sched) != 0)
		fprintf(stderr, "settings: could not write %s\n", PANELGAMMA_COLOR_FILE);
}

/* The warmth on the display at `now`: the list's cursor's, or the kept
 * Night Mode's */
static int night_now(time_t now)
{
	return night_preview > 0 ? night_preview : panelgamma_night_at(&night_sched, (long long)now);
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

/* Saturation: the display engine's own color block, in sysfs, at the Pixel
 * 2's steps (src/panelgamma_sunxi.h) */
#define SCREEN_SATURATION_FILE PANELGAMMA_SUNXI_SATURATION
static int screen_saturation_on = 0;   /* the step on the knob now */

bool plat_screen_saturation_here(void)
{
	return access(SCREEN_SATURATION_FILE, W_OK) == 0;
}

static void screen_saturation_apply(int step)
{
	char text[8];
	FILE *f;

	step = clampi(step, -SCREEN_COLORS_RANGE, SCREEN_COLORS_RANGE);
	if (step == screen_saturation_on || !(f = fopen(SCREEN_SATURATION_FILE, "w"))) return;
	snprintf(text, sizeof text, "%d\n", panelgamma_sunxi_saturation(step));
	fputs(text, f);
	if (fclose(f) == 0) screen_saturation_on = step;
	else fprintf(stderr, "settings: could not write %s\n", SCREEN_SATURATION_FILE);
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
	night_preview = warmth < 0 ? 0 : warmth > PANELGAMMA_NIGHT_MAX ? PANELGAMMA_NIGHT_MAX : warmth;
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
	 * time set by hand, and the next night written for Diatom */
	if (now - night_planned >= 60 || now < night_planned ||
	    (night_sched.n > 0 && (long long)now >= night_sched.until[0]))
		night_plan(now, false);
	w = night_now(now);
	if (w == screen_want.night) return false;
	night_want(true);
	fprintf(stderr, "night: Night Mode %s\n", w ? "on" : "off");
	return true;
}

/* Screen Colors and Night Mode as kept, before the launcher's first frame:
 * the file written even when Standard, so a launcher started again in the
 * same boot leaves no older line for Diatom to read, and the table set
 * whatever the last launcher left on the display */
static void screen_colors_init(void)
{
	screen_color.temp = db_get_int(db_dev(), "screen_temp", 0);
	screen_color.tint = db_get_int(db_dev(), "screen_tint", 0);
	screen_color.contrast = db_get_int(db_dev(), "screen_contrast", 0);
	screen_color.gamma = db_get_int(db_dev(), "screen_gamma", 0);
	panelgamma_color_clamp(&screen_color);
	screen_kept = screen_color;
	night_kept = night_load();
	night_plan(time(NULL), true);
	screen_color.night = night_now(time(NULL));
	screen_want = screen_color;
	/* Written whatever the knob holds: a launcher started again keeps
	 * nothing of the last one's (screen_saturation_on starts at 0) */
	screen_saturation_on = SCREEN_COLORS_RANGE + 1;
	screen_saturation_apply(db_get_int(db_dev(), "screen_saturation", 0));
	display_gamma("at the start");
}

/* Before a program of its own that draws (Flash Drive): the panel plain,
 * saturation too. The next display_gamma puts the player's back. */
void plat_display_plain(void)
{
	screen_saturation_apply(0);
	if (disp_fd >= 0 && panelgamma_sunxi_apply(disp_fd, NULL) == 0)
		fprintf(stderr, "video: the display's gamma table off for the program after this one\n");
}

#else   /* not BRICK_HW: the host build, on a Mac or Linux */

/* The host build exists to look at the shelf while changing how it looks
 * (mk/native.mk). There is no codec and no display engine here, so the
 * settings are state and nothing more - enough that the OSD draws and the
 * levels the launcher reports are consistent. */
#define VOL_MAX    PLAT_VOL_MAX
#define BRIGHT_MAX PLAT_BRIGHT_MAX
static int cur_vol = 8, cur_bright = 7;
static int mixer_fd = 0, disp_fd = 0;    /* "present", so the nudges run */
static void levels_save(void) { }
static void apply_volume(int v) { cur_vol = v; }
static void apply_brightness(int b) { cur_bright = b; }
/* No jack on the host, so nothing can be plugged into it. */
void plat_audio_jack_poll(void) { }
/* And no switch to flip: ZYPEROS_FN_SWITCH=on stands for one down (on),
 * anything else for one up, under a profile that has one (--device brick,
 * brickpro, smartpro), for the shots and the checks; its job is the card's
 * (src/fnswitch.h) */
static int muted = -1;
int plat_fn_switch(void)
{
	const char *e = getenv("ZYPEROS_FN_SWITCH");

	if (!plat_has_fn_switch()) return -1;
	return e && !strcmp(e, "on") ? 1 : 0;
}
bool plat_mute_poll(bool own_volume)
{
	int now = fns_mute_held() ? 1 : 0;

	(void)own_volume;
	if (!plat_has_fn_switch()) return false;
	if (now == muted) return false;
	muted = now;
	mute_say(now);
	return true;
}
bool plat_muted(void)
{
	fns_poll(true);
	return muted == 1;
}
bool plat_headphones_present(void) { return false; }
bool plat_usb_audio_present(void) { return false; }
bool plat_cable_link(char *addr, size_t n)
{
#ifdef ZYPEROS_DESK
	if (deskcable_on()) return deskcable_link(addr, n);
#endif
	(void)addr; (void)n;
	return false;
}
/* The Brick's address on its cable (its own, plat_cable_id's), or desk
 * mode's stand-in for it */
const char *plat_cable_addr(void)
{
#ifdef ZYPEROS_DESK
	static char desk[32];

	if (deskcable_on() && deskcable_link(desk, sizeof desk)) return desk;
#endif
	return plat_cable_id()->addr;
}
void plat_cable_reconnect(void)
{
#ifdef ZYPEROS_DESK
	if (deskcable_on()) deskcable_reconnect();
#endif
}
usb_peer plat_usb_peer(void)
{
#ifdef ZYPEROS_DESK
	if (deskcable_on()) return deskcable_peer();
#endif
	return USB_PEER_UNKNOWN;
}
#ifdef ZYPEROS_DESK
/* The worn handheld's port (its profile's, usbport_of), with desk mode's
 * stand-in cable alone: with no cable there is no port to hold for a
 * computer. The cable's first look (deskcable_on) points usbport's folders
 * into its own, so a port that is a host by default holds and reads there,
 * never in the computer's /run and /sys (deskcable.h). */
const usb_port *plat_usb_port(void)
{
	return usbport_of(deskcable_on() ? plat_profile() : NULL);
}
#endif
bool plat_usb_link(int op)
{
#ifdef ZYPEROS_DESK
	if (deskcable_on()) return deskcable_usb_link(op);
#endif
	(void)op;
	return true;
}
int plat_usb_configured(void)
{
#ifdef ZYPEROS_DESK
	if (deskcable_on()) return deskcable_configured();
#endif
	return -1;
}
bool plat_cable_sense(link_sense *out)
{
#ifdef ZYPEROS_DESK
	if (deskcable_on()) return deskcable_sense(out);
#endif
	(void)out;
	return false;
}
bool plat_usb_power(usb_power *out) { (void)out; return false; }
bool plat_usb_power_grant(unsigned plug) { (void)plug; return false; }
bool plat_usb_power_mode(bool automatic) { (void)automatic; return false; }
bool plat_phone_link(bool act, char *ifname, size_t in, char *ip, size_t n)
{
	(void)act; (void)ifname; (void)in; (void)ip; (void)n;
	return false;
}
bool plat_usb_iphone(void) { return false; }
void plat_cable_join(bool on) { (void)on; }
static void jack_forget(void) { }
static void mute_forget(void) { muted = -1; }
void plat_backlight(bool on, const char *why)
{
	(void)why;
#ifdef ZYPEROS_DESK
	desk_note_backlight(on);
#else
	(void)on;
#endif
}
void plat_backlight_dim(bool dim)
{
#ifdef ZYPEROS_DESK
	desk_note_dim(dim);
#else
	(void)dim;
#endif
}
void plat_display_plain(void) { }
/* No table on a computer: desk mode keeps what the panel's would hold, for
 * `tools/desk state` (src/device/desk.h) */
void plat_screen_colors(const screen_colors *c, bool keep)
{
#ifdef ZYPEROS_DESK
	desk_note_colors(c, keep);
#else
	(void)c; (void)keep;
#endif
}
void plat_brightness_lift(int lift) { (void)lift; }
void plat_screen_colors_tick(bool now) { (void)now; }
void plat_night(const struct night_cfg *n) { (void)n; }
void plat_night_preview(int warmth) { (void)warmth; }
bool plat_night_tick(void) { return false; }
/* The host draws the Pixel 2's page whole, Saturation too, for the shots */
bool plat_screen_saturation_here(void) { return true; }
/* No stick reader here: the profile worn says whether its sticks take gains
 * (stick_gains: the R36S's, the Smart Pro's), so the shots and desk mode show
 * the Sticks row and the tutorial's step where that handheld shows them;
 * nothing is read or given */
static bool desk_sticks_here(void) { return plat_profile()->stick_gains; }
static int desk_sticks_none(void) { return 0; }
static bool desk_sticks_read(int g[STICKCAL_DIRS]) { (void)g; return false; }
static int desk_sticks_write(const int g[STICKCAL_DIRS])
{
#ifdef ZYPEROS_DESK
	/* held for desk's `state`, as a handheld's driver holds them */
	desk_note_stick_gains(g);
#else
	(void)g;
#endif
	return 0;
}
static const stickcal_gains desk_sticks = {
	.here = desk_sticks_here, .measure = desk_sticks_none, .read = desk_sticks_read,
	.write = desk_sticks_write, .own = desk_sticks_none,
};
const stickcal_gains *plat_stick_gains(void) { return &desk_sticks; }

/* No settings database on the host, so the config defaults are all there is.
 * Taken anyway rather than ignored: a shelf rendered by --shot should show the
 * OSD at the levels the card is configured for. */
void plat_settings_init(void)
{
	/* The host has no codec and no display engine, so the levels above are
	 * all there is and nothing needs applying to hardware. */
}

#endif  /* BRICK_HW */

/* Called by the transport the moment a game hands input back: whatever this
 * side remembers about the jack and the switch was formed while something
 * else was driving. */
void device_levels_forget(void)
{
	jack_forget();
	mute_forget();
}

int plat_volume_get(void)     { return cur_vol; }
int plat_brightness_get(void) { return cur_bright; }
#ifdef BRICK_HW
/* The display engine's own value at a rung (DISP_LCD_SET_BRIGHTNESS), for the
 * boot screens (src/boottheme.h); the host has no ladder to give */
int plat_brightness_raw(int level) { return level >= 0 && level <= BRIGHT_MAX ? bright_ladder[level] : -1; }
#else
int plat_brightness_raw(int level) { (void)level; return -1; }
#endif

/* A press of a level key: the bar on the screen, and the level on the LEDs
 * (MENU > Side Lights' Volume and Brightness), at an end of the scale too */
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
	if (disp_fd < 0) return;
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

void plat_brightness_set(int level)
{
	if (disp_fd < 0) return;
	apply_brightness(clampi(level, 0, BRIGHT_MAX));
	levels_save();
}

/* Both radios are on the Brick's board: the xradio chip carries Wi-Fi and
 * Bluetooth. Not asked of wlan0, as the Pixel 2's adapter is: Wi-Fi Off
 * takes the chip's driver out (plastron's init.d/wpa_supplicant stop), and
 * wlan0 goes with it, so here no wlan0 is only the radio off - and MENU >
 * Wi-Fi, where the player turns it on, shows only where there is Wi-Fi. */
bool plat_has_wifi(void)      { return true; }

/* The hotspot's radio: with the supplicant stopped (wifi_down) the chip is
 * off and wlan0 gone, so on is plastron's init.d/wpa_supplicant radio, the
 * chip's modules and wlan0 up with no supplicant, and off its stop, the
 * chip off again. Off after every hotspot, also when Wi-Fi comes back after
 * it: the chip starts again from its firmware in station mode, as at a
 * Wi-Fi On, never as hostapd left it. On the host, no chip.
 *
 * On is a child followed each frame and never waited on: the modules load
 * the chip's firmware, a second or two the screen stood still for while
 * the launcher waited (File Transfer's hotspot, 2026-12-03), where its
 * loading bar moves now. RADIO_S is the bound the wait had (spawn_capture's
 * 20 s): a script still going then is killed, as spawn_capture killed it. */
#define WIFI_SCRIPT "/etc/init.d/wpa_supplicant"
#define RADIO_S     20
#ifdef BRICK_HW
static long     g_radio_pid;   /* the script bringing the chip on, while it runs */
static unsigned g_radio_t0;
static int      g_radio_on;    /* its answer once it ended: 1 on, -1 not; 0 before */

/* The script ended, or killed at its bound: the answer, and the log's line */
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
#endif

int plat_wifi_radio_on(void)
{
#ifdef BRICK_HW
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
#else
	return -1;
#endif
}

void plat_wifi_radio_off(void)
{
#ifdef BRICK_HW
	char *argv[] = { (char *)WIFI_SCRIPT, (char *)"stop", NULL };

	/* An on still going (the hotspot closed as it started) ends first,
	 * within its bound, as the wait for it did: modules half loaded are not
	 * taken out under it. The close blocks anyway (hotspot_stop) */
	while (g_radio_pid > 0 && g_radio_on == 0) {
		struct timespec nap = { 0, 20 * 1000000L };

		if (plat_wifi_radio_on() != 0) break;
		nanosleep(&nap, NULL);
	}
	g_radio_on = 0;
	spawn_capture(argv, NULL, 0, RADIO_S);
#endif
}
/* Bluetooth, the GPU's shaders, two speakers, F1 and F2 for brightness, the
 * battery on its LEDs, and Player 2: its profile's (src/device/brick_profile.c
 * and smartpro_profile.c), or on the host desktop's. */

/* MENU > Side Lights, on the Brick's LEDs: one line on the card, in the file
 * plastron's gauge reads at its start and again on SIGHUP (its board's
 * /etc/default/gauge names it; the line's words, src/sidelights.h), as on
 * the Pixel 2. Replaced whole (src/atomic.h), so the gauge never reads half
 * a line; a missing file is every part but Battery Level. The Smart Pro's
 * gauge reads its own folder's (plastron's board/smartpro gauge file), which
 * ZYPEROS_DEVICE_ID names here. The host keeps the stubs: it has no gauge,
 * and its shots no card. */
#ifndef ZYPEROS_DESK
#define SIDE_LIGHTS_FILE "/mnt/SDCARD/.userdata/" ZYPEROS_DEVICE_ID "/side-lights"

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
	if (atomic_commit(f, SIDE_LIGHTS_FILE)) signal_named("gauge", SIGHUP);
}

/* The gauge's FIFO, which it makes at its start (src/sidelights.h); nothing
 * when no gauge is there to read it */
void plat_side_lights_say(const char *line) { side_lights_say_to(SIDE_LIGHTS_FIFO, line); }
#else
side_lights plat_side_lights(void) { return LIGHTS_DEFAULT; }
void plat_side_lights_set(side_lights on) { (void)on; }
void plat_side_lights_say(const char *line) { (void)line; }
#endif

/* The A133's DRAM clock is its kernel's, with nothing here to lower. */
void plat_ram_idle(bool idle)
{
#ifdef ZYPEROS_DESK
	desk_note_ram(idle);
#else
	(void)idle;
#endif
}
/* No clock of its own changes under the Brick's sound */
void plat_sound_clocks(bool playing) { (void)playing; }

/* ---- the chip's temperature ---- */

/* The A133's CPU and GPU sensors, the zones its profile names. Its device
 * tree's passive trips, where the kernel slows the CPU, are at 58 and 63 C,
 * and its critical trip, a power-off, at 90 C, so "Getting hot" (src/heat.h)
 * at 85 C comes a little before that. A number in the test file comes
 * first, as on the Pixel 2 (src/device/pixel2.c), so a host shot or a check
 * can ask for the warning; the host has no zones. */
bool plat_chip_temp(int *mc)
{
	FILE *f = fopen("/tmp/zyperos_fake_temp", "r");
	int v = -1;

	if (f) {
		if (fscanf(f, "%d", &v) != 1) v = -1;
		fclose(f);
		if (v >= 0) {
			*mc = v < 1000 ? v * 1000 : v;
			return true;
		}
	}
#ifdef BRICK_HW
	if ((v = thermal_max_c(plat_profile()->thermal_zones, NULL)) < 0) return false;
	*mc = v * 1000;
	return true;
#else
	return false;
#endif
}

/* ---- charging ---- */

/* The AXP2202's power supplies, as plastron's kernel names them (its patch
 * 0016): the battery's gauge and the USB input */
#define AXP_BATTERY    "/sys/class/power_supply/axp2202-battery"
#define AXP_USB_ONLINE "/sys/class/power_supply/axp2202-usb/online"

#ifdef BRICK_HW
/* A sysfs number, or -1 for no file or nothing in it */
static int read_int(const char *path)
{
	char buf[16];

	return file_head(path, buf, sizeof buf) > 0 ? atoi(buf) : -1;
}

/* The averaged reading where the driver gives one, as rk817's does, else the
 * one of the moment: which of the two the AXP2202's driver has is not
 * measured yet */
static int read_avg_or_now(const char *avg, const char *now)
{
	int v = read_int(avg);

	return v != -1 ? v : read_int(now);
}
#endif

/* MENU > Charge Limit: plastron's AXP2202 driver's end threshold, where it
 * holds the battery, and its start threshold, CHARGE_LIMIT_GAP under it,
 * where it charges again, as on the Pixel 2: 80% holds between 78 and 80%.
 * The driver (kernel patch 0047) holds it by keeping the USB input to
 * 100 mA, under what the Brick draws, and never turns the charger off, so a
 * cable pulled at the limit changes nothing; it puts the start 2 under the
 * end itself, and the launcher writes it too, as on the Pixel 2. plastron's
 * `make charge-limit-check` holds the two numbers equal. A system without
 * the patch has no such file, and the page is not offered. Or the fake
 * gauge's file, for a host shot. */
#define CHARGE_LIMIT      AXP_BATTERY "/charge_control_end_threshold"
#define CHARGE_START      AXP_BATTERY "/charge_control_start_threshold"
#define CHARGE_LIMIT_GAP  2
#define CHARGE_LIMIT_FAKE "/tmp/zyperos_fake_charge_limit"

bool plat_charge_limit_supported(void)
{
	return access(CHARGE_LIMIT, W_OK) == 0 || access("/tmp/zyperos_fake_charge", F_OK) == 0;
}

/* A number into a sysfs file that is there already, whole in one write */
static void write_sysfs(const char *path, const char *v)
{
	int fd = open(path, O_WRONLY | O_CLOEXEC);
	size_t n = strlen(v);

	if (fd < 0) return;
	if (write(fd, v, n) != (ssize_t)n)
		fprintf(stderr, "charge limit: %s: %s\n", path, strerror(errno));
	close(fd);
}

void plat_charge_limit_set(int pct)
{
	char v[8];
	FILE *f;

	if (pct < 50 || pct > 100) pct = 100;
	snprintf(v, sizeof v, "%d\n", pct);
	if (access(CHARGE_LIMIT, W_OK) == 0) {
		write_sysfs(CHARGE_LIMIT, v);
		/* After the end: the driver checks the start against it, and
		 * writing the end moves the start too. 100 is no limit. */
		if (pct < 100) {
			snprintf(v, sizeof v, "%d\n", pct - CHARGE_LIMIT_GAP);
			write_sysfs(CHARGE_START, v);
		}
	} else if (access("/tmp/zyperos_fake_charge", F_OK) == 0 && (f = fopen(CHARGE_LIMIT_FAKE, "w"))) {
		fputs(v, f);
		fclose(f);
	}
}

/* The gauge for the charging screen and the corner's time left
 * (src/charging.h), read as the Pixel 2 reads rk817's: the charge, the
 * battery's current and voltage, its charge in mAh where the driver says,
 * the cable, and Full. The screen comes with POWER or Auto Off on the cable
 * (charge_instead, src/powerscreens.c), and at a start a charger made: the
 * cable plugged into a Brick or a Smart Pro that was off (plastron's U-Boot
 * patch 0012, TRIMUI_CHARGER_STARTS in both boards' defconfigs, and
 * boot-prelude.cmd, zycharge=1), or plugged in during a power-off
 * (plastron's lastoff and launch.sh's off-pending), as on the Pixel 2. The
 * test file comes first, as on the Pixel 2, so a host
 * shot or a check can draw the screen; the host has no gauge. */
bool plat_charge_read(ch_reading *r)
{
	FILE *f = fopen("/tmp/zyperos_fake_charge", "r");
	char line[64] = "";

	if (f) {
		bool ok = fgets(line, sizeof line, f) != NULL && ch_fake_parse(line, r);

		fclose(f);
		if (ok) return true;
	}
#ifdef BRICK_HW
	{
		char st[16] = "";
		int v;

		memset(r, 0, sizeof *r);
		if ((v = read_int(AXP_BATTERY "/capacity")) < 0) return false;
		r->pct = v;
		/* In uA and uV, into the battery positive, as the power_supply
		 * class has them; -1 uA is read_int's no answer, and none either */
		v = read_avg_or_now(AXP_BATTERY "/current_avg", AXP_BATTERY "/current_now");
		r->ma_known = v != -1;
		r->ma = r->ma_known ? v / 1000 : 0;
		r->mv = read_avg_or_now(AXP_BATTERY "/voltage_avg", AXP_BATTERY "/voltage_now") / 1000;
		v = read_int(AXP_BATTERY "/charge_now");
		r->now_mah = v >= 0 ? v / 1000 : -1;
		v = read_int(AXP_BATTERY "/charge_full");
		r->full_mah = v > 0 ? v / 1000 : -1;
		r->online = read_int(AXP_USB_ONLINE) == 1;
		if (file_head(AXP_BATTERY "/status", st, sizeof st) > 0) r->full = !strncmp(st, "Full", 4);
		/* Held at the charge limit: the driver says "Not charging" with
		 * the cable in only then (kernel patch 0047); a system without
		 * the patch has no limit, and no file to say one is set */
		r->held = r->online && !strncmp(st, "Not charging", 12) && access(CHARGE_LIMIT, F_OK) == 0;
		/* Not told: the port's BC1.2 answer is "dedicated charger" for a
		 * computer's USB-A port too (kernel patch 0029), so the screen
		 * says "charger" */
		r->kind = CH_UNKNOWN;
		return true;
	}
#else
	return false;
#endif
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

	if (dir && *dir)
		return dir;
#ifdef BRICK_HW
	return AXP_BATTERY;
#else
	return NULL;
#endif
}

bool plat_battery(int *pct, bool *charging)
{
	FILE *fake = fopen("/tmp/zyperos_fake_batt", "r");
	if (charging) *charging = false;
	if (fake) {
		int v = -1;
		if (fscanf(fake, "%d", &v) != 1) v = -1;
		fclose(fake);
		if (v >= 0) {
			if (pct) *pct = v;
			return true;
		}
	}
#ifdef BRICK_HW
	if (pct) {
		FILE *f = fopen(AXP_BATTERY "/capacity", "r");
		if (!f) return false;
		int v = -1;
		if (fscanf(f, "%d", &v) != 1) v = -1;
		fclose(f);
		if (v < 0) return false;
		*pct = v;
	}
	if (charging) {
		/* The cable, not the battery's status, as on the Pixel 2
		 * (src/charging_rule.h): the USB input's online, which
		 * plat_cable_link reads too. The status is read only where online
		 * gives no answer. */
		int v = read_int(AXP_USB_ONLINE);
		FILE *s;

		if (v == 0 || v == 1) {
			*charging = charging_from(v, NULL);
			return true;
		}
		if ((s = fopen(AXP_BATTERY "/status", "r"))) {
			char st[32] = { 0 };
			bool read = fgets(st, sizeof st, s) != NULL;
			if (read) *charging = charging_from(v, st);
			fclose(s);
			if (read) return true;
		}
	}
	return pct != NULL;
#else
	(void)pct;
	return false;
#endif
}
