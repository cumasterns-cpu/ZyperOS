/* SPDX-License-Identifier: GPL-3.0-only */
#include "zyperdraw.h"
#include "zyper.h"
#include "link_screen.h"

#include "battery_eta.h"
#include "battempty.h"
#include "charging.h"
#include "artscrape.h"
#include "radl.h"
#include "cheatsdl.h"
#include "dlq.h"
#include "battery_poll.h"
#include "db.h"
#include "blur.h"
#include "design.h"
#include "mp4c.h"
#include "status.h"
#include "taskhold.h"
#include "theme.h"
#include "xfer_screen.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- drawing ------------------------------------------------------- */

/* Zyper as pixel art, from the Zyper module (src/zyper.h): his head's
 * frames, kept as textures, a texel a cell, and drawn a whole number of the
 * panel's pixels a cell on whole pixels, so every cell is sharp and square
 * at every size and on every handheld; his shadow on Beard; and his whole
 * body for Try It.
 *
 * A frame is a pose on a grid (zy_look and n): the first time one is asked
 * for, src/zyperhead.c makes its cells and they go up as two textures, his
 * colors and his shape in white, which is the dim. ZYPER_FRAMES are kept,
 * the one used longest ago going for a new one: a place's moves are a few
 * dozen frames (the rig's tilt in 2-degree steps, the tongue in eighths, the
 * blink, the pant and the landing each one frame), so after its first time
 * a move costs a texture copy a frame. Making one takes 0.04 ms for the
 * menu's n of 20 and 0.09 ms for low battery's 36 on an M3 host (-O2), and
 * only the first time. */
#define ZYPER_FRAMES 48

static struct {
	bool         used;
	int          n;
	zy_look      look;
	SDL_Texture *tex;      /* his colors; NULL when it could not be made */
	SDL_Texture *mask;     /* his shape in white, tinted the ground for the dim */
	int          i0, j0, w, h;
	unsigned     last;     /* when it was last drawn, by g_zf_clock */
} g_zf[ZYPER_FRAMES];
static unsigned g_zf_clock;

static bool same_look(const zy_look *a, const zy_look *b)
{
	return a->tilt == b->tilt && a->tongue == b->tongue && a->tdx == b->tdx &&
	       a->ears == b->ears && a->asleep == b->asleep && a->squash == b->squash &&
	       a->shut == b->shut && a->pant == b->pant && a->outline == b->outline;
}

static SDL_Texture *cells_texture(SDL_Renderer *r, const uint8_t *c, int w, int h, int stride,
                                  bool white)
{
	static uint32_t px[ZY_MAX * ZY_MAX];
	SDL_Texture *t;
	int x, y;

	if (w > ZY_MAX || h > ZY_MAX) return NULL;
	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++) {
			const uint8_t k = c[y * stride + x];

			px[y * w + x] = !k ? 0 : 0xFF000000u | (white ? 0xFFFFFFu : zy_rgb[k]);
		}
	if (!(t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h)))
		return NULL;
	SDL_UpdateTexture(t, NULL, px, w * (int)sizeof px[0]);
	SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
	SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
	return t;
}

static void frame_free(int i)
{
	if (g_zf[i].tex) SDL_DestroyTexture(g_zf[i].tex);
	if (g_zf[i].mask) SDL_DestroyTexture(g_zf[i].mask);
	memset(&g_zf[i], 0, sizeof g_zf[i]);
}

/* The frame for a look on `n` cells, made if it is not kept; -1 for none */
static int frame_for(SDL_Renderer *r, int n, const zy_look *o)
{
	static zy_frame f;
	static bool said;
	int i, slot = 0;

	g_zf_clock++;
	for (i = 0; i < ZYPER_FRAMES; i++) {
		if (g_zf[i].used && g_zf[i].n == n && same_look(&g_zf[i].look, o)) {
			g_zf[i].last = g_zf_clock;
			return i;
		}
		if (!g_zf[i].used) slot = i;
		else if (g_zf[slot].used && g_zf[i].last < g_zf[slot].last) slot = i;
	}
	frame_free(slot);
	g_zf[slot].used = true;
	g_zf[slot].n = n;
	g_zf[slot].look = *o;
	g_zf[slot].last = g_zf_clock;
	if (!zy_head(n, o, &f)) {
		if (!said) fprintf(stderr, "zyper: no frame of %d cells across; drawn without\n", n);
		said = true;
		return slot;
	}
	g_zf[slot].i0 = f.i0;
	g_zf[slot].j0 = f.j0;
	g_zf[slot].w = f.w;
	g_zf[slot].h = f.h;
	g_zf[slot].tex = cells_texture(r, &f.c[0][0], f.w, f.h, ZY_MAX, false);
	g_zf[slot].mask = cells_texture(r, &f.c[0][0], f.w, f.h, ZY_MAX, true);
	return slot;
}

static float render_scale(SDL_Renderer *r)
{
	float sx = 1.0f, sy = 1.0f;

	SDL_RenderGetScale(r, &sx, &sy);
	return sx > 0.0f ? sx : 1.0f;
}

/* Zyper's head about his middle (cx, cy), `h` units tall at rest, in a look
 * on the cells (zy_look), moved `dy` units (a hop, a breath: whole cells),
 * on a grid of `n` cells (0 for the grid of his size, zy_grid). `dim` fades
 * him toward the ground, 0 to 1, by drawing his shape again in the ground's
 * color at that alpha: the light going out, which is how the shutdown
 * animation ends. */
static void draw_look(SDL_Renderer *r, float cx, float cy, float h, const zy_look *o, int n_at,
                      float dy, float dim, Uint8 alpha)
{
	const float sc = render_scale(r);
	int n, cpx, gx, gy, i, x, y;
	SDL_FRect d;

	zy_grid(h, sc, &n, &cpx);
	if (n_at > 0) n = n_at;
	if (alpha == 0 || (i = frame_for(r, n, o)) < 0 || !g_zf[i].tex) return;
	zy_origin(n, cpx, sc, cx, cy, &gx, &gy);
	x = gx + g_zf[i].i0 * cpx;
	y = gy + g_zf[i].j0 * cpx + (int)floorf(dy * sc / (float)cpx + 0.5f) * cpx;
	d = (SDL_FRect){ (float)x / sc, (float)y / sc, (float)(g_zf[i].w * cpx) / sc,
	                 (float)(g_zf[i].h * cpx) / sc };
	SDL_SetTextureAlphaMod(g_zf[i].tex, alpha);
	SDL_RenderCopyF(r, g_zf[i].tex, NULL, &d);
	if (dim > 0.0f && g_zf[i].mask) {
		/* Toward the ground he is on, so at 1 he is gone into it. */
		const ds_rgb g = theme()->ground;

		SDL_SetTextureColorMod(g_zf[i].mask, g.r, g.g, g.b);
		SDL_SetTextureAlphaMod(g_zf[i].mask, (Uint8)(alpha * (dim > 1.0f ? 1.0f : dim)));
		SDL_RenderCopyF(r, g_zf[i].mask, NULL, &d);
	}
}

/* Zyper about his middle, `h` tall, in the rig's pose `p` (src/zyperrig.h),
 * on the cells as zy_look_at puts it: the high brow follows his tilt. */
void draw_zyper_pose(SDL_Renderer *r, float cx, float cy, float h,
                     const zr_pose *p, float dim, Uint8 alpha)
{
	const zy_look o = zy_look_at(p);

	draw_look(r, cx, cy, h, &o, 0, p->dy, dim, alpha);
}

/* ...popping in or out by `scale` (the tutorial's overshoot): fewer cells
 * across, each the size of his whole size's, so he grows a cell at a time */
void draw_zyper_scaled(SDL_Renderer *r, float cx, float cy, float h, const zr_pose *p,
                       float scale, float dim, Uint8 alpha)
{
	const zy_look o = zy_look_at(p);
	int n, cpx;

	zy_grid(h, render_scale(r), &n, &cpx);
	n = (int)floorf((float)n * scale + 0.5f);
	if (n < 3) return;
	draw_look(r, cx, cy, h, &o, n, p->dy, dim, alpha);
}

/* Zyper as the power-off screen and the pages draw him: a tilt and a tongue
 * and nothing else. */
void draw_zyper(SDL_Renderer *r, float cx, float cy, float h,
                float tilt, float tongue, float dim, Uint8 alpha)
{
	const zr_pose p = { tilt, tongue, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };

	draw_zyper_pose(r, cx, cy, h, &p, dim, alpha);
}

/* His shadow on Beard, DESIGN.md 10: there his beard is the ground's own
 * white, and he casts the **focus-small** shadow, 8 down, blurred 20, ink at
 * 18%, the way everything in Beard is lifted. Salt & Pepper casts none.
 *
 * In his own shape: his cells at the size he is drawn, untilted with the
 * tongue out and the cell round him, filled into a grid a texel to
 * BLUR_UNIT units, blurred by focus-small's three boxes as Beard's other
 * shadows are (blur_shadow_size, blur_box3_by), and kept as a white texture
 * whose alpha is the shadow, tinted **ink** as it is drawn. The tongue, the
 * eyes and the brows are all inside his outline, so his rest pose casts the
 * shadow of every pose but for the tilt, and that is drawn by turning the
 * texture about his origin as he turns. Under a 20-unit blur a cell's step
 * is gone: the shadow is soft, as the lab's was.
 *
 * Its blur is baked, so it is the shadow of one drawn size: one each for
 * the sizes he is drawn at on Beard, made the first time each is asked for
 * and dropped with the other textures, before the renderer goes. The fill
 * and the blur take 0.3 ms for the menu's and 2 ms for the power-off's on
 * the host, a few times that on the handheld: the frame that first asks is
 * that much late, once. A size that cannot be made, or a size past the
 * ZYPER_SHADOWS made, is drawn without one, said once on stderr. */
#define ZYPER_SHADOWS 6

static struct {
	float        h;        /* the height it was made for; 0 is a free slot */
	SDL_Texture *tex;      /* NULL when it could not be made */
	float        ox, oy;   /* his origin in it, units from its top left */
	float        w, hh;    /* its size in units */
} zyper_sh[ZYPER_SHADOWS];

static SDL_Texture *g_body_tex;

static int zyper_shadow_for(SDL_Renderer *r, float h)
{
	static bool full_said;
	static zy_frame f;
	const float sc = render_scale(r);
	zy_look o = zy_rest();
	float *a = NULL, *line = NULL, k, cell;
	SDL_Surface *sf = NULL;
	blur_shadow bs;
	int i, x, y, w, ht, n, cpx, slot = -1;

	for (i = 0; i < ZYPER_SHADOWS; i++) {
		if (zyper_sh[i].h == h) return i;
		if (slot < 0 && zyper_sh[i].h == 0.0f) slot = i;
	}
	if (slot < 0) {
		if (!full_said)
			fprintf(stderr, "zyper: no room for a shadow at %.0f tall, with %d "
			        "sizes made; drawn without\n", h, ZYPER_SHADOWS);
		full_said = true;
		return -1;
	}
	zyper_sh[slot].h = h;
	zy_grid(h, sc, &n, &cpx);
	o.tilt = 0;
	if (!zy_head(n, &o, &f)) goto out;
	/* The blur alone: the corner is a rect's, and his shape is his own */
	bs = blur_shadow_size(DS_SHADOW_FOCUS_SMALL_BLUR, 0, BLUR_UNIT);
	k = zy_unit(n, cpx, sc);                   /* units a design unit */
	cell = (float)cpx / sc;                     /* units a cell */
	w = (int)ceilf((float)f.w * cell / BLUR_UNIT) + 2 * bs.m;
	ht = (int)ceilf((float)f.h * cell / BLUR_UNIT) + 2 * bs.m;
	a = calloc((size_t)w * ht, sizeof *a);
	line = malloc((size_t)(w > ht ? w : ht) * sizeof *line);
	if (!a || !line) goto out;
	for (y = 0; y < ht; y++)
		for (x = 0; x < w; x++) {
			const int cx = (int)floorf(((float)(x - bs.m) + 0.5f) * BLUR_UNIT / cell);
			const int cy = (int)floorf(((float)(y - bs.m) + 0.5f) * BLUR_UNIT / cell);

			if (cx >= 0 && cy >= 0 && cx < f.w && cy < f.h && f.c[cy][cx])
				a[(size_t)y * w + x] = 1.0f;
		}
	blur_box3_by(a, w, ht, bs.rad, line);
	if (!(sf = SDL_CreateRGBSurfaceWithFormat(0, w, ht, 32, SDL_PIXELFORMAT_ARGB8888)))
		goto out;
	for (y = 0; y < ht; y++) {
		Uint32 *row = (Uint32 *)((Uint8 *)sf->pixels + (size_t)y * sf->pitch);

		for (x = 0; x < w; x++) {
			float t = a[(size_t)y * w + x];

			t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
			row[x] = (Uint32)(t * 255.0f + 0.5f) << 24 | 0x00FFFFFFu;
		}
	}
	if ((zyper_sh[slot].tex = SDL_CreateTextureFromSurface(r, sf))) {
		SDL_SetTextureBlendMode(zyper_sh[slot].tex, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(zyper_sh[slot].tex, SDL_ScaleModeLinear);
		/* his origin, design (0, 0), from the box's corner */
		zyper_sh[slot].ox = (float)(bs.m * BLUR_UNIT) - (ZYPER_VX + (float)f.i0 * ZYPER_VW / (float)n) * k;
		zyper_sh[slot].oy = (float)(bs.m * BLUR_UNIT) - (ZYPER_VY + (float)f.j0 * ZYPER_VW / (float)n) * k;
		zyper_sh[slot].w = (float)(w * BLUR_UNIT);
		zyper_sh[slot].hh = (float)(ht * BLUR_UNIT);
	}
out:
	if (!zyper_sh[slot].tex)
		fprintf(stderr, "zyper: no shadow at %.0f tall; drawn without\n", h);
	if (sf) SDL_FreeSurface(sf);
	free(line);
	free(a);
	return slot;
}

/* The shadow under Zyper drawn at (cx, cy), `h` tall and cocked `tilt`, at
 * `k` of its strength: 1, or 1 - dim as he goes into the ground. Drawn
 * before him, on Beard only. It stays where he stands: a hop or a breath
 * lifts him off it. */
void zyper_shadow_draw(SDL_Renderer *r, float cx, float cy, float h,
                       float tilt, float k)
{
	const ds_rgb ink = theme()->ink;
	const float sc = render_scale(r);
	int i, n, cpx, gx, gy;
	float ox, oy;

	if (theme_index() != DS_LIGHT || !(k > 0.0f)) return;
	if ((i = zyper_shadow_for(r, h)) < 0 || !zyper_sh[i].tex) return;
	if (k > 1.0f) k = 1.0f;
	/* his origin where draw_zyper_pose puts it */
	zy_grid(h, sc, &n, &cpx);
	zy_origin(n, cpx, sc, cx, cy, &gx, &gy);
	ox = (float)gx / sc - ZYPER_VX * zy_unit(n, cpx, sc);
	oy = (float)gy / sc - ZYPER_VY * zy_unit(n, cpx, sc);
	SDL_SetTextureColorMod(zyper_sh[i].tex, ink.r, ink.g, ink.b);
	SDL_SetTextureAlphaMod(zyper_sh[i].tex, (Uint8)(DS_SHADOW_FOCUS_SMALL_A * k + 0.5f));
	SDL_RenderCopyExF(r, zyper_sh[i].tex, NULL,
	                  &(SDL_FRect){ ox - zyper_sh[i].ox, oy - zyper_sh[i].oy + DS_SHADOW_FOCUS_SMALL_Y,
	                                zyper_sh[i].w, zyper_sh[i].hh },
	                  tilt, &(SDL_FPoint){ zyper_sh[i].ox, zyper_sh[i].oy },
	                  SDL_FLIP_NONE);
}

/* Zyper's whole body from the side, Try It's hero (src/zyperbody.c), with
 * the cell round him: each cell a whole number of the panel's pixels (2 of
 * the Pixel 2's) and on its grid, his feet on `ground`, facing left when
 * `face` is negative, and a shadow under him `shadow` of its width (a jump
 * makes it smaller). */
/* His z's from the cell whose top left is (ax, ay) panel pixels, cells of
 * `cpx` pixels, toward `face`: each z's place from zy_zee_at, never
 * turned (a z read backwards is no z), `alpha` of each */
static void zees(SDL_Renderer *r, int ax, int ay, int cpx, int face, uint32_t t, float alpha)
{
	const float sc = render_scale(r), cell = (float)cpx / sc;
	int i;

	if (alpha <= 0.0f) return;
	SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
	for (i = 0; i < ZY_ZEES; i++) {
		uint8_t c[ZY_ZEE_MAX][ZY_ZEE_MAX];
		int dx, dy, w, h, x, y, x0, y0;
		const float a = zy_zee_at(i, t, &dx, &dy) * (alpha > 1.0f ? 1.0f : alpha);

		if (a <= 0.01f) continue;
		zy_zee(i, c, &w, &h);
		x0 = face < 0 ? ax - (dx + w - 1) * cpx : ax + dx * cpx;
		y0 = ay - (dy + h - 1) * cpx;
		for (y = 0; y < h; y++)
			for (x = 0; x < w; x++) {
				const uint32_t rgb = zy_rgb[c[y][x]];

				if (!c[y][x]) continue;
				SDL_SetRenderDrawColor(r, (Uint8)(rgb >> 16), (Uint8)(rgb >> 8), (Uint8)rgb, (Uint8)(255.0f * a + 0.5f));
				SDL_RenderFillRectF(r, &(SDL_FRect){ (float)(x0 + x * cpx) / sc, (float)(y0 + y * cpx) / sc, cell, cell });
			}
	}
}

void draw_zyper_zees(SDL_Renderer *r, float cx, float cy, float h, float ax, float ay, uint32_t t,
                     float alpha)
{
	const float sc = render_scale(r);
	int n, cpx, gx, gy;

	zy_grid(h, sc, &n, &cpx);
	zy_origin(n, cpx, sc, cx, cy, &gx, &gy);
	/* on the head's own cells: the anchor at the nearest of them */
	zees(r, gx + (int)lroundf((ax * sc - (float)gx) / (float)cpx) * cpx,
	     gy + (int)lroundf((ay * sc - (float)gy) / (float)cpx) * cpx, cpx, 1, t, alpha);
}

void draw_zyper_body(SDL_Renderer *r, const zy_body_pose *p, int face, float cx, float ground,
                     float shadow, uint32_t now, const zy_body_extra *ex)
{
	uint8_t cells[ZY_BODY_ROWS][ZY_BODY_COLS];
	uint32_t px[ZY_BODY_ROWS * ZY_BODY_COLS];
	const float sc = render_scale(r);
	float cell, sw, sx = 0.0f, lift = 0.0f, gy;
	SDL_FRect d;
	int x, y;

	if (!g_body_tex) {
		g_body_tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
		                               ZY_BODY_COLS, ZY_BODY_ROWS);
		if (!g_body_tex) return;
		SDL_SetTextureScaleMode(g_body_tex, SDL_ScaleModeNearest);
		SDL_SetTextureBlendMode(g_body_tex, SDL_BLENDMODE_BLEND);
	}
	zy_body(p, now, cells);
	zy_outline(&cells[0][0], ZY_BODY_COLS, ZY_BODY_ROWS, ZY_BODY_COLS);
	for (y = 0; y < ZY_BODY_ROWS; y++)
		for (x = 0; x < ZY_BODY_COLS; x++) {
			const uint8_t k = cells[y][x];
			const uint32_t rgb = k == ZY_CAPE ? (ex ? ex->cape : 0) : k == ZY_CAPE_IN ? (ex ? ex->cape_in : 0) : zy_rgb[k];

			px[y * ZY_BODY_COLS + x] = k ? 0xFF000000u | rgb : 0;
		}
	SDL_UpdateTexture(g_body_tex, NULL, px, ZY_BODY_COLS * (int)sizeof px[0]);

	cell = roundf(ZY_BODY_CELL * sc);
	if (cell < 1.0f) cell = 1.0f;
	cell /= sc;
	/* off his place as he flies, by whole cells */
	if (ex) {
		sx = roundf(ex->sx / cell) * cell;
		lift = roundf(ex->lift / cell) * cell;
	}
	d.w = ZY_BODY_COLS * cell;
	d.h = ZY_BODY_ROWS * cell;
	d.x = roundf((cx + sx - d.w / 2) * sc) / sc;
	/* the ground is under the grid's last row but one */
	gy = roundf((ground - (ZY_BODY_ROWS - 1) * cell) * sc) / sc;
	d.y = gy - lift;
	sw = roundf(shadow * 9.0f) * cell;
	SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(r, 0, 0, 0, 61);
	if (sw > 0.0f) SDL_RenderFillRectF(r, &(SDL_FRect){ d.x + d.w / 2 - sw, gy + (ZY_BODY_ROWS - 1) * cell, 2 * sw, cell });
	SDL_RenderCopyExF(r, g_body_tex, NULL, &d, 0.0, NULL, face < 0 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
	if (ex && ex->zees > 0.0f) {
		const int cpx = (int)lroundf(cell * sc);
		int col, row;

		zy_body_zee_cell(&col, &row);
		if (face < 0) col = ZY_BODY_COLS - 1 - col;
		zees(r, (int)lroundf(d.x * sc) + col * cpx, (int)lroundf(d.y * sc) + row * cpx, cpx, face, ex->zees_t,
		     ex->zees);
	}
}

void zyper_textures_free(void)
{
	int i;

	for (i = 0; i < ZYPER_FRAMES; i++) frame_free(i);
	for (i = 0; i < ZYPER_SHADOWS; i++) {
		if (zyper_sh[i].tex) SDL_DestroyTexture(zyper_sh[i].tex);
		memset(&zyper_sh[i], 0, sizeof zyper_sh[i]);
	}
	if (g_body_tex) SDL_DestroyTexture(g_body_tex);
	g_body_tex = NULL;
}

/* The corner, Diatom's warning and Auto Off share one reading. Capacity stays
 * at five seconds; the cable is read every 200 ms, including while no frame
 * is drawn (idle_due -> on_charger). Only a changed reading asks for a frame.
 * redraw_now also holds the status corner's radio forks back for that frame. */
static battery_poll g_battery;
static batt_eta     g_eta;
/* The last known average use, ms a percent (battery_eta.h), 0 for none,
 * and what the card holds of it */
static uint32_t     g_use, g_use_kept;

static void battery_use_keep(void);

bool battery_now(int *pct, bool *charging)
{
	static bool was;
	uint32_t now = plat_now_ms();

	if (battery_poll_update(&g_battery, now, plat_battery)) redraw_now();
	/* The cable ends a discharge: its average, if trusted, is the use the
	 * next one starts from. Before the reading below clears it */
	if (g_battery.charging && !was) battery_use_keep();
	/* A full charge asked for ends with the cable out, or full */
	if (was && !g_battery.charging) charge_full_end();
	if (g_battery.valid && g_battery.pct >= 100) charge_full_end();
	was = g_battery.charging;
	/* Every reading goes to the time-left estimate, whatever draws or does
	 * not: the falls it learns from happen with the screen as it is. It
	 * compares one int and returns, until the percent changes. */
	batt_eta_note(&g_eta, now, g_battery.valid ? g_battery.pct : -1, g_battery.charging);
	if (pct) *pct = g_battery.pct;
	if (charging) *charging = g_battery.charging;
	return g_battery.valid;
}

int battery_minutes_left(void)
{
	return battery_minutes_left_with(-1, 0);
}

int battery_minutes_left_with(int gauge_min, int gauge_weight)
{
	uint32_t now = plat_now_ms();

	battery_now(NULL, NULL);
	return batt_left_now(batt_use_minutes(&g_eta, now, g_use, BATT_EMPTY_PCT), gauge_min, gauge_weight,
	                     batt_eta_minutes(&g_eta, now, BATT_EMPTY_PCT), batt_eta_weight(&g_eta, now));
}

/* The device's database keys of what battery_eta_keep keeps: the average
 * since the last charge, and the last known average use (ms a percent) */
#define BATT_ETA_KEY "battery_since_charge"
#define BATT_USE_KEY "battery_use"

/* The average since the charge, once trusted whole, as the last known use,
 * written to the card when it changed */
static void battery_use_keep(void)
{
	g_use = batt_use_learn(&g_eta, plat_now_ms(), g_use);
	if (g_use == g_use_kept) return;
	if (db_set_int(db_dev(), BATT_USE_KEY, (int)g_use)) g_use_kept = g_use;
	fprintf(stderr, "battery: the last known average use is %u s a percent\n", (unsigned)(g_use / 1000u));
}

void battery_eta_keep(void)
{
	char line[BATT_ETA_SAVED];

	battery_now(NULL, NULL);
	battery_use_keep();
	batt_eta_save(&g_eta, plat_now_ms(), line, sizeof line);
	if (line[0]) db_set_str(db_dev(), BATT_ETA_KEY, line);
	else db_del(db_dev(), BATT_ETA_KEY);
}

void battery_eta_restore(void)
{
	char line[BATT_ETA_SAVED];
	int use = db_get_int(db_dev(), BATT_USE_KEY, 0);

	/* The last known use stays on the card, across charges: the time shows
	 * from the first reading (battery_eta.h) */
	if (use > 0 && batt_use_valid((uint32_t)use)) {
		g_use = g_use_kept = (uint32_t)use;
		fprintf(stderr, "battery: the last known average use, %u s a percent\n", (unsigned)(g_use / 1000u));
	}
	if (!db_get_str(db_dev(), BATT_ETA_KEY, line, sizeof line, "") || !line[0]) return;
	batt_eta_load(&g_eta, line);
	/* Taken back once: a start that ends without a power-off (a crash, a
	 * power cut) leaves nothing for the next one to trust */
	db_del(db_dev(), BATT_ETA_KEY);
	fprintf(stderr, "battery: the use since the last charge kept from before the power-off (%s)%s\n", line,
	        g_eta.kept ? "" : ": not read");
}

/* Too low to go on, cached as battery_level is. Asked by every screen through
 * idle_due, and by the game's wait loop (plat_resident_on_battery_empty), so
 * an empty battery ends things the way the power button does: a game saves
 * on its way out, and power_off follows. A reading every five seconds, and
 * the rule is src/battempty.h's: the level at BATT_EMPTY_PCT or under twice
 * in a row, or the voltage under the device's empty voltage three times in a
 * row whatever the level says, so one stray reading never powers the device
 * off. The voltage is read only off the charger, and only where the device
 * has an empty voltage: the charging screen's reading (plat_charge_read),
 * the gauge's voltage_avg under the load of the moment. */
bool battery_empty(void)
{
	static unsigned     last;
	static bool         primed;
	static batt_empty   run;
	static batt_verdict verdict;
	unsigned now = plat_now_ms();

	if (!primed || now - last >= 5000) {
		int  pct = -1, mv = 0, empty_mv = plat_profile()->batt_empty_mv;
		bool charging = false, ok;
		batt_verdict was = verdict;
		ch_reading r;

		primed = true;
		last = now;
		ok = plat_battery(&pct, &charging);
		if (ok && !charging && empty_mv > 0 && plat_charge_read(&r)) mv = r.mv;
		verdict = batt_empty_note(&run, ok, pct, charging, mv, empty_mv);
		if (verdict != BATT_FINE && was == BATT_FINE) {
			if (verdict == BATT_EMPTY_VOLTAGE)
				fprintf(stderr, "battery: %d mV, under %d mV on %d readings in a row, at %d%%; empty, powering off\n",
				        mv, empty_mv, BATT_EMPTY_MV_READINGS, pct);
			else
				fprintf(stderr, "battery: %d%%, empty; powering off\n", pct);
		}
	}
	return verdict != BATT_FINE;
}

/* A job is running in the background, and Auto Off waits for it
 * (src/taskhold.h).
 *
 * THE ONE PLACE. Every job that runs with nobody pressing anything - the
 * Downloads lanes (covers, videos, names and details, achievements, cheats),
 * System Update's download and install, PortMaster's installer, the library
 * read again, the second card read, checked, repaired or listed, Storage's
 * walk, File Transfer's copies, MP4's covers, an SSH session - holds Auto
 * Off the way the charger does. A job that is a state of its own is asked
 * here, each from its own state; a job that is a loop says so with
 * task_note. A new job is one of the two, never a clock reset of its own:
 * three of them held the clock each their own way and the rest did not hold
 * it at all. Which of them holds, and the game's exception, is
 * task_holding's, where a check reaches it.
 *
 * Asked by idle_due for every screen, and by the game's SETIDLE, which hands
 * Diatom the same answer. The reason is said once in the log when it changes,
 * so "why did it not turn off" has an answer on a card read afterwards. */
bool long_task_busy(void)
{
	static const char *said;
	const task_asked asked = {
		.update       = up_working(),
		.scraper      = art_running(),
		.achievements = radl_running(),
		.cheats       = cheats_running(),
		.portmaster   = pm_installing(),
		.library      = lib_read_busy(),
		.in_game      = dlq_in_game(),
	};
	const char *what = task_holding(&asked, plat_now_ms());

	if (what != said && (!what || !said || strcmp(what, said))) {
		if (what) fprintf(stderr, "idle: Auto Off waits, %s is running\n", what);
		else      fprintf(stderr, "idle: Auto Off is back, nothing long is running\n");
		said = what;
	}
	return what != NULL;
}

/* What keeps the countdown from running: the charger or a long task. The
 * music is the screens' own, and is added by idle_due. */
bool idle_held(void)
{
	/* Desk mode as the Link Cable's joiner (ZYPEROS_DESK_LINK_CABLE): a
	 * test with a Pixel 2 that hosts, nobody at this keyboard for minutes */
	return on_charger() || long_task_busy() || link_desk_holds_idle();
}

/* Has the player been away long enough to power the device off?
 *
 * The gathering half; the policy is idle_check, in src/idle.c, where a check
 * can reach it. This part is the three things only the launcher knows: the
 * setting, whether any button is down or a stick pushed, and whether the
 * charger is in.
 *
 * Every screen the launcher draws polls input in its own loop, and Auto Off
 * lived in exactly one of them: the shelf. The other seven simply held the
 * device on - both menus, Wi-Fi, About, Cheevos, the slot strip and the
 * keyboard. A menu left open is not evidence that somebody is there, it is
 * evidence somebody WAS; pausing because something else came up is the most
 * ordinary way there is to walk away from a device still switched on.
 *
 * Called beside each loop's existing power-button check, because that is what
 * the answer means. A device left alone does what the power button does -
 * already the rule for Diatom's IDLE during a game. `grep -n idle_due` is the
 * list of screens that honor it, and it should have no gaps. */
bool idle_due(app *a)
{
	bool input = false;
	int b;

	/* Every screen's loop comes through here, so the heat is read on all of
	 * them, and a warning that comes due over a menu waits for the home */
	heat_tick();
	if (battery_empty()) return true;
	a->idle.seconds = a->auto_off;
	for (b = 0; b < IN_COUNT && !input; b++)
		input = a->in.pressed[b] || a->in.down[b];
	/* A stick off its dead middle is a hand on the device too, a button or
	 * not. The sticks' calibration, its Try It and the tutorial's sticks
	 * step read them as they are (plat_sticks_raw), where no push of theirs
	 * is a button, and a push short of the d-pad's line is none anywhere:
	 * counting buttons alone, a player using nothing but the sticks there
	 * was nobody, and Auto Off turned the handheld off under them. */
	if (!input) input = plat_sticks_pushed();

	/* Music playing HOLDS the clock the way the charger does, rather than
	 * counting as input: an album is somebody using the device with nobody
	 * touching it, and when it stops the countdown starts fresh. */
	return idle_check(&a->idle, plat_now_ms(), input, idle_held() || mp4c_playing());
}
