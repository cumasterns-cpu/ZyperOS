/* Diatom - a minimal libretro frontend.
 *
 * Standalone is the primary mode:  diatom --core X.so --rom game.nes
 * A host application driving a resident Diatom over a socket is an additional
 * mode, not the fundamental one. Designing for a program that stands alone is
 * a stricter test than designing for one embedder.
 *
 * The frame is copied inside the core's video callback and presented AFTER
 * retro_run returns. Cores emit video and audio from inside retro_run in an
 * order that varies, so presenting from the callback means committing to a
 * frame before knowing how much audio it produced.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#include <sys/stat.h>
#include <zlib.h>

#include "cheats.h"
#include "cheevos.h"
#include "chord.h"
#include "diatom.h"
#include "emumeter.h"
#include "levels.h"
#include "now.h"
#include "pace.h"
#include "flipwatch.h"
#include "player2.h"
#include "screens.h"
#include "sgb.h"
#include "border.h"
#include "loading.h"
#include "mic.h"
#include "heap.h"
#include "homehold.h"
#include "thname.h"

/* --- the frame the core last handed us ----------------------------------- */
static void       *g_frame;
static size_t      g_frame_cap;
static int         g_frame_w, g_frame_h;
static size_t      g_frame_pitch;
static bool        g_frame_fresh;
static bool        g_frame_gpu;     /* the last frame handed over was the GPU's (hw.c) */

/* The state plane, defined below but reachable from the menu loop that comes
 * first. */
/* The session, up here because menu_pause reads its persistence paths. The
 * lifecycle comment lives with run_session_inner below, which is what actually
 * runs one. */
typedef struct diatom_session {
	const char   *core, *rom, *shot, *state_load, *state_exit;
	const char   *preview;    /* BMP of the frame, written on pause and exit */
	const char   *card;       /* BMP for the game's card: one frame, a minute
	                           * into play, if there is none there yet */
	const char   *firmware;   /* what the launcher says this content needs */
	const char   *cheevos;    /* an achievement set to watch */
	const char   *cheats;     /* the cheat codes that are on (cheats.h) */
	int           console;    /* which console's address space it is written against */
	long          limit;
	int           mode;
	diatom_filter filter;
	int           strength;   /* the old screens', percent (diatom_port_strength) */
	bool          list_only;
	/* 2: the frame is two screens, top over bottom (RUN screens=2, a DS
	 * game). Layouts and the stylus apply only then; see screens.h. */
	int           screens;
	/* RUN frameskip=late: at 1x too, a frame that starts late is run with
	 * its drawing left out, when the core can do that. See the frame loop. */
	bool          late_skip;
	/* RUN frameskip=steady: as late, but while frames run late exactly
	 * every second one is drawn (no launcher sends it now; see diatom.h) */
	bool          late_steady;
	bool          stylus;     /* --stylus: start with stylus mode on (tests) */
	/* RUN power=: the clock ceiling the system keeps its speed under, a
	 * DIATOM_POWER_ level. See diatom_port_power and power_trouble. */
	int           power;
	/* RUN controller=: the libretro controller type for port 0, 0 for the
	 * plain joypad. See set_controller_port_device below. */
	unsigned      controller;
	/* RUN stick=dpad: the d-pad is the left analog stick (stick.h) */
	bool          dpad_stick;
	/* RUN stick=toggle (1) or toggle-stick (2): R2 turns the d-pad into the
	 * left stick and back, from the d-pad (1) or the stick (2). 0: no R2 */
	int           stick_toggle;
	/* RUN stick=plain: the d-pad is the left stick always, and the joypad's
	 * d-pad too. No SELECT rule (SELECT is the system's own) and no R2 turn */
	bool          stick_plain;
	/* RUN stick=dpad-pad or plain-pad: dpad or plain, starting on the
	 * d-pad's side, for a button the map gives the stick to turn */
	bool          stick_pad;
	/* RUN lstick=dpad: the left stick is the d-pad too (stick.h) */
	bool          lstick_dpad;
	/* RUN pace=smooth: the display's rate where it is close to the core's
	 * (src/pace.h, DISPLAY LOCK), the launcher's Timing: Smooth. Without
	 * it, the core's own rate (Exact) */
	bool          pace_smooth;
	/* RUN hotkeys=: SELECT's keys (chord.h), "" for the shoulders' four */
	const char   *hotkeys;
	/* RUN ffspeed=: the speed Fast Forward turns on, "" for 2x */
	const char   *ffspeed;
	/* RUN shots=: a screenshot's folder and name, "" for none */
	const char   *shots;
	/* RUN menukeys=: MENU's chords (chord.h, mchord), "" for none */
	const char   *menukeys;
	/* RUN menumark=: MENU's key on the settings pill over SELECT's hold */
	const char   *menumark;
	/* RUN menu=: the player's MENU Button where it is not the handheld's
	 * own key: "r3", "l3", "select"; "" for the key's own */
	const char   *menu;
	/* RUN saves=: the folder of this game's battery save where it is not
	 * --save's (the launcher's Sync keeps a system's saves in a folder of
	 * their own); NULL for --save's */
	const char   *saves;
} diatom_session;

static bool game_msg(const diatom_msg *m);
static void hotkeys_set(const char *spec, bool say);
static void bg_report(bool wait, bool apply);
static void levels_forget(void);
static void apply_display(int mode, diatom_filter filter);
static void load_refused(void);

static diatom_core     *g_core;   /* resident, never unloaded */
static bool             g_paused; /* the in-game menu is open (menu_pause) */
static diatom_policy    g_policy;

/* An overlay image, from the launcher, to be composited over the game.
 *
 * Diatom has no font and is not getting one: drawing text means a face, a
 * layout, and opinions about wording, all of which belong to whoever is
 * saying something. So the launcher renders the line and this carries the
 * pixels. The port composites (diatom_port.h), for the reason the level bar
 * is drawn there too - the OSD is screen space, after scaling.
 *
 * The file is eight bytes of header and then BGRA rows:
 *
 *     "DTOV"  uint16 width LE  uint16 height LE  w*h*4 bytes
 *
 * Deliberately not BMP, which is the obvious choice and the wrong one here:
 * getting an alpha channel through BMP means BI_BITFIELDS, SDL will not write
 * it, and a notice with no alpha is a hard rectangle stamped over the game.
 * This is a private channel between two programs in one repository pair,
 * written and read within milliseconds, so it is worth being exactly what is
 * needed and saying so.
 *
 * The buffer is held HERE because the port borrows rather than copies - one
 * buffer instead of one per port. */
#define OVERLAY_MAX_W 1024
#define OVERLAY_MAX_H 256

static uint8_t *g_overlay;

static bool show_overlay(const char *path, unsigned ms)
{
	unsigned char hdr[8];
	FILE *f;
	size_t need;
	int w, h;

	if (!path || !*path || ms == 0) {
		diatom_port_overlay(NULL, 0, 0, 0);
		return true;
	}
	f = fopen(path, "rb");
	if (!f) return false;
	if (fread(hdr, 1, sizeof hdr, f) != sizeof hdr || memcmp(hdr, "DTOV", 4) != 0) {
		fclose(f);
		return false;
	}
	w = hdr[4] | (hdr[5] << 8);
	h = hdr[6] | (hdr[7] << 8);
	if (w <= 0 || h <= 0 || w > OVERLAY_MAX_W || h > OVERLAY_MAX_H) {
		fclose(f);
		return false;
	}
	need = (size_t)w * (size_t)h * 4;

	/* Replacing frees the previous one, so at most one is ever held. The port
	 * is cleared first: it is holding the pointer about to be freed. */
	diatom_port_overlay(NULL, 0, 0, 0);
	free(g_overlay);
	g_overlay = malloc(need);
	if (!g_overlay) { fclose(f); return false; }
	if (fread(g_overlay, 1, need, f) != need) {
		fclose(f);
		free(g_overlay);
		g_overlay = NULL;
		return false;
	}
	fclose(f);

	diatom_port_overlay(g_overlay, w, h, ms);
	return true;
}

/* The preview is the CORE'S frame, not the screen. Three reasons, none of
 * them taste: it is 8-30x smaller (a 256x224 frame against a 1024x768 panel),
 * it never contains the OSD bar or a menu, and it needs nothing from the port
 * - the host already holds the last frame for dupe handling. minarch's
 * previews are small for the same reason a launcher cares: it decodes one per
 * visible card, on a shelf of dozens. BMP because that is what ZyperOS already
 * reads, top-down rows because that is what BMP wants for a positive height...
 * negative height, rather - top-down needs biHeight < 0, and getting that
 * wrong renders every card upside down. */
static uint8_t *bmp_encode(const void *pixels, int w, int h, size_t pitch, size_t *len)
{
	uint8_t *out, *o;
	int y, x;
	size_t row = (size_t)w * 3, pad = (4 - (row & 3)) & 3;
	unsigned int size = 54 + (unsigned int)((row + pad) * (size_t)h);

	*len = 0;
	if (!pixels || w <= 0 || h <= 0 || !(out = calloc(1, size))) return NULL;

	out[0] = 'B'; out[1] = 'M';
	out[2]  = (unsigned char)size;       out[3]  = (unsigned char)(size >> 8);
	out[4]  = (unsigned char)(size >> 16); out[5] = (unsigned char)(size >> 24);
	out[10] = 54;
	out[14] = 40;
	out[18] = (unsigned char)w; out[19] = (unsigned char)(w >> 8);
	out[22] = (unsigned char)h; out[23] = (unsigned char)(h >> 8);
	out[26] = 1;                          /* planes */
	out[28] = 24;                         /* bpp */
	o = out + 54;

	/* Bottom-up, as positive-height BMP requires. The pad bytes are the
	 * calloc's zeros. */
	for (y = h - 1; y >= 0; y--) {
		const unsigned char *src = (const unsigned char *)pixels
		                         + (size_t)y * pitch;

		for (x = 0; x < w; x++, o += 3) {
			if (g_policy.pixfmt == DIATOM_PIX_RGB565) {
				unsigned v = ((const unsigned short *)src)[x];
				o[2] = (unsigned char)(((v >> 11) & 0x1f) * 255 / 31);
				o[1] = (unsigned char)(((v >>  5) & 0x3f) * 255 / 63);
				o[0] = (unsigned char)(( v        & 0x1f) * 255 / 31);
			} else {   /* XRGB8888 */
				unsigned v = ((const unsigned *)src)[x];
				o[2] = (unsigned char)(v >> 16);
				o[1] = (unsigned char)(v >> 8);
				o[0] = (unsigned char)v;
			}
		}
		o += pad;
	}
	*len = size;
	return out;
}

/* Two screens laid out (screens.h): defined below, with the display mode. */
static bool         g_dual;
/* The pause preview's path while a game with two screens is paused, so a
 * layout changed from the launcher's menu can be shown there at once: the
 * preview of a layout is that layout's picture (write_preview), and the
 * menu draws it as its backdrop. NULL while running, when nothing is drawn
 * from it until the next pause writes it anyway. */
static const char  *g_paused_preview;
static diatom_plane g_planes[DIATOM_PLANES_MAX];
static int          g_nplanes;

/* What is on the panel, at the game's own scale. For a DS layout that is not
 * the frame: a single screen is half of it, and focus puts the second screen
 * beside the first at a quarter of the size. The launcher draws the paused
 * frame into DISPLAY's rect, which for a layout is the planes' bounds, so the
 * preview is that rect's picture, composed (scr_compose) - the in-game menu
 * then sits over what the player was looking at, not over a tall strip
 * squeezed into the wrong box. Once per pause and once at exit. */
/* A GPU frame (hw.c) is no pixels until asked: read back into g_frame as
 * XRGB8888, top row first, for a preview. Once per pause and once at exit,
 * like the preview itself, so the cost of the read never reaches a frame. */
static bool gpu_snapshot(void)
{
	size_t need = (size_t)g_frame_w * (size_t)g_frame_h * 4;
	int w = 0, h = 0;

	if (need == 0) return false;
	if (need > g_frame_cap) {
		void *p = realloc(g_frame, need);
		if (!p) return false;
		g_frame = p;
		g_frame_cap = need;
	}
	if (!diatom_port_gpu_read(g_frame, &w, &h, g_frame_cap)) return false;
	g_frame_w = w;
	g_frame_h = h;
	g_frame_pitch = (size_t)w * 4;
	g_policy.pixfmt = DIATOM_PIX_XRGB8888;
	return true;
}

/* The frame as a preview's BMP, in memory: what write_preview writes, for a
 * quick save to carry to its thread (diatom_state_save_bg). malloc'd, or NULL
 * when there is no picture. */
static uint8_t *preview_encode(size_t *len)
{
	*len = 0;
	/* No picture rather than the last game's pixels, which g_frame still
	 * holds while a GPU game draws none of its own */
	if (diatom_hw_active() && !gpu_snapshot()) return NULL;
	if (g_dual && g_nplanes > 0 && g_frame) {
		int bpp = g_policy.pixfmt == DIATOM_PIX_RGB565 ? 2 : 4, w = 0, h = 0;
		void *pic = scr_compose(g_frame, g_frame_pitch, bpp, g_planes, g_nplanes, &w, &h);
		uint8_t *b = pic ? bmp_encode(pic, w, h, (size_t)w * (size_t)bpp, len) : NULL;

		free(pic);
		if (b) return b;
	}
	return bmp_encode(g_frame, g_frame_w, g_frame_h, g_frame_pitch, len);
}

/* ---- the card's frame ----
 *
 * The launcher's card for a game with no box art shows a frame of its play
 * once there is one (src/cardart.h there). The frame at quit (the preview)
 * changes every session and is often a death or a black fade; this one is
 * taken once, CARD_FRAME_US of unpaused play into the game (the in-game
 * menu stops that clock), when the game is well under way, and is never
 * written again: the card keeps its look. Encoded here, between frames, as a
 * quick save's picture is; written on a thread of its own, so the frame loop
 * never waits on the card. A GPU core's frame is on the GPU, and reading it
 * back mid-game would cost a frame, so a GPU game's is taken at the next
 * pause or at the quit instead, where its frame is read back anyway. */
#define CARD_FRAME_US (60ull * 1000000ull)

/* DIATOM_CARD_FRAME_MS: a check's shorter minute (test/cardframe.py) */
static uint64_t card_frame_after(void)
{
	const char *e = getenv("DIATOM_CARD_FRAME_MS");

	return e && *e ? (uint64_t)strtoull(e, NULL, 10) * 1000ull : CARD_FRAME_US;
}

typedef struct { char path[1024]; uint8_t *bmp; size_t n; } card_job;

static void *card_write(void *arg)
{
	card_job *j = arg;

	if (diatom_write_atomic(j->path, j->bmp, j->n))
		printf("diatom: card frame %s (%zu bytes)\n", j->path, j->n);
	free(j->bmp);
	free(j);
	return NULL;
}

/* `now`: on this thread (at the quit: a Diatom started for one game exits
 * right after, and a thread of its own would go with it) */
static void card_frame(const char *path, bool now)
{
	card_job *j;
	pthread_t th;

	if (!path || access(path, F_OK) == 0) return;   /* never over one already there */
	if (!(j = calloc(1, sizeof *j))) return;
	snprintf(j->path, sizeof j->path, "%s", path);
	if (!(j->bmp = preview_encode(&j->n))) { free(j); return; }
	if (now || pthread_create(&th, NULL, card_write, j) != 0) {
		/* no thread: on this one, once */
		card_write(j);
		return;
	}
	pthread_detach(th);
}

static bool write_preview(const char *path)
{
	size_t   n;
	uint8_t *b = preview_encode(&n);
	FILE    *f;
	bool     ok;

	if (!b) return false;
	f = fopen(path, "wb");
	ok = f && fwrite(b, 1, n, f) == n;
	if (f) fclose(f);
	free(b);
	return ok;
}

/* ---- the screenshot (CHORD_SHOT, DESIGN.md 11.61) ----
 *
 * The game's own frame, as a save's picture is, at its own size: the
 * frame Diatom already keeps (a GPU core's read back once, gpu_snapshot),
 * copied here between frames and written as a PNG on a thread of its own,
 * so the frame loop never waits on the card or on the encoding. Where it
 * goes is the launcher's (RUN shots=): the time and ".png" are added. As
 * it is taken, a short buzz and HOTKEY key=shot, the launcher's shutter
 * (DESIGN.md 9); SHOT path= once the file is there, said by the loop, which
 * looks once a turn; one at a time, a press while one is being written is
 * said and dropped, unfelt and unheard. */
static char g_shots[1024];

typedef struct {
	char     path[1100];
	uint8_t *px;            /* w x h, `bpp` bytes a pixel, top row first */
	int      w, h, bpp;     /* 2: RGB565, 4: XRGB8888 */
} shot_job;

/* 0 idle, 1 being written, 2 written, 3 failed: the thread's answer, read
 * by the loop (shot_poll) */
static volatile int g_shot_state;
static char         g_shot_done[1100];

static void png_u32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

/* A chunk at out: its length, type, data and CRC; the new end */
static uint8_t *png_chunk(uint8_t *out, const char *type, const uint8_t *data, uint32_t n)
{
	uLong crc;

	png_u32(out, n);
	memcpy(out + 4, type, 4);
	if (n) memcpy(out + 8, data, n);
	crc = crc32(0L, out + 4, 4 + n);
	png_u32(out + 8 + n, (uint32_t)crc);
	return out + 12 + n;
}

/* The pixels as an 8-bit RGB PNG, every row filter none; malloc'd */
static uint8_t *png_encode(const shot_job *j, size_t *len)
{
	static const uint8_t SIG[8] = { 137, 'P', 'N', 'G', 13, 10, 26, 10 };
	const size_t row = (size_t)j->w * 3 + 1, raw_n = row * (size_t)j->h;
	uint8_t *raw, *out, *o, ihdr[13];
	uLongf zn;
	int x, y;

	*len = 0;
	if (!(raw = malloc(raw_n))) return NULL;
	for (y = 0; y < j->h; y++) {
		uint8_t *r = raw + (size_t)y * row;
		const uint8_t *src = j->px + (size_t)y * (size_t)j->w * (size_t)j->bpp;

		r[0] = 0;
		for (x = 0; x < j->w; x++) {
			uint8_t *d = r + 1 + x * 3;

			if (j->bpp == 2) {
				unsigned v = ((const uint16_t *)src)[x];

				d[0] = (uint8_t)(((v >> 11) & 0x1f) * 255 / 31);
				d[1] = (uint8_t)(((v >> 5) & 0x3f) * 255 / 63);
				d[2] = (uint8_t)((v & 0x1f) * 255 / 31);
			} else {
				uint32_t v = ((const uint32_t *)src)[x];

				d[0] = (uint8_t)(v >> 16); d[1] = (uint8_t)(v >> 8); d[2] = (uint8_t)v;
			}
		}
	}
	zn = compressBound((uLong)raw_n);
	if (!(out = malloc(8 + 25 + 12 + zn + 12))) { free(raw); return NULL; }
	memcpy(out, SIG, 8);
	png_u32(ihdr, (uint32_t)j->w);
	png_u32(ihdr + 4, (uint32_t)j->h);
	ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;   /* 8-bit RGB */
	o = png_chunk(out + 8, "IHDR", ihdr, 13);
	if (compress2(o + 8, &zn, raw, (uLong)raw_n, 6) != Z_OK) { free(raw); free(out); return NULL; }
	free(raw);
	/* the IDAT written in place: its data is already at o + 8 */
	png_u32(o, (uint32_t)zn);
	memcpy(o + 4, "IDAT", 4);
	png_u32(o + 8 + zn, (uint32_t)crc32(0L, o + 4, (uInt)(4 + zn)));
	o += 12 + zn;
	o = png_chunk(o, "IEND", NULL, 0);
	*len = (size_t)(o - out);
	return out;
}

/* Every folder of `path` but its last part, made as needed */
static void make_dirs(const char *path)
{
	char d[1100];
	size_t i;

	snprintf(d, sizeof d, "%s", path);
	for (i = 1; d[i]; i++) {
		if (d[i] != '/') continue;
		d[i] = '\0';
		mkdir(d, 0755);
		d[i] = '/';
	}
}

static void *shot_write(void *arg)
{
	shot_job *j = arg;
	size_t n = 0;
	uint8_t *png = png_encode(j, &n);
	bool ok;

	make_dirs(j->path);
	ok = png && diatom_write_atomic(j->path, png, n);
	free(png);
	snprintf(g_shot_done, sizeof g_shot_done, "%s", j->path);
	__sync_synchronize();
	g_shot_state = ok ? 2 : 3;
	free(j->px);
	free(j);
	return NULL;
}

/* SELECT and the screenshot's button: this frame, to the card */
static void shot_take(void)
{
	shot_job *j;
	pthread_t th;
	const void *src = g_frame;
	void *pic = NULL;
	size_t pitch = g_frame_pitch;
	int w = g_frame_w, h = g_frame_h, bpp, y;
	char when[32];
	time_t t = time(NULL);
	struct tm tm;

	if (!g_shots[0] || g_shot_state == 1) {
		printf("diatom: screenshot: %s\n", g_shots[0] ? "one is being written" : "no folder (RUN shots=)");
		fflush(stdout);
		return;
	}
	/* A GPU game's frame is on the GPU: read back once, here, between
	 * frames, as a pause's preview is */
	if (diatom_hw_active() && !gpu_snapshot()) return;
	src = g_frame;
	pitch = g_frame_pitch;
	w = g_frame_w;
	h = g_frame_h;
	bpp = g_policy.pixfmt == DIATOM_PIX_RGB565 ? 2 : 4;
	if (!src || w <= 0 || h <= 0) return;
	/* Two screens laid out: the picture the player sees, as the preview */
	if (g_dual && g_nplanes > 0 && (pic = scr_compose(g_frame, g_frame_pitch, bpp, g_planes, g_nplanes, &w, &h))) {
		src = pic;
		pitch = (size_t)w * (size_t)bpp;
	}
	if (!(j = calloc(1, sizeof *j)) || !(j->px = malloc((size_t)w * (size_t)h * (size_t)bpp))) {
		free(j);
		free(pic);
		return;
	}
	for (y = 0; y < h; y++)
		memcpy(j->px + (size_t)y * (size_t)w * (size_t)bpp, (const uint8_t *)src + (size_t)y * pitch,
		       (size_t)w * (size_t)bpp);
	free(pic);
	j->w = w;
	j->h = h;
	j->bpp = bpp;
	localtime_r(&t, &tm);
	strftime(when, sizeof when, "%Y-%m-%d %H.%M.%S", &tm);
	snprintf(j->path, sizeof j->path, "%s %s.png", g_shots, when);
	g_shot_state = 1;
	/* Felt and heard as it is taken, never after the file (DESIGN.md
	 * 11.61): the buzz here, at the game's rumble level, and the shutter
	 * the launcher's, told now and played on the mix beside the game's
	 * sound. Neither touches the frame copied above, nor the game's sound. */
	diatom_levels_buzz();
	if (diatom_proto_connected()) diatom_proto_send("HOTKEY\tkey=shot");
	if (pthread_create(&th, NULL, shot_write, j) != 0) {
		shot_write(j);
		return;
	}
	pthread_detach(th);
}

/* Once a turn: a screenshot written is said, SHOT path=, for the
 * launcher's pop-up with the picture in it */
static void shot_poll(void)
{
	int st = g_shot_state;

	if (st < 2) return;
	__sync_synchronize();
	printf("diatom: screenshot %s %s\n", st == 2 ? "written" : "failed", g_shot_done);
	fflush(stdout);
	if (diatom_proto_connected()) {
		if (st == 2) diatom_proto_send("SHOT\tpath=%s", g_shot_done);
		else diatom_proto_send("ERROR\tcode=shot_failed\tmsg=%s", g_shot_done);
	}
	g_shot_state = 0;
}

static diatom_port_caps g_caps;


static diatom_rect      g_dst;   /* locked at load */

/* Set from a signal handler and read by the frame loop. The handler does NO
 * file I/O: it flips this, the loop notices after retro_run returns and does
 * the flush itself. Measured on the Brick, SIGTERM arrives about 810 ms before
 * the process dies on power-off, and one frame of retro_run is ~10 ms of that
 * budget - a 1% price for not calling malloc or open from a handler. */
static volatile sig_atomic_t g_terminate;
static bool g_quit_requested;   /* launcher said QUIT */

/* The Border around the game (src/border.h): a picture the launcher made,
 * handed to the port once, or the game's own picture blurred, made again
 * every BORDER_BLUR_EVERY frames presented (border_tick). Dropped at each
 * RUN: a game the launcher says nothing for is black around, as before. */
static bool     g_border_blur;
static unsigned g_border_frames;
/* The blurs made this game, and what each cost on the frame loop's thread
 * (the blur and the port's taking it), for the summary at its end: a log
 * says whether a game ran with the Blur, and what it cost a frame */
static long     g_border_made;
static uint64_t g_border_us;
/* A picture that says where the game goes (SETBORDER rect=, a handheld's
 * frame, whose window is the game at one LCD dot a game pixel): the game's
 * rect while it is on, whatever the display mode says (apply_display) */
static diatom_rect g_border_rect;
static bool        g_border_rect_on;

static void border_off(void)
{
	g_border_blur = false;
	g_border_rect_on = false;
	diatom_port_border(NULL, 0, 0);
}

/* The game's picture, blurred, from the frame kept for previews: nothing for
 * a frame the GPU drew (no pixels here without a read back, which a border
 * is not worth) */
static void border_make_blur(void)
{
	static uint8_t px[BORDER_BLUR_W * BORDER_BLUR_H * 4];
	uint64_t t0;

	if (!g_frame || g_frame_w <= 0 || diatom_hw_active()) return;
	t0 = diatom_port_now_us();
	if (border_blur(g_frame, g_frame_w, g_frame_h, g_frame_pitch, g_policy.pixfmt == DIATOM_PIX_RGB565,
	                g_caps.surface_w, g_caps.surface_h, px)) {
		diatom_port_border(px, BORDER_BLUR_W, BORDER_BLUR_H);
		g_border_made++;
		g_border_us += diatom_port_now_us() - t0;
	}
}

static bool border_set(const diatom_msg *m)
{
	/* A Super Game Boy game draws its own border in its picture: none
	 * around it (DESIGN.md 11.59), whatever was asked, and the answer ok */
	if (diatom_sgb_active()) {
		border_off();
		return true;
	}
	if (m->path[0]) {
		int w = 0, h = 0, rw = 0, rh = 0, rx = 0, ry = 0;
		bool rect = m->brect[0] != '\0';
		uint8_t *px;

		/* The window must be on the surface and the size of something */
		if (rect && (sscanf(m->brect, "%dx%d+%d+%d", &rw, &rh, &rx, &ry) != 4 || rw <= 0 || rh <= 0 ||
		             rx < 0 || ry < 0 || rx + rw > g_caps.surface_w || ry + rh > g_caps.surface_h))
			return false;
		px = border_read(m->path, &w, &h);
		if (!px) return false;
		g_border_blur = false;
		diatom_port_border(px, w, h);   /* copied: see diatom_port.h */
		free(px);
		g_border_rect_on = rect;
		if (rect) g_border_rect = (diatom_rect){ rx, ry, rw, rh };
		return true;
	}
	if (!strcmp(m->blur, "1")) {
		g_border_blur = true;
		g_border_frames = 0;
		border_make_blur();
		return true;
	}
	border_off();
	return true;
}


/* Whether the game's picture leaves any of the surface uncovered */
static bool border_room_now(void)
{
	return g_dst.x > 0 || g_dst.y > 0 || g_dst.x + g_dst.w < g_caps.surface_w ||
	       g_dst.y + g_dst.h < g_caps.surface_h;
}

/* After each frame presented: the blur made again, a few times a second,
 * and not at all while the picture covers the whole surface */
static void border_tick(void)
{
	if (g_border_blur && ++g_border_frames % BORDER_BLUR_EVERY == 0 && border_room_now())
		border_make_blur();
}

/* The pipe that lets a blocked poll notice the flag above. See
 * diatom_proto_wake_fd - the flag alone is not enough, because the signal may
 * be delivered to any of SDL's threads while the main one sits in poll(-1). */
static int g_wake_pipe[2] = { -1, -1 };

static void on_terminate(int sig)
{
	(void)sig;
	g_terminate = 1;
	/* write() is on the async-signal-safe list; one byte down a non-blocking
	 * pipe, and a full pipe means a wake is already pending, so the failure
	 * case is the case that needed nothing. The result is read to keep the
	 * compiler quiet about a return value there is genuinely nothing to do
	 * about. */
	if (g_wake_pipe[1] >= 0) {
		ssize_t rc = write(g_wake_pipe[1], "", 1);
		(void)rc;
	}
}

/* Called once, before anything can be signaled: before the port's init,
 * whose SDL_Init would otherwise install SDL's handler first (main).
 *
 * The per-session sigaction further down is about saving a game's state on
 * power-off. This is about the process being able to exit at all, which an
 * idle one could not: that sigaction is the ONLY install there was, and it
 * runs as part of starting a game, so a Diatom that had not run one had no
 * handler of its own at all.
 *
 * Measured on the device 2026-08-30, on a Diatom sitting at the shelf:
 * SigCgt had SIGTERM but not SIGHUP, and this function installs all three -
 * so what was catching SIGTERM was SDL's own handler, which sets an SDL quit
 * flag that the idle loop below never looks at. SIGTERM was delivered,
 * caught, and swallowed; the main thread stayed in poll_schedule_timeout
 * through six seconds of waiting and every attempt after that. The pre-fix
 * binary reproduces it on a desktop, which is where the two halves of this -
 * an install that happens early enough, and a poll that can be woken - were
 * checked against each other. */
static void terminate_init(void)
{
	struct sigaction sa;

	if (pipe(g_wake_pipe) == 0) {
		fcntl(g_wake_pipe[0], F_SETFL, O_NONBLOCK);
		fcntl(g_wake_pipe[1], F_SETFL, O_NONBLOCK);
		fcntl(g_wake_pipe[0], F_SETFD, FD_CLOEXEC);
		fcntl(g_wake_pipe[1], F_SETFD, FD_CLOEXEC);
		diatom_proto_wake_fd(g_wake_pipe[0]);
	}

	memset(&sa, 0, sizeof sa);
	sa.sa_handler = on_terminate;
	/* No SA_RESTART, deliberately: a poll that resumes where it left off is
	 * a poll that never returns to the loop that would read the flag. */
	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGINT,  &sa, NULL);
	sigaction(SIGHUP,  &sa, NULL);
}

/* --- crash reporting - `EXIT reason=crash` -------------------------------- */

/* A core is dlopen'd into this address space, so a core that dies kills
 * Diatom. That rules out the trick on_terminate uses: there is no "after
 * retro_run returns" to defer the work to, because the process is going away
 * inside the handler.
 *
 * Which side of RUNNING the crash lands on decides the message, and that comes
 * straight from proto.c's rule rather than from taste. A core that dies while
 * loading means the game never started, so the launcher is still drawing and
 * must be told ERROR. A core that dies mid-game means it ran and stopped, so
 * the launcher is NOT drawing and must be told EXIT to take the display back.
 * Sending the wrong one leaves a handheld showing a dead frame.
 *
 * What this deliberately does not do is try to survive. Continuing after a
 * fault in a dlopen'd core - longjmp back to the protocol loop, accept the next
 * RUN - is tempting precisely because residency makes the process valuable, and
 * it is wrong: the address space is already suspect, the core's own state is
 * arbitrary, and the next game would inherit both. */
enum { PHASE_IDLE, PHASE_LOADING, PHASE_RUNNING };
static volatile sig_atomic_t g_phase;

/* Complete lines, one per signal per phase, because a handler cannot build a
 * string: snprintf is not async-signal-safe. Repetitive on purpose - the
 * alternative is assembling the line in pieces, and a torn write would put a
 * malformed message on the socket at the worst possible moment.
 *
 * `signal=` is an extra key, which the protocol makes free: unknown keys are
 * ignored, so an older launcher sees a plain crash and a newer one can log
 * which signal it was. That name is the only trace that survives - the process
 * is about to die, and nothing else records it. */
static const struct {
	int         sig;
	const char *running;   /* crashed after RUNNING: it ran and stopped */
	const char *loading;   /* crashed before RUNNING: it never started */
} crash_lines[] = {
	{ SIGSEGV, "EXIT\treason=crash\tsignal=SIGSEGV\n", "ERROR\tcode=crash\tmsg=SIGSEGV\n" },
	{ SIGBUS,  "EXIT\treason=crash\tsignal=SIGBUS\n",  "ERROR\tcode=crash\tmsg=SIGBUS\n"  },
	{ SIGILL,  "EXIT\treason=crash\tsignal=SIGILL\n",  "ERROR\tcode=crash\tmsg=SIGILL\n"  },
	{ SIGFPE,  "EXIT\treason=crash\tsignal=SIGFPE\n",  "ERROR\tcode=crash\tmsg=SIGFPE\n"  },
	{ SIGABRT, "EXIT\treason=crash\tsignal=SIGABRT\n", "ERROR\tcode=crash\tmsg=SIGABRT\n" },
};

/* Where it died, for whoever reads the log: the faulting address, the
 * instruction, and the executable mappings to place it in a library. All of
 * it with write(), open() and read(), which are async-signal-safe; formatting
 * is by hand for the same reason. A crash that came with nothing but its
 * signal's name (flycast2021 leaving a game, SIGBUS, 2026-11-04) is what this
 * is for. */
static void crash_hex(const char *label, uintptr_t v)
{
	char buf[64];
	size_t n = 0, i;
	int shift;

	for (i = 0; label[i] && n < 40; i++) buf[n++] = label[i];
	buf[n++] = '0';
	buf[n++] = 'x';
	for (shift = (int)sizeof v * 8 - 4; shift >= 0; shift -= 4)
		buf[n++] = "0123456789abcdef"[(v >> shift) & 15];
	buf[n++] = '\n';
	if (write(2, buf, n) < 0) { /* nothing to do about it here */ }
}

static void crash_where(siginfo_t *si, void *uc)
{
	char chunk[4096], line[512];
	size_t len = 0;
	ssize_t got;
	int fd, i;

	crash_hex("diatom: crash at ", (uintptr_t)si->si_addr);
	/* glibc's signal.h gives ucontext_t, and its aarch64 registers; Darwin's
	 * are elsewhere, behind a pointer, and the desktop port builds there */
#if defined(__linux__) && defined(__aarch64__)
	crash_hex("diatom: pc ", (uintptr_t)((ucontext_t *)uc)->uc_mcontext.pc);
	crash_hex("diatom: lr ", (uintptr_t)((ucontext_t *)uc)->uc_mcontext.regs[30]);
#else
	(void)uc;
#endif
	if ((fd = open("/proc/self/maps", O_RDONLY | O_CLOEXEC)) < 0) return;
	while ((got = read(fd, chunk, sizeof chunk)) > 0)
		for (i = 0; i < got; i++) {
			if (len < sizeof line - 1) line[len++] = chunk[i];
			else line[sizeof line - 2] = '\n';   /* cut short, still a line */
			if (chunk[i] != '\n') continue;
			/* the executable ones only: "r-xp" at the permissions */
			if (len > 30 && memchr(line, 'x', len < 40 ? len : 40))
				if (write(2, line, len) < 0) { /* as above */ }
			len = 0;
		}
	close(fd);
}

/* Deliberately no diatom_port_present_stop() below. It waits on a condition
 * variable, which is not async-signal-safe, and a crashed game that tears on
 * its way out is a far better outcome than one that deadlocks in a signal
 * handler with the display held. The tear is milliseconds; the deadlock would
 * be a power cycle. */
static void on_crash(int sig, siginfo_t *si, void *uc)
{
	size_t i;

	/* PHASE_IDLE says no game was in flight, so there is nothing to report
	 * about one. Diatom dying between sessions reaches the launcher as the
	 * socket closing, which the protocol already relies on for liveness. */
	if (g_phase != PHASE_IDLE)
		for (i = 0; i < sizeof crash_lines / sizeof crash_lines[0]; i++)
			if (crash_lines[i].sig == sig) {
				diatom_proto_emit_fatal(g_phase == PHASE_RUNNING
				                        ? crash_lines[i].running
				                        : crash_lines[i].loading);
				break;
			}

	/* Player 2's file goes with the game, so p2d is not left serving a
	 * picture that will never move again (player2.h) */
	p2_abandon();

	/* Then where, for the log: after the launcher has heard, since a stalled
	 * stderr would block these writes. */
	crash_where(si, uc);

	/* Then die of the original signal with its original disposition. Anything
	 * else lies about how the process ended: the wait status is how a
	 * supervisor tells a crash from a clean stop, and the core dump is how
	 * anyone finds out why. Returning instead would re-run the faulting
	 * instruction and loop here forever.
	 *
	 * signal() and raise() are both on the async-signal-safe list; sigaction()
	 * with a memset struct is not, which is why the older-looking call is the
	 * correct one here. */
	signal(sig, SIG_DFL);
	raise(sig);
}

/* A core that calls exit() on a fatal error - some do - raises no signal, so
 * the handler above never runs and the launcher would wait forever on a
 * process that has already gone. Not signal context, so the ordinary send is
 * fine here.
 *
 * Fires on every exit including the clean ones, which is what PHASE_IDLE is
 * for: after a normal EXIT there is nothing left to say. */
static void on_exit_hook(void)
{
	/* A core's exit() ends player 2's game too. Not p2_set: a core's thread
	 * may still be drawing into the share, and the process unmaps it anyway. */
	p2_abandon();
	if (g_phase == PHASE_IDLE) return;
	if (g_phase == PHASE_RUNNING)
		diatom_proto_send("EXIT\treason=crash\tmsg=core called exit");
	else
		diatom_proto_send("ERROR\tcode=crash\tmsg=core called exit");
}

/* 64 KB, a fixed size rather than SIGSTKSZ: since glibc 2.34 that expands to a
 * sysconf() call, which cannot size an array at file scope, and the Brick
 * builds against a newer glibc than the desktop does. */
static char g_crash_stack[65536];

static void install_crash_handlers(void)
{
	static stack_t ss;
	struct sigaction sa;
	size_t i;

	/* A private stack, because the failure most likely to arrive here is a
	 * core recursing without bound, and a SIGSEGV raised by an exhausted stack
	 * cannot run a handler on that same stack.
	 *
	 * MEASURED on the Brick, 2026-08-25, A/B on one binary an hour apart -
	 * stubcore recursing until the 8 MB stack is gone:
	 *
	 *   SA_ONSTACK      EXIT reason=crash signal=SIGSEGV
	 *   without it      nothing; the launcher saw only the socket close
	 *
	 * So this is load-bearing rather than defensive. Both runs still died on
	 * signal 11 - what the flag buys is the report, not the death.
	 *
	 * Per-thread, so this covers the main thread only. The port's flip thread
	 * does not recurse; a fault there still reports, just not the overflow. */
	ss.ss_sp    = g_crash_stack;
	ss.ss_size  = sizeof g_crash_stack;
	ss.ss_flags = 0;
	sigaltstack(&ss, NULL);

	memset(&sa, 0, sizeof sa);
	sa.sa_sigaction = on_crash;
	sa.sa_flags     = SA_ONSTACK | SA_SIGINFO;
	/* Block everything for the duration: a second fault inside the handler
	 * then cannot re-enter it, and the kernel kills us outright instead. That
	 * is the right outcome - it is already the second failure. */
	sigfillset(&sa.sa_mask);
	for (i = 0; i < sizeof crash_lines / sizeof crash_lines[0]; i++)
		sigaction(crash_lines[i].sig, &sa, NULL);

	atexit(on_exit_hook);
}

/* How long a rect has to survive before it counts as the real mode. Herzog
 * Zwei, the slowest observed, corrects at frame 29; three seconds is two orders
 * of margin over that and still far short of anything a person would reach by
 * opening a menu. */
#define SETTLE_FRAMES 180

/* Display mode state. The BASE geometry is kept because that, not the current
 * geometry, is what a rect is ever computed from: the locked rect's invariant
 * is "never recompute from a mid-run SET_GEOMETRY", which a deliberate
 * user-driven mode change does not violate as long as it recomputes from the
 * base. */
static int           g_base_w, g_base_h;
static double        g_base_aspect;
static int           g_mode;
static diatom_filter g_filter;

/* The command line's --border (a DTOV file, or "blur"), for a run with no
 * launcher: set as the session starts, after RUN's black */
static const char *g_border_arg, *g_border_rect_arg;

static void border_from_arg(void)
{
	diatom_msg m;

	if (!g_border_arg || !*g_border_arg) return;
	memset(&m, 0, sizeof m);
	if (!strcmp(g_border_arg, "blur"))
		snprintf(m.blur, sizeof m.blur, "1");
	else
		snprintf(m.path, sizeof m.path, "%s", g_border_arg);
	if (g_border_rect_arg) snprintf(m.brect, sizeof m.brect, "%s", g_border_rect_arg);
	if (!border_set(&m)) fprintf(stderr, "diatom: --border %s: not a picture\n", g_border_arg);
	else if (g_border_rect_on) apply_display(g_mode, g_filter);
}
/* How strongly an old screen's filter is drawn, percent: 100 is the filter as
 * it is (diatom_port_strength). Held across games as the filter is, and set
 * back to the command line's at every RUN, the launcher's SETDISPLAY after it
 * saying the game's. */
static int           g_strength = 100;

/* The DS layout, and whether the bottom screen goes first. Held across games,
 * as the display mode is, and set by the launcher after each RUN
 * (SETSCREENS); L2 swaps in a game. Applies only while g_dual. The top screen
 * alone until told otherwise (screens.h). */
static scr_layout    g_layout = SCR_SINGLE;
static bool          g_swap;

/* What presenting cost this session, for the summary at exit. */
static long     g_present_frames;
static uint64_t g_present_us;

/* What the overlay's Speed and FPS and the now file's counter are made of
 * (emumeter.h): the sound frames the core made, on any thread since a game
 * began (the core's thread adds to it, hence atomic; a relaxed add is one
 * instruction), and the new pictures it handed over, on the host's. A frame
 * pays one add each. */
static uint64_t g_sound_made;
static uint64_t g_pictures;
static bool     g_frame_pic;     /* this core frame handed over a picture (not NULL) */

/* The frame turned by the game's rotation (SET_ROTATION, see env.c), written
 * packed into g_frame. Libretro's quarter turns are counter-clockwise: a
 * source pixel (x, y) in a w x h frame lands at
 *
 *   1  (y, w-1-x)        in an h x w frame
 *   2  (w-1-x, h-1-y)    in a w x h frame
 *   3  (h-1-y, x)        in an h x w frame
 *
 * Walked in DESTINATION order, so the writes are sequential and only the
 * reads stride; on the A35 the read side is the one the cache forgives. A
 * vertical CPS frame is 384x224, 86,016 pixels, about the cost of the memcpy
 * it replaces times a small factor - nothing beside the core's own frame. */
#define ROTATE_LOOP(T)                                                      \
	do {                                                                    \
		const unsigned char *s = data;                                      \
		T *d = g_frame;                                                     \
		unsigned dx, dy;                                                    \
		for (dy = 0; dy < dh; dy++)                                         \
			for (dx = 0; dx < dw; dx++) {                                   \
				unsigned sx, sy;                                            \
				if (rot == 1)      { sx = w - 1 - dy; sy = dx; }            \
				else if (rot == 2) { sx = w - 1 - dx; sy = h - 1 - dy; }    \
				else               { sx = dy;         sy = h - 1 - dx; }    \
				*d++ = ((const T *)(s + (size_t)sy * pitch))[sx];           \
			}                                                               \
	} while (0)

static void store_rotated(const void *data, unsigned w, unsigned h,
                          size_t pitch, unsigned rot)
{
	unsigned dw = (rot & 1) ? h : w, dh = (rot & 1) ? w : h;

	if (g_policy.pixfmt == DIATOM_PIX_RGB565) {
		ROTATE_LOOP(uint16_t);
		g_frame_pitch = (size_t)dw * 2;
	} else {
		ROTATE_LOOP(uint32_t);
		g_frame_pitch = (size_t)dw * 4;
	}
	g_frame_w = (int)dw;
	g_frame_h = (int)dh;
}

/* Called from inside retro_run. Copy and return; do not present here. */
void diatom_on_video(const void *data, unsigned w, unsigned h, size_t pitch)
{
	unsigned rot = diatom_env_rotation();
	size_t need;

	if (!data) return;          /* dupe: keep the previous frame */
	/* Counted in the frame loop, as the panel gets it (g_pictures) */
	g_frame_pic = true;
	/* Drawn by the GPU into the port's framebuffer (hw.c): no pixels to copy,
	 * only the size. Not turned: no GPU core here asks for a rotation. */
	if (data == RETRO_HW_FRAME_BUFFER_VALID) {
		g_frame_w = (int)w;
		g_frame_h = (int)h;
		g_frame_fresh = true;
		g_frame_gpu = true;
		return;
	}
	g_frame_gpu = false;
	/* A turned frame is stored packed, which is never more than pitch * h,
	 * so one size covers both and the buffer still only grows - the frame
	 * loop allocates nothing once it has seen its largest frame. */
	need = pitch * h;
	if (need > g_frame_cap) {
		void *p = realloc(g_frame, need);
		if (!p) return;
		g_frame = p;
		g_frame_cap = need;
	}
	if (rot) {
		store_rotated(data, w, h, pitch, rot);
	} else {
		size_t row = (size_t)w * (g_policy.pixfmt == DIATOM_PIX_RGB565 ? 2 : 4);

		/* The picture's rows, not the core's whole pitch, where a core hands
		 * a buffer wider than its picture (one sized for its widest mode):
		 * the padding was copied here, copied again by the port's present
		 * and skipped only at the upload. Packed, both copies move w x bpp a
		 * row. On the Pixel 2 the two copies of a 320x240 RGB565 frame with
		 * a 2048-byte pitch took 1,354 us, as rows 341; 256x224 with 1024,
		 * 237 us and 80 (2026-11-06). Not for a little padding: 240x160 with
		 * 512 was 36 us whole and 39 as rows, the calls costing more than
		 * the bytes they skip. */
		if (pitch > row && pitch - row >= row / 4) {
			const unsigned char *s = data;
			unsigned char *d = g_frame;
			unsigned y;

			for (y = 0; y < h; y++)
				memcpy(d + (size_t)y * row, s + (size_t)y * pitch, row);
			g_frame_pitch = row;
		} else {
			memcpy(g_frame, data, need);
			g_frame_pitch = pitch;
		}
		g_frame_w = (int)w;
		g_frame_h = (int)h;
	}
	g_frame_fresh = true;
}

/* Raised for the warmup frames only. Their audio is pre-roll for a game that
 * has not started, produced by three unpaced calls to retro_run, and queueing
 * it is what filled the buffer before the paced loop ever ran:
 *
 *   prime to half   2048
 *   warmup frame 1  3008
 *   warmup frame 2  3968
 *   warmup frame 3  4096, and 831 of 960 frames refused
 *
 * Measured on the Brick 2026-08-25 - 4120 frames dropped at every launch,
 * identical at 300, 600, 1200 and 2400 frames of run, because it is entirely a
 * startup transient. Dropping this audio deliberately is more honest than
 * queueing it and then having the port refuse it. */
static bool g_audio_warmup;
/* Fast forward is muted. The core's sound is dropped here, and the frame
 * loop pushes silence for the time each fast turn stands for. */
static bool g_audio_fast;

/* A core that makes its sound on a thread of its own pushes it from there:
 * flycast2021's threaded rendering does, from its emulation thread. audio.c
 * takes a lock for it.
 *
 * And it is that thread's pace. Nothing else holds it back - RetroArch's
 * sound write blocks, which is what holds it there - and unheld it ran
 * Crazy Taxi 2 31% fast, its sound dropped by the second and frames it had
 * no time to hand over thrown away (2026-11-04). So it waits while the
 * device's queue is over three quarters full, which holds the game to the
 * speaker's rate: the queue drains on its own, whatever the frame loop is
 * doing. (Held to sound the frame loop moved, it waited on a frame that was
 * waiting on it: 72% of real time.) Never past a bound, so a stopped device
 * only loses that thread some sound. Not in fast forward, which is meant to
 * outrun the speaker; the loop pushes silence then. */
#define FOREIGN_WAIT_US 100000
#define FOREIGN_POLL_US 2000
static pthread_t g_host_thread;
static size_t    g_foreign_high;       /* three quarters of the device's queue; 0 none */
/* Sound frames the core handed over on the host's thread since the frame
 * loop last took them: what a turn of a core paced by its sound lasts (see
 * paced_by_sound). Read and cleared by the loop, on the same thread. */
static uint64_t  g_turn_sound;
static volatile bool g_foreign_held = true;   /* false while the core ends its threads */
/* DIATOM_AUDIO_DEBUG, read on the host's thread as a session configures its
 * sound: getenv on the core's thread could race a setenv here (AUDIODEV, on
 * SETAUDIO). */
static bool      g_foreign_debug;

/* The core's clear-waits callback (env.c): false lets go of a thread held for
 * the speaker, while the core winds its threads down at unload. */
void diatom_audio_hold_waits(bool hold)
{
	g_foreign_held = hold;
}

static void foreign_pace(void)
{
	unsigned waited = 0;

	if (!g_foreign_high || g_audio_fast || !g_foreign_held) return;
	while (g_foreign_held && diatom_port_audio_queued() > g_foreign_high &&
	       waited < FOREIGN_WAIT_US) {
		usleep(FOREIGN_POLL_US);
		waited += FOREIGN_POLL_US;
	}
}

void diatom_on_audio_batch_store(const int16_t *data, size_t frames)
{
	__atomic_fetch_add(&g_sound_made, (uint64_t)frames, __ATOMIC_RELAXED);
	if (pthread_equal(pthread_self(), g_host_thread))
		g_turn_sound += frames;
	else {
		foreign_pace();
		if (g_foreign_debug) {
			static uint64_t since, got;
			uint64_t now = diatom_port_now_us();

			got += frames;
			if (!since) since = now;
			if (now - since >= 2000000) {
				printf("diatom: %.0f sound frames a second from the core's thread, queue %zu\n",
				       got * 1e6 / (double)(now - since), diatom_port_audio_queued());
				got = 0;
				since = now;
			}
		}
	}
	if (g_audio_fast) return;    /* the frame loop pushes silence instead */
	diatom_audio_note_input(data, frames);
	if (g_audio_warmup) return;
	diatom_audio_push(data, frames);
}

/* ZyperOS's language codes (src/i18n.h) → libretro's RETRO_LANGUAGE_*, so a
 * core's SET_CORE_OPTIONS_V2_INTL local set matches the UI. Unknown → English. */
static unsigned language_from_code(const char *code)
{
	if (!code || !code[0]) return RETRO_LANGUAGE_ENGLISH;
	if (!strcmp(code, "fr")) return RETRO_LANGUAGE_FRENCH;
	if (!strcmp(code, "es")) return RETRO_LANGUAGE_SPANISH;
	if (!strcmp(code, "de")) return RETRO_LANGUAGE_GERMAN;
	if (!strcmp(code, "it")) return RETRO_LANGUAGE_ITALIAN;
	if (!strcmp(code, "ja")) return RETRO_LANGUAGE_JAPANESE;
	if (!strcmp(code, "vi")) return RETRO_LANGUAGE_VIETNAMESE;
	if (!strcmp(code, "ko")) return RETRO_LANGUAGE_KOREAN;
	if (!strcmp(code, "pt-BR") || !strcmp(code, "pt-br") || !strcmp(code, "pt"))
		return RETRO_LANGUAGE_PORTUGUESE_BRAZIL;
	if (!strcmp(code, "zh-Hans") || !strcmp(code, "zh-hans") ||
	    !strcmp(code, "zh-CN") || !strcmp(code, "zh") || !strcmp(code, "zh-cn"))
		return RETRO_LANGUAGE_CHINESE_SIMPLIFIED;
	return RETRO_LANGUAGE_ENGLISH;
}

static void usage(void)
{
	int i;
	fprintf(stderr,
		"usage: diatom --core <core.so> --rom <file> [--system <dir>] [--save <dir>]\n"
		"              [--saves <dir>]     the game's battery save there, not in --save (RUN saves=)\n"
		"              [--display <mode>] [--filter nearest|sharp|shimmerless]\n"
		"              [--strength 0-100]  an old screen's filter, percent (crt, scanlines, lcd)\n"
		"              [--channels stereo|mono|left|right]\n"
		"              [--language <code>]  UI language (en, fr, de, …); core option labels\n"
		"              [--load-state <file>] [--state-on-exit <file>]\n"
		"              [--firmware <name>]  required in --system, checked first\n"
		"              [--frames <n>] [--shot <file.bmp>] [--preview-on-exit <file.bmp>]\n"
		"              [--border <file.dtov>|blur] [--border-rect WxH+X+Y]\n"
		"              [--card-frame <file.bmp>]\n"
		"              [--socket <path>]   launcher protocol\n"
		"              [--cores <dir>]     where the cores PREMAP names are\n"
		"              [--core-option key=value] ...   repeatable\n"
		"              [--list-options]    what this core offers, then exit\n"
		"              [--screens 2]       the frame is two screens, top over bottom (DS)\n"
		"              [--layout stacked|focus|single] [--swap] [--stylus]\n"
		"              [--frameskip late|steady]  leave a late frame undrawn, at 1x too;\n"
		"                                  steady: every second one while late\n"
		"              [--power light|medium]  run under that clock ceiling\n"
		"              [--pace smooth]     the display's rate where close, one frame a refresh\n"
		"              [--controller <n>]  libretro controller type for port 0\n"
		"              [--stick dpad]      the d-pad as the left analog stick (N64)\n"
		"              [--stick toggle]    the d-pad, which a Stick On/Off button (r2:stick in the map) turns into the left stick and back (PSP)\n"
		"              [--stick toggle-stick]  the same, starting as the stick\n"
		"              [--stick plain]     the d-pad is the left stick and the d-pad; no SELECT rule (PlayStation)\n"
		"              [--stick dpad-pad|plain-pad]  dpad or plain, starting as the d-pad until a stick button turns it\n"
		"              [--lstick dpad]     the left stick is the d-pad too (a system with no stick: NES, Game Boy, PICO-8)\n"
		"\n--firmware names a file the content needs, e.g. syscard3.pce for a PC\n"
		"Engine CD. Diatom does not know which content needs what and will not\n"
		"learn - it has no core list - so whoever launches it says.\n"
		"\nSRAM is automatic: read at load, written when it changes, flushed on\n"
		"exit and on SIGTERM. Save states take paths, never slot numbers - slots\n"
		"belong to the launcher.\n\n");
	for (i = 0; i < diatom_mode_count; i++)
		fprintf(stderr, "  %-10s %s\n",
		        diatom_modes[i].name, diatom_modes[i].note);
	fprintf(stderr, "\n");
	for (i = 0; i < DIATOM_FILTER_COUNT; i++)
		fprintf(stderr, "  %-11s %s\n",
		        diatom_filters[i].name, diatom_filters[i].note);
}

static const char *filter_name(diatom_filter f)
{
	return diatom_filters[f >= 0 && f < DIATOM_FILTER_COUNT ? f : 0].name;
}

/* The old screens' strength, 0 to 100, to the port; DISPLAY says it */
static void set_strength(int percent)
{
	g_strength = percent < 0 ? 0 : percent > 100 ? 100 : percent;
	diatom_port_strength(g_strength);
}

static void apply_display(int mode, diatom_filter filter)
{
	diatom_rect shown;
	int i;

	g_mode   = mode;
	g_filter = filter;
	g_dst = diatom_scale_rect(diatom_modes[mode].mode, g_base_w, g_base_h,
	                          g_base_aspect, g_caps.surface_w, g_caps.surface_h);
	/* A handheld's frame puts the game in its window (border_set) */
	if (g_border_rect_on && !g_dual) g_dst = g_border_rect;
	shown = g_dst;
	/* Two screens: each half where the layout puts it, and what the launcher
	 * hears as the rect is where they are together. The stylus puts the
	 * bottom screen first in focus and single, so the screen it touches is
	 * the large one, or the one shown. */
	g_nplanes = 0;
	if (g_dual)
		g_nplanes = scr_planes(g_layout,
		                       g_layout == SCR_STACKED ? g_swap : (g_swap || sty_on()),
		                       diatom_modes[mode].mode, g_base_w, g_base_h,
		                       g_caps.surface_w, g_caps.surface_h, g_planes);
	if (g_nplanes) shown = scr_bounds(g_planes, g_nplanes);
	diatom_port_planes(g_planes, g_nplanes);
	printf("diatom: display %-10s %-7s %4dx%-4d at %4d,%-4d  %s\n",
	       diatom_modes[mode].name, filter_name(filter),
	       shown.w, shown.h, shown.x, shown.y, diatom_modes[mode].note);
	for (i = 0; i < g_nplanes; i++)
		printf("diatom: screens %-7s %s screen %3dx%-3d -> %4dx%-4d at %4d,%-4d\n",
		       scr_layout_names[g_layout], g_planes[i].src.y ? "bottom" : "top",
		       g_planes[i].src.w, g_planes[i].src.h,
		       g_planes[i].dst.w, g_planes[i].dst.h, g_planes[i].dst.x, g_planes[i].dst.y);
	fflush(stdout);

	/* Reported from the ONE place the mode ever changes, so a launcher hears
	 * about it whether it asked or the rect settled underneath it. `rect=` is
	 * free here and is what a launcher would otherwise have to recompute from
	 * geometry it does not have.
	 *
	 * `surface=` says what the rect is measured in. A launcher that draws at
	 * another size scales the rect to its own: on the GKD Pixel 2 the surface
	 * is 640x480 under ZyperOS's 1024x768, and the in-game menu drew the paused
	 * frame in the top-left 640x480 of the screen until it was said.
	 *
	 * `source=` and `aspect=` are the picture the core makes and the shape it
	 * asks for (0 for square pixels), so a launcher can show what each mode
	 * would do with it before one is chosen (ZyperOS's Display list). */
	if (diatom_proto_connected())
		diatom_proto_send("DISPLAY\tmode=%s\tfilter=%s\trect=%dx%d+%d+%d\tsurface=%dx%d"
		                  "\tsource=%dx%d\taspect=%.5f\tstrength=%d",
		                  diatom_modes[mode].name, filter_name(filter),
		                  shown.w, shown.h, shown.x, shown.y,
		                  g_caps.surface_w, g_caps.surface_h,
		                  g_base_w, g_base_h, g_base_aspect > 0 ? g_base_aspect : 0.0, g_strength);
}

/* The in-game menu handover.
 *
 * MENU pauses the game and gives the display to the launcher, which draws its
 * own menu and answers. Diatom draws nothing: it has no UI, and the display
 * handoff spike of 2026-08-24 (src/proto.c says where it is) proved an fbdev
 * presenter and an EGL launcher can alternate safely so long as only one
 * presents at a time.
 *
 * Blocks until the launcher answers, because a paused game is paused - running
 * the core would advance a world the player cannot see.
 *
 * Returns false if the session should end. */
/* The launcher asking for the menu. Exists for one case that has no other
 * answer: coming back after a shutdown, where the game has to be loaded and
 * the menu has to be up, and nobody pressed anything. Edge-consumed, so a
 * launcher that sends it twice gets one menu. */
static bool g_pause_requested;

/* Idleness, for the launcher's auto-off.
 *
 * Reported rather than acted on: Diatom does not decide that a device should
 * turn itself off, and does not know whether it is on a charger or what the
 * player set. It knows one thing the launcher cannot see - whether anybody is
 * pressing anything - because it owns the pad while a game runs and the
 * launcher is blocked on a socket. The launcher drives.
 *
 * A held button counts. Reading a map with a direction pressed is somebody
 * being there. So does a stick off its dead middle (the launcher's own,
 * diatom_port_input_sticks_pushed), whatever the core does with it: a game
 * of two analog sticks is played with no button down at all, and the d-pad
 * only sees the left one where it is the d-pad.
 *
 * IDLE and nothing else. There is no ACTIVE, because nothing would consume
 * one: the launcher acts on IDLE at once rather than warning first, since
 * powering off costs about two seconds and lands the player back in the same
 * game with the menu up. A window to cancel is only worth having when the
 * thing being canceled is expensive. */
static unsigned g_idle_after_ms;      /* 0: not asked for */
static uint64_t g_idle_since_us;
static bool     g_idle_said;

/* Start the count again from now.
 *
 * For the stretches when this loop is not running and somebody is plainly
 * there anyway - the in-game menu, where the player is operating the
 * LAUNCHER's pad and nothing here polls it. The clock is a timestamp, so it
 * goes on advancing through a pause it is not being read across, and the
 * first read after the menu closes would see the whole menu as idle time and
 * power the device off in the frame after RESUME.
 *
 * Safe when nobody asked for idle reporting: idle_note_input returns before
 * it looks at any of this. */
static void idle_restart(void)
{
	g_idle_since_us = diatom_port_now_us();
	g_idle_said = false;
}

static void idle_note_input(bool any)
{
	if (!g_idle_after_ms) return;

	if (any) {
		g_idle_since_us = diatom_port_now_us();
		g_idle_said = false;
		return;
	}
	if (!g_idle_said && g_idle_since_us &&
	    diatom_port_now_us() - g_idle_since_us >
	        (uint64_t)g_idle_after_ms * 1000ull) {
		g_idle_said = true;
		diatom_proto_send("IDLE");
	}
}

/* The speed. The step the player chose with SELECT+R2 (faster) and SELECT+L2
 * (slower), or with the Fast Forward hotkey, reset at every RUN and kept
 * across the menu. A state on the state plane that only Diatom writes:
 * `SPEED x=1.5`, as the reply to `SPEED` and unsolicited on every step, so the
 * launcher can say so on screen - at the ends too, where the step does not
 * move, so a press is always answered.
 *
 * The steps are in halves of the normal speed, and a half is what a fast turn
 * runs: a fast turn stands for two refreshes (below), so it runs one core
 * frame for each half - 3 at 1.5x, 6 at 3x. 1x, 1.5x, 2x and 3x: 4x reached
 * about 2.5x on a heavy SNES or GBA game, as 3x did, so it was a step that
 * said more than it did. Nothing under 1x: slow motion would stretch the
 * sound or drop it, and fast forward's silence is only right going fast.
 * MENU+R1 stepped 2x, 3x, 4x and off until 2026-11-07.
 *
 * And Max, past 3x (2026-11-23, asked for on the Discord: a Game Boy Pokemon
 * game went faster under RetroArch on an RK3326): no step to hold to, a turn
 * runs frames until the next would not fit its two refreshes, as a turn short
 * of its step always has, and the loop never sleeps, so the game runs as fast
 * as the handheld can run it and draw it 30 times a second. SPEED_MAX_HALVES
 * is only a turn's ceiling, 32x, for a core that costs next to nothing (the
 * stub, a desktop): no handheld game comes near it. Muted as every fast step. */
#define SPEED_MAX_HALVES 64
static const int SPEED_HALVES[] = { 2, 3, 4, 6, SPEED_MAX_HALVES };
#define SPEED_STEPS ((int)(sizeof SPEED_HALVES / sizeof SPEED_HALVES[0]))
#define SPEED_MAX_IX (SPEED_STEPS - 1)
/* Fast Forward's speed from 1x (RUN ffspeed=, SETHOTKEYS ffspeed=): 2x until
 * the launcher says another */
#define SPEED_FF_DEFAULT_IX 2
/* frameskip=steady: how many frames after the last that started late it
 * keeps drawing every second one, half a second, so a game that is slow by
 * moments does not change between 60 and 30 at every frame */
#define STEADY_HOLD 30
/* What a fast turn leaves spare, for the save tick, the socket and the pad. */
#define FAST_MARGIN_US 1500.0
/* Presenting's cost before the first present of a game has measured it: the
 * exit summary's figure for stretch, 6.6 to 7.0 ms, rounded up. */
#define FAST_PRESENT_GUESS_US 7000.0
static int  g_speed_ix;     /* into SPEED_HALVES; 0 is 1x */
static int  g_ff_ix = SPEED_FF_DEFAULT_IX;  /* where Fast Forward goes from 1x */
/* SETFFWD's, for the game's next turn: 1 Fast Forward's speed, 0 back to
 * 1x, -1 nothing asked (the launcher's FN switch, ZyperOS's src/fnswitch.h) */
static int  g_ffwd_set = -1;

/* "1.5", "2", "3" or "max": Fast Forward's speed; anything else is 2x */
static void ffspeed_set(const char *v)
{
	g_ff_ix = SPEED_FF_DEFAULT_IX;
	if (!v) return;
	if (!strcmp(v, "1.5"))      g_ff_ix = 1;
	else if (!strcmp(v, "3"))   g_ff_ix = 3;
	else if (!strcmp(v, "max")) g_ff_ix = SPEED_MAX_IX;
}

/* The speed in halves: 2 is 1x */
static int speed_half(void)
{
	return SPEED_HALVES[g_speed_ix];
}

/* For a core that asks (GET_FASTFORWARDING, env.c) */
bool diatom_fast_forwarding(void)
{
	return g_speed_ix > 0;
}

/* A Super Game Boy's clock is the SNES's, 2.4% faster than a Game Boy's, and
 * mGBA, running an SGB-flagged game as one (in the GBC folder, where the model
 * is left to autodetect), announces the SGB's frame rate and the plain Game
 * Boy's sound rate, and sends sound at the SGB's: 2.4% more than it says,
 * which rate control's 0.5% cannot cover. On the Brick, 2026-10-27, 85995
 * frames dropped in 89 s, heard as crackle. Both rates are the
 * clock over a fixed count, 70224 cycles a frame and 32 a sample, so the rate
 * it really sends is known: the SGB's clock over 32. It applies only while
 * mGBA announces the Game Boy's rate, so a later mGBA that announces the right
 * one is left alone.
 *
 * Measured over whole games in Donkey Kong it came out 0.02-0.11% higher, from
 * frames a game makes longer or shorter by turning its screen off and on, well
 * inside rate control's reach.
 *
 * An earlier version measured every core's rate half a second into the game
 * instead, and a fresh start of Metroid Zero Mission, whose 23rd frame carries
 * 600 sound frames where the rest carry 1097, read 1.5% slow and dropped sound
 * for ten seconds until the next check. A known constant for the one core
 * and mode that needs it, and nothing measured for the rest. */
#define GB_CLOCK  4194304.0   /* cycles a second */
#define SGB_CLOCK 4295454.0

/* PPSSPP's libretro core, paced by the sound it makes rather than by its fps.
 *
 * Its retro_run runs the PSP until the game shows a new picture, and a game
 * that draws at 30 fps shows one every second vblank: that frame is two of
 * the PSP's 59.94 Hz periods, with two periods of sound. The core has no
 * clock of its own to hold that to real time. RetroArch holds it with audio
 * sync, its sound write blocking while the buffer is full; Diatom paces every
 * frame by one period of the announced fps, so on the Pixel 2 LittleBigPlanet
 * ran 1.3 to 2 times too fast, and the sound that did not fit the queue was
 * dropped, 26 to 50% of it: the PSP's crackle (2026-11-13).
 *
 * So the turn waits for as long as its sound lasts: a frame with one period
 * of sound waits one, as before, a 30 fps frame waits two, and the game runs
 * at 1x with each picture on the panel for two refreshes, the sound queue
 * where rate control holds it. A frame that brought no sound (the core
 * starting, or its emulation thread paused) waits a period, and a burst after
 * a stall at most four, the schedule's own debt rule. Not in fast forward,
 * which has its own rule.
 *
 * By the core, as sound_rate below knows mGBA's: it is what the core does,
 * whichever shelf runs it. */
static bool paced_by_sound(const struct retro_system_info *si)
{
	return si->library_name && !strcmp(si->library_name, "PPSSPP");
}

static double sound_rate(const struct retro_system_info *si,
                         const struct retro_system_av_info *av)
{
	if (si->library_name && !strcmp(si->library_name, "mGBA") &&
	    av->timing.sample_rate == GB_CLOCK / 32.0 &&
	    fabs(av->timing.fps - SGB_CLOCK / 70224.0) < 0.001)
		return SGB_CLOCK / 32.0;
	return av->timing.sample_rate;
}

/* One step's measurement: frames run against the wall clock's time in the
 * step's turns, as the game's time, so a step the core could not reach says
 * how far short it fell. Wall time includes the menu; the speed does not.
 * Until 2026-11-16 it was against the turns' periods, two a fast turn, which
 * said 1.0x for a core that ran flat out in shorter turns.
 *
 * And against the clock: the frames a second the game really ran, over the
 * time the step was held less the menu's, as a share of its own rate. The
 * turns alone said 1.00x for Super Mario 64 at 1x while the game ran at 56%
 * of its speed (2026-11-08): a turn that runs late still counts one period.
 *
 * And how long the loop slept in the step, and how much of that after a
 * fast turn short of the step's frames (one that stopped because the next
 * frame would not fit its two refreshes): such a turn is behind, and the
 * next should start at once, so its sleep is the pacing's fault, whatever
 * the machine (until 2026-11-16 a slow core slept there a fifth of the
 * time). The turns short of the step say whether the machine could keep the
 * step at all. test/fastforward.py judges by these on any machine.
 *
 * And the time the schedule gave up: a fast turn that ends more than one turn
 * behind the schedule (a sleep that woke late, a stall in the last frame, the
 * CPU taken between two turns) is repaid up to one turn, and the rest is
 * dropped, so a core is never held to a step it missed. That is the one place
 * a machine loses time without a turn short of the step: GitHub's macOS
 * runner read 1.5x at 2.0x with none short, and the same figure from the
 * turns and from the clock (2026-11-19). What the clock says is the step
 * less what was lost: reached = step x (held - lost - at most one turn) /
 * held. test/hudspeed.py and test/fastforward.py judge a step only where
 * little was lost. */
struct step_sleep { double us, short_us, lost_us; long turns, short_turns; };

static void step_report(int half, long frames, double turns_us, uint64_t held_us,
                        uint64_t paused, double frame_us, uint64_t dropped,
                        const struct step_sleep *sl)
{
	double ran_us = held_us > paused ? (double)(held_us - paused) : 0.0;
	char step[16];

	/* "1.5x", or "max", whose every turn is short of its ceiling */
	if (half >= SPEED_MAX_HALVES) snprintf(step, sizeof step, "max");
	else snprintf(step, sizeof step, "%.1fx", half / 2.0);
	printf("diatom: speed %s held %.1fs, reached %.2fx (%.2fx of the clock), "
	       "%llu audio frame(s) dropped, slept %.2fs (%.2fs after %ld of %ld turns short "
	       "of the step), lost %.2fs\n",
	       step, held_us / 1000000.0,
	       turns_us > 0.0 ? (double)frames * frame_us / turns_us : 0.0,
	       ran_us > 0.0 ? (double)frames * frame_us / ran_us : 0.0,
	       (unsigned long long)dropped, sl->us / 1000000.0, sl->short_us / 1000000.0,
	       sl->short_turns, sl->turns, sl->lost_us / 1000000.0);
	fflush(stdout);
}

/* "1", "1.5", "2", "3", "max": the step as SPEED says it */
static void speed_said(int half, char *out, size_t n)
{
	if (half >= SPEED_MAX_HALVES) snprintf(out, n, "max");
	else if (half % 2) snprintf(out, n, "%d.5", half / 2);
	else          snprintf(out, n, "%d", half / 2);
}

static void speed_emit(void)
{
	char x[8];

	speed_said(speed_half(), x, sizeof x);
	if (diatom_proto_connected()) diatom_proto_send("SPEED\tx=%s", x);
}

/* What a pause a hotkey asks for is for, "reset" or "quit"; "" for MENU's;
 * "link" and "linklost" for the Link Cable's holds (link_hold) */
static char g_pause_for[16];

/* The Link Cable's hold (link_hold): the session it holds a frame of, how
 * long it held this turn's frame (0 none), and whether the launcher ended
 * the game meanwhile. The frame loop takes a hold as a menu's pause. */
static const diatom_session *g_hold_sn;
static uint64_t g_link_held_us;
static bool     g_link_hold_stop;

static bool take_pause_request(void)
{
	bool v = g_pause_requested;
	g_pause_requested = false;
	return v;
}

/* `in_frame` for the Link Cable's holds (link_hold): the game is held
 * inside its frame, not between frames; with a `link_fd` (>= 0) until that
 * socket has something to read, said to the launcher as LINKBACK, which
 * hands the display back as from its menu (RESUME). False and -1 for the
 * menu. */
static bool menu_pause_inner(const diatom_session *sn, bool in_frame, int link_fd)
{
	bool link_back = false;

	/* The pause preview goes out BEFORE PAUSED, so by the time the launcher
	 * hears it owns the display, the frame it will dim and draw its menu over
	 * is already on disk. The order is the contract. */
	if (sn->preview && write_preview(sn->preview))
		diatom_proto_send("PREVIEW\tpath=%s", sn->preview);

	/* The same handover as EXIT, and the same requirement: nothing in flight
	 * before the launcher starts drawing. This was a 20ms sleep, which is a
	 * guess at how long a pan takes rather than a wait for one - right often
	 * enough to look correct and wrong whenever the panel or the load
	 * disagreed.
	 *
	 * KEEP, because the launcher is about to draw its menu over the frame the
	 * player stopped on. Parking the same picture that is already showing is
	 * invisible, which is why this handover never flashed. */
	diatom_port_present_stop(DIATOM_PARK_KEEP);
	g_paused_preview = sn->preview;
	/* A rumble the game had going would run under the launcher's menu for as
	 * long as the menu is up: the core is not running to stop it. */
	diatom_rumble_hold(true);

	/* Symmetrical with RUNNING: the launcher may draw from here. A pause a
	 * hotkey asked for says what for (Reset Game asks first, Quit stops):
	 * the launcher shows that, not its menu. And whether the core asked for
	 * the motor, for the in-game menu's Rumble row (an old launcher reads
	 * the verb alone). */
	diatom_proto_send("PAUSED%s%s%s", g_pause_for[0] ? "\tfor=" : "", g_pause_for,
	                  diatom_rumble_asked() ? "\trumble=1" : "");
	g_pause_for[0] = '\0';
	if (link_fd >= 0) diatom_proto_watch_fd(link_fd);

	/* NOT for(;;). A paused Diatom blocks here on a socket with no timeout,
	 * and this loop used to ignore g_terminate entirely - so SIGTERM set the
	 * flag and nothing read it, and the process could not be signaled out of
	 * an open menu at all. Seen on the device 2026-08-29: the launcher was
	 * asked to quit, left its menu loop without sending RESUME, and went back
	 * to waiting on a game that would never report anything, while this sat
	 * waiting for a message that would never come. Each on the other.
	 *
	 * Ending the pause is enough. The caller stops the game, which is what a
	 * termination means anyway. */
	while (!g_terminate) {
		diatom_msg m;
		diatom_msg_kind k = diatom_proto_poll(&m, -1, false);

		/* The other game goes on (its GO is there), or the link ended (its
		 * socket cut, closed): once, and the launcher's RESUME follows */
		if (link_fd >= 0 && !link_back && diatom_proto_watch_ready()) {
			link_back = true;
			diatom_proto_send("LINKBACK");
		}
		/* A state saved or loaded, or a reset, is never done inside a
		 * frame; the launcher's panel over the hold offers none */
		if (in_frame && (k == DIATOM_MSG_SAVE || k == DIATOM_MSG_LOAD || k == DIATOM_MSG_RESET)) {
			diatom_port_log(DIATOM_LOG_WARN, "the link holds the game: no state or reset now");
			if (k != DIATOM_MSG_RESET)
				diatom_proto_send(k == DIATOM_MSG_SAVE ? "ERROR\tcode=save_failed\tmsg=%s"
				                                       : "ERROR\tcode=state_rejected\tmsg=%s", m.path);
			continue;
		}

		switch (k) {
		case DIATOM_MSG_RESUMING:
			/* The launcher has let the display go, its last frame the paused
			 * one: what comes before RESUME (a state loaded, a reset) is
			 * this resume's load, and gets its picture if it is still going
			 * at the hold */
			diatom_loading_begin(m.loading, m.load_hold > 0 ? (unsigned)m.load_hold : 0,
			                     m.load_in > 0 ? (unsigned)m.load_in : 0,
			                     g_caps.surface_w, g_caps.surface_h, LOADPIC_RESUME);
			break;
		case DIATOM_MSG_RESUME:
			/* Its loading picture stops before the game's next frame */
			diatom_loading_end();
			/* The launcher had the display and therefore owned the levels;
			 * it may have moved either while its menu was up. Re-read rather
			 * than step from a cached value nobody is at. */
			diatom_levels_invalidate();
			levels_forget();
			/* The clocks too: the caller says the game's level next, and it
			 * is written, whatever the launcher left the ceilings at */
			diatom_port_power_invalidate();
			/* And whatever was pressed in it is the launcher's, already
			 * acted on: dropped here, not read back on the next poll. */
			diatom_port_input_reset();
			/* The menu was time somebody spent pressing buttons, on a pad
			 * this loop could not see. Counting it as idle is the opposite of
			 * what happened. */
			idle_restart();
			diatom_rumble_hold(false);
			diatom_proto_send("RUNNING");
			return true;
		case DIATOM_MSG_STOP:
			load_refused();
			return false;
		case DIATOM_MSG_QUIT:
			load_refused();
			g_quit_requested = true;
			return false;
		case DIATOM_MSG_HANGUP:
			diatom_loading_end();
			/* The launcher died while holding the menu open. Resuming is the
			 * kinder failure: the alternative strands the player in a paused
			 * game with nothing left to talk to. */
			diatom_port_log(DIATOM_LOG_WARN,
			                "launcher vanished during menu; resuming the game");
			return true;
		/* The game's verbs and the whole state plane, by falling through
		 * rather than by a list. This enumerated five of the seven, so
		 * DISPLAY and SETDISPLAY sent from an open menu parsed correctly,
		 * reached here, and were dropped with no reply and no log line -
		 * silence indistinguishable from the launcher never having sent them.
		 * Display mode was then the one state-plane setting unreachable at
		 * the one moment a launcher has a menu open to reach it from, which
		 * the state plane's design says it must not be.
		 *
		 * The running loop always dispatched this way and so could not go
		 * stale; a hand-kept list here would go stale again the next time
		 * something joins the plane. game_msg returns false for anything it
		 * does not own, so this discards exactly what the old default
		 * discarded. */
		default:
			game_msg(&m);
			break;
		}
	}

	/* Terminated while paused. False means "do not resume", and the caller's
	 * loop then ends the session the same way STOP does - which is the right
	 * reading of a termination arriving with the menu open. */
	load_refused();
	return false;
}

/* The menu, with the states as the menu's (g_paused), and a quick save still
 * on its thread finished and said first: SAVED before PAUSED, so the launcher
 * hears it while it is still listening to the game. */
static bool menu_pause(const diatom_session *sn)
{
	bool resumed;

	bg_report(true, true);
	g_paused = true;
	/* A menu on one linked handheld pauses both games (DESIGN.md 11.72):
	 * Gambatte tells the other one's core, which holds its game (link_hold
	 * there) until this one goes on */
	if (g_core->link_pause) g_core->link_pause(true);
	resumed = menu_pause_inner(sn, false, -1);
	if (resumed && g_core->link_pause) g_core->link_pause(false);
	g_paused = false;
	return resumed;
}

/* The Link Cable's hold: the other handheld's game paused (its menu, its
 * lock) while this one's waits on the link, and its Gambatte said so
 * (HOLD, mk/patches/gambatte-link.patch). The core asks for this from
 * inside its frame (DIATOM_ENV_LINK_HOLD), the frame half run: the game is
 * paused as for the menu, PAUSED for=link, the launcher saying why over
 * it, until the link's socket `fd` has something to read (the other one's
 * GO, or the link's end: a lost link is cut, src/link.c) and the launcher
 * hands the display back. 1 then; 0 when the launcher ended the game
 * meanwhile (Quit, POWER); -1 with no launcher, or a menu already open
 * (the core waits in its read). The frame loop counts the time as a
 * pause's (g_link_held_us).
 *
 * `lost` (DIATOM_ENV_LINK_LOST, no socket): the other one's game went (the
 * cable out, its game ended, the link lost), and the core holds this one
 * rather than give it 0xFF, inside its frame or before it. PAUSED
 * for=linklost: the launcher asks the player what next, sets the link's
 * options for the answer (Link Again, Keep Playing) and hands the display
 * back, or ends the game (Quit). 1, 0 and -1 as above (the core gives the
 * game 0xFF on -1, as before). */
static int link_hold(int fd, bool lost)
{
	const uint64_t t0 = diatom_port_now_us();
	bool resumed;

	if (!g_hold_sn || g_paused || (!lost && fd < 0) || !diatom_proto_connected()) return -1;
	printf("diatom: %s: holding this one\n", lost ? "the other game went" : "the other game paused");
	diatom_port_fast_clock(false, false);
	diatom_port_power(DIATOM_POWER_FULL);
	bg_report(true, true);
	g_paused = true;
	snprintf(g_pause_for, sizeof g_pause_for, "%s", lost ? "linklost" : "link");
	resumed = menu_pause_inner(g_hold_sn, true, lost ? -1 : fd);
	diatom_proto_watch_fd(-1);
	g_paused = false;
	g_link_held_us += diatom_port_now_us() - t0;
	if (!resumed) g_link_hold_stop = true;
	printf("diatom: the link hold ends after %.1f s (%s)\n",
	       (double)(diatom_port_now_us() - t0) / 1e6, resumed ? "the game goes on" : "the game ends");
	return resumed ? 1 : 0;
}

/* One game, start to finish. Extracted so the protocol loop can run it
 * repeatedly in a process that never exits - which is what makes a warm
 * launch ~35 ms instead of ~700 ms, measured. Standalone mode calls it once.
 *
 * Returns 0 on a clean run, or a non-zero code that main turns into an exit
 * status or an ERROR message depending on how Diatom was started. */

/* ---- the state plane -------------------------------------------------- */

static const char *const level_kind_name[DIATOM_LEVEL_COUNT] = {
	"volume", "brightness"
};
static int g_last_index[DIATOM_LEVEL_COUNT];
static int g_last_count[DIATOM_LEVEL_COUNT];
static int g_last_boost[DIATOM_LEVEL_COUNT];

static void levels_forget(void)
{
	int k;
	for (k = 0; k < DIATOM_LEVEL_COUNT; k++)
		g_last_index[k] = g_last_count[k] = g_last_boost[k] = -1;
}

/* With the boost's cells past the top (levels.h), boost=0 when it is closed:
 * a field more on the line, which a launcher from before it skips */
static void level_emit(int k, int idx, int cnt)
{
	const int boost = diatom_levels_boost((diatom_level_kind)k);

	g_last_index[k] = idx;
	g_last_count[k] = cnt;
	g_last_boost[k] = boost;
	diatom_proto_send("LEVEL\tkind=%s\tindex=%d\tcount=%d\tboost=%d",
	                  level_kind_name[k], idx, cnt, boost);
}

/* Polled with the input bitfield and emitted on change. The port cannot send
 * anything itself - it must not know the protocol exists - so this is the
 * whole path by which a volume press during a game reaches a launcher that is
 * not drawing and cannot see it. */
static void levels_tick(void)
{
	int k, idx, cnt;

	if (!diatom_proto_connected()) return;
	for (k = 0; k < DIATOM_LEVEL_COUNT; k++) {
		if (!diatom_levels_get((diatom_level_kind)k, &idx, &cnt)) continue;
		if (idx == g_last_index[k] && cnt == g_last_count[k] &&
		    diatom_levels_boost((diatom_level_kind)k) == g_last_boost[k]) continue;
		level_emit(k, idx, cnt);
	}
}

/* Did any level change since the last call? Separate from levels_tick, which
 * runs only with a launcher connected: the MENU chord it serves matters
 * standalone too, where MENU's release ends the session. A level key acted on
 * at all counts: with the boost past the top a press there moves no level -
 * it charges the boost, or fills a cell - and was the chord all the same. */
static bool levels_moved(void)
{
	static int seen[DIATOM_LEVEL_COUNT] = { -1, -1 };
	static unsigned presses;
	bool moved = diatom_levels_presses() != presses;
	int k, idx, cnt;

	presses = diatom_levels_presses();
	for (k = 0; k < DIATOM_LEVEL_COUNT; k++) {
		if (!diatom_levels_get((diatom_level_kind)k, &idx, &cnt)) continue;
		if (seen[k] >= 0 && idx != seen[k]) moved = true;
		seen[k] = idx;
	}
	return moved;
}

static void levels_emit_all(void)
{
	int k, idx, cnt, n = 0;

	for (k = 0; k < DIATOM_LEVEL_COUNT; k++)
		if (diatom_levels_get((diatom_level_kind)k, &idx, &cnt)) n++;

	/* count=0 is the answer on a port with no level control of its own, and
	 * says "expect no events" instead of leaving it to be inferred. */
	diatom_proto_send("LEVELS\tcount=%d", n);
	for (k = 0; k < DIATOM_LEVEL_COUNT; k++)
		if (diatom_levels_get((diatom_level_kind)k, &idx, &cnt))
			level_emit(k, idx, cnt);
}

/* ---- audio output ------------------------------------------------------- */

/* What was last reported, so a change can be told from a restatement. Empty is
 * a real value here - the default device - so `said` carries "reported at all"
 * rather than overloading the empty string with it. */
static char g_audio_said[128];
static bool g_audio_ever;

/* Restated on the next tick rather than assumed to be still known. Called at
 * game start beside levels_forget, for the same reason: a launcher that has
 * just connected, or just launched, should be told where sound is going
 * without having to ask. Unlike the levels there is no invalidate to pair with
 * it - the port's sink can only be moved through SETAUDIO, which Diatom
 * handles itself, so it cannot change behind this process's back. */
static void audio_forget(void)
{
	g_audio_ever = false;
	g_audio_said[0] = '\0';
}

static void audio_emit(void)
{
	char dev[128];

	diatom_port_audio_get(dev, sizeof dev);
	snprintf(g_audio_said, sizeof g_audio_said, "%s", dev);
	g_audio_ever = true;
	diatom_proto_send("AUDIO\tdevice=%s", dev);
}

/* Polled beside the levels, and for the identical reason: the port cannot send
 * anything itself, so this is the whole path by which a sink that died under
 * it - a headset switched off mid-game - reaches a launcher that is not
 * drawing and cannot see it. */
static void audio_tick(void)
{
	char dev[128];

	if (!diatom_proto_connected()) return;
	diatom_port_audio_get(dev, sizeof dev);
	if (g_audio_ever && !strcmp(dev, g_audio_said)) return;
	audio_emit();
}

/* No ERROR branch, deliberately. A device that will not open is not a refusal:
 * the port falls back, keeps the game running, and AUDIO then says where the
 * sound actually ended up. Answering with an error as well would describe the
 * same event twice and invite a launcher to treat it as fatal, which is the
 * behavior the fallback exists to remove. */
static void audio_set(const diatom_msg *m)
{
	char actual[128];

	diatom_port_audio_set(m->device, actual, sizeof actual);
	audio_emit();
}

/* ---- mute ----------------------------------------------------------------
 *
 * The one state on the plane this host does not own. The launcher reads a
 * hardware switch; all this side does is hold the output off and, crucially,
 * stop putting it back. See include/diatom_port.h. */
static void mute_emit(void)
{
	diatom_proto_send("MUTE\ton=%d", diatom_port_mute_get() ? 1 : 0);
}

static void mute_set(const diatom_msg *m)
{
	diatom_port_mute_set(m->on != 0);
	mute_emit();
}

/* ---- quiet ---------------------------------------------------------------
 *
 * The launcher decides - it knows what else is playing - and this host does
 * it, in its own stream (audio.c). Never emitted unsolicited: nothing on this
 * side ever changes it. */
static void quiet_emit(void)
{
	diatom_proto_send("QUIET\ton=%d", diatom_audio_quiet_get() ? 1 : 0);
}

static void quiet_set(const diatom_msg *m)
{
	diatom_audio_quiet(m->on != 0);
	quiet_emit();
}

/* ---- low battery ----------------------------------------------------------
 *
 * The launcher decides what counts as low and says so; the port draws the
 * disc over the game. Held across sessions like quiet, and never emitted
 * unsolicited: nothing on this side ever changes it. */
static bool g_low_battery, g_low_battery_blink;

static void low_battery_emit(void)
{
	diatom_proto_send("LOWBATTERY\ton=%d\tblink=%d", g_low_battery ? 1 : 0,
	                  g_low_battery_blink ? 1 : 0);
}

static void low_battery_set(const diatom_msg *m)
{
	g_low_battery = m->on != 0;
	g_low_battery_blink = g_low_battery && m->blink != 0;
	diatom_port_low_battery(g_low_battery, g_low_battery_blink);
	low_battery_emit();
}

/* ---- discs ---------------------------------------------------------------
 *
 * Which disc of a multi-disc game is in the tray, and changing it. The game
 * says when - "insert disc 2" on its own screen - and the player answers from
 * the launcher's menu, so the launcher asks DISC to know whether to offer the
 * row at all and sends SETDISC when it is chosen.
 *
 * The tray is the core's (env.c takes it from SET_DISK_CONTROL_*), and only a
 * game that is loaded has discs: idle, or a core with no tray, answers
 * `count=0`, which a launcher reads as "no disc row", the same as a game on
 * one disc answering `count=1`. */
static bool disc_ready(void)
{
	return g_core && g_core->game_loaded && g_core->disc_set &&
	       g_core->disc.get_num_images && g_core->disc.get_image_index;
}

static void disc_emit(void)
{
	const struct retro_disk_control_ext_callback *d;
	unsigned idx, n;
	char label[128] = "";
	bool ejected;
	size_t i;

	if (!disc_ready()) {
		diatom_proto_send("DISC	count=0");
		return;
	}
	d = &g_core->disc;
	n = d->get_num_images();
	idx = d->get_image_index();
	ejected = d->get_eject_state && d->get_eject_state();
	/* The core's own name for the disc: the file's stem for an .m3u entry,
	 * "Metal Gear Solid (USA) (Disc 1)" style, or what a PBP calls its
	 * discs. Only the EXT interface has labels; without one the launcher
	 * counts them itself. Tabs and newlines would break the line protocol. */
	if (d->get_image_label && idx < n &&
	    d->get_image_label(idx, label, sizeof label)) {
		for (i = 0; label[i]; i++)
			if (label[i] == '\t' || label[i] == '\n' || label[i] == '\r')
				label[i] = ' ';
	} else {
		label[0] = '\0';
	}
	diatom_proto_send("DISC\tindex=%u\tcount=%u\tejected=%d%s%s", idx, n,
	                  ejected ? 1 : 0, label[0] ? "\tlabel=" : "", label);
}

/* The whole swap in one message: open the tray, change the disc, close it.
 * The three steps are libretro's, and a launcher sending them one by one
 * would leave the tray open for as long as its menu took - with
 * pcsx_rearmed the game sees the lid open and then, two seconds after the
 * close, a new disc, which is what a PlayStation's own lid looked like.
 *
 * Answered with DISC either way, as SETMAP is, so the launcher always knows
 * which disc is in. A refused index changes nothing. */
static void disc_set(const diatom_msg *m)
{
	const struct retro_disk_control_ext_callback *d;
	unsigned n;
	bool ok = false;

	if (disc_ready() && g_core->disc.set_image_index) {
		d = &g_core->disc;
		n = d->get_num_images();
		if (m->index >= 0 && (unsigned)m->index < n) {
			if (d->set_eject_state) d->set_eject_state(true);
			ok = d->set_image_index((unsigned)m->index);
			/* Closed again even when the change failed, so a refusal
			 * leaves the game with a disc in rather than an open lid. */
			if (d->set_eject_state) d->set_eject_state(false);
		}
	}
	if (!ok)
		diatom_proto_send("ERROR\tcode=bad_disc\tmsg=%d", m->index);
	else {
		char msg[64];
		snprintf(msg, sizeof msg, "disc: changed to %d", m->index);
		diatom_port_log(DIATOM_LOG_INFO, msg);
	}
	disc_emit();
}

/* ---- channels ------------------------------------------------------------
 *
 * Which ears hear what, for a player who hears with one. The launcher decides
 * per output and this host mixes, in its own stream (audio.c), like quiet. */
static void channels_emit(void)
{
	diatom_proto_send("CHANNELS\tmode=%s",
	                  diatom_channels_names[diatom_audio_channels_get()]);
}

static void channels_set(const diatom_msg *m)
{
	int c;

	for (c = 0; c < DIATOM_CHANNELS_COUNT; c++)
		if (!strcmp(diatom_channels_names[c], m->dmode)) break;
	/* A name it does not know changes nothing, and says so: guessing stereo
	 * for it would undo a mix the player depends on. Answered either way,
	 * as SETMAP is, so the launcher always knows what is in force. */
	if (c == DIATOM_CHANNELS_COUNT)
		diatom_proto_send("ERROR\tcode=bad_channels\tmsg=%s", m->dmode);
	else
		diatom_audio_channels((diatom_channels)c);
	channels_emit();
}

static void level_set(const diatom_msg *m)
{
	int k, idx, cnt;

	for (k = 0; k < DIATOM_LEVEL_COUNT; k++)
		if (!strcmp(level_kind_name[k], m->lkind)) break;

	if (k == DIATOM_LEVEL_COUNT || m->count <= 0 ||
	    !diatom_levels_set((diatom_level_kind)k, m->index, m->count, m->boost)) {
		diatom_proto_send("ERROR\tcode=bad_level\tmsg=%s", m->lkind);
		return;
	}
	/* Answer in OUR positions rather than echoing theirs. The launcher sent a
	 * fraction of its own ladder and needs to know which rung it landed on. */
	if (diatom_levels_get((diatom_level_kind)k, &idx, &cnt))
		level_emit(k, idx, cnt);
}

/* On-Screen Stats (ZyperOS's src/hud.h): on while the launcher's in-game
 * menu says so (SETHUD on=1), for every game until it says otherwise, as it
 * keeps the setting per player. The meter measures (emumeter.h), hud_turn
 * hands its numbers over and the port draws. */
static bool g_hud_on;

static void hud_set(const diatom_msg *m)
{
	g_hud_on = m->on != 0;
	diatom_port_hud_style(&m->hud);
}

static void display_set(const diatom_msg *m)
{
	int mode = g_mode, i, strength = g_strength;
	diatom_filter filter = g_filter;

	if (m->dmode[0]) {
		for (i = 0; i < diatom_mode_count; i++)
			if (!strcmp(diatom_modes[i].name, m->dmode)) break;
		if (i == diatom_mode_count) {
			diatom_proto_send("ERROR\tcode=bad_display\tmsg=%s", m->dmode);
			return;
		}
		mode = i;
	}
	if (m->dfilter[0]) {
		int k = diatom_filter_index(m->dfilter);

		if (k >= 0) filter = diatom_filters[k].filter;
		else {
			diatom_proto_send("ERROR\tcode=bad_display\tmsg=%s", m->dfilter);
			return;
		}
	}
	/* A whole number of percent, 0 to 100, and nothing after it */
	if (m->dstrength[0]) {
		char *end;
		long v = strtol(m->dstrength, &end, 10);

		if (*end || end == m->dstrength || v < 0 || v > 100) {
			diatom_proto_send("ERROR\tcode=bad_display\tmsg=%s", m->dstrength);
			return;
		}
		strength = (int)v;
	}
	/* Every field validated before any is applied, for the same reason
	 * SETMAP is all-or-nothing: a half-applied setting is one nobody asked
	 * for and neither side believes in. */
	set_strength(strength);
	apply_display(mode, filter);
}

/* Once a window (emumeter.h: half a second of the game's time, the menu's
 * left out): the pictures the core made a second, and the frames it emulated
 * against the game's own rate, from the same counters px2-perf reads in the
 * now file (now.h), so the two say the same; to the port twice a second.
 * Speed is the emulation's, so a game that draws 30 pictures a second at
 * full speed reads 30 fps and 1.00x. Off, one test. A new game hides the
 * last game's numbers until it has a window of its own. */
static bool g_hud_shown;

static void hud_hide(void)
{
	if (g_hud_shown) diatom_port_hud(false, 0, -1);
	g_hud_shown = false;
}

static void hud_turn(const emumeter *m, bool closed)
{
	if (!g_hud_on) {
		hud_hide();
		return;
	}
	/* The window just closed; or, with the overlay just turned on, the last */
	if (!closed && (g_hud_shown || !m->have)) return;
	diatom_port_hud(true, m->pic_fps, m->speed);
	g_hud_shown = true;
}

/* ---- two screens ---------------------------------------------------------
 *
 * The layout is the launcher's to choose and Diatom's to apply, as the display
 * mode is: SETSCREENS writes it, SCREENS reads it, and both answer with the
 * whole state, `dual=` saying whether this game is one it applies to. The
 * stylus is the player's, toggled in the game with R2, so STYLUS is also sent
 * unsolicited on every change; the launcher's menu reads it to say On or Off. */
/* Paused, the launcher's menu is drawn over the preview in DISPLAY's rect:
 * a new layout is a new picture there as well as a new rect, so it is written
 * again and said, between the DISPLAY that apply_display sent and the
 * SCREENS or STYLUS that closes the answer. */
static void repreview(void)
{
	if (g_paused_preview && write_preview(g_paused_preview))
		diatom_proto_send("PREVIEW\tpath=%s", g_paused_preview);
}

static void screens_emit(void)
{
	diatom_proto_send("SCREENS\tlayout=%s\tswap=%d\tdual=%d",
	                  scr_layout_names[g_layout], g_swap ? 1 : 0, g_dual ? 1 : 0);
}

static void screens_set(const diatom_msg *m)
{
	int l = g_layout;

	if (m->layout[0] && (l = scr_layout_index(m->layout)) < 0) {
		diatom_proto_send("ERROR\tcode=bad_screens\tmsg=%s", m->layout);
		return;
	}
	if (m->swap[0] && strcmp(m->swap, "0") && strcmp(m->swap, "1")) {
		diatom_proto_send("ERROR\tcode=bad_screens\tmsg=swap=%s", m->swap);
		return;
	}
	/* Both checked before either applies, as SETDISPLAY does. */
	g_layout = (scr_layout)l;
	if (m->swap[0]) g_swap = m->swap[0] == '1';
	if (g_dual) {
		apply_display(g_mode, g_filter);
		repreview();
	}
	screens_emit();
}

/* A button the map gives Stick On/Off (`r2:stick`, the PSP's R2 by
 * default) turned the d-pad into the left stick or back. "STICK\ton=1"
 * while it is the stick, sent at every turn, so the launcher says it over
 * the game and keeps it for the game. Additive: an old launcher ignores the
 * line, and an old Diatom refuses a map with `stick` in it and leaves the
 * d-pad the d-pad. */
static void stick_emit(bool on)
{
	printf("diatom: the d-pad is the %s\n", on ? "left stick" : "d-pad");
	fflush(stdout);
	if (diatom_proto_connected())
		diatom_proto_send("STICK\ton=%d", on ? 1 : 0);
}

/* Sets how the d-pad is the stick, from a RUN's stick= or a SETSTICK's mode=
 * (plain, dpad, toggle, toggle-stick, dpad-pad, plain-pad, off). False, and
 * nothing touched, for a name it does not know. `say` sends STICK on=1 when
 * the d-pad is now the stick and on=0 when it is the d-pad (the SELECT
 * rule's dpad counts as the stick, as it is until SELECT says otherwise).
 * Toggle has no SELECT rule; plain is the toggle's stick side, and the d-pad
 * stays the joypad's d-pad as well, so a PlayStation game whose DualShock
 * stays digital still moves. What turns the side is a button the map gives
 * the stick (stick_keys), in every mode; dpad-pad and plain-pad are dpad
 * and plain starting on the d-pad's side, for a game whose D-pad as Stick
 * is off and whose map gives a button the stick. */
static bool stick_set(const char *mode, bool say)
{
	bool on;

	if (!strcmp(mode, "dpad"))              { diatom_input_set_stick(true); on = true; }
	else if (!strcmp(mode, "plain"))        { diatom_input_set_stick_plain(); on = true; }
	else if (!strcmp(mode, "toggle"))       { diatom_input_set_stick_toggle(false); on = false; }
	else if (!strcmp(mode, "toggle-stick")) { diatom_input_set_stick_toggle(true); on = true; }
	else if (!strcmp(mode, "dpad-pad"))     { diatom_input_set_stick(true); diatom_input_stick_side(true); on = false; }
	else if (!strcmp(mode, "plain-pad"))    { diatom_input_set_stick_plain(); diatom_input_stick_side(true); on = false; }
	else if (!strcmp(mode, "off"))          { diatom_input_set_stick(false); on = false; }
	else return false;
	if (say && diatom_proto_connected())
		diatom_proto_send("STICK\ton=%d", on ? 1 : 0);
	return true;
}

static void stylus_emit(void)
{
	if (diatom_proto_connected())
		diatom_proto_send("STYLUS\ton=%d", sty_on() ? 1 : 0);
}

/* On only for a game with two screens: anywhere else there is no bottom
 * screen to touch, and the answer says so - on=0 - rather than agreeing to a
 * stylus nothing will draw. Focus and single put the touched screen first,
 * so they are laid out again. */
static void stylus_set(bool on)
{
	if (!g_dual) on = false;
	if (on != sty_on()) {
		sty_set(on);
		printf("diatom: stylus %s\n", on ? "on" : "off");
		fflush(stdout);
		if (g_dual && g_layout != SCR_STACKED) {
			apply_display(g_mode, g_filter);
			repreview();
		}
	}
	stylus_emit();
}

/* L2 in a DS game: the other screen in front (scr_switch says which, and
 * whether the stylus goes off with it). Said as the menu's rows would be:
 * SCREENS, and STYLUS when that changed too. */
static void screens_switch(void)
{
	bool was = sty_on(), sw = g_swap, on = was;

	if (!g_dual) return;
	scr_switch(g_layout, &sw, &on);
	g_swap = sw;
	if (on != was) {
		sty_set(on);
		printf("diatom: stylus %s\n", on ? "on" : "off");
	}
	apply_display(g_mode, g_filter);
	screens_emit();
	if (on != was) stylus_emit();
}

/* Guest players, NES player 2 first (player2.h), which the launcher turns
 * on from the in-game menu with the system's buttons and players. On only
 * while a game is loaded: the share is that game's frames, so between games
 * the answer is on=0 rather than a file nothing will draw into. Every game
 * starts with it off and ends with it off (run_session and the frame loop's
 * end). While on, the answer says what it gives, so the launcher hears what
 * Diatom made of what it sent. */
static void player2_emit(void)
{
	if (p2_on())
		diatom_proto_send("PLAYER2\ton=1\tbuttons=0x%04X\tplayers=%u",
		                  (unsigned)p2_buttons(), p2_players());
	else
		diatom_proto_send("PLAYER2\ton=0");
}

/* The device each of ports 1 to 3 has been given this game, 0 for none yet
 * (guest_ports, same_port), and port 0's, which the load gave it */
static unsigned g_port_dev[P2S_GUESTS];
static unsigned g_port0_dev;

/* Port `port` given `device`, unless it has it already this game or the core
 * says it has no such port: true when it has it now */
static bool port_give(unsigned port, unsigned device)
{
	if (g_core->ports > 0 && (int)port >= g_core->ports) return false;
	if (g_port_dev[port - 1] == device) return true;
	g_core->set_controller_port_device(port, device);
	g_port_dev[port - 1] = device;
	return true;
}

/* Every guest's port a joypad, once a game, as RetroArch gives every port
 * one: Diatom sets port 0 alone as it loads the game, and a core may want
 * its port 1 set before it reads it. Not on a port the core says it has
 * not got. */
static void guest_ports(void)
{
	for (unsigned port = 1; port < p2_players() && port <= P2S_GUESTS; port++) {
		if (g_port_dev[port - 1] == RETRO_DEVICE_JOYPAD) continue;
		if (port_give(port, RETRO_DEVICE_JOYPAD))
			printf("diatom: player 2: port %u is a joypad\n", port);
	}
}

static void player2_set(bool on, uint32_t buttons, long players)
{
	if (g_phase != PHASE_RUNNING) on = false;
	if (on != p2_on() && p2_set(on, buttons, players)) {
		if (on) {
			printf("diatom: player 2 on, buttons 0x%04X, %u players\n",
			       (unsigned)p2_buttons(), p2_players());
			/* The guest has port 1 now: Same Buttons goes, so it does
			 * not come back by itself when the guest's player 2 stops.
			 * Said by nothing: the launcher turned it off first (its
			 * SETSAME on=0, answered), so this is only one owner kept */
			if (diatom_input_same()) {
				diatom_input_set_same(false);
				printf("diatom: same buttons off: player 2's guest has port 1\n");
			}
			guest_ports();
		} else {
			printf("diatom: player 2 off\n");
		}
		fflush(stdout);
	}
	player2_emit();
}

/* Same Buttons (diatom.h's diatom_input_set_same), which the launcher's
 * in-game Player 2 row turns on and off over the paused game, for this play
 * of the game only */
static void same_emit(void)
{
	diatom_proto_send("SAME\ton=%d", diatom_input_same() ? 1 : 0);
}

/* On only while a game runs, and never while a guest of player 2 has port
 * 1: refused then, as player 2's on=1 is between games. Port 1 is given port
 * 0's device first, as the load gave port 0, so the core reads the same
 * controller there (the PlayStation's DualShock, not only a pad); a core
 * that says it has no port 1 cannot have it. */
static void same_set(bool on)
{
	if (g_phase != PHASE_RUNNING || p2_on()) on = false;
	if (on && !diatom_input_same() && !port_give(1, g_port0_dev)) {
		printf("diatom: same buttons refused: the core has no port 1\n");
		on = false;
	}
	if (on != diatom_input_same()) {
		diatom_input_set_same(on);
		printf("diatom: same buttons %s\n", on ? "on, port 1 is port 0" : "off");
		fflush(stdout);
	}
	same_emit();
}

/* Socket mode's premap, on its own thread. A signal may land on this thread
 * too, which the wake pipe above already allows for.
 *
 * It waits for the launcher's PREMAP, which says it has drawn its first
 * frame. Mapped the moment Diatom listened, the cores were read from the card
 * at the same moment as the launcher's GPU libraries and firmware, and the
 * launcher's video setup took 510-630 ms instead of 260: its first frame came
 * about 0.4 s later on most boots of the TrimUI Brick (measured 2026-10-18,
 * six cold boots, and three with the mapping moved after the first frame: all
 * fast). A RUN meanwhile maps its own core, as a RUN always could.
 *
 * PREMAP names the cores (cores=, the systems on the launcher's home: core.c's
 * diatom_core_premap says why), and the launcher says it again when its home
 * gains a system, after a rescan or Home Systems, and to a Diatom that is new
 * since it last said it. So the thread waits for each, maps what it names
 * that is not open yet, and waits again; a list that comes while it maps
 * takes the place of the one it was mapping, from its next core on. Nothing
 * is mapped without a PREMAP: until 2026-12-03 the folder's every core was,
 * five seconds into a launcher that never said, and a launcher that does not
 * say has named nothing. A condition, not naps: it waits on no clock at all,
 * so the wall clock's jumps (a Brick boots into 2076 and NTP puts it back
 * fifty years) cannot reach it. */
static const char     *g_cores_dir;
static pthread_mutex_t g_premap_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  g_premap_cv = PTHREAD_COND_INITIALIZER;
static char            g_premap_want[sizeof ((diatom_msg *)0)->cores];
static unsigned        g_premap_ver;      /* each PREMAP's, from 1 */
static bool            g_premap_thread;   /* else PREMAP maps in line */

static bool premap_superseded(void *seen)
{
	bool newer;

	pthread_mutex_lock(&g_premap_mx);
	newer = g_premap_ver != *(unsigned *)seen;
	pthread_mutex_unlock(&g_premap_mx);
	return newer;
}

/* One list mapped, and said in the log; `seen` the list's version on the
 * thread (a newer one stops it), NULL in line */
static void premap_run(const char *list, unsigned *seen)
{
	int had, absent, n, named = 0;
	const char *p;

	for (p = list; *p; ) {
		size_t len = strcspn(p, ",");

		named += len > 0;
		p += len;
		if (*p) p++;
	}
	n = diatom_core_premap(g_cores_dir, list, &had, &absent, seen ? premap_superseded : NULL, seen);
	fprintf(stderr, "diatom: premapped %d of %d core(s) named from %s (%d open already, %d not there)%s\n",
	        n, named, g_cores_dir, had, absent, seen && premap_superseded(seen) ? ", a newer list came" : "");
}

static void *premap_cores(void *unused)
{
	unsigned seen = 0;

	(void)unused;
	for (;;) {
		char list[sizeof g_premap_want];

		pthread_mutex_lock(&g_premap_mx);
		while (g_premap_ver == seen)
			pthread_cond_wait(&g_premap_cv, &g_premap_mx);
		seen = g_premap_ver;
		memcpy(list, g_premap_want, sizeof list);
		pthread_mutex_unlock(&g_premap_mx);
		premap_run(list, &seen);
	}
	return NULL;
}

/* The launcher's list, for the thread; with no thread, mapped here */
static void premap_ask(const char *list)
{
	if (!g_cores_dir) return;
	if (!g_premap_thread) {
		premap_run(list, NULL);
		return;
	}
	pthread_mutex_lock(&g_premap_mx);
	snprintf(g_premap_want, sizeof g_premap_want, "%s", list);
	g_premap_ver++;
	pthread_cond_signal(&g_premap_cv);
	pthread_mutex_unlock(&g_premap_mx);
}

/* Shared by all three message loops. A launcher may read or write any of this
 * whenever it likes: the two moments it is drawing - menu and idle - are
 * exactly the moments Diatom is not, and it is no less valid mid-game. */
static bool state_plane_msg(const diatom_msg *m)
{
	switch (m->kind) {
	case DIATOM_MSG_INPUTS: diatom_input_emit_labels(); return true;
	case DIATOM_MSG_MAP:    diatom_input_emit_map();    return true;
	case DIATOM_MSG_SETMAP:
		if (!diatom_input_set_map(m->map))
			diatom_proto_send("ERROR\tcode=bad_map\tmsg=%s", m->map);
		/* Answered either way, so a refusal cannot leave the launcher
		 * believing a map it does not have. */
		diatom_input_emit_map();
		return true;
	case DIATOM_MSG_LEVELS:   levels_emit_all(); return true;
	case DIATOM_MSG_SETLEVEL: level_set(m);      return true;
	case DIATOM_MSG_AUDIO:    audio_emit();      return true;
	case DIATOM_MSG_SETAUDIO: audio_set(m);      return true;
	case DIATOM_MSG_MUTE:     mute_emit();       return true;
	case DIATOM_MSG_SETMUTE:  mute_set(m);       return true;
	case DIATOM_MSG_QUIET:    quiet_emit();      return true;
	case DIATOM_MSG_SETQUIET: quiet_set(m);      return true;
	case DIATOM_MSG_LOWBATTERY:    low_battery_emit(); return true;
	case DIATOM_MSG_SETLOWBATTERY: low_battery_set(m); return true;
	case DIATOM_MSG_SETPOWERHOLD:
		diatom_port_power_hold(m->on != 0, m->count > 0 ? (unsigned)m->count : 0,
		                       m->index > 0 ? (unsigned)m->index : 0, m->done != 0);
		return true;
	case DIATOM_MSG_CHANNELS:    channels_emit();  return true;
	case DIATOM_MSG_SETCHANNELS: channels_set(m);  return true;
	case DIATOM_MSG_DISC:    disc_emit();  return true;
	case DIATOM_MSG_SETDISC: disc_set(m);  return true;
	case DIATOM_MSG_SCREENS:    screens_emit();      return true;
	case DIATOM_MSG_SETSCREENS: screens_set(m);      return true;
	case DIATOM_MSG_STYLUS:     stylus_emit();       return true;
	case DIATOM_MSG_SETSTYLUS:  stylus_set(m->on);   return true;
	case DIATOM_MSG_SETSTICK:
		if (!stick_set(m->dmode, true))
			diatom_proto_send("ERROR\tcode=bad_stick\tmsg=%s", m->dmode);
		return true;
	case DIATOM_MSG_SETLSTICK:  diatom_input_set_lstick(!strcmp(m->lstick, "dpad")); return true;
	case DIATOM_MSG_SETHOTKEYS: ffspeed_set(m->ffspeed); hotkeys_set(m->hotkeys, true); return true;
	case DIATOM_MSG_SETFFWD:    g_ffwd_set = m->on != 0; return true;
	case DIATOM_MSG_SETSCREEN:  diatom_port_screen_again(); return true;
	case DIATOM_MSG_PLAYER2:    player2_emit();      return true;
	case DIATOM_MSG_SETPLAYER2: player2_set(m->on, m->buttons, m->players); return true;
	case DIATOM_MSG_SAME:       same_emit();         return true;
	case DIATOM_MSG_SETSAME:    same_set(m->on != 0); return true;
	case DIATOM_MSG_PREMAP:
		/* The launcher has drawn: the cores it names and the sound device,
		 * which both waited so as not to compete with its start. Said again
		 * when its home gains a system: the audio start is a no-op then. */
		premap_ask(m->cores);
		diatom_port_audio_start();
		return true;
	case DIATOM_MSG_SPEED:    speed_emit();      return true;
	case DIATOM_MSG_DISPLAY:
		/* apply_display is what emits, so ask it to restate the current one
		 * rather than growing a second path that could disagree with it. */
		apply_display(g_mode, g_filter);
		return true;
	case DIATOM_MSG_SETDISPLAY: display_set(m); return true;
	case DIATOM_MSG_SETHUD:     hud_set(m); return true;
	case DIATOM_MSG_SETRUMBLE:  diatom_env_rumble_level(m->rumble); return true;
	case DIATOM_MSG_SETEQ:
		if (!diatom_audio_eq(m->bands))
			diatom_proto_send("ERROR\tcode=bad_eq\tmsg=%s", m->bands);
		return true;
	case DIATOM_MSG_OVERLAY:
		/* Not on the state plane's query/write shape, because there is no
		 * state to query: it is a thing that happens and then stops. The
		 * launcher is told whether the image was usable, and nothing else. */
		diatom_proto_send(show_overlay(m->path, (unsigned)m->count)
		                  ? "OVERLAID" : "ERROR\tcode=bad_overlay\tmsg=%s",
		                  m->path);
		return true;
	case DIATOM_MSG_SETBORDER: {
		bool had = g_border_rect_on, ok;
		diatom_rect was = g_border_rect;

		ok = border_set(m);
		diatom_proto_send(ok ? "BORDER\tok=1" : "ERROR\tcode=bad_border\tmsg=%s", m->path);
		/* A window came, went or moved: the game's rect again, said */
		if (had != g_border_rect_on || (had && memcmp(&was, &g_border_rect, sizeof was) != 0))
			apply_display(g_mode, g_filter);
		return true;
	}
	case DIATOM_MSG_CHEEVOS: diatom_cheevos_emit(); return true;
	case DIATOM_MSG_SETCHEATS:
		/* A switch in the in-game menu: the codes on from now. A file
		 * that will not read changes nothing, and says so. */
		if (diatom_cheats_read(m->path) < 0) {
			diatom_proto_send("ERROR\tcode=bad_cheats\tmsg=%s", m->path);
			return true;
		}
		diatom_cheats_apply(g_core);
		diatom_proto_send("CHEATS\tcount=%d", diatom_cheats_count());
		return true;
	case DIATOM_MSG_SETCHEEVOS:
		if (m->console) diatom_cheevos_set_console((unsigned)m->console);
		diatom_cheevos_load(m->path);
		diatom_cheevos_emit();
		return true;
	default: return false;
	}
}

/* What a launcher may send while a game is loaded, paused in the menu or
 * running, besides what each of those two loops handles itself: the verbs that
 * act on the game, then the whole state plane. One place, so the menu and the
 * frame loop answer them with the same lines. The idle loop has no game for
 * the first five and does not come here: it answers OPTIONS and SETOPT itself
 * and the state plane through state_plane_msg. False for anything neither
 * owns. */
/* ---- states while the game runs ------------------------------------------
 *
 * With the menu open, SAVE and LOAD are the menu's: written and read at once,
 * as they always were, while nothing is drawn. Outside it they are the quick
 * slot's - SELECT+R1 and SELECT+L1 ask the launcher, which knows the slot,
 * and it sends them while the game runs - and the card's half goes to a
 * thread (diatom_state_save_bg) so the game keeps its frames. Either way the
 * answer is SAVED or LOADED, or the ERROR the menu's would get. g_paused is
 * the menu's being open (menu_pause). */

/* A job that ended, said: `wait` for one in flight, and `apply` a load to the
 * game - not to one that is ending, which takes no state. */
static void bg_report(bool wait, bool apply)
{
	char path[1024];
	bool ok;

	switch (diatom_state_bg_poll(g_core, wait, apply, path, sizeof path, &ok)) {
	case DIATOM_BG_SAVE:
		diatom_proto_send(ok ? "SAVED\tpath=%s" : "ERROR\tcode=save_failed\tmsg=%s", path);
		break;
	case DIATOM_BG_LOAD:
		if (apply && ok) diatom_rumble_forget();
		/* A state may carry the core's codes away: handed again */
		if (apply && ok) diatom_cheats_apply(g_core);
		if (apply)
			diatom_proto_send(ok ? "LOADED\tpath=%s" : "ERROR\tcode=state_rejected\tmsg=%s",
			                  path);
		break;
	default:
		break;
	}
}

static bool game_msg(const diatom_msg *m)
{
	switch (m->kind) {
	/* Also honored while running, not only from the menu. Slot CHOICE belongs
	 * in the launcher's menu, but nothing about that requires the game to be
	 * paused to write a state. `preview=` writes the frame beside it, which
	 * the menu does itself from the pause's picture. */
	case DIATOM_MSG_SAVE:
		bg_report(true, true);
		if (!g_paused) {
			size_t n = 0;
			uint8_t *pic = m->preview[0] ? preview_encode(&n) : NULL;

			if (!diatom_state_save_bg(g_core, m->path, m->preview, pic, n))
				diatom_proto_send("ERROR\tcode=save_failed\tmsg=%s", m->path);
			return true;
		}
		if (diatom_state_save(g_core, m->path)) {
			if (m->preview[0]) write_preview(m->preview);
			diatom_proto_send("SAVED\tpath=%s", m->path);
		} else {
			diatom_proto_send("ERROR\tcode=save_failed\tmsg=%s", m->path);
		}
		return true;
	case DIATOM_MSG_LOAD:
		bg_report(true, true);
		if (!g_paused) {
			if (!diatom_state_load_bg(g_core, m->path))
				diatom_proto_send("ERROR\tcode=state_rejected\tmsg=%s", m->path);
			return true;
		}
		if (diatom_state_load(g_core, m->path)) {
			diatom_rumble_forget();
			diatom_cheats_apply(g_core);
			diatom_proto_send("LOADED\tpath=%s", m->path);
		} else {
			diatom_proto_send("ERROR\tcode=state_rejected\tmsg=%s", m->path);
		}
		return true;
	case DIATOM_MSG_RESET:
		/* The menu's Reset row, or a launcher's reset while the game runs.
		 * From the menu the game stays paused - the launcher still owns the
		 * display and sends RESUME when it is done. */
		g_core->reset();
		/* Same reason as a state load, one step further: the game is back at
		 * the title screen and nothing in progress survived. */
		diatom_cheevos_runtime_reset();
		diatom_rumble_forget();
		/* A core may clear its codes with the reset: handed again */
		diatom_cheats_apply(g_core);
		diatom_proto_send("RESETDONE");
		return true;
	case DIATOM_MSG_OPTIONS:
		diatom_options_emit();
		return true;
	case DIATOM_MSG_SETOPT:
		diatom_proto_send(diatom_options_set(m->key, m->value)
		                  ? "OPTSET\tkey=%s" : "ERROR\tcode=bad_option\tmsg=%s",
		                  m->key);
		return true;
	default:
		return state_plane_msg(m);
	}
}

/* One present, with the stylus cursor in it while it is on. Stamped into the
 * kept frame and taken out again straight after, because every port copies
 * the frame inside present (diatom_port.h): the cursor reaches the panel and
 * the frame kept for dupes and previews never holds it. With the cursor up the
 * frame goes out even when the core sent none new, so a cursor moved over a
 * still picture moves on the panel too. */
static void present_frame(bool fresh)
{
	int  bpp = g_policy.pixfmt == DIATOM_PIX_RGB565 ? 2 : 4;
	bool cur = g_dual && sty_on() && g_frame && g_frame_w > 0;

	if (diatom_hw_active()) {
		if (fresh) diatom_port_present_gpu(g_frame_w, g_frame_h, g_dst, g_filter);
		return;
	}
	if (cur) sty_stamp(g_frame, g_frame_pitch, bpp, g_frame_w, g_frame_h);
	diatom_port_present((fresh || cur) ? g_frame : NULL,
	                    g_frame_w, g_frame_h, g_frame_pitch,
	                    g_policy.pixfmt, g_dst, g_filter);
	if (cur) sty_unstamp(g_frame, g_frame_pitch, bpp);
	if (fresh) border_tick();
}

/* The clock ceiling a game runs under: the system's (RUN power=), stepped
 * toward full for the rest of the game at the first sign it is short of
 * clock - a frame that starts a whole period late, a stall, sound dropped -
 * since the ceiling is there to save battery, never frames. Not again before
 * g_power_calm_us: a clock change holds the memory up for a moment, and the
 * first seconds of a game (its warmup, a state loaded) run late anyway. */
static int      g_power_level;
static uint64_t g_power_calm_us;

/* SELECT's chords (chord.h), judged at every poll the core makes
 * (diatom_env_poll_hook), so no press reaches the game before the rule has
 * seen it: what the polls of a turn asked for (acts) and the shoulders they
 * took gather here for the frame loop to act on once a turn. g_sel_live is
 * which shoulders are hotkeys in this game. The rule reads the pad as
 * chord_view gives it, a hotkey tapped between two polls under a held SELECT
 * in it: g_sel_was is the last view, g_sel_pad the last pad as it was. */
static chord    g_sel;
static uint32_t g_sel_was, g_sel_pad, g_sel_live, g_sel_took;
static unsigned g_sel_acts;
/* MENU's chords (chord.h, mchord), judged at the same polls: the acts they
 * made for the frame loop, and their keys as the launcher said them */
static mchord   g_mc;
static unsigned g_mc_acts;
/* RUN menu=select, the MENU Button's SELECT held (chord.h): how long, 0 for
 * none; a chord taken under the hold's MENU, so the menu stays shut as it
 * is let go; and whether the hold was MENU at the last poll */
static unsigned g_sel_menu_ms;
static bool     g_sel_mc, g_sel_held_was;
/* The level keys' presses as the hold became MENU: one under it (MENU+VOL,
 * the backlight) made it a chord too */
static unsigned g_sel_presses;
/* Whether the core had a microphone open at the last poll (src/mic.h): the
 * Microphone's key is a hotkey only while it does */
static bool     g_sel_mic;

static void sel_live_update(void);

/* The hold on the settings pill (diatom_port_menu_hold), as the launcher
 * shows it on its screens: up from SELECT's press while it waits alone,
 * filling over g_sel_menu_ms, and full while the hold is MENU with no chord
 * under it, its check coming and the motor's tap (diatom_levels_buzz, the
 * arm-tap's 40 ms) as it is; down at once when SELECT is let go, a button
 * makes it a chord, a chord takes the hold's MENU, or the menu opens.
 * g_menu_mark is MENU's key as the launcher writes it (RUN menumark=). */
static bool     g_sel_pill;
static char     g_menu_mark[8];

/* Every hold pill taps the motor as it is full (osdbar.h's osdbar_hold_tap,
 * the launcher's and portkeys' one rule), asked here as each hold this side
 * judges is shown, `held` ms of `total`: SELECT's as MENU (sel_pill) and
 * MENU+START's (home_pill); the port draws the check or the solid house on
 * its own clock. POWER's hold over a game is the launcher's: it judges it
 * and taps as it is full, before it stops the game, so Diatom draws that
 * one and taps none, and the tap is felt once and whole. */
static int      g_hold_tapped;

static void hold_tap(int kind, uint64_t held, unsigned total)
{
	const int lit = osdbar_hold_lit(held > UINT32_MAX ? UINT32_MAX : (uint32_t)held, total);

	if (osdbar_hold_tap(kind, lit, OSDBAR_HOLD_STEPS, &g_hold_tapped)) diatom_levels_buzz();
}

static void sel_pill(const chord_out *o)
{
	const bool chorded = g_sel_mc || diatom_levels_presses() != g_sel_presses;
	const bool show = o->menu_wait || (o->menu_held && !chorded);
	const uint64_t now = diatom_port_now_us() / 1000;

	/* The hold done, SELECT now MENU: the motor's tap, once (hold_tap) */
	if (show) hold_tap(OSDBAR_MENU, o->menu_held ? g_sel_menu_ms : now - g_sel.down_ms, g_sel_menu_ms);

	if (show && !g_sel_pill) {
		const unsigned at = o->menu_held ? g_sel_menu_ms : (unsigned)(now - g_sel.down_ms);

		diatom_port_menu_hold(true, g_sel_menu_ms, at, g_menu_mark);
	} else if (!show && g_sel_pill) {
		diatom_port_menu_hold(false, 0, 0, NULL);
	}
	g_sel_pill = show;
}

/* MENU and START held together, the way Home (ZyperOS's tools/zyhome.c,
 * which ends the game and draws nothing): the settings pill's Home kind
 * (diatom_port_home_hold), as the launcher shows it on its screens, judged
 * at the same polls as SELECT's, on this clock, over HOME_HOLD_MS
 * (homehold.h, zyhome's), MENU the MENU Button as this game has it (its own
 * key, a stick's press, SELECT past its hold); full, the motor's tap
 * (hold_tap) as the house goes solid; down at once when one is
 * let go. Both held end MENU's hold as a chord of its does: MENU opens
 * nothing as it is let go (g_sel_mc, and the frame loop's menu_chorded) */
static bool     g_home;
static uint64_t g_home_at;

static void home_pill(bool home)
{
	const uint64_t now = diatom_port_now_us() / 1000;

	if (home && !g_home) {
		g_home_at = now;
		diatom_port_home_hold(true, HOME_HOLD_MS, 0);
	} else if (!home && g_home) {
		diatom_port_home_hold(false, 0, 0);
	}
	if (home) hold_tap(OSDBAR_HOME, now - g_home_at, HOME_HOLD_MS);
	g_home = home;
}

static uint32_t sel_poll(uint32_t pad, uint32_t pressed, uint32_t *give)
{
	uint32_t view;
	chord_out o;
	unsigned mc_before;

	/* dsperate-lr opens it inside a retro_run, after that frame's polls,
	 * the first time the game reads the DS's microphone: the key is the
	 * Microphone's from the next poll on */
	if (diatom_mic_listening() != g_sel_mic) {
		g_sel_mic = !g_sel_mic;
		sel_live_update();
	}
	view = chord_view(&g_sel, pad, g_sel_pad, pressed, g_sel_live);
	o = chord_turn(&g_sel, view, g_sel_was, diatom_port_now_us() / 1000, g_sel_live);
	mc_before = g_mc_acts;
	/* Held from its chord until its key is let go: the microphone hears a
	 * blow for that long, and the core reads it later in this frame */
	diatom_mic_hold(chord_holding(&g_sel, CHORD_MIC));
	/* The hold is MENU: its chords see the key as where the handheld has
	 * one, and so does the port's brightness (MENU+VOL) */
	const uint32_t menu_pad = pad | (o.menu_held ? DIATOM_BIT(DIATOM_BTN_MENU) : 0);
	const uint32_t mine = mchord_poll(&g_mc, menu_pad, pressed, &g_mc_acts);

	g_sel_was = view;
	g_sel_pad = pad;
	g_sel_acts |= o.acts;
	g_sel_took |= o.took;
	if (o.menu_held && !g_sel_held_was) {
		g_sel_mc = false;
		g_sel_presses = diatom_levels_presses();
	}
	if (o.menu_held && g_mc_acts != mc_before) g_sel_mc = true;
	if (o.menu && diatom_levels_presses() != g_sel_presses) g_sel_mc = true;
	/* MENU+START: Home's, and the hold's MENU no more */
	const bool home = (menu_pad & DIATOM_BIT(DIATOM_BTN_MENU)) && (pad & DIATOM_BIT(DIATOM_BTN_START));

	if (home && o.menu_held) g_sel_mc = true;
	if (o.menu_held != g_sel_held_was) diatom_port_input_menu(diatom_env_menu_as(), o.menu_held);
	sel_pill(&o);
	home_pill(home);
	/* Let go inside the hold: the menu opens unless a chord under it took
	 * it, read at the next turn's MENU check as a pause the game did not
	 * ask for (a brightness step under it took it too). Standalone
	 * has no menu, and a hold there stays nothing. */
	if (o.menu && !g_sel_mc && diatom_proto_active()) g_pause_requested = true;
	g_sel_held_was = o.menu_held;
	*give = o.give & ~mine;
	return o.hide | mine;
}

/* SELECT's keys for each hotkey (chord.h): the shoulders' four and the
 * Microphone's Y unless the launcher said others (RUN hotkeys=,
 * SETHOTKEYS), kept through every sel_reset; and whether this game's core
 * keeps states, without which save and load are no hotkeys and their keys
 * the game's under SELECT. The Microphone's key is one only while the core
 * has a microphone open (src/mic.h): a game that never listens, every
 * system but the DS's among them, keeps it under SELECT as before. */
static int  g_hk_key[CHORD_ACTS];
static bool g_hk_keyed, g_sel_states = true;

static void sel_live_update(void)
{
	g_sel_live = chord_keys(&g_sel);
	if (!g_sel_states)
		g_sel_live &= ~(chord_key_of(&g_sel, CHORD_SAVE) | chord_key_of(&g_sel, CHORD_LOAD));
	g_sel_mic = diatom_mic_listening();
	if (!g_sel_mic) g_sel_live &= ~chord_key_of(&g_sel, CHORD_MIC);
}

/* A fresh start for SELECT: at a game's start and as the menu resumes it,
 * from the pad as it is, so a button already held is no press */
static void sel_reset(uint32_t pad)
{
	chord_reset(&g_sel);
	if (g_hk_keyed) chord_set_keys(&g_sel, g_hk_key);
	chord_menu_hold(&g_sel, g_sel_menu_ms);
	if (g_sel_held_was) diatom_port_input_menu(diatom_env_menu_as(), false);
	if (g_sel_pill) diatom_port_menu_hold(false, 0, 0, NULL);
	if (g_home) diatom_port_home_hold(false, 0, 0);
	g_sel_mc = g_sel_held_was = g_sel_pill = false;
	g_home = false;
	g_hold_tapped = 0;
	sel_live_update();
	g_sel_was = g_sel_pad = pad;
	g_sel_acts = 0;
	g_sel_took = 0;
	diatom_mic_hold(false);
	mchord_restart(&g_mc, pad);
	g_mc_acts = 0;
	diatom_env_poll_hook(sel_poll);
}

/* The player's MENU Button (RUN menu=): R3's or L3's press is MENU in the
 * pad, SELECT held a second is MENU by chord.h's rule; none, the handheld's
 * own MENU alone. Said at a game's start, before its first sel_reset */
static void menu_button_set(const char *word, const char *mark)
{
	const bool r3 = word && !strcmp(word, "r3"), l3 = word && !strcmp(word, "l3");

	diatom_input_set_menu_as(r3 ? DIATOM_BIT(DIATOM_BTN_R3) : l3 ? DIATOM_BIT(DIATOM_BTN_L3) : 0);
	g_sel_menu_ms = word && !strcmp(word, "select") ? DIATOM_MENU_HOLD_MS : 0;
	chord_menu_hold(&g_sel, g_sel_menu_ms);
	snprintf(g_menu_mark, sizeof g_menu_mark, "%s", mark ? mark : "");
	if (word && word[0]) {
		printf("diatom: MENU is %s too\n", word);
		fflush(stdout);
	}
}

/* The launcher's MENU chords (RUN menukeys=): "" none, MENU's buttons the
 * game's as ever */
static void menukeys_set(const char *spec)
{
	int key[MCHORD_ACTS];

	mchord_reset(&g_mc, g_sel_pad);
	if (spec && spec[0]) {
		if (mchord_keys_parse(spec, key)) {
			mchord_set_keys(&g_mc, key);
			printf("diatom: menu keys %s\n", spec);
			fflush(stdout);
		} else {
			diatom_port_log(DIATOM_LOG_WARN, "menukeys: refused, none");
		}
	}
}

/* The launcher's keys: "" the shoulders' four. `say` answers HOTKEYS ok= */
static void hotkeys_set(const char *spec, bool say)
{
	int key[CHORD_ACTS];
	bool ok;

	if (!spec || !spec[0]) {
		chord_default_keys(key);
		ok = true;
	} else {
		ok = chord_keys_parse(spec, key);
	}
	if (ok) {
		memcpy(g_hk_key, key, sizeof key);
		g_hk_keyed = true;
		chord_set_keys(&g_sel, g_hk_key);
		sel_live_update();
		printf("diatom: hotkeys %s\n", spec && spec[0] ? spec : "save:r1,load:l1,faster:r2,slower:l2,mic:y");
		fflush(stdout);
	} else {
		diatom_port_log(DIATOM_LOG_WARN, "hotkeys: refused, kept as they were");
	}
	if (say && diatom_proto_connected()) diatom_proto_send("HOTKEYS\tok=%d", ok ? 1 : 0);
}

/* SELECT+R1 or SELECT+L1. The quick slot is the launcher's - it keeps one a
 * system and knows the game's paths - so the hotkey is said, and the launcher
 * sends SAVE or LOAD back (game_msg). With no launcher there is no slot. */
static void quick_ask(const char *key)
{
	if (diatom_proto_connected()) {
		diatom_proto_send("HOTKEY\tkey=%s", key);
		return;
	}
	printf("diatom: quick %s needs a launcher, which keeps the slot\n", key);
	fflush(stdout);
}

static void power_trouble(const char *why, uint64_t now)
{
	if (g_power_level == DIATOM_POWER_FULL || now < g_power_calm_us) return;
	g_power_level--;
	diatom_port_power(g_power_level);
	g_power_calm_us = now + 1000000;
	printf("diatom: power up to %s after %s\n",
	       g_power_level == DIATOM_POWER_FULL ? "full" : "medium", why);
}

/* The player's zone, which a cartridge's clock reads through localtime. This
 * process is started by launch.sh, which has no zone to give it, so the
 * launcher sends it with every game: a Diatom that has restarted since the
 * last one has forgotten. Said in the log when it changes. */
static void apply_zone(const char *tz)
{
	static char current[64];
	char offset[48] = "";
	struct tm tm;
	time_t now;

	if (!tz[0] || !strcmp(tz, current)) return;
	snprintf(current, sizeof current, "%s", tz);
	setenv("TZ", tz, 1);
	tzset();
	now = time(NULL);
	if (localtime_r(&now, &tm)) strftime(offset, sizeof offset, "%z %Z", &tm);
	fprintf(stderr, "diatom: time zone %s, %s\n", tz, offset);
}

/* A start refused before RUNNING: the loading picture, if it came, stops, and
 * the display it took goes back before ERROR says the launcher may draw. The
 * picture stays on the panel until the launcher's next frame. */
static void load_refused(void)
{
	if (diatom_loading_end()) diatom_port_present_stop(DIATOM_PARK_KEEP);
}

static int run_session_inner(const diatom_session *sn)
{
	struct retro_system_av_info av;
	struct retro_system_info si;
	double   frame_us, next_us;
	uint64_t t_start, paused_us = 0;   /* menu time, excluded from the rate */
	uint32_t buttons = 0, prev_buttons = 0, held_at_entry = 0;
	uint32_t sel_took = 0;      /* shoulders SELECT's chords took this turn */
	uint32_t stick_hold = 0;    /* Stick While Held buttons held as one (not a chord's) */
	uint32_t sty_wait = 0;      /* d-pad and A held as the stylus came on */
	bool     menu_armed = false, menu_chorded = false;
	long     fast_frames = 0, fast_unshown = 0;
	double   fast_us = 0.0;        /* the wall clock's time in fast turns */
	uint64_t fast_sound_t = 0;     /* when fast forward's silence was last pushed, 0 at 1x */
	/* frameskip=late: frames run late and left undrawn, and how many in a
	 * row the last of them was. */
	long     late_unshown = 0;
	/* frameskip=late for a core paced by its sound: how far its turns' work
	 * has fallen behind the sound they brought (the frame loop, below) */
	double   sound_debt_us = 0.0;
	int      late_row = 0;
	/* frameskip=steady: frames still to go at every second one drawn, from
	 * the last that started late */
	int      steady_left = 0;
	bool     last_shown = true;
	/* What retro_run cost in all, drawn and undrawn apart, for the summary:
	 * the paced rate says only that the loop kept up, this says by how much -
	 * the one number that compares a container with a device. */
	double   run_us_shown = 0.0, run_us_unshown = 0.0;
	long     run_n_shown = 0, run_n_unshown = 0;
	/* What a core frame costs, run to be shown and run to be skipped, kept
	 * apart because skipping the drawing is the point (see the batch below).
	 * For a core that doesn't skip they come out the same. */
	double   shown_us = 0.0, unshown_us = 0.0;
	/* The step in force, measured: what it reached, how long it was held, and
	 * any audio dropped while it was - logged when it changes and at exit. */
	long     step_frames = 0;
	double   step_us = 0.0;        /* the wall clock's time in this step's turns */
	struct step_sleep step_sleep = { 0 };   /* ... and how the loop slept in it */
	bool     turn_short = false;   /* the last fast turn ran short of the step's frames */
	uint64_t step_t0 = 0, step_drop0 = 0, step_pause0 = 0;
	/* Sound dropped at 1x so far, and whether the last turn ran fast, for
	 * the power ceiling (power_trouble) */
	uint64_t power_drops = 0;
	bool     power_fast = false;
	/* Refreshes missed with the frame ready (src/flipwatch.h): the watch,
	 * the clocks it holds at their tops for the rest of the game, and the
	 * port's count at the game's start, for the summary */
	flipwatch fw;
	bool     held = false;
	unsigned missed0 = 0;
	long     locked_at = 0;     /* frame the current rect was computed on */
	/* The sound rate the resampler uses: the announced one, or what the core
	 * really sends where that is known to differ (sound_rate). */
	double   audio_rate = 0.0;
	double   core_sound_rate = 0.0;   /* audio_rate before the display lock scales it */
	emumeter em;                      /* the overlay's numbers and the now file's counter */
	bool     sound_paced = false;   /* paced_by_sound: this core's turns last its sound */
	/* The display lock (src/pace.h): the panel's rate over the core's when
	 * this game runs at the panel's, one frame a refresh; 0 when it runs at
	 * its own. t_shown: when the last drawn frame was handed over, for the
	 * lock's phase. */
	double   lock = 0;
	uint64_t t_shown = 0;

	/* Every game starts from identity and from an unknown level, so a launcher
	 * that sends no map gets no map, and the first poll reports where the
	 * levels actually are without being asked. */
	diatom_input_reset_map();
	diatom_input_set_stick(sn->dpad_stick);
	if (sn->dpad_stick)
		printf("diatom: the d-pad is the %s; SELECT, then the d-pad, its D-pad\n",
		       sn->stick_pad ? "d-pad until a stick button turns it" : "left stick");
	if (!sn->dpad_stick && sn->stick_toggle) {
		diatom_input_set_stick_toggle(sn->stick_toggle == 2);
		printf("diatom: the d-pad is the %s; a Stick On/Off button turns it into the %s\n",
		       sn->stick_toggle == 2 ? "left stick" : "d-pad",
		       sn->stick_toggle == 2 ? "d-pad" : "left stick");
	} else if (!sn->dpad_stick && sn->stick_plain) {
		stick_set("plain", false);
		printf("diatom: the d-pad is the %s\n",
		       sn->stick_pad ? "d-pad until a stick button turns it" : "left stick and the d-pad");
	}
	if (sn->stick_pad && (sn->dpad_stick || sn->stick_plain)) diatom_input_stick_side(true);
	diatom_input_set_lstick(sn->lstick_dpad);
	if (sn->lstick_dpad) printf("diatom: the left stick is the d-pad too\n");
	levels_forget();
	audio_forget();
	diatom_levels_invalidate();
	long frames = 0, geom_changes = 0, resyncs = 0;
	long caught_up = 0;   /* debts cut to the sound queue's depth (pace.h) */
	int  audio_cap = 0;   /* the sound queue's capacity this session; 0 without a device */
	bool card_due = sn->card != NULL;   /* the card's frame, not taken yet */
	bool card_later = false;            /* a GPU game's, at the next pause or the quit */
	const uint64_t card_after = card_frame_after();
	size_t q_min = (size_t)-1, q_max = 0;
	bool stop = false;

	/* Per-game state that must not carry over from the previous session. */
	g_speed_ix = 0;
	g_ffwd_set = -1;
	g_sel_states = true;
	hotkeys_set(sn->hotkeys, false);
	menukeys_set(sn->menukeys);
	menu_button_set(sn->menu, sn->menumark);
	ffspeed_set(sn->ffspeed);
	snprintf(g_shots, sizeof g_shots, "%s", sn->shots ? sn->shots : "");
	diatom_env_core_quit_reset();
	g_audio_fast = false;
	g_present_frames = 0;
	g_present_us = 0;
	g_border_made = 0;
	g_border_us = 0;
	g_frame_w = g_frame_h = 0;
	g_frame_pitch = 0;
	g_frame_fresh = false;
	/* One screen until this game's geometry says it can be two. */
	g_dual = false;
	g_nplanes = 0;
	diatom_port_planes(NULL, 0);
	sty_reset(0, 0);
	diatom_env_pointer(false, 0, 0);

	g_core = diatom_core_resident(sn->core);
	if (!g_core) {
		corefail why;

		load_refused();
		/* Why, in words the launcher puts on the screen (corefail.h): the
		 * game went straight back to the shelf with nothing said. The log
		 * has dlerror's own text. */
		if (diatom_core_failure(sn->core, &why))
			diatom_proto_send("ERROR\tcode=core_load\tmsg=%s\twhy=%s\tname=%s\tversion=%s",
			                  sn->core, corefail_word(why.why), why.name, why.version);
		else
			diatom_proto_send("ERROR\tcode=core_missing\tmsg=%s", sn->core);
		return 3;
	}
	diatom_env_bind(g_core, &g_policy, &g_caps);

	g_core->get_system_info(&si);
	printf("diatom: %s %s\n",
	       si.library_name ? si.library_name : "?",
	       si.library_version ? si.library_version : "?");

	/* Most cores declare their options during core open, but not all: some
	 * wait until content is loaded, because what they offer depends on the
	 * ROM. So list after loading when a ROM was given, and before when it was
	 * not - listing what a core offers should not *require* owning a game. */
	if (sn->list_only && !sn->rom) {
		diatom_options_list();
		return 0;
	}

	if (!sn->rom && !g_policy.supports_no_game) {
		fprintf(stderr, "diatom: this core needs content; pass --rom\n");
		load_refused();
		diatom_proto_send("ERROR\tcode=rom_unreadable\tmsg=core needs content");
		return 4;
	}
	/* Firmware, checked BEFORE the core is asked to load.
	 *
	 * Diatom does not know that a PC Engine CD needs `syscard3.pce`, and will
	 * not learn: it has no core list, and a firmware table is a core list by
	 * another name. The launcher already maps system to core, so it is the
	 * thing that knows, and it says so with `firmware=`.
	 *
	 * Checked here rather than after a failed load because the distinction
	 * the protocol draws is about the DISPLAY. A missing System Card means
	 * the game never started, so the launcher must keep drawing and hear
	 * ERROR. The core only ever tells us `retro_load_game` returned false,
	 * which is the same answer it gives for a corrupt ROM. */
	if (sn->firmware && *sn->firmware) {
		char path[1024];
		snprintf(path, sizeof path, "%s/%s", g_policy.system_dir, sn->firmware);
		if (access(path, R_OK) != 0) {
			fprintf(stderr, "diatom: missing firmware %s\n", path);
			load_refused();
			diatom_proto_send("ERROR\tcode=bios_missing\tmsg=%s", sn->firmware);
			return 4;
		}
	}

	/* Before the core starts, because the address space is resolved during
	 * the load and it cannot be laid out until someone says which console it
	 * belongs to. Diatom never guesses this. */
	diatom_cheevos_set_console((unsigned)sn->console);

	if (!diatom_core_start(g_core, sn->rom)) {
		load_refused();
		/* Say the firmware was found, so a launcher that reports this does not
		 * send someone hunting for a BIOS they already have. */
		if (sn->firmware && *sn->firmware)
			diatom_proto_send("ERROR\tcode=rom_unreadable"
			                  "\tmsg=core refused the rom (%s was present)",
			                  sn->firmware);
		else
			diatom_proto_send("ERROR\tcode=rom_unreadable\tmsg=core refused the rom");
		return 4;
	}

	if (sn->list_only) {
		diatom_options_list();
		diatom_core_stop(g_core);
		return 0;
	}

	/* THE PLAIN JOYPAD, WHICH IS NOT THE THREE-BUTTON PAD. This comment used
	 * to say it was, and ZyperOS's backlog carried a whole item built on that
	 * reading: Genesis six-button games were supposed to be playing with three
	 * because of this line.
	 *
	 * They are not. Read out of genesis_plus_gx on 2026-09-17, after Eric
	 * pressed L1 in a fighter and it threw a punch: RETRO_DEVICE_JOYPAD is a
	 * case in its retro_set_controller_port_device, and it sets padtype to
	 * DEVICE_PAD2B | DEVICE_PAD6B | DEVICE_PAD3B - every pad at once, which is
	 * also what config_default() starts with. The core decides per game from
	 * there, and it puts Genesis X, Y and Z on L1, X and R1.
	 *
	 * So this is "give me the core's ordinary pad", not a choice between pad
	 * types, and it is the right call for nearly every core here. The one that
	 * wants another is pcsx_rearmed, whose rumble is the DualShock's: its
	 * plain pad has no motor, so a PlayStation game rumbles only on its
	 * DualShock, 517 (RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_ANALOG, 1)), as
	 * ROGUE OS set it. Diatom has no core list, so the launcher says, as RUN
	 * controller=. Digital-only input removes axes, not device types: the
	 * DualShock's sticks read centered. */
	g_port0_dev = sn->controller ? sn->controller : RETRO_DEVICE_JOYPAD;
	g_core->set_controller_port_device(0, g_port0_dev);
	/* The guests' ports are set when player 2 first turns on (guest_ports),
	 * port 1 for Same Buttons when it first turns on (same_set) */
	memset(g_port_dev, 0, sizeof g_port_dev);

	/* SRAM first: it is the game's own data and is not optional. A state, if
	 * the launcher asked for one, is layered on top - and a state that fails
	 * to load is not an error, it just means the game starts normally. That
	 * fallback is what makes resume-by-default safe across a core update. */
	diatom_save_init(g_core, sn->saves ? sn->saves : g_policy.save_dir, sn->rom);
	/* Not yet for a core that draws with the GPU: flycast2021 runs its
	 * machine on a thread that starts with the first frame, and refuses a
	 * state before then, so a game never resumed. Its state goes in after the
	 * warmup, below. */
	if (sn->state_load && !diatom_hw_active()) diatom_loading_stage(LOADPIC_RESTORE);
	if (sn->state_load && !diatom_hw_active() && !diatom_state_load(g_core, sn->state_load))
		printf("diatom: no usable state at %s; starting the game normally\n",
		       sn->state_load);

	/* Standalone's install. Socket mode did this in terminate_init before it
	 * ever listened, and re-doing it here is idempotent; standalone has no
	 * such moment, because there is nothing before the game. */
	{
		struct sigaction sa;
		memset(&sa, 0, sizeof sa);
		sa.sa_handler = on_terminate;
		sigaction(SIGTERM, &sa, NULL);
		sigaction(SIGINT,  &sa, NULL);
		sigaction(SIGHUP,  &sa, NULL);
	}

	g_core->get_system_av_info(&av);
	printf("diatom: %ux%u (max %ux%u) aspect %.4f, %.4f fps, %.0f Hz -> %d Hz\n",
	       av.geometry.base_width, av.geometry.base_height,
	       av.geometry.max_width, av.geometry.max_height,
	       (double)av.geometry.aspect_ratio,
	       av.timing.fps, av.timing.sample_rate, g_caps.audio_rate);

	/* The device opens here if the launcher has not had it opened yet: a
	 * game resumed at power-on comes before the launcher draws. Capacity 0
	 * when it will not open, which turns rate control off. */
	audio_rate = sound_rate(&si, &av);
	if (audio_rate != av.timing.sample_rate)
		printf("diatom: Super Game Boy timing: resampling from %.0f Hz, "
		       "not the %.0f Hz announced\n", audio_rate, av.timing.sample_rate);
	/* Locked to the display: the core's frames come at the panel's rate,
	 * so its sound comes that much faster too, and is resampled as such -
	 * 0.59% for a GBA, past rate control's 0.5% */
	core_sound_rate = audio_rate;   /* as the core announces it, for the meter */
	sound_paced = paced_by_sound(&si) && audio_rate > 0.0;
	lock = sound_paced || !sn->pace_smooth ? 0 : pace_lock_ratio(g_caps.refresh_hz, av.timing.fps);
	if (lock > 0) {
		audio_rate *= lock;
		printf("diatom: locked to the display, %.3f Hz for the core's %.4f fps (%+.2f%%), "
		       "the sound resampled to match\n", g_caps.refresh_hz, av.timing.fps, (lock - 1) * 100);
	} else if (sn->pace_smooth && g_caps.refresh_hz > 0 && !sound_paced) {
		printf("diatom: at the core's own %.4f fps, not the display's %.3f Hz "
		       "(more than 1%% apart)\n", av.timing.fps, g_caps.refresh_hz);
	}
	{
		int cap = diatom_port_audio_start() ? g_caps.audio_buffer_frames : 0;

		audio_cap = cap;

		diatom_audio_configure(audio_rate, g_caps.audio_rate, cap);
		g_foreign_high = (size_t)cap * 3 / 4;
		g_foreign_held = true;
		g_foreign_debug = getenv("DIATOM_AUDIO_DEBUG") != NULL;
	}
	diatom_audio_prime();
	if (sound_paced)
		printf("diatom: each frame paced by the sound it made, not by %.4f fps\n",
		       av.timing.fps);

	/* The rect is computed from BASE geometry and does not move again unless
	 * the user asks.
	 *
	 * Cores announce hires by calling SET_GEOMETRY with a larger base_width
	 * mid-run (measured: 3 of 6 do this). Recomputing an integer factor from
	 * the new width collapses 3x to 1x and the picture shrinks to a fifth.
	 * Holding the rect fixed keeps the picture the same size AND is more
	 * faithful: SNES and PC Engine hires pixels are physically half-width, so
	 * 512 columns belong in the same screen width as 256.
	 *
	 * A mode change recomputes from these same base values, never from the
	 * current geometry, which is what keeps the invariant intact. */
	g_base_w      = (int)av.geometry.base_width;
	g_base_h      = (int)av.geometry.base_height;
	g_base_aspect = (double)av.geometry.aspect_ratio;
	/* A vertical arcade game: the rect is for the turned picture. */
	diatom_env_rotate_dims(&g_base_w, &g_base_h);
	if (diatom_env_rotation())
		printf("diatom: turned %u quarter(s) counter-clockwise to %dx%d\n",
		       diatom_env_rotation(), g_base_w, g_base_h);
	/* Two screens, if the launcher said so and the frame can be cut in two.
	 * A DS frame is 256x384 and stays that, so the base geometry is the
	 * frame's for the whole game. */
	if (sn->screens == 2 && g_base_h >= 2 && g_base_h % 2 == 0) {
		g_dual = true;
		sty_reset(g_base_w, g_base_h / 2);
		printf("diatom: two screens of %dx%d, layout %s%s\n", g_base_w, g_base_h / 2,
		       scr_layout_names[g_layout], g_swap ? ", bottom first" : "");
		if (sn->stylus) sty_set(true);
	} else if (sn->screens == 2) {
		printf("diatom: screens=2, but %dx%d does not cut in two; one picture\n",
		       g_base_w, g_base_h);
	}
	set_strength(sn->strength);
	apply_display(sn->mode, sn->filter);
	border_from_arg();
	if (g_dual) { screens_emit(); stylus_emit(); }
	locked_at = 0;

	/* Pace against a monotonic clock at the core's own rate, on an ABSOLUTE
	 * schedule kept in floating point.
	 *
	 * Absolute matters: an incremental "sleep frame_us each time" accumulates
	 * every scheduler overshoot forever, while a running deadline absorbs them -
	 * a long sleep is followed by a correspondingly short one.
	 *
	 * Floating point matters too, if less: 1000000/59.7275 is 16742.63us, and
	 * truncating loses 38ms per hour.
	 *
	 * Audio drift is not this loop's problem. It is handled by rate control,
	 * because no panel and no core will ever agree on a rate. */
	frame_us = 1000000.0 / (lock > 0 ? g_caps.refresh_hz : av.timing.fps > 0 ? av.timing.fps : 60.0);

	/* Idle reporting belongs to this game, and this game has not asked yet.
	 * The launcher's SETIDLE comes behind SETLEVEL, SETMUTE and SETDISPLAY,
	 * and the loop reads one message a frame, so the first frames checked the
	 * LAST game's timeout against the last game's last press. Anyone who had
	 * sat on the shelf longer than Auto Off had the device switch off seven
	 * frames into the next game - measured on the device 2026-09-28, and seen
	 * by a reviewer before that. Off until SETIDLE turns it back on. */
	g_idle_after_ms = 0;
	idle_restart();

	/* The display handover, and the reason the protocol separates ERROR from
	 * EXIT: from here the launcher must stop drawing. Announced before the
	 * warmup, because the warmup already puts frames on the panel. */
	/* The loading picture, if the load came to one, stops here: the warmup's
	 * frames are the game's */
	diatom_loading_end();
	diatom_proto_send("RUNNING");
	g_phase = PHASE_RUNNING;   /* a crash from here on is EXIT, not ERROR */

	/* A set sent with RUN is watched from the first frame. A launcher that is
	 * still fetching one sends SETCHEEVOS when it arrives; both paths run the
	 * same loader. */
	if (sn->cheevos) diatom_cheevos_load(sn->cheevos);
	/* The cheats that are on, handed to the core now the game and its state
	 * are in (a GPU core's state comes after the warmup, and they are handed
	 * again then). A core that holds the last game's is reset, and while one
	 * is on the set above is not evaluated (cheats.h). */
	diatom_cheats_begin(g_core, sn->cheats);

	/* Warm up before starting the clock. The first frames create the texture,
	 * fault in code paths and prime the audio device; measured on a COLD
	 * process, they overrun the frame budget badly enough to trip a resync
	 * every single run. Timing them reports a rate the loop never actually
	 * sustains - and, worse, hides whether the steady-state loop is correct.
	 *
	 * Note for anyone tempted to skip this when resident: measured 2026-08-25
	 * across five launches in one process, the warmup costs 23-34 ms every
	 * time, flat. It is not cold-start overhead that residency has already
	 * paid; it is three real frames of emulation and blitting at ~8 ms each.
	 * Skipping it would save frames, not overhead. */
	/* Input already held when the game begins is not the game's. Pressing A on
	 * the shelf to launch otherwise fires a weapon in the game: the launcher's
	 * A is still down when the first frame runs, `prev_buttons` starts at 0 so
	 * it reads as a fresh edge, and `cb_input_state` returns the level.
	 *
	 * Same fault as the menu resume below, at the sibling entry point that fix
	 * did not cover, and its reasoning transfers word for word - including
	 * suppressing until genuine RELEASE rather than narrowing to what went down
	 * recently, since the player may well have released A on the shelf and
	 * pressed it again to launch.
	 *
	 * BEFORE the warmup rather than after it. The warmup calls `retro_run`
	 * three times and the core polls the pad from inside it, so a mask set
	 * after would leak on exactly the frames it exists to protect.
	 *
	 * This is also the only thing that clears a mask left over from the
	 * previous game. `g_suppress` is static and the resident process never
	 * resets it, so quitting with SELECT held used to carry that suppression
	 * into the next game's warmup frames. */
	diatom_env_input_poll();
	prev_buttons  = diatom_env_input_state();
	held_at_entry = prev_buttons;
	/* And a press the last game's polls gathered after its last turn is
	 * not this one's */
	(void)diatom_env_pressed();
	sty_wait = 0;
	diatom_env_suppress(held_at_entry | (g_dual ? scr_own_keys(sty_on()) : 0));
	sel_reset(prev_buttons);

	/* The system's clock ceiling, before the warmup, so its frames already
	 * run under it. Written even when it is the level the last game ended
	 * at: between games the ceilings were the launcher's, and ZyperOS on the
	 * Pixel 2 puts the DDR's down to 328 MHz on a shelf left still for 2 s.
	 * A press lifts it, but a game started with none (px2-open) found it
	 * there; remembered from Diatom's start, FULL wrote nothing here, and the
	 * game ran under that ceiling: Mario Kart DS at 20 to 28 fps instead of
	 * 59.8 (2026-11-16). */
	g_power_level = sn->power;
	diatom_port_power_invalidate();
	diatom_port_power(g_power_level);
	g_power_calm_us = diatom_port_now_us() + 2000000;
	if (g_power_level != DIATOM_POWER_FULL)
		printf("diatom: power %s\n", g_power_level == DIATOM_POWER_LIGHT ? "light" : "medium");

	/* From here the core's DEBUG/INFO goes nowhere. Load-time chatter was worth
	 * keeping - it is where a core states its version - but per-frame chatter is
	 * not, and under the launcher it is written to the SD card. The measurement
	 * is in env.c; the short version is that mGBA's per-DMA logging cost 16 fps
	 * and put a real hole in the audio. */
	diatom_env_core_log_quiet(true);

	{
		uint64_t w0 = diatom_port_now_us();
		int w;
		g_audio_warmup = true;
		for (w = 0; w < 3; w++) {
			diatom_env_frame_begin();
			g_core->run();
			if (diatom_hw_active())
				present_frame(g_frame_fresh);
			else
				diatom_port_present(g_frame, g_frame_w, g_frame_h, g_frame_pitch,
				                    g_policy.pixfmt, g_dst,
				                    g_filter);
		}
		g_audio_warmup = false;
		g_turn_sound = 0;      /* the warmup's sound was never played */
		printf("diatom: warmup 3 frames in %.1f ms\n",
		       (diatom_port_now_us() - w0) / 1000.0);
	}
	if (sn->state_load && diatom_hw_active() && diatom_state_load(g_core, sn->state_load))
		diatom_cheats_apply(g_core);
	else if (sn->state_load && diatom_hw_active())
		printf("diatom: no usable state at %s; starting the game normally\n",
		       sn->state_load);
	/* A core that keeps no state (FreeJ2ME-Plus, ScummVM) has no quick save
	 * or load, so under SELECT its R1 and L1 are its own. Asked after the
	 * warmup, when a core whose machine runs on a thread (flycast2021) has a
	 * state to size; once a game, since some cores size it by writing one. */
	if (!g_core->serialize_size || !g_core->serialize_size()) {
		g_sel_states = false;
		sel_live_update();
		printf("diatom: this core keeps no state; SELECT+R1 and SELECT+L1 are the game's\n");
	}

	t_start = diatom_port_now_us();
	next_us = (double)t_start;
	step_t0 = t_start;
	missed0 = diatom_port_refreshes_missed();
	flipwatch_begin(&fw, missed0, t_start);
	step_drop0 = diatom_audio_dropped();
	/* What runs, for a tool on the device (now.h): from here until
	 * run_session's end, paused or not */
	diatom_now_begin(sn->core, sn->rom, av.timing.fps);
	emumeter_begin(&em, av.timing.fps, core_sound_rate, frames,
	               __atomic_load_n(&g_sound_made, __ATOMIC_RELAXED), g_pictures, 0);
	hud_hide();

	g_hold_sn = sn;
	g_link_held_us = 0;
	g_link_hold_stop = false;
	diatom_env_link_hold(link_hold);
	while (!diatom_port_should_quit() && !g_terminate && !stop && !diatom_env_core_quit() &&
	       (sn->limit <= 0 || frames < sn->limit)) {
		uint64_t now;

		/* At 1x a turn of this loop is one core frame and one pacing period.
		 * Fast, a turn covers TWO periods and is drawn once: presenting costs
		 * ~7 ms on this thread, so drawing every refresh would leave the core
		 * too little of each. It runs core frames up to the step - two periods'
		 * worth - or until the next one would not fit in the two periods less
		 * what presenting costs, whichever comes first. The present cost is the
		 * running average, so a cheaper display mode buys speed by itself. */
		const bool fast = g_speed_ix > 0;
		const int periods = fast ? 2 : 1;
		/* Fast, at the top clock; see diatom_port_fast_clock. Every ceiling
		 * lifted first, since a minimum held at the top cannot pass the
		 * maximum, and put back after, with time for the clocks to settle. */
		if (fast && !power_fast) diatom_port_power(DIATOM_POWER_FULL);
		/* A core that draws with the GPU is held at the top at 1x too, when
		 * nothing caps its clocks, and so is the CPU under a game that leaves
		 * its late frames undrawn (a DS game): see diatom_port_fast_clock. */
		/* And held so, both, after a refresh missed at full power with the
		 * frame ready (src/flipwatch.h); a miss below full lifts the power
		 * level first, as a late frame does. Fast forward draws one frame in
		 * two periods and is not judged. */
		if (fast) {
			fw.seen = diatom_port_refreshes_missed();
		} else {
			uint64_t t = diatom_port_now_us();

			switch (flipwatch_turn(&fw, diatom_port_refreshes_missed(),
			                       g_power_level == DIATOM_POWER_FULL, t)) {
			case FLIPWATCH_LEVEL_UP:
				power_trouble("a refresh missed with the frame ready", t);
				break;
			case FLIPWATCH_HOLD:
				held = true;
				printf("diatom: the CPU and the GPU held at their tops after a refresh missed at full power\n");
				break;
			case FLIPWATCH_NONE:
				break;
			}
		}
		{
			const bool full = g_power_level == DIATOM_POWER_FULL;
			const bool gpu_top = fast || (diatom_hw_active() && full) || (held && full);

			diatom_port_fast_clock(gpu_top || (sn->late_skip && full), gpu_top);
		}
		if (!fast && power_fast) {
			diatom_port_power(g_power_level);
			g_power_calm_us = diatom_port_now_us() + 1000000;
		}
		if (!fast && diatom_audio_dropped() != power_drops)
			power_trouble("dropped sound", diatom_port_now_us());
		power_fast = fast;
		power_drops = diatom_audio_dropped();
		const uint64_t batch_t0 = diatom_port_now_us();
		const uint64_t held0 = diatom_audio_held_pushes();
		const uint64_t held_us0 = diatom_audio_held_us();
		const double budget = periods * frame_us - FAST_MARGIN_US -
		                      (g_present_frames ? (double)g_present_us /
		                                          (double)g_present_frames
		                                        : FAST_PRESENT_GUESS_US);
		int ran = 0;

		g_frame_fresh = false;
		g_audio_fast = fast;
		/* A core paced by its sound has its pushes wait for room rather
		 * than be refused (audio.c, HOLD), at 1x: fast forward's own
		 * silence is the loop's, and never waits */
		diatom_audio_hold(sound_paced && !fast);
		/* Only the last frame of a turn is drawn on the panel, so fast, a core
		 * with a frameskip runs the frames before it unshown and skips their
		 * drawing (env.c, diatom_env_frame_shown). A frame runs unshown while
		 * the turn has room after it for one more unshown and the shown one to
		 * end on; otherwise it is the shown one, and the turn ends with it. So
		 * the frame on the panel is always one the core drew, never a guess
		 * that was wrong.
		 *
		 * A core without a frameskip keeps the rule from before it: frames
		 * until the next would not fit, judged after each one. The first try
		 * gave both kinds of core the new rule, with each cost timed inside
		 * retro_run alone, and that left out the step's other work: it fitted
		 * one frame too many now and then, and the overrun turn took a third
		 * refresh. Sonic at 4x on the Pixel 2 reached 2.05x against 2.24x
		 * before, measured 2026-10-27. Each cost is now the whole step's, on
		 * the wall clock, as the old rule's always was. */
		const bool skips = fast && diatom_env_frame_skippable();
		for (;;) {
			bool     shown = true;
			uint64_t s0 = diatom_port_now_us();
			double   cost;

			if (!fast && (double)s0 > next_us + frame_us)
				power_trouble("a late frame", s0);

			/* Never fewer frames than the turn's periods, whatever the
			 * budget says: below them a fast turn is slower than 1x. The
			 * budget only decides how far past 1x a turn goes. */
			if (skips && ran + 1 < speed_half() &&
			    !(sn->limit > 0 && frames + 1 >= sn->limit))
				shown = ran + 1 >= periods &&
				        (double)(s0 - batch_t0) + unshown_us + shown_us > budget;
			/* frameskip=late, at 1x: a frame that starts more than half a
			 * period behind the schedule is run with its drawing left out,
			 * so the game keeps its speed and the panel its last picture.
			 * Two in a row at most, so at least every third frame is drawn
			 * however far behind the loop is - 20 pictures a second at the
			 * worst, with the game, its sound and its timing whole. A core
			 * that draws in its own time (a DS game's 3D on an A35) gets the
			 * time back from the frames it does not draw; the schedule's own
			 * debt rule below still drops a stall of four frames. The idea,
			 * at 1x and from libretro's audio buffer status callback, is
			 * nelynes's slotPlus, as plorpOS's Diatom has it too. */
			/* frameskip=steady (a RUN word no launcher sends now, see
			 * diatom.h): once a frame starts late, exactly every second
			 * frame is drawn, until frames have started on time for half a
			 * second (STEADY_HOLD). The panel then changes at an even 30 a
			 * second while the game is slow, where late draws whatever the
			 * schedule allows, 16.7 and 33.3 ms apart in turn: Mario Kart DS
			 * at a median 41 fps on the Pixel 2, uneven (2026-11-16). The
			 * game's speed is the same either way when, as a DS game's, a
			 * frame left undrawn costs the emulation thread as much as a
			 * drawn one; it can only fall below late's where one undrawn in
			 * two is not enough and late would leave out two. */
			/* A core paced by its sound (paced_by_sound: PPSSPP, a PSP game
			 * under frameskip|PSP|late) has a schedule made of the sound its
			 * turns brought, and a turn whose push waited for room in a full
			 * queue starts the next one past that schedule while the game is
			 * ahead, not behind: against the stub as PPSSPP, two periods a
			 * call at 2 ms, 46% of the frames looked late by the schedule.
			 * So for such a core a frame is late by its work instead: the
			 * time its turns took, less what their sound waited for room,
			 * against the time their sound lasts (sound_debt_us, kept below
			 * with the schedule), the game slower than its own sound. */
			else if (!fast && sn->late_skip && diatom_env_frame_skippable()) {
				const bool behind = sound_paced ? sound_debt_us > frame_us * 0.5
				                                : (double)s0 > next_us + frame_us * 0.5;

				if (sn->late_steady) {
					if (behind) steady_left = STEADY_HOLD;
					if (steady_left > 0) {
						steady_left--;
						shown = !last_shown;
					}
					if (!shown) late_unshown++;
				} else {
					shown = !(behind && late_row < 2);
					if (shown) late_row = 0;
					else { late_row++; late_unshown++; }
				}
			}
			diatom_env_frame_shown(shown);
			last_shown = shown;

			diatom_env_frame_begin();
			g_frame_pic = false;
			g_core->run();
			frames++;
			ran++;
			/* A picture is one the panel gets: FPS is those (emumeter.h). A
			 * frame run undrawn under frameskip=late still hands over one, the
			 * last frame's pixels again (DSperate), and it is not presented
			 * (the present, below), so it is not counted: a DS game that left
			 * out two frames in three read 60 fps (1.1.0). At 1x a turn is
			 * one frame, so this is the present's own test; fast, each frame
			 * of the turn drawn is counted, as the step's FPS always was. */
			if (g_frame_pic && (shown || pace_present_undrawn(g_frame_gpu, fast, sn->late_skip)))
				g_pictures++;
			/* The game ended itself (env.c, RETRO_ENVIRONMENT_SHUTDOWN): no
			 * frame more, and the session ends as a quit does */
			if (diatom_env_core_quit()) break;
			/* The Link Cable held this frame (link_hold): the turn ends
			 * with it, and the pause below takes the hold as a menu's */
			if (g_link_held_us) break;

			/* Immediately after the frame the core produced, and before
			 * anything else can touch memory. This one line is why
			 * achievements belong to the frontend: conditions compare against
			 * the previous frame, so they have to be evaluated once per frame,
			 * here, and not over a socket at 10Hz. Every frame the game runs,
			 * fast or not. */
			diatom_cheevos_frame();

			/* A running average, an eighth new, of each kind. The first one
			 * measured seeds both, so the first fast turn has a figure. */
			cost = (double)(diatom_port_now_us() - s0);
			if (shown) { run_us_shown += cost; run_n_shown++; }
			else       { run_us_unshown += cost; run_n_unshown++; }
			if (shown) shown_us = shown_us > 0.0 ? shown_us + (cost - shown_us) / 8.0 : cost;
			else       unshown_us = unshown_us + (cost - unshown_us) / 8.0;
			if (unshown_us <= 0.0) unshown_us = shown_us;

			if (skips) {
				if (!shown) fast_unshown++;
				if (shown) break;
			} else {
				double spent;

				if (!fast || ran >= speed_half()) break;
				if (sn->limit > 0 && frames >= sn->limit) break;
				/* The turn's periods first, as above: a step the device
				 * cannot reach runs at 1x, never under it */
				if (ran < periods) continue;
				spent = (double)(diatom_port_now_us() - batch_t0);
				if (spent + spent / ran > budget) break;
			}
		}
		step_frames += ran;
		turn_short = fast && ran < speed_half();
		if (fast) step_sleep.turns++;
		if (turn_short) step_sleep.short_turns++;
		{
			const uint64_t t = diatom_port_now_us();
			const uint64_t run_us = t - t_start > paused_us ? t - t_start - paused_us : 0;
			const bool closed = emumeter_turn(&em, frames,
			                                  __atomic_load_n(&g_sound_made, __ATOMIC_RELAXED),
			                                  g_pictures, run_us);

			diatom_now_turn(t, emumeter_frames(&em, frames), run_us,
			                g_speed_ix == SPEED_MAX_IX ? 0.0 : speed_half() / 2.0,
			                diatom_audio_dropped());
			if (card_due && t - t_start > paused_us && t - t_start - paused_us >= card_after) {
				card_due = false;
				if (diatom_hw_active()) card_later = true;
				else card_frame(sn->card, false);
			}
			hud_turn(&em, closed);
		}

		if (fast) {
			/* Silence for the time since the last, on the wall clock, so the
			 * queue holds its target and the rate control never sees fast
			 * forward: a turn is two refreshes when the step is reached, less
			 * when the core runs flat out under it (the pacing below). At the
			 * rate the resampler is using, which is not always the announced
			 * one. The first fast turn, and one after a long gap (the menu),
			 * stand for the two refreshes. */
			static const int16_t quiet[2 * 4096];
			const uint64_t t = diatom_port_now_us();
			double us = fast_sound_t ? (double)(t - fast_sound_t) : periods * frame_us;
			size_t n;

			if (us > periods * frame_us * 2.0) us = periods * frame_us;
			n = (size_t)(us * audio_rate / 1000000.0);
			if (n > 4096) n = 4096;
			fast_sound_t = t;
			diatom_audio_push(quiet, n);
			fast_frames += ran;
		} else {
			fast_sound_t = 0;
		}

		/* The rect was locked at load and never moved. That is right when the
		 * load-time geometry is the mode the game runs in and the change is an
		 * excursion - SNES and PC Engine hires - and wrong when the load-time
		 * value is a boot artifact.
		 *
		 * Measured 2026-08-26 with envlog, a probe, over 3600 frames:
		 *
		 *   genesis_plus_gx  Herzog Zwei       256x192 for 29 frames, then
		 *                                      320x224 for the other 3571
		 *                    Phantasy Star IV  256x192 for ONE frame
		 *   snes9x2010       four games        256x224 for all 3600
		 *   mednafen_pce_fast three games      256x243 for all 3600
		 *
		 * So the discriminator is not what changed, it is whether what we
		 * locked onto ever really held: relock only if the geometry we are
		 * displaying turned out to be transient. Genesis corrects itself
		 * within half a second, during the boot logo. A hires menu opened
		 * minutes in does not qualify and the rect stays put, which is the
		 * behavior locking the rect exists to protect. */
		if (diatom_env_geometry_changed()) {
			int nw, nh;
			double na;

			geom_changes++;
			if (frames - locked_at < SETTLE_FRAMES &&
			    diatom_env_new_geometry(&nw, &nh, &na) &&
			    (nw != g_base_w || nh != g_base_h)) {
				printf("diatom: geometry settled %dx%d -> %dx%d "
				       "at frame %ld\n",
				       g_base_w, g_base_h, nw, nh, frames);
				/* Reprinted in the SAME format as the load-time
				 * line so anything parsing that format sees the
				 * mode the game actually runs in by taking the
				 * last one. The core facts script took the first and
				 * recorded Genesis as 256x192 at 1.5238 - twenty-
				 * nine frames of boot - which a display
				 * table was then computed from. */
				printf("diatom: %dx%d (max %ux%u) aspect %.4f, "
				       "%.4f fps, %.0f Hz -> %d Hz\n",
				       nw, nh, av.geometry.max_width,
				       av.geometry.max_height, na,
				       av.timing.fps, av.timing.sample_rate,
				       g_caps.audio_rate);
				g_base_w      = nw;
				g_base_h      = nh;
				g_base_aspect = na;
				apply_display(g_mode, g_filter);
				locked_at = frames;
			}
		}

		/* Nothing over the launcher's screen once it ended the game in a
		 * hold (link_hold) */
		if (!g_link_hold_stop) {
			uint64_t p0 = diatom_port_now_us();
			/* A frame run undrawn is not presented: its pixels are the last
			 * drawn frame's, already on the panel, and presenting them again
			 * would spend on the upload what skipping saved. Unless it is a
			 * GPU frame at 1x under frameskip=late, drawn ahead by a core on
			 * a thread of its own (pace.h, pace_present_undrawn). */
			present_frame(g_frame_fresh &&
			              (last_shown || pace_present_undrawn(g_frame_gpu, fast, sn->late_skip)));
			t_shown = diatom_port_now_us();
			g_present_us += t_shown - p0;
			g_present_frames++;
		}

		diatom_save_tick();
		/* A quick save's write or a quick load's read that finished on its
		 * thread: said, and a load handed to the core, between two frames */
		bg_report(false, true);

		if (diatom_proto_active()) {
			diatom_msg m;
			switch (diatom_proto_poll(&m, 0, true)) {
			case DIATOM_MSG_STOP: stop = true; break;
			case DIATOM_MSG_QUIT: stop = true; g_quit_requested = true; break;
			/* Consumed at the top of the next frame, beside the MENU press it
			 * stands in for - not here, because the menu takes the display and
			 * this is the middle of a frame that has already been presented. */
			case DIATOM_MSG_PAUSE: g_pause_requested = true; break;
			case DIATOM_MSG_SETIDLE:
				g_idle_after_ms = (unsigned)(m.count > 0 ? m.count : 0);
				g_idle_since_us = diatom_port_now_us();
				g_idle_said = false;
				break;
			/* HANGUP is deliberately not a stop. Diatom is a separate process
			 * so a launcher that died cannot take a running game with it. */
			default: game_msg(&m); break;
			}
		}

		/* The level keys, stepped here from what the port reports, before the
		 * tick that reports a move and the MENU chord check that reads one. */
		diatom_levels_frame();
		levels_tick();
		audio_tick();

		/* The pad, and Diatom's own keys pressed at any poll since the last
		 * turn: MENU, the stick's turn and the DS's screens act on a press
		 * edge read here once a turn, and a slow game's turn is long - a
		 * Saturn game at 10 fps lost an 80 ms MENU (2026-11-20), down and
		 * up again between two polls. Such a key is held for this turn and
		 * let go at the next, a press and a release a turn apart, as a short
		 * real one is; a key held is as it was. The core never sees these
		 * (MENU is never its button; the others are suppressed below), so
		 * the game's buttons are still as libretro polls them. Not Stick
		 * While Held's: a hold over in a moment holds nothing. */
		buttons = diatom_env_input_state();
		{
			uint32_t own = DIATOM_BIT(DIATOM_BTN_MENU) | diatom_input_stick_keys(NULL);

			if (g_dual) own |= scr_own_keys(false);
			buttons |= diatom_env_pressed() & own;
		}
		/* Player 2's presses keep the game awake too: in a game played in
		 * turns, player 1 touches nothing for all of player 2's */
		idle_note_input(buttons != 0 || diatom_env_p2_pad() != 0 ||
		                diatom_port_input_sticks_pushed());

		/* Latched at whichever entry point began these frames - game start or
		 * menu resume - and narrowed here: a button the player has genuinely
		 * let go of becomes the game's again on its next real press. Tested
		 * against the raw pad state, so a button that is suppressed but still
		 * physically down stays latched. */
		held_at_entry &= buttons;

		/* SELECT's chords (chord.h): SELECT+R1 saves to the quick slot,
		 * SELECT+L1 loads from it, SELECT+R2 steps the speed up and
		 * SELECT+L2 down, and Fast Forward turns 1x into its speed and any
		 * fast step into 1x. Judged at the core's polls (sel_poll) and acted on
		 * here, once a turn, before the DS's L2 and R2 below, so a shoulder
		 * a chord took does not also switch a screen. */
		{
			unsigned acts = g_sel_acts;
			int step = ((acts >> CHORD_FASTER) & 1) - ((acts >> CHORD_SLOWER) & 1);
			const int ffwd_set = g_ffwd_set;

			g_sel_acts = 0;
			sel_took = g_sel_took;
			g_sel_took = 0;
			shot_poll();
			if (acts & (1u << CHORD_SAVE)) quick_ask("save");
			if (acts & (1u << CHORD_LOAD)) quick_ask("load");
			/* The five a player gives keys (chord.h): the screenshot here;
			 * the next shader and display mode are the launcher's to
			 * step, keep and send back; Reset Game and Quit pause as MENU
			 * does, for the launcher to ask or to stop */
			if (acts & (1u << CHORD_SHOT)) shot_take();
			if ((acts & (1u << CHORD_SHADER)) && diatom_proto_connected())
				diatom_proto_send("HOTKEY\tkey=shader");
			if ((acts & (1u << CHORD_DISPLAY)) && diatom_proto_connected())
				diatom_proto_send("HOTKEY\tkey=display");
			if ((acts & ((1u << CHORD_RESET) | (1u << CHORD_QUIT))) && diatom_proto_active()) {
				snprintf(g_pause_for, sizeof g_pause_for, "%s",
				         (acts & (1u << CHORD_QUIT)) ? "quit" : "reset");
				g_pause_requested = true;
			}
			g_ffwd_set = -1;
			if ((acts & ((1u << CHORD_FASTER) | (1u << CHORD_SLOWER) | (1u << CHORD_FFWD))) ||
			    ffwd_set >= 0) {
				int to = g_speed_ix + step;

				/* One press each way, as RetroArch's toggle: from 1x to
				 * the speed it is given, from any fast step (one SELECT+R2
				 * reached too) back to 1x. Over a step in the same turn. */
				if (acts & (1u << CHORD_FFWD)) to = g_speed_ix > 0 ? 0 : g_ff_ix;
				/* The launcher's FN switch, over both: Fast Forward's speed
				 * while it is on, 1x as it goes off (SETFFWD) */
				if (ffwd_set >= 0) to = ffwd_set ? g_ff_ix : 0;
				if (to < 0) to = 0;
				if (to >= SPEED_STEPS) to = SPEED_STEPS - 1;
				if (to != g_speed_ix) {
					step_report(speed_half(), step_frames, step_us,
					            diatom_port_now_us() - step_t0,
					            paused_us - step_pause0, frame_us,
					            diatom_audio_dropped() - step_drop0, &step_sleep);
					g_speed_ix = to;
					{
						char x[8];

						speed_said(speed_half(), x, sizeof x);
						printf("diatom: speed %s%s\n", x, g_speed_ix == SPEED_MAX_IX ? "" : "x");
					}
					fflush(stdout);
					step_frames = 0;
					step_us = 0.0;
					memset(&step_sleep, 0, sizeof step_sleep);
					step_t0 = diatom_port_now_us();
					step_pause0 = paused_us;
					step_drop0 = diatom_audio_dropped();
				}
				/* At an end as well: the press is answered on screen */
				speed_emit();
			}
		}

		/* A game with two screens, a DS game: its buttons are screens.h's
		 * (THE BUTTONS). L1 and R1 are the DS's shoulders. L2 brings the
		 * other screen in front, R2 turns stylus mode on and off, and while
		 * it is on the d-pad moves the cursor and A is the stylus on the
		 * screen. L2 and R2 under MENU are left to MENU's chords, and under
		 * SELECT to its (sel_took). MENU+L1
		 * switched the screens too, from before L2 did; it went on
		 * 2026-11-06, L2 alone being the one way, and L1 under MENU
		 * was the DS's own L again until MENU's chords (mchord) took it
		 * for the screenshot, where the launcher gives them. The pointer
		 * goes to the core on its next frame. */
		{
			uint32_t sty_mask = 0;

			if (g_dual) {
				uint32_t down = buttons & ~prev_buttons & ~sel_took;
				uint32_t lent = scr_own_keys(true) & ~scr_own_keys(false);
				bool was = sty_on();

				bool menu = (buttons & DIATOM_BIT(DIATOM_BTN_MENU)) != 0;

				if ((down & DIATOM_BIT(DIATOM_BTN_L2)) && !menu)
					screens_switch();
				if ((down & DIATOM_BIT(DIATOM_BTN_R2)) && !menu)
					stylus_set(!sty_on());
				/* Lent and given back mid-press: a d-pad direction or A
				 * held as the stylus comes on moves and touches nothing
				 * until pressed again, and one held as it goes off reaches
				 * the game on its next press, as a button held into a
				 * resume does. */
				if (!was && sty_on()) sty_wait = buttons & lent;
				if (was && !sty_on()) held_at_entry |= buttons & lent;
				sty_wait &= buttons;
				sty_mask = scr_own_keys(sty_on());
				if (sty_on()) {
					uint32_t b = buttons & ~sty_wait;
					unsigned dirs =
					    (b & DIATOM_BIT(DIATOM_BTN_UP)    ? STY_UP    : 0) |
					    (b & DIATOM_BIT(DIATOM_BTN_DOWN)  ? STY_DOWN  : 0) |
					    (b & DIATOM_BIT(DIATOM_BTN_LEFT)  ? STY_LEFT  : 0) |
					    (b & DIATOM_BIT(DIATOM_BTN_RIGHT) ? STY_RIGHT : 0);

					sty_frame(dirs, (b & DIATOM_BIT(DIATOM_BTN_A)) != 0);
				}
				{
					int16_t px, py;
					bool pd = sty_pointer(&px, &py);

					diatom_env_pointer(pd, px, py);
				}
			}

			/* The buttons the map gives the stick (`r2:stick`, the PSP's
			 * R2 by default, which the PSP has no button for; `l2:stickhold`):
			 * a press of Stick On/Off turns the d-pad into the stick and
			 * back, and while Stick While Held is held it is on its other
			 * side; neither reaches the core. Under MENU a button is MENU's;
			 * under SELECT, a hotkey's (sel_took), and one a chord took
			 * starts no hold until it is let go. */
			{
				uint32_t hold, tog = diatom_input_stick_keys(&hold);

				if (tog | hold) {
					const bool menu = (buttons & DIATOM_BIT(DIATOM_BTN_MENU)) != 0;
					uint32_t down = buttons & ~prev_buttons & ~sel_took;

					if ((down & tog) && !menu)
						stick_emit(diatom_input_stick_flip());
					if ((down & hold) && !menu) stick_hold |= down & hold;
					stick_hold &= buttons;
					diatom_input_stick_hold(stick_hold != 0);
					sty_mask |= tog | hold;
				} else {
					stick_hold = 0;
				}
			}

			/* The single writer. Every reason to hide a button from the core
			 * is composed here, so no reason can clear another. */
			diatom_env_suppress(held_at_entry | sty_mask);
		}

		/* MENU is a modifier too, so it is armed by its press and acts on
		 * its RELEASE. MENU+R1 stepped the speed until 2026-11-07, when
		 * SELECT+R2 and SELECT+L2 took it (chord.h); R1 under MENU is the
		 * game's again, as L1 under it is since the DS's screens left it. */
		{
			uint32_t pressed = buttons & ~prev_buttons;

			if (pressed & DIATOM_BIT(DIATOM_BTN_MENU)) {
				menu_armed = true;
				menu_chorded = false;
			}
			/* A level that moves while MENU is held made MENU a modifier
			 * too: the Pixel 2's brightness is MENU plus the volume keys,
			 * and letting go of MENU afterwards must not open the menu.
			 * Read every frame so `levels_moved` stays current. */
			if (levels_moved() && (buttons & DIATOM_BIT(DIATOM_BTN_MENU)))
				menu_chorded = true;
			/* MENU+START held, the way Home (home_pill): Home's, and
			 * MENU opens nothing as it is let go */
			if (g_home && (buttons & DIATOM_BIT(DIATOM_BTN_MENU))) menu_chorded = true;
		}

		/* MENU's chords (chord.h, mchord), judged at the core's polls and
		 * acted on here, after MENU's own press, so one made in the turn
		 * MENU went down still leaves MENU opening nothing: the screenshot
		 * as SELECT's (shot_take: its notice, its shutter), and the lock,
		 * a pause as MENU's, for the launcher to lock the handheld over
		 * the game and resume it (PAUSED for=lock) */
		{
			const unsigned mc = g_mc_acts;

			g_mc_acts = 0;
			if (mc) {
				menu_chorded = true;
				if (mc & (1u << MCHORD_SHOT)) shot_take();
				if ((mc & (1u << MCHORD_LOCK)) && diatom_proto_active()) {
					snprintf(g_pause_for, sizeof g_pause_for, "%s", "lock");
					g_pause_requested = true;
				}
			}
		}

		/* MENU is Diatom's own key and the ports no longer act on it, because
		 * what it means is host policy: standalone it ends the session, under
		 * the launcher it opens the launcher's menu. On release, and only for a
		 * press this loop saw, unless that press became a chord: a MENU still
		 * held when a menu resumes the game was not pressed here. */
		if (g_link_held_us ||
		    (menu_armed && !menu_chorded &&
		     ((prev_buttons & ~buttons) & DIATOM_BIT(DIATOM_BTN_MENU))) ||
		    take_pause_request()) {
			menu_armed = false;
			if (!diatom_proto_active()) {
				stop = true;
			} else {
				uint64_t pause_t0 = diatom_port_now_us();
				bool resumed;

				/* The menu is the launcher's, at the governor's clock and
				 * under no ceiling; a fast game takes the top one back on
				 * its next turn, and a game at 1x its ceiling here. */
				if (g_link_held_us) {
					/* The Link Cable's hold was this pause, inside the
					 * frame (link_hold): its time and how it ended */
					pause_t0 -= g_link_held_us;
					resumed = !g_link_hold_stop;
					g_link_held_us = 0;
				} else {
					diatom_port_fast_clock(false, false);
					diatom_port_power(DIATOM_POWER_FULL);
					if (card_later) {
						card_later = false;
						card_frame(sn->card, false);
					}
					resumed = menu_pause(sn);
				}
				diatom_port_power(power_fast ? DIATOM_POWER_FULL : g_power_level);
				g_power_calm_us = diatom_port_now_us() + 1000000;
				power_drops = diatom_audio_dropped();
				/* The menu's own frames are not the game's */
				fw.seen = diatom_port_refreshes_missed();
				g_paused_preview = NULL;

				/* The summary line divides frames by wall clock, and an open
				 * menu produces no frames, so without this a long menu reads
				 * as the core having run slow. Measured on device: "364
				 * frames in 25.20s = 14.44 fps" was six seconds of play and
				 * nineteen of menu. Pacing already rebases next_us below for
				 * the same reason; the summary was simply never told. */
				paused_us += diatom_port_now_us() - pause_t0;

				if (!resumed) {
					stop = true;
				} else {
					/* The clock ran on while the menu was open. Without this the
					 * loop believes it is thousands of frames late and spends the
					 * next second catching up. */
					next_us = (double)diatom_port_now_us();
					g_turn_sound = 0;
					sound_debt_us = 0.0;
					{
						/* The window's clock restarts where the game's now is
						 * (the menu's time is in paused_us), and the sound a
						 * core's thread made meanwhile is not the game's */
						const uint64_t tn = (uint64_t)next_us;

						emumeter_rebase(&em, frames,
						                __atomic_load_n(&g_sound_made, __ATOMIC_RELAXED),
						                g_pictures,
						                tn - t_start > paused_us ? tn - t_start - paused_us : 0);
					}

					/* And the device played the sound buffer out meanwhile, so
					 * it is filled back to target before the first frame. */
					diatom_audio_prime();

					/* Re-read input and treat it as already-seen, so a key still
					 * held is not a fresh press.
					 *
					 * Clearing prev_buttons instead looks equivalent and is not:
					 * a finger can still be on a key when the launcher resumes,
					 * and the next frame reads that as a fresh press. Measured
					 * with a human 2026-08-25, when the menu opened on MENU's
					 * press - one press produced two menus. On release now, a
					 * MENU held across the resume would otherwise arm, and open
					 * the menu again when let go. */
					diatom_env_input_poll();
					prev_buttons = diatom_env_input_state();
					(void)diatom_env_pressed();
					menu_armed = false;

					/* Resuming fast is the one moment the speed could surprise,
					 * so it is said again. At 1x there is nothing to say. */
					if (g_speed_ix > 0) speed_emit();

					/* prev_buttons covers everything edge-triggered, which is
					 * every consumer except the one that matters: the core reads
					 * the LEVEL, in cb_input_state. So choosing Continue with A
					 * put an A into the game - a stray jump on every dismissal.
					 *
					 * menu_pause blocks in proto_poll and never polls the pad, so
					 * the whole menu session's events queue up and land in one
					 * drain here. Nothing in that batch was aimed at the game.
					 *
					 * Suppressed until RELEASE rather than until the next press,
					 * and deliberately not narrowed to buttons that went down
					 * while paused. That narrowing looks more precise and has a
					 * hole: release A during the menu, press it again to choose
					 * Continue, and it was held before the menu too, so it would
					 * not be caught. Holding a direction across a menu is the cost,
					 * and it self-corrects on the next press.
					 *
					 * Set here as well as at the top of the loop because `continue`
					 * goes straight to retro_run - recording the latch without
					 * applying it would leak the button on exactly the frame this
					 * exists to protect. */
					held_at_entry = prev_buttons;
					/* A SELECT the menu was opened over is no chord or tap
					 * of this game's: it is held_at_entry's until let go */
					sel_reset(prev_buttons);
					sel_took = 0;
					diatom_env_suppress(held_at_entry |
					                    (g_dual ? scr_own_keys(sty_on()) : 0));
					continue;
				}
			}
		}
		prev_buttons = buttons;

		{
			size_t q = diatom_port_audio_queued();
			if (q < q_min) q_min = q;
			if (q > q_max) q_max = q;
		}
		diatom_audio_sync();

		if (sound_paced && !fast && g_turn_sound) {
			double us = (double)g_turn_sound * 1000000.0 / audio_rate;

			/* The work's lateness, for frameskip=late (above): what this turn
			 * took, less its sound's wait for room, past what its sound
			 * lasts, carried; never below nothing (time spare is not banked)
			 * and never more than four frames, the schedule's own stall rule */
			{
				const double busy = (double)(diatom_port_now_us() - batch_t0) -
				                    (double)(diatom_audio_held_us() - held_us0);

				sound_debt_us += busy - us;
				if (sound_debt_us < 0.0) sound_debt_us = 0.0;
				if (sound_debt_us > frame_us * 4.0) sound_debt_us = frame_us * 4.0;
			}
			next_us += us < frame_us * 4.0 ? us : frame_us * 4.0;
			/* A turn whose sound waited for room (audio.c, HOLD) left the
			 * queue full: the next one waits until it is back at its
			 * target, so the sound is no later than before the burst, where
			 * rate control alone would take seconds to bring it down */
			if (diatom_audio_held_pushes() != held0 && audio_cap > 0 && g_caps.audio_rate > 0) {
				const double q = (double)diatom_port_audio_queued(), target = audio_cap / 2.0;
				const double back = (double)diatom_port_now_us() +
				                    (q > target ? (q - target) * 1e6 / g_caps.audio_rate : 0);

				if (next_us < back) next_us = back;
			}
		} else if (fast) {
			/* The time the turn's frames stand for at the step, not the two
			 * refreshes the turn is drawn in: a core that ran the step's
			 * frames sleeps to the turn's end as before, and one that could
			 * not runs its next turn at once, flat out, where it slept
			 * before. Pokemon Black on the Pixel 2, at 11 to 12 ms a frame,
			 * fitted 2 frames in a turn and went 1.0x at every step past
			 * 1.5x, the emulation thread idle a fifth of the time
			 * (2026-11-16); flat out it is 1/12 ms, 1.39x. Never over the
			 * step for long: one turn of debt at most (below). */
			next_us += frame_us * 2.0 * ran / speed_half();
			/* Max holds to no step: the next turn at once, no debt kept
			 * and none given up, since there is no schedule to be behind */
			if (g_speed_ix == SPEED_MAX_IX) next_us = (double)diatom_port_now_us();
		} else {
			next_us += frame_us * periods;
			/* Locked (src/pace.h): the measured refresh as the period, and
			 * the next frame handed over half a refresh from the boundary,
			 * where a millisecond's noise cannot carry it across - only from
			 * a turn on time, whose start was the schedule's */
			if (lock > 0 && t_shown >= batch_t0 && (double)diatom_port_now_us() < next_us) {
				uint64_t vb;
				double per;

				if (diatom_port_vblank(&vb, &per)) {
					frame_us = per;
					next_us += pace_phase_step((double)t_shown, (double)vb, per, per / 2,
					                           PACE_PHASE_GAIN, per * PACE_PHASE_MAX_FRAC);
				}
			}
		}
		g_turn_sound = 0;
		now = diatom_port_now_us();

		if (next_us > (double)now) {
			double d = next_us - (double)now;

			diatom_port_sleep_us(d);
			step_sleep.us += d;
			if (turn_short) step_sleep.short_us += d;
		} else if (fast) {
			/* Behind, fast. One turn of debt is kept, so a turn that ran
			 * over (a busy moment) is repaid by the next and a core that
			 * reaches the step holds it; no more, so a core short of the step
			 * runs flat out and never sprints past the step later to repay
			 * a slow stretch. */
			if ((double)now - next_us > frame_us * periods) {
					step_sleep.lost_us += (double)now - next_us - frame_us * periods;
					next_us = (double)now - frame_us * periods;
				}
		} else {
			/* Behind at 1x (pace.h). The debt is kept and the next turns
			 * repay it, unless it is more than four frames: something stalled
			 * - the scheduler, a page fault, a slow core - and trying to catch
			 * up would just run fast for a while, which looks worse than
			 * dropping the debt. And only as deep as the sound queue: the
			 * rest is time the device already played silence for, and
			 * repaying it overfilled the queue, the newest sound refused.
			 * Both counted, because a loop that resyncs often is a loop that
			 * is lying about its frame rate. */
			const double depth_us = audio_cap > 0 && g_caps.audio_rate > 0
			                      ? pace_depth_frames(audio_cap) * 1e6 / g_caps.audio_rate
			                      : 0.0;
			double keep_us;

			switch (pace_when_late((double)now - next_us, frame_us, depth_us, &keep_us)) {
			case PACE_RESYNC:
				next_us = (double)now;
				resyncs++;
				if (g_speed_ix == 0) power_trouble("a stall", now);
				break;
			case PACE_CAUGHT_UP:
				next_us = (double)now - keep_us;
				caught_up++;
				break;
			case PACE_KEEP:
				break;
			}
		}
		{
			const double turn_us = (double)(diatom_port_now_us() - batch_t0);

			step_us += turn_us;
			if (fast) fast_us += turn_us;
		}
	}

	/* Read the clock before the capture: converting and writing a full-screen
	 * BMP costs hundreds of milliseconds, and it happens after the last frame.
	 * Measured on the Brick: leaving it inside the timed span understated a
	 * perfectly paced 59.73fps loop as 58.1 - a measurement bug wearing the
	 * costume of a pacing bug. */
	if (g_terminate)
		printf("diatom: terminated by signal; saving\n");
	if (diatom_env_core_quit())
		printf("diatom: the game ended itself (RETRO_ENVIRONMENT_SHUTDOWN); saving\n");
	/* The game is over, and a rumble it had going stops now rather than
	 * after the saves below, which can take a second: a power press ends a
	 * game this way and the device powers off after them (the core's stop
	 * resets the hold). */
	diatom_rumble_hold(true);
	diatom_audio_hold(false);
	diatom_port_fast_clock(false, false);
	diatom_port_power(DIATOM_POWER_FULL);
	/* And player 2's file goes now, before EXIT, so it is gone by the time
	 * the launcher hears the game end (player2.h) */
	p2_set(false, 0, 0);
	/* Same Buttons is this play's alone */
	diatom_input_set_same(false);

	/* A quick save still on its thread is finished and said before EXIT; a
	 * quick load is not handed to a game that is over. */
	bg_report(true, false);
	diatom_env_poll_hook(NULL);
	diatom_env_link_hold(NULL);
	g_hold_sn = NULL;
	g_link_hold_stop = false;

	/* Both paths, and in this order: the game's own save first, because losing
	 * it is a defect, then the state, which is a convenience. */
	diatom_save_shutdown();
	if (sn->state_exit) diatom_state_save(g_core, sn->state_exit);
	if (card_later) card_frame(sn->card, true);

	/* The frame the player was looking at, for the launcher's card - written
	 * with the exit state so a card that shows a preview always has a state
	 * to resume, and announced before EXIT so it is on disk before the
	 * launcher redraws. */
	if (sn->preview && write_preview(sn->preview))
		diatom_proto_send("PREVIEW\tpath=%s", sn->preview);

	if (fast_frames)
		step_report(speed_half(), step_frames, step_us,
		            diatom_port_now_us() - step_t0,
		            paused_us - step_pause0, frame_us,
		            diatom_audio_dropped() - step_drop0, &step_sleep);

	{
		uint64_t t_end = diatom_port_now_us();

		if (sn->shot)
			printf("diatom: capture %s: %s\n", sn->shot,
			       diatom_port_capture(sn->shot) ? "ok" : "FAILED");

		uint64_t span = t_end - t_start;
		double fast_secs = fast_us / 1000000.0;
		double secs = (span > paused_us ? span - paused_us : 0) / 1000000.0 - fast_secs;
		long   paced = frames - fast_frames;

		if (secs < 0) secs = 0;
		printf("diatom: %ld frames in %.2fs = %.2f fps (target %.4f)\n",
		       paced, secs, secs > 0 ? paced / secs : 0.0, lock > 0 ? 1e6 / frame_us : av.timing.fps);
		if (lock > 0)
			printf("diatom: locked to the display: its refresh measured at %.4f Hz, the core's own %.4f fps\n",
			       1e6 / frame_us, av.timing.fps);
		/* Fast forward is kept out of the rate, as the menu is, and said. */
		if (fast_frames)
			printf("diatom: %ld more frames fast over %.2fs = %.2fx, "
			       "excluded from the rate above\n",
			       fast_frames, fast_secs,
			       fast_secs > 0 ? fast_frames / fast_secs / av.timing.fps : 0.0);
		if (run_n_shown)
			printf("diatom: the core took %.2f ms a drawn frame on average "
			       "(%.0f fps if unpaced)\n",
			       run_us_shown / run_n_shown / 1000.0,
			       1000000.0 / (run_us_shown / run_n_shown));
		if (run_n_unshown)
			printf("diatom: and %.2f ms a frame run undrawn, over %ld\n",
			       run_us_unshown / run_n_unshown / 1000.0, run_n_unshown);
		if (late_unshown)
			printf("diatom: %ld frame(s) ran late at 1x and were left undrawn "
			       "(frameskip=%s), %.1f%% of them\n", late_unshown,
			       sn->late_steady ? "steady" : "late",
			       paced ? late_unshown * 100.0 / paced : 0.0);
		if (fast_unshown)
			printf("diatom: %ld of them run unshown, the core told to skip drawing them; "
			       "a frame %.1f ms shown, %.1f ms unshown\n",
			       fast_unshown, shown_us / 1000.0, unshown_us / 1000.0);
		/* Stated rather than silently subtracted, so the line cannot be read
		 * as wall clock by anyone who does not know it is not. */
		if (paused_us)
			printf("diatom: %.2fs paused, excluded from the rate above\n",
			       paused_us / 1000000.0);
		printf("diatom: %ld geometry change(s), last rect %dx%d at %d,%d\n",
		       geom_changes, g_dst.w, g_dst.h, g_dst.x, g_dst.y);
		printf("diatom: %ld resync(s)\n", resyncs);
		if (diatom_port_refreshes_missed() != missed0 || held)
			printf("diatom: %u refresh(es) missed with the frame ready%s\n",
			       diatom_port_refreshes_missed() - missed0,
			       held ? "; the CPU and the GPU held at their tops" : "");
		printf("diatom: %ld debt(s) cut to the sound queue's depth\n", caught_up);
		if (g_present_frames)
			printf("diatom: present avg %.2f ms over %ld frames\n",
			       (double)g_present_us / (double)g_present_frames / 1000.0,
			       g_present_frames);
		if (g_border_made)
			printf("diatom: border blur made %ld time(s), %.2f ms each on average\n",
			       g_border_made, (double)g_border_us / (double)g_border_made / 1000.0);
		printf("diatom: audio dropped %llu frame(s)\n",
		       (unsigned long long)diatom_audio_dropped());
		if (diatom_audio_held_pushes())
			printf("diatom: audio waited %.1f s for room, over %llu push(es)\n",
			       diatom_audio_held_us() / 1e6, (unsigned long long)diatom_audio_held_pushes());
		printf("diatom: audio IN  peak %d rms %.0f, %llu of %llu non-zero\n",
		       diatom_audio_in_peak(), diatom_audio_in_rms(),
		       (unsigned long long)diatom_audio_in_nonzero(),
		       (unsigned long long)diatom_audio_in_samples());
		printf("diatom: audio OUT peak %d rms %.0f (%.1f%% fs), "
		       "%llu of %llu samples non-zero\n",
		       diatom_audio_peak(), diatom_audio_rms(), diatom_audio_peak() * 100.0 / 32767.0,
		       (unsigned long long)diatom_audio_nonzero(),
		       (unsigned long long)diatom_audio_samples());
		printf("diatom: audio quiet for %llu frame(s), fades included\n",
		       (unsigned long long)diatom_audio_quiet_frames());
		printf("diatom: audio queued min %zu max %zu final %zu, target %d, capacity %d\n",
		       q_min == (size_t)-1 ? 0 : q_min, q_max,
		       diatom_port_audio_queued(),
		       g_caps.audio_buffer_frames / 2, g_caps.audio_buffer_frames);
		printf("diatom: rate control drift %+.3f%% (max %+.3f%%)\n",
		       diatom_audio_ratio_drift() * 100.0, 0.5);
		diatom_env_core_log_summary();
	}

	diatom_core_stop(g_core);
	/* No dlclose here: only the core that runs one game per load is
	 * unloaded, by diatom_core_stop itself (core.c). */

	/* Stop presenting BEFORE saying so. The launcher begins drawing the moment
	 * it reads EXIT, and until this call returned the flip thread could still
	 * have a pan in flight - two processes driving one framebuffer, which
	 * measured from the launcher side as a boundary sweeping down the panel
	 * over several frames. Not a wedge, because the window is milliseconds,
	 * but the contract below is only true once this has returned.
	 *
	 * BLANK, and the asymmetry with the pause above is the whole point. This
	 * park replaces whatever is on glass, and at an exit that is often the
	 * launcher's own in-game menu - the player quit from it. Parking the last
	 * frame there showed a bare game frame, without the menu, for the few tens
	 * of milliseconds before the shelf faded up: a flash on quit and never on
	 * opening the menu, which is exactly the asymmetry that identified it. The
	 * launcher fades up from black, so black is the state it is about to
	 * assume anyway. */
	diatom_port_present_stop(DIATOM_PARK_BLANK);
	/* The next game is one screen until it says otherwise; the planes go
	 * now, so nothing presented between games is cut in two. */
	g_dual = false;
	g_nplanes = 0;
	diatom_port_planes(NULL, 0);
	sty_reset(0, 0);
	diatom_env_pointer(false, 0, 0);

	/* The game ran and stopped, which is EXIT rather than ERROR whatever the
	 * reason. The launcher may take the display back now.
	 *
	 * Always `user`, and that is not a placeholder. Every way of arriving here
	 * is someone deciding to stop: STOP or QUIT from the launcher, MENU when
	 * standalone, a closed window, or SIGTERM - which on the Brick is the power
	 * button, so still the player. The other two reasons the protocol lists are
	 * produced elsewhere: `crash` by the handler above, since a crash never
	 * reaches this line, and `error` by nothing yet - there is no post-RUNNING
	 * failure Diatom can currently detect that is not a crash. */
	diatom_proto_send("EXIT\treason=user");
	return 0;
}

/* The phase belongs out here, not inside, so that an early return added later
 * cannot forget to clear it and leave the crash handler reporting on a game
 * that is no longer in flight. There are six such returns already. */
static int run_session(const diatom_session *sn)
{
	int rc;

	g_phase = PHASE_LOADING;
	/* Off for every game until the launcher asks (player2.h) */
	p2_set(false, 0, 0);
	diatom_input_set_same(false);
	rc = run_session_inner(sn);
	diatom_now_end();
	/* The game is unloaded and the launcher has its EXIT: what the game
	 * freed goes back to the system (heap.h) */
	diatom_heap_release();
	g_phase = PHASE_IDLE;
	return rc;
}

int main(int argc, char **argv)
{
	const char *core_path = NULL, *rom_path = NULL, *shot_path = NULL;

	g_host_thread = pthread_self();
	diatom_thname_keep();
	/* Stretch by default, judged on the panel. A handheld's screen
	 * is its whole interface, and full use of it beat both the letterbox and
	 * the crop. nearest because sharp earned nothing visible at these factors
	 * and is the only thing that has made this loop miss a frame. */
	const char *display = "stretch", *filter = "nearest";
	const char *state_load = NULL, *state_exit = NULL, *firmware = NULL, *tap = NULL;
	/* --saves: the game's battery save's folder, as RUN saves= gives it */
	const char *saves_dir = NULL;
	const char *preview_path = NULL, *cheevos_path = NULL, *card_path = NULL;
	const char *sock = getenv("DIATOM_SOCKET");
	const char *cores_dir = NULL;
	const char *channels = "stereo";
	bool list_options = false, stylus = false;
	const char *frameskip = "";
	const char *power = "";
	const char *pace = "";
	unsigned controller = 0;
	bool dpad_stick = false;
	int  stick_toggle = 0;
	bool stick_plain = false;
	bool stick_pad = false;
	bool lstick_dpad = false;
	int screens = 1;
	diatom_filter start_filter;
	int  start_strength = 100;
	long limit = 0;
	int i, start_mode = -1, console = 0;

	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--core") && i + 1 < argc) core_path = argv[++i];
		else if (!strcmp(argv[i], "--rom") && i + 1 < argc) rom_path = argv[++i];
		else if (!strcmp(argv[i], "--system") && i + 1 < argc) g_policy.system_dir = argv[++i];
		else if (!strcmp(argv[i], "--save") && i + 1 < argc) g_policy.save_dir = argv[++i];
		else if (!strcmp(argv[i], "--saves") && i + 1 < argc) saves_dir = argv[++i];
		else if (!strcmp(argv[i], "--language") && i + 1 < argc)
			g_policy.language = language_from_code(argv[++i]);
		else if (!strcmp(argv[i], "--frames") && i + 1 < argc) limit = strtol(argv[++i], NULL, 10);
		else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot_path = argv[++i];
		else if (!strcmp(argv[i], "--border") && i + 1 < argc) g_border_arg = argv[++i];
		else if (!strcmp(argv[i], "--border-rect") && i + 1 < argc) g_border_rect_arg = argv[++i];
		else if (!strcmp(argv[i], "--display") && i + 1 < argc) display = argv[++i];
		else if (!strcmp(argv[i], "--filter") && i + 1 < argc) filter = argv[++i];
		else if (!strcmp(argv[i], "--strength") && i + 1 < argc) {
			char *end;
			long v = strtol(argv[++i], &end, 10);

			if (*end || v < 0 || v > 100) {
				fprintf(stderr, "diatom: --strength wants 0 to 100\n");
				usage();
				return 1;
			}
			start_strength = (int)v;
		}
		else if (!strcmp(argv[i], "--load-state") && i + 1 < argc) state_load = argv[++i];
		else if (!strcmp(argv[i], "--state-on-exit") && i + 1 < argc) state_exit = argv[++i];
		else if (!strcmp(argv[i], "--preview-on-exit") && i + 1 < argc) preview_path = argv[++i];
		else if (!strcmp(argv[i], "--card-frame") && i + 1 < argc) card_path = argv[++i];
		else if (!strcmp(argv[i], "--firmware") && i + 1 < argc) firmware = argv[++i];
		/* Present on the command line as well as the protocol so a set can be
		 * exercised on the desktop with no launcher at all, which is how
		 * anything here gets debugged. */
		else if (!strcmp(argv[i], "--cheevos") && i + 1 < argc) cheevos_path = argv[++i];
		else if (!strcmp(argv[i], "--console") && i + 1 < argc)
			console = (int)strtol(argv[++i], NULL, 10);
		else if (!strcmp(argv[i], "--tap-audio") && i + 1 < argc) tap = argv[++i];
		/* The channels as SETCHANNELS sets them, for the launcher's standalone
		 * fallback: a player who hears with one ear should not lose half a
		 * game's sound because the resident one was not there. */
		else if (!strcmp(argv[i], "--channels") && i + 1 < argc) channels = argv[++i];
		else if (!strcmp(argv[i], "--socket") && i + 1 < argc) sock = argv[++i];
		else if (!strcmp(argv[i], "--cores") && i + 1 < argc) cores_dir = argv[++i];
		else if (!strcmp(argv[i], "--list-options")) list_options = true;
		/* RUN's screens=, frameskip= and SETSCREENS, for a DS game run
		 * standalone: the desktop and the container tests have no launcher. */
		else if (!strcmp(argv[i], "--screens") && i + 1 < argc)
			screens = (int)strtol(argv[++i], NULL, 10);
		else if (!strcmp(argv[i], "--frameskip") && i + 1 < argc) frameskip = argv[++i];
		else if (!strcmp(argv[i], "--power") && i + 1 < argc) power = argv[++i];
		else if (!strcmp(argv[i], "--pace") && i + 1 < argc) pace = argv[++i];
		else if (!strcmp(argv[i], "--sgb") && i + 1 < argc) diatom_sgb_set(diatom_sgb_parse(argv[++i]));
		else if (!strcmp(argv[i], "--controller") && i + 1 < argc)
			controller = (unsigned)strtoul(argv[++i], NULL, 10);
		else if (!strcmp(argv[i], "--stick") && i + 1 < argc) {
			const char *v = argv[++i];

			dpad_stick = !strcmp(v, "dpad") || !strcmp(v, "dpad-pad");
			stick_plain = !strcmp(v, "plain") || !strcmp(v, "plain-pad");
			stick_pad = !strcmp(v, "dpad-pad") || !strcmp(v, "plain-pad");
			stick_toggle = !strcmp(v, "toggle") ? 1 : !strcmp(v, "toggle-stick") ? 2 : 0;
		}
		else if (!strcmp(argv[i], "--lstick") && i + 1 < argc)
			lstick_dpad = !strcmp(argv[++i], "dpad");
		else if (!strcmp(argv[i], "--layout") && i + 1 < argc) {
			int l = scr_layout_index(argv[++i]);
			if (l < 0) { usage(); return 1; }
			g_layout = (scr_layout)l;
		}
		else if (!strcmp(argv[i], "--swap")) g_swap = true;
		else if (!strcmp(argv[i], "--stylus")) stylus = true;
		else if (!strcmp(argv[i], "--core-option") && i + 1 < argc) {
			/* Recorded now, applied when the core declares its options - the
			 * command line is parsed long before retro_set_environment runs. */
			char *kv = argv[++i], *eq = strchr(kv, '=');
			if (!eq) { fprintf(stderr, "diatom: --core-option wants key=value\n"); return 1; }
			*eq = '\0';
			diatom_options_set(kv, eq + 1);
			*eq = '=';
		}
		else { usage(); return 1; }
	}
	/* A core is required standalone, but under the protocol it arrives with
	 * each RUN, so its absence is not an error at startup. */
	if (!core_path && !sock) { usage(); return 1; }

	for (i = 0; i < diatom_mode_count; i++)
		if (!strcmp(display, diatom_modes[i].name)) start_mode = i;
	if (start_mode < 0) {
		fprintf(stderr, "diatom: unknown display mode '%s'\n", display);
		usage();
		return 1;
	}
	if ((i = diatom_filter_index(filter)) >= 0) start_filter = diatom_filters[i].filter;
	else {
		fprintf(stderr, "diatom: unknown filter '%s'\n", filter);
		usage();
		return 1;
	}
	for (i = 0; i < DIATOM_CHANNELS_COUNT; i++)
		if (!strcmp(channels, diatom_channels_names[i])) break;
	if (i == DIATOM_CHANNELS_COUNT) {
		fprintf(stderr, "diatom: unknown channels '%s'\n", channels);
		usage();
		return 1;
	}
	diatom_audio_channels((diatom_channels)i);

	/* Reflect the process default in the live state, AFTER both are parsed.
	 *
	 * g_mode is a static and defaults to 0, which is diatom_modes[0] -
	 * `integer`. The real default is `stretch`, and it was only ever applied
	 * once a session started. Harmless while nothing could ask; the state
	 * plane lets a launcher query DISPLAY on an idle Diatom, and it answered
	 * `mode=integer` for a frontend that would have used `stretch`. Caught on
	 * hardware 2026-08-26 by asking with no game loaded. */
	g_mode   = start_mode;
	g_filter = start_filter;
	set_strength(start_strength);

	if (!g_policy.system_dir) g_policy.system_dir = ".";
	if (!g_policy.save_dir)   g_policy.save_dir   = ".";
	g_policy.pixfmt = DIATOM_PIX_RGB565;   /* libretro's default is 0RGB1555,
	                                          which Diatom refuses; every core
	                                          measured picked RGB565 anyway */

	/* Line-buffered, so a crash cannot swallow the log that explains it.
	 * Redirected to a file stdout is block-buffered, and the crash runs on
	 * 2026-08-25 lost everything since the last 4 KB boundary - including the
	 * warmup line, which made a session look like it had never got that far.
	 * Costs one write per line, and Diatom prints tens of lines per session,
	 * not per frame. */
	setvbuf(stdout, NULL, _IOLBF, 0);

	/* The resident's SIGTERM handler BEFORE the port's init, not after it.
	 * SDL_Init installs its own for SIGTERM and SIGINT, which only sets an
	 * SDL quit flag, and it does so only where the handler is still the
	 * default (SDL_quit.c). Installed after, there was a window from
	 * SDL_Init to the idle loop where SIGTERM was caught and swallowed: a
	 * Diatom stopped as it started (a restart soon after a start, a check
	 * that could not reach it yet) listened and sat idle for good, and
	 * whoever waited for it to go waited forever (check-diatom's
	 * gamezone-check, 2026-11-30). Installed first, SDL leaves it alone,
	 * and a SIGTERM that comes before the loop ends the loop at its first
	 * test. */
	if (sock) terminate_init();

	if (!diatom_port_init(&g_caps)) {
		fprintf(stderr, "diatom: port init failed\n");
		return 2;
	}
	diatom_port_fast_clock(false, false);
	diatom_port_power(DIATOM_POWER_FULL);

	/* Once for the life of the process, not per session: the first thing a
	 * session does is dlopen and start a core, and a core that dies there is
	 * exactly the case worth reporting. */
	install_crash_handlers();

	if (tap) {
		char a[512], b[512];
		snprintf(a, sizeof a, "%s.in.raw",  tap);
		snprintf(b, sizeof b, "%s.out.raw", tap);
		diatom_audio_tap(a, b);
	}

	/* Two modes, and standalone is the primary one - designing for a program
	 * that stands alone is a stricter test than designing for one embedder.
	 *
	 * The socket mode is what makes launches fast: the process outlives the
	 * game, so SDL init and every core dlopen are paid once at boot rather
	 * than per launch. Measured: ~35 ms warm against 625-750 ms cold. */
	if (sock) {
		if (!diatom_proto_listen(sock)) return 5;
		/* AFTER listening, not before. Mapping first delayed the socket by
		 * the best part of 400ms, and the launcher probes early: it found no
		 * socket, fell back to running the game standalone, and every launch
		 * paid a dlopen the premap existed to avoid.
		 *
		 * And on a thread, not in line. A connection arriving during the
		 * mapping waited in the backlog, which was thought to cost the
		 * launcher nothing - but its connect waits for READY, and READY only
		 * went out once every core was mapped. Measured on the GKD Pixel 2
		 * 2026-10-02: the launcher's first frame waited about 280 ms on it,
		 * hidden until then behind a 350 ms input grace of its own.
		 *
		 * And the thread waits for the launcher's PREMAP: see premap_cores.
		 * With no thread, each PREMAP maps its cores in line, as it comes. */
		g_cores_dir = cores_dir;
		if (cores_dir) {
			pthread_t premap;
			int err = pthread_create(&premap, NULL, premap_cores, NULL);

			if (err == 0) {
				pthread_detach(premap);
				g_premap_thread = true;
			} else {
				fprintf(stderr, "diatom: no premap thread (%s): PREMAP maps in line\n", strerror(err));
			}
		}

		while (!g_quit_requested && !g_terminate) {
			diatom_msg m;
			diatom_session sn;

			/* Idle: block. Nothing is on screen, so there is nothing to
			 * pace and no reason to spin. */
			switch (diatom_proto_poll(&m, -1, false)) {
			case DIATOM_MSG_RUN:     break;
			case DIATOM_MSG_OPTIONS: diatom_options_emit(); continue;
			case DIATOM_MSG_SETOPT:  diatom_options_set(m.key, m.value); continue;
			/* QUIT was falling through to `continue` here, so an IDLE Diatom
			 * ignored it and only a running one could be shut down - the exact
			 * opposite of what a launcher needs, since between games is when it
			 * would ask. Found 2026-08-25 while testing the crash paths: every
			 * run ended on the watchdog's SIGKILL rather than on QUIT. */
			case DIATOM_MSG_QUIT:    g_quit_requested = true; continue;
			default:                 state_plane_msg(&m); continue;
			}
			if (!m.core[0]) {
				diatom_proto_send("ERROR\tcode=core_missing\tmsg=no core given");
				continue;
			}
			/* The load starts with RUN read: its picture comes if it is
			 * still going loadhold= from now (loading.h) */
			diatom_loading_begin(m.loading, m.load_hold > 0 ? (unsigned)m.load_hold : 0,
			                     m.load_in > 0 ? (unsigned)m.load_in : 0,
			                     g_caps.surface_w, g_caps.surface_h, LOADPIC_LOAD);

			apply_zone(m.tz);
			memset(&sn, 0, sizeof sn);
			sn.core     = m.core;
			sn.rom      = m.rom[0] ? m.rom : NULL;
			sn.firmware = m.firmware[0] ? m.firmware : NULL;
			/* The launcher owns where things persist and says so
			 * per game. resume is load-if-exists - a missing state is a
			 * fresh start, not an error, which is what makes it safe to
			 * pass unconditionally. */
			sn.state_load = m.resume[0]     ? m.resume     : NULL;
			sn.state_exit = m.exit_state[0] ? m.exit_state : NULL;
			sn.preview    = m.preview[0]    ? m.preview    : NULL;
			sn.card       = m.card[0]       ? m.card       : NULL;
			sn.saves      = m.saves[0]      ? m.saves      : NULL;
			sn.cheevos    = m.cheevos[0]    ? m.cheevos    : NULL;
			sn.cheats     = m.cheats[0]     ? m.cheats     : NULL;
			sn.console    = m.console;
			sn.screens    = m.screens;
			sn.late_skip  = !strcmp(m.frameskip, "late") || !strcmp(m.frameskip, "steady");
			sn.late_steady = !strcmp(m.frameskip, "steady");
			sn.power      = !strcmp(m.power, "light")  ? DIATOM_POWER_LIGHT
			              : !strcmp(m.power, "medium") ? DIATOM_POWER_MEDIUM
			              : DIATOM_POWER_FULL;
			sn.controller = m.controller;
			/* The player's Rumble level times the system's share of
			 * the core's rumble, this game on (0: Off) */
			diatom_env_rumble_scale(m.rumble);
			sn.dpad_stick = !strcmp(m.stick, "dpad") || !strcmp(m.stick, "dpad-pad");
			sn.stick_toggle = !strcmp(m.stick, "toggle") ? 1
			                : !strcmp(m.stick, "toggle-stick") ? 2 : 0;
			sn.stick_plain = !strcmp(m.stick, "plain") || !strcmp(m.stick, "plain-pad");
			sn.stick_pad = !strcmp(m.stick, "dpad-pad") || !strcmp(m.stick, "plain-pad");
			sn.lstick_dpad = !strcmp(m.lstick, "dpad");
			sn.pace_smooth = !strcmp(m.pace, "smooth");
			/* The Super Game Boy, if the game's header says it can be one */
			diatom_sgb_set(diatom_sgb_parse(m.sgb));
			/* Black around a new game until the launcher says otherwise */
			border_off();
			sn.hotkeys = m.hotkeys;
			sn.ffspeed = m.ffspeed;
			sn.shots   = m.shots;
			sn.menukeys = m.menukeys;
			sn.menu = m.menu;
			sn.menumark = m.menumark;
			/* The panel's glass for the launcher's units over the game
			 * (the level bar, On-Screen Stats, the notices), with every
			 * game, so a Diatom that has restarted has it again */
			diatom_port_panel(m.panel_h_um);
			sn.mode   = start_mode;
			sn.filter = start_filter;
			sn.strength = start_strength;
			run_session(&sn);   /* its own ERROR/EXIT is the report */
			load_refused();     /* a return this did not see: nothing, normally */

			/* The options the launcher sent were for THAT game. Cores are
			 * resident and several systems share one, so a value left
			 * standing reaches the next game through the same core. */
			diatom_options_clear_pending();
		}
		diatom_proto_close();
	} else {
		/* Named, not positional. A positional list mis-assigns silently the
		 * moment a field is added in the middle, and this one has grown
		 * three times. */
		diatom_session sn = {
			.core = core_path, .rom = rom_path, .shot = shot_path,
			.state_load = state_load, .state_exit = state_exit,
			.preview = preview_path, .card = card_path, .firmware = firmware,
			.cheevos = cheevos_path, .console = console,
			.limit = limit, .mode = start_mode, .filter = start_filter,
			.strength = start_strength,
			.list_only = list_options, .screens = screens,
			.late_skip = !strcmp(frameskip, "late") || !strcmp(frameskip, "steady"),
			.late_steady = !strcmp(frameskip, "steady"), .stylus = stylus,
			.power = !strcmp(power, "light")  ? DIATOM_POWER_LIGHT
			       : !strcmp(power, "medium") ? DIATOM_POWER_MEDIUM
			       : DIATOM_POWER_FULL,
			.controller = controller,
			.dpad_stick = dpad_stick,
			.stick_toggle = stick_toggle,
			.stick_plain = stick_plain,
			.stick_pad = stick_pad,
			.lstick_dpad = lstick_dpad,
			.pace_smooth = !strcmp(pace, "smooth"),
			.saves = saves_dir,
		};
		int rc = run_session(&sn);
		if (rc) return rc;
	}
	diatom_audio_tap_close();
	diatom_port_shutdown();
	free(g_frame);
	return 0;
}
