/* SPDX-License-Identifier: GPL-3.0-only OR MPL-2.0 */
/* Vendored from ZyperOS src/canvasfit.h, which is where it is changed: the
 * launcher, this port and portkeys get the same canvas from a panel, and
 * draw the launcher's pictures at the same scale on it. Copy it back here
 * whole, below this note, when it changes there: make check fails while the
 * two differ (tools/check-copies.py). */
#ifndef ZYPEROS_CANVASFIT_H
#define ZYPEROS_CANVASFIT_H

/* The canvas a panel gets, and how it goes on that panel, for every program
 * that draws in the launcher's units: the launcher (src/canvas.h), its copy
 * of the canvas onto a panel (src/device/pixel2.c), Diatom's ports (the
 * level bar, On-Screen Stats and the notices over a game) and portkeys (the
 * same over a port). Plain C and nothing else, so Diatom carries a copy
 * (diatom/port/canvasfit.h) and the checks compile it alone.
 *
 * The canvas is at least 1024 units wide and at least 768 high, and has
 * the panel's shape on the 8-unit grid (DESIGN.md 2): 1024 x 768 on 4:3,
 * 1368 x 768 on 16:9, 1024 x 1024 on 1:1. A panel wider than 4:3 gives the
 * canvas more width, a narrower one more height; the 4:3 block, 1024 x 768,
 * fits in every canvas. And a unit is never larger on the glass than
 * CANVAS_H_UM over CANVAS_H: a panel whose lit height is more than that
 * gets a taller canvas, at its own shape, so a row and a letter are the
 * same size in millimetres on every larger panel and the panel shows more
 * of them (the Smart Pro's 61.8 mm: 1624 x 912, where the shape alone made
 * 1368 x 768 and every letter 1.18 times the R36S's). It fills the panel,
 * which shows a unit at the panel's height over the canvas's: 0.625 pixels
 * on the 640x480 panels (the GKD Pixel 2, the R36S), 1 on the Brick's
 * 1024x768, 0.789 on the Smart Pro's 1280x720, 0.682 on the R36S Plus's
 * 720x720. A program that knows only its surface (Diatom, portkeys) gets
 * the canvas the launcher has from the surface's shape and the panel's lit
 * height, as the launcher gets it from its profile's (Diatom from the
 * launcher's RUN line, portkeys from the profile the boot names): the
 * panels have square pixels. */

/* The 4:3 block: the least a canvas is each way */
#define CANVAS_W     1024
#define CANVAS_H     768
/* The lit height CANVAS_H units span at most, in micrometres: 52.5 mm, the
 * 3.5-inch 4:3 panel's (the R36S's), the largest a unit is on any glass */
#define CANVAS_H_UM  52500
/* The most it is each way: twice the 4:3 block's, a panel up to 105 mm
 * high, from a 1:1 panel to a 2:1 one */
#define CANVAS_W_MAX 2048
#define CANVAS_H_MAX 1536

typedef struct { int w, h; } canvasfit_size;
typedef struct { int x, y, w, h; } canvasfit_box;

/* x / 8 to the nearest whole number, times 8: a length on the 8-unit grid,
 * x being num / den units */
static inline long canvasfit_grid(long num, long den)
{
	return (num * 2 + den * 8) / (den * 16) * 8;
}

/* The least height a panel lit `lit_h_mm` high takes, on the grid: its lit
 * height at CANVAS_H units for each CANVAS_H_UM, up to the next 8 units, so
 * a unit is never larger than that; 0 for a height it cannot read */
static inline long canvasfit_lit_h(float lit_h_mm)
{
	const long um = lit_h_mm > 0.0f ? (long)(lit_h_mm * 1000.0f + 0.5f) : 0;
	const long h = (um * CANVAS_H + CANVAS_H_UM - 1) / CANVAS_H_UM;

	return (h + 7) / 8 * 8;
}

/* The canvas for a panel of this shape and this lit height (its profile's
 * screen.active_h_mm, landscape): CANVAS_H times the shape wide and
 * CANVAS_W over the shape high, each to the nearest 8 units, at least the
 * 4:3 block; one of the two is the block's own. Then, where the lit height
 * asks for more height than that (canvasfit_lit_h), that height, and the
 * shape's width at it. At most CANVAS_W_MAX x CANVAS_H_MAX. A shape it
 * cannot read (a zero) is 4:3's; a height it cannot read (0) asks for no
 * more height. */
static inline canvasfit_size canvasfit_for(int shape_w, int shape_h, float lit_h_mm)
{
	canvasfit_size c = { CANVAS_W, CANVAS_H };
	long w, h, lit;

	if (shape_w <= 0 || shape_h <= 0) return c;
	w = canvasfit_grid((long)CANVAS_H * shape_w, shape_h);
	h = canvasfit_grid((long)CANVAS_W * shape_h, shape_w);
	if (w < CANVAS_W) w = CANVAS_W;
	if (h < CANVAS_H) h = CANVAS_H;
	lit = canvasfit_lit_h(lit_h_mm);
	if (lit > h) {
		h = lit;
		w = canvasfit_grid(h * shape_w, shape_h);
		if (w < CANVAS_W) w = CANVAS_W;
	}
	c.w = (int)(w > CANVAS_W_MAX ? CANVAS_W_MAX : w);
	c.h = (int)(h > CANVAS_H_MAX ? CANVAS_H_MAX : h);
	return c;
}

/* Whether canvas `c` has the shape of a panel W x H pixels: one of its
 * sides is the other at the panel's shape, to the nearest 8 units. Every
 * canvas canvasfit_for makes for that shape has it, whatever its height. */
static inline int canvasfit_shaped(canvasfit_size c, int panel_w, int panel_h)
{
	return c.w == canvasfit_grid((long)c.h * panel_w, panel_h) ||
	       c.h == canvasfit_grid((long)c.w * panel_h, panel_w);
}

/* Where canvas `c` goes on a panel W x H pixels as it is seen (landscape):
 * the whole panel when `c` has the panel's shape (canvasfit_shaped), which
 * is a unit at H / c.h both ways but for the 8-unit grid's part of a pixel
 * across (the Smart Pro's 1624 units on 1280 pixels); any other canvas (a
 * profile that is not this panel's) as large as it goes at its own shape,
 * in the middle. Nothing for a panel that cannot be read. */
static inline canvasfit_box canvasfit_place(canvasfit_size c, int panel_w, int panel_h)
{
	canvasfit_box b = { 0, 0, panel_w, panel_h };
	float k;

	if (panel_w <= 0 || panel_h <= 0 || c.w <= 0 || c.h <= 0) {
		b.w = b.h = 0;
		return b;
	}
	if (canvasfit_shaped(c, panel_w, panel_h)) return b;
	k = (float)panel_w / (float)c.w;
	if ((float)panel_h / (float)c.h < k) k = (float)panel_h / (float)c.h;
	b.w = (int)((float)c.w * k + 0.5f);
	b.h = (int)((float)c.h * k + 0.5f);
	b.x = (panel_w - b.w) / 2;
	b.y = (panel_h - b.h) / 2;
	return b;
}

/* A panel's pixels to one unit of canvas `c` on it (canvasfit_place): what
 * the launcher's sizes are multiplied by to be drawn there. 0 for a panel
 * that cannot be read. */
static inline float canvasfit_scale(canvasfit_size c, int panel_w, int panel_h)
{
	const canvasfit_box b = canvasfit_place(c, panel_w, panel_h);

	return b.h > 0 ? (float)b.h / (float)c.h : 0.0f;
}

/* The same on a surface that is the whole panel, in the canvas its own
 * shape and the panel's lit height make: what Diatom and portkeys draw the
 * launcher's pictures at */
static inline float canvasfit_surface_scale(int panel_w, int panel_h, float lit_h_mm)
{
	return canvasfit_scale(canvasfit_for(panel_w, panel_h, lit_h_mm), panel_w, panel_h);
}

#endif
