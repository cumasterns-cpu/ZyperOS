/* SPDX-License-Identifier: GPL-3.0-only */
/* make check-pklayer: portkeys's overlay on the A133's display engine's own
 * layer (tools/pklayer.h, tools/pklayer_sunxi.c, src/sunxi_layer.h), on the
 * host, against a stand-in kernel: /dev/disp as the disp2 driver's dev_disp.c
 * answers it (the screen's size as the ioctl's value; a layer's config the
 * second of four words, their count the third, screen 0 the first), /dev/ion
 * as the 4.9 ION answers it (a handle, a dma-buf shared from it, the handle
 * let go of), and fb0's turn in sysfs as fb_g2d_rot.c writes it.
 *
 * For the Brick (1024 x 768, nothing turned), the Brick Pro (its own
 * 1024 x 768 panel, the Brick's kernel) and the Smart Pro (720 x 1280, fb0
 * turned by the G2D for degree0 3, G2D_ROT_270), each panel as its profile
 * says it (src/device/<id>_profile.c):
 *
 *   - opening turns the layer off and nothing else: one SET_CONFIG2 on
 *     channel 2, layer 0, enable 0; no memory yet; /dev/fb0 never opened;
 *   - the first frame makes three uncached buffers on the CMA heap, each
 *     the panel's width padded to 16 by its height, every handle let go;
 *   - a frame is one SET_CONFIG2: channel 2, layer 0, zorder 8 (above fb0's
 *     0), its pixels' own alpha, premultiplied ARGB8888, the buffer's size,
 *     the crop and the window pixel for pixel; never channel 1, fb0's;
 *   - its pixels are byte for byte what the cursor window gets for the
 *     same scene (pkover_render into the window pkover_window gives);
 *   - on the panel, each pixel of the picture is where the kernel's own
 *     software turn for degree0 3 puts fb0's (de/disp_rotation_sw.h's
 *     rot_270_u32, its loop as it is there) on the Smart Pro, and where it
 *     is drawn on the Brick; and nothing of it falls outside the window;
 *   - the buffers in turn: a frame is never written into the buffer on the
 *     panel nor the one before it, after a hide too;
 *   - hiding is the layer off; closing is the layer off and everything given
 *     back; a new portkeys after one killed with the layer up turns it off
 *     as it opens, and so does the launcher's clear (sunxi_layer_clear);
 *
 * and: a turn or a panel shape the overlay does not know is no overlay; no
 * frame when the CMA heap has no room, and never the system heap, whose
 * buffers the engine cannot map in one piece; the window cut at each edge
 * of the panel with the crop moved with it; no request the driver would not
 * know. */
#include "pklayer_sunxi.c"   /* its state, to start it again as a new process would */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/canvasfit.h"
#include "../src/device/profile.h"
#include "../src/osdbar.h"

static int fails;
#define CHECK(cond, what) do { if (cond) printf("  ok   %s\n", what); \
                               else { printf("  FAIL %s\n", what); fails++; } } while (0)

/* ---- the stand-in kernel ------------------------------------------------- */

#define FD_DISP 100
#define FD_ION  101
#define FD_BUF  200                  /* the dma-bufs: FD_BUF + their number */
#define MAX_BUF 32

static int panel_w, panel_h, rotate;
static bool cma_full, no_ion;
static char opened[32][32];
static int nopened, nbad, ncfg, nalloc, shares, frees, closes_disp, closes_ion, closes_buf, unmaps;
static sunxi_layer_config2 cfg[64];
static struct pk_ion_alloc alloc[32];
static uint32_t *bufmem[MAX_BUF];
static size_t buflen[MAX_BUF];
static int nbufs;
/* The overlay's layer as the engine keeps it, past any process's end */
static sunxi_layer_config2 engine;

static int fake_open(const char *path, int flags)
{
	(void)flags;
	if (nopened < 32) snprintf(opened[nopened++], sizeof opened[0], "%s", path);
	if (!strcmp(path, "/dev/disp")) return FD_DISP;
	if (!strcmp(path, "/dev/ion") && !no_ion) return FD_ION;
	errno = ENOENT;
	return -1;
}

static int fake_close(int fd)
{
	if (fd == FD_DISP) closes_disp++;
	else if (fd == FD_ION) closes_ion++;
	else if (fd >= FD_BUF && fd < FD_BUF + nbufs) closes_buf++;
	else nbad++;
	return 0;
}

static bool live_buf(int fd)
{
	return fd >= FD_BUF && fd < FD_BUF + nbufs;
}

static int fake_ioctl(int fd, unsigned long request, void *arg)
{
	if (fd == FD_DISP) {
		unsigned long *a = arg;

		if (request == SUNXI_DISP_GET_SCN_WIDTH) return panel_w;
		if (request == SUNXI_DISP_GET_SCN_HEIGHT) return panel_h;
		if (request == SUNXI_DISP_LAYER_SET_CONFIG2 && a[0] == 0 && a[2] == 1 && ncfg < 64) {
			const sunxi_layer_config2 *c = (const sunxi_layer_config2 *)(uintptr_t)a[1];

			cfg[ncfg++] = *c;
			if (c->enable && !live_buf(c->info.fb.fd)) nbad++;
			engine = *c;
			return 0;
		}
	} else if (fd == FD_ION) {
		if (request == PK_ION_IOC_ALLOC) {
			struct pk_ion_alloc *al = arg;

			if (nalloc < 32) alloc[nalloc++] = *al;
			if (cma_full || al->heap_id_mask != PK_ION_HEAP_CMA) {
				errno = ENOMEM;
				return -1;
			}
			al->handle = 10 + nalloc;
			return 0;
		}
		if (request == PK_ION_IOC_SHARE && nbufs < MAX_BUF) {
			struct pk_ion_fd *sh = arg;

			sh->fd = FD_BUF + nbufs++;
			shares++;
			return 0;
		}
		if (request == PK_ION_IOC_FREE) {
			frees++;
			return 0;
		}
	}
	nbad++;
	errno = EINVAL;
	return -1;
}

static void *fake_map(int fd, size_t len)
{
	if (!live_buf(fd) || bufmem[fd - FD_BUF]) {
		nbad++;
		return NULL;
	}
	buflen[fd - FD_BUF] = len;
	return bufmem[fd - FD_BUF] = calloc(len, 1);
}

static void fake_unmap(void *p, size_t len)
{
	int i;

	for (i = 0; i < nbufs; i++)
		if (bufmem[i] == p && buflen[i] == len) {
			free(bufmem[i]);
			bufmem[i] = NULL;
			unmaps++;
			return;
		}
	nbad++;
}

static int fake_read_int(const char *path)
{
	return !strcmp(path, "/sys/class/graphics/fb0/rotate") ? rotate : -1;
}

static const pklayer_sys fake = { fake_open, fake_close, fake_ioctl, fake_map, fake_unmap, fake_read_int };

/* A new portkeys: the backend's state as a process starts with it, the
 * kernel's (the engine's layer, the dma-bufs the driver still maps) kept */
static void new_process(void)
{
	int k;

	L.disp = -1;
	L.p = (pklayer_panel){ 0, 0, false };
	for (k = 0; k < BUFS; k++) {
		L.fd[k] = -1;
		L.map[k] = NULL;
	}
	L.size = 0;
	L.cur = L.prev = -1;
	L.broke = false;
	nopened = ncfg = nalloc = shares = frees = closes_disp = closes_ion = closes_buf = unmaps = 0;
}

static bool opened_any(const char *path)
{
	int i;

	for (i = 0; i < nopened; i++)
		if (!strcmp(opened[i], path)) return true;
	return false;
}

static bool is_off(const sunxi_layer_config2 *c)
{
	sunxi_layer_config2 off;

	sunxi_layer_off(&off);
	return !memcmp(c, &off, sizeof off);
}

/* ---- the scene ----------------------------------------------------------- */

static uint32_t bar[OSDBAR_W * OSDBAR_H], note[1024 * 200];
static uint32_t *out, *scratch, *ref, *canvas, *panel_px;
#define ROOM ((size_t)1400 * 1400)

/* The panel's lit height the scene is laid out for: the handheld's own
 * (its profile's), as portkeys takes it from the profile the boot names */
static float scene_mm;

/* The bar at `rise`, the heat notice's place with a notice in it, the disc:
 * as portkeys's scene_fill lays them on the landscape surface lw x lh */
static void scene(pk_scene *s, int lw, int lh, float rise)
{
	const float k = canvasfit_surface_scale(lw, lh, scene_mm);
	int bw, bh, nw = lw * 5 / 8, nh = lh / 8, i;

	memset(s, 0, sizeof *s);
	s->lw = lw;
	s->lh = lh;
	osdbar_size(k, &bw, &bh);
	osdbar_render(bar, bw, bh, bw, k, DS_LIGHT, OSDBAR_VOLUME, 12, 20, 1.0f, true);
	s->layer[PK_LAYER_BAR] = (pk_layer){ bar, (int)(OSDBAR_X_ON(canvasfit_for(lw, lh, scene_mm).w) * k + 0.5f),
	                                     (int)((OSDBAR_Y - rise) * k + 0.5f), bw, bh };
	for (i = 0; i < nw * nh; i++) note[i] = 0xD8000000u | (uint32_t)(i * 2654435761u >> 8 & 0x00C0C0C0u);
	s->layer[PK_LAYER_NOTICE] = (pk_layer){ note, (lw - nw) / 2, lh - nh - lh / 24, nw, nh };
	s->disc = true;
}

/* Allwinner's own software turn for degree0 3, de/disp_rotation_sw.h's
 * rot_270_u32 with its loop as it is there: `sh` rows of `sw` pixels into
 * the panel's rows of `sh` pixels */
static void rot_270_ref(const uint32_t *src_addr, int src_width, int src_height, uint32_t *dst)
{
	const uint32_t *p_src, *p_src_end;
	uint32_t *p_dst, *dst_addr = dst + (size_t)src_height * (src_width - 1), *dst_addr_end;

	dst_addr_end = dst_addr + src_height;
	for (; dst_addr != dst_addr_end; dst_addr++) {
		p_src = src_addr;
		p_src_end = p_src + src_width;
		p_dst = dst_addr;
		for (; p_src != p_src_end;) {
			*p_dst = *p_src++;
			p_dst -= src_height;
		}
		src_addr += src_width;
	}
}

/* The scene as the panel would show it: composed on the landscape surface
 * unturned, then turned by the kernel's own turn where fb0 is */
static void panel_of(const pk_scene *s, bool turned, int pw, int ph)
{
	pk_rect u = pkover_union(s);
	pk_window w = pkover_window(u, false, 0);
	int y;

	pkover_render(s, u, w, false, ref, scratch);
	memset(canvas, 0, (size_t)s->lw * s->lh * 4);
	for (y = 0; y < u.h; y++)
		memcpy(canvas + (size_t)(u.y + y) * s->lw + u.x, ref + (size_t)y * w.bw, (size_t)u.w * 4);
	if (turned) rot_270_ref(canvas, s->lw, s->lh, panel_px);
	else memcpy(panel_px, canvas, (size_t)pw * ph * 4);
}

/* The frame the layer shows (config `c`, its buffer's pixels) against the
 * panel's picture: every pixel in its window, nothing outside it */
static bool lands_right(const sunxi_layer_config2 *c, int pw, int ph)
{
	const sunxi_rect *sw = &c->info.screen_win;
	const uint32_t *buf = bufmem[c->info.fb.fd - FD_BUF];
	const int cx = (int)(c->info.fb.crop.x >> 32), cy = (int)(c->info.fb.crop.y >> 32);
	const int stride = (int)c->info.fb.size[0].w;
	int x, y;

	for (y = 0; y < ph; y++)
		for (x = 0; x < pw; x++) {
			const bool in = x >= sw->x && y >= sw->y && x < sw->x + (int)sw->w && y < sw->y + (int)sw->h;
			const uint32_t want = panel_px[(size_t)y * pw + x];

			if (in ? buf[(size_t)(cy + y - sw->y) * stride + (cx + x - sw->x)] != want : want != 0)
				return false;
		}
	return true;
}

/* A frame of the scene at `rise` on the layer: true when it went up, with
 * its window in *w */
static bool frame(const pklayer_panel *p, float rise, pk_window *w)
{
	pk_scene s;
	int lw, lh;

	pklayer_landscape(p, &lw, &lh);
	scene(&s, lw, lh, rise);
	return pklayer_put(&pklayer_sunxi, p, &s, out, ROOM, scratch, ROOM, w);
}

/* ---- each handheld ------------------------------------------------------- */

typedef struct {
	const char *name;
	int pw, ph, rotate;
	bool turned;
	float mm;
} handheld;

/* The handhelds on the A133's display engine (the Brick's backend: the
 * Brick, the Brick Pro its image carries, the Smart Pro), each as its
 * profile says its panel: as the engine scans it, and the clockwise turn
 * to the picture. A turn of 270 is fb0 turned for degree0 3, G2D_ROT_270
 * in its var.rotate (fb_g2d_rot.c); 90 would be G2D_ROT_90, which the
 * overlay does not turn, so a handheld with it fails here first. */
extern const device_profile device_profile_brick, device_profile_brickpro, device_profile_smartpro;
static const struct { const char *name; const device_profile *dev; } A133[] = {
	{ "the Brick", &device_profile_brick },
	{ "the Brick Pro", &device_profile_brickpro },
	{ "the Smart Pro", &device_profile_smartpro },
};

static handheld from_profile(const char *name, const device_profile *d)
{
	const int turn = d->screen.turn;

	return (handheld){ name, d->screen.panel_w, d->screen.panel_h,
	                   turn == 270 ? 0x300 : turn == 90 ? 0x100 : turn == 180 ? 0x200 : 0, turn != 0,
	                   d->screen.active_h_mm };
}

static void handheld_checks(const handheld *h)
{
	char what[200];
	pklayer_panel p;
	pk_window w;
	pk_scene s;
	int lw, lh, i, first, k;
	size_t len = ((size_t)(h->pw + 15) / 16 * 16 * (size_t)h->ph * 4 + 4095) & ~(size_t)4095;
	const sunxi_layer_config2 *c;
	uint32_t *keep0, *keep1;

	printf("%s (%dx%d, fb0 turned %#x):\n", h->name, h->pw, h->ph, (unsigned)h->rotate);
	scene_mm = h->mm;
	panel_w = h->pw;
	panel_h = h->ph;
	rotate = h->rotate;
	new_process();
	first = nbufs;

	CHECK(pklayer_sunxi.open(&p) && p.pw == h->pw && p.ph == h->ph && p.turned == h->turned,
	      "it opens on the engine's panel, turned as fb0 is");
	CHECK(ncfg == 1 && is_off(&cfg[0]) && !engine.enable, "opening turns the layer off, channel 2 layer 0");
	CHECK(nalloc == 0 && nopened == 1 && opened_any("/dev/disp"), "and opens /dev/disp alone, no memory yet");

	/* The first frame: the buffers, then the frame on the first of them */
	CHECK(frame(&p, 0, &w), "the first frame goes up");
	CHECK(nalloc == 3 && shares == 3 && frees == 3 && closes_ion == 1 && nbufs - first == 3,
	      "three buffers made at it, each handle let go, /dev/ion closed");
	for (i = 0, k = 1; i < nalloc; i++)
		k &= alloc[i].len == len && alloc[i].align == 0 && alloc[i].heap_id_mask == PK_ION_HEAP_CMA &&
		     alloc[i].flags == 0;
	snprintf(what, sizeof what, "each %zu bytes (%d wide by %d), uncached, on the CMA heap", len,
	         (h->pw + 15) / 16 * 16, h->ph);
	CHECK(k, what);
	c = &cfg[ncfg - 1];
	CHECK(ncfg == 2 && c->enable && c->channel == 2 && c->layer_id == 0 && c->info.fb.fd == FD_BUF + first,
	      "one SET_CONFIG2: channel 2, layer 0, enabled, the first buffer");
	CHECK(c->info.mode == 0 && c->info.zorder == 8 && c->info.alpha_mode == 0 && c->info.alpha_value == 0xff,
	      "a buffer, zorder 8 over fb0's 0, the pixels' own alpha");
	CHECK(c->info.fb.format == SUNXI_FORMAT_ARGB8888 && c->info.fb.pre_multiply &&
	      c->info.fb.color_space == SUNXI_COLOR_BT601 && c->info.fb.eotf == SUNXI_EOTF_UNDEF &&
	      c->info.fb.align[0] == 0 && c->info.fb.flags == 0 && !c->info.b_trd_out && !c->info.atw.used &&
	      c->info.fb.metadata_flag == 0 && c->info.transform == 0,
	      "premultiplied ARGB8888, as fb0's layer: no stereo, no metadata, no turn of the engine's");
	CHECK(c->info.fb.size[0].w == (uint32_t)w.bw && c->info.fb.size[0].h == (uint32_t)w.bh &&
	      c->info.fb.crop.x == 0 && c->info.fb.crop.y == 0 && c->info.fb.crop.w == (int64_t)w.w << 32 &&
	      c->info.fb.crop.h == (int64_t)w.h << 32,
	      "the buffer's size, the picture's crop in 32.32");
	CHECK(c->info.screen_win.x == w.x && c->info.screen_win.y == w.y &&
	      c->info.screen_win.w == (uint32_t)w.w && c->info.screen_win.h == (uint32_t)w.h &&
	      w.x >= 0 && w.y >= 0 && w.x + w.w <= h->pw && w.y + w.h <= h->ph,
	      "the window pixel for pixel, on the panel");
	/* The cursor window's frame for the same scene */
	pklayer_landscape(&p, &lw, &lh);
	scene(&s, lw, lh, 0);
	{
		pk_rect u = pkover_union(&s);
		pk_window dw = pkover_window(u, h->turned, h->ph);

		pkover_render(&s, u, dw, h->turned, ref, scratch);
		CHECK(dw.x == w.x && dw.y == w.y && dw.bw == w.bw && dw.bh == w.bh &&
		      !memcmp(ref, bufmem[first], (size_t)w.bw * w.bh * 4),
		      "its pixels the cursor window's for the same scene, byte for byte");
	}
	panel_of(&s, h->turned, h->pw, h->ph);
	snprintf(what, sizeof what, "on the panel %s, and nothing outside the window",
	         h->turned ? "where the kernel's own turn for degree0 3 puts fb0's pixels" : "where it is drawn");
	CHECK(lands_right(c, h->pw, h->ph), what);

	/* The bar as it slides in from above the top edge (osdbar_envelope's
	 * rise, 14 units at its start): the window cut at the panel's edge, the
	 * crop moved with it, every pixel still where it would be */
	CHECK(frame(&p, 14, &w) && cfg[ncfg - 1].info.fb.fd == FD_BUF + first + 1, "the next frame on the second");
	c = &cfg[ncfg - 1];
	k = h->turned ? w.x : w.y;
	CHECK(k < 0 && (h->turned ? c->info.screen_win.x == 0 && c->info.fb.crop.x == (int64_t)-k << 32 &&
	                            c->info.screen_win.w == (uint32_t)(w.w + k)
	                          : c->info.screen_win.y == 0 && c->info.fb.crop.y == (int64_t)-k << 32 &&
	                            c->info.screen_win.h == (uint32_t)(w.h + k)),
	      "the bar sliding in from above the top: cut there, the crop moved with it");
	scene(&s, lw, lh, 14);
	panel_of(&s, h->turned, h->pw, h->ph);
	CHECK(lands_right(c, h->pw, h->ph), "and on the panel where it would be");
	keep0 = malloc(len);
	keep1 = malloc(len);
	memcpy(keep0, bufmem[first], len);
	memcpy(keep1, bufmem[first + 1], len);
	CHECK(frame(&p, 7, &w) && cfg[ncfg - 1].info.fb.fd == FD_BUF + first + 2, "the third on the third");
	CHECK(!memcmp(keep0, bufmem[first], len) && !memcmp(keep1, bufmem[first + 1], len),
	      "never into the buffer on the panel nor the one before it");
	free(keep0);
	free(keep1);
	CHECK(frame(&p, 0, &w) && cfg[ncfg - 1].info.fb.fd == FD_BUF + first, "the fourth on the first again");
	CHECK(nalloc == 3, "no more memory after the first frame");

	/* Off, and the next frame after it */
	pklayer_sunxi.hide();
	CHECK(is_off(&cfg[ncfg - 1]) && !engine.enable, "hiding is the layer off, nothing else in the config");
	CHECK(frame(&p, 0, &w) && cfg[ncfg - 1].info.fb.fd == FD_BUF + first + 1,
	      "after it, a frame into neither of the last two shown");
	CHECK(engine.enable, "the layer up again");

	/* Killed with it up: the next portkeys turns it off as it opens */
	new_process();
	CHECK(pklayer_sunxi.open(&p) && ncfg == 1 && is_off(&cfg[0]) && !engine.enable,
	      "a portkeys killed with the layer up: the next one turns it off as it opens");
	first = nbufs;
	CHECK(frame(&p, 0, &w) && nbufs - first == 3 && cfg[ncfg - 1].info.fb.fd == FD_BUF + first,
	      "and shows its frames on buffers of its own");
	/* Closing: off, everything given back */
	pklayer_sunxi.close();
	CHECK(is_off(&cfg[ncfg - 1]) && !engine.enable && unmaps == 3 && closes_buf == 3 && closes_disp == 1,
	      "closing turns it off, unmaps and closes its buffers and /dev/disp");
	/* The launcher's clear, as it starts (src/device/brick.c) */
	engine.enable = true;
	CHECK(sunxi_layer_clear(FD_DISP, fake_ioctl) == 0 && !engine.enable && is_off(&engine),
	      "the launcher's clear turns it off");
	for (i = 0, k = 0; i < ncfg; i++) k |= cfg[i].channel != 2 || cfg[i].layer_id != 0;
	CHECK(!k && !opened_any("/dev/fb0"), "never fb0's layer (channel 1), never /dev/fb0 opened");
}

/* ---- the rest ------------------------------------------------------------ */

static void refusals(void)
{
	pklayer_panel p;
	pk_window w;
	sunxi_layer_config2 c;

	printf("a turn or a shape the overlay does not know:\n");
	panel_w = 720, panel_h = 1280, rotate = 0x100;
	new_process();
	CHECK(!pklayer_sunxi.open(&p) && ncfg == 0 && closes_disp == 1, "fb0 turned G2D_ROT_90: no overlay");
	panel_w = 720, panel_h = 1280, rotate = 0;
	new_process();
	CHECK(!pklayer_sunxi.open(&p) && ncfg == 0, "a portrait panel with fb0 not turned: none");
	panel_w = 1024, panel_h = 768, rotate = 0x300;
	new_process();
	CHECK(!pklayer_sunxi.open(&p) && ncfg == 0, "a landscape panel with fb0 turned: none");
	panel_w = 1024, panel_h = 768, rotate = -1;
	new_process();
	CHECK(pklayer_sunxi.open(&p) && !p.turned && ncfg == 1, "no turn to read: nothing turned");
	pklayer_sunxi.close();

	printf("memory:\n");
	new_process();
	cma_full = true;
	CHECK(pklayer_sunxi.open(&p) && !frame(&p, 0, &w) && ncfg == 1 && closes_ion == 1 && nalloc == 1 &&
	      alloc[0].heap_id_mask == PK_ION_HEAP_CMA,
	      "no room on the CMA heap: no frame, the layer left off, and never the system heap");
	{
		const int was = nalloc;

		CHECK(!frame(&p, 0, &w) && nalloc == was && ncfg == 1, "and no more asking after");
	}
	pklayer_sunxi.close();
	cma_full = false;
	new_process();
	no_ion = true;
	CHECK(pklayer_sunxi.open(&p) && !frame(&p, 0, &w) && ncfg == 1, "no /dev/ion: no frame");
	pklayer_sunxi.close();
	no_ion = false;

	printf("a frame more than the buffers hold:\n");
	new_process();
	pklayer_sunxi.open(&p);
	{
		static uint32_t big[1040 * 800];

		CHECK(!pklayer_sunxi.show(big, 1040, 800, 0, 0, 1024, 768) && ncfg == 1, "refused, nothing shown");
	}
	pklayer_sunxi.close();

	printf("the window at the panel's edges (src/sunxi_layer.h):\n");
	CHECK(sunxi_layer_show(&c, 5, 112, 50, -10, 5, 100, 50, 1024, 768) && c.info.screen_win.x == 0 &&
	      c.info.screen_win.w == 90 && c.info.fb.crop.x == (int64_t)10 << 32 && c.info.fb.crop.w == (int64_t)90 << 32,
	      "off the left: cut, the crop moved right");
	CHECK(sunxi_layer_show(&c, 5, 112, 50, 20, -8, 100, 50, 1024, 768) && c.info.screen_win.y == 0 &&
	      c.info.screen_win.h == 42 && c.info.fb.crop.y == (int64_t)8 << 32 && c.info.fb.crop.h == (int64_t)42 << 32,
	      "off the top: cut, the crop moved down");
	CHECK(sunxi_layer_show(&c, 5, 112, 50, 1000, 740, 100, 50, 1024, 768) && c.info.screen_win.w == 24 &&
	      c.info.screen_win.h == 28 && c.info.fb.crop.x == 0 && c.info.fb.crop.w == (int64_t)24 << 32,
	      "off the right and the bottom: cut");
	CHECK(!sunxi_layer_show(&c, 5, 112, 50, 1024, 0, 100, 50, 1024, 768) && is_off(&c), "all off it: the layer off");
	CHECK(!sunxi_layer_show(&c, 5, 96, 50, 0, 0, 100, 50, 1024, 768) && is_off(&c), "wider than its rows: none");
	CHECK(!sunxi_layer_show(&c, -1, 112, 50, 0, 0, 100, 50, 1024, 768) && is_off(&c), "no buffer: none");
}

int main(void)
{
	size_t i;

	pklayer_sunxi_sys = &fake;
	out = malloc(ROOM * 4);
	scratch = malloc(ROOM * 4);
	ref = malloc(ROOM * 4);
	canvas = malloc(ROOM * 4);
	panel_px = malloc(ROOM * 4);
	if (!out || !scratch || !ref || !canvas || !panel_px) return 2;
	for (i = 0; i < sizeof A133 / sizeof A133[0]; i++) {
		const handheld h = from_profile(A133[i].name, A133[i].dev);

		handheld_checks(&h);
	}
	refusals();
	printf("no request the driver would not know:\n");
	CHECK(nbad == 0, "none");
	printf("pklayer: %d failed\n", fails);
	return fails ? 1 : 0;
}
