/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef ZYPEROS_CANVAS_H
#define ZYPEROS_CANVAS_H

/* The canvas: the design space every screen is laid out and drawn in
 * (DESIGN.md 2, "Canvas"), ZYPEROS_SCREEN_W x ZYPEROS_SCREEN_H in
 * src/platform.h.
 *
 * It is at least 1024 x 768 units, the 4:3 block every screen was made in,
 * and has the shape of the handheld's panel (src/canvasfit.h's rule): a
 * panel wider than 4:3 makes it wider, and a narrower one taller, 1024 x
 * 1024 on a 1:1 panel; a 4:3 panel (the GKD Pixel 2, the TrimUI Brick, the
 * R36S) makes it the block itself. And a panel taller on the glass than the
 * R36S's 52.5 mm makes it taller still, at its shape, so a unit is never
 * larger there than on the R36S: 1624 x 912 on the TrimUI Smart Pro's 61.8
 * mm 16:9, 1056 x 1056 on the R36S Plus's 71.8 mm 1:1, 1184 x 888 on the
 * Brick Pro's 60.2 mm 4:3. So a type size and a row are the same size in
 * units everywhere, and at most the R36S's in millimetres, and a screen
 * takes its places from the canvas's edges, its middle and its columns,
 * never from a typed 1024 or 768, so it fits whatever room the handheld
 * gives it: more columns on a wide canvas, more rows on a tall one.
 *
 * Set once at the start from the device's profile (canvas_init), before
 * anything is drawn or laid out, and again when the host wears another
 * handheld's (--device). A 4:3 handheld up to 52.5 mm high has the 1024 x
 * 768 it always had, unit for unit. */

#include "canvasfit.h"   /* CANVAS_W, CANVAS_H, the most each way, and the rule */
#include "ds/layout.h"   /* DS_FOOT_Y */
#include "device/profile.h"

/* The canvas's width and height in units, for this run (ZYPEROS_SCREEN_W,
 * ZYPEROS_SCREEN_H) */
extern int canvas_w, canvas_h;

/* The width of the canvas for a panel of this shape and lit height
 * (src/canvasfit.h's rule, which the programs that draw over a game in
 * these units share): CANVAS_H times the aspect, to the nearest 8 units,
 * inside CANVAS_W..CANVAS_W_MAX, where the panel is at most 52.5 mm high.
 * 4:3 is 1024, 16:9 is 1368 (1365.3 to the grid), 3:2 is 1152, 1:1 is
 * 1024; a taller panel's is wider at its shape, 16:9 at 61.8 mm 1624. A
 * shape it cannot read (a zero) is 4:3's. CANVAS_W_MAX sizes what is kept
 * a whole row of the canvas long, and CANVAS_H_MAX what is kept a whole
 * column high. */
int canvas_w_for(int aspect_w, int aspect_h, float lit_h_mm);

/* The canvas for this handheld, from its profile's panel shape and its
 * glass's lit height */
void canvas_init(const device_profile *p);

/* Whether this canvas is wider than 4:3: the wide size class, where a
 * screen may lay its parts out side by side. By its shape, not its width
 * (wider than 4:3 at its height, to the grid): a taller glass's 4:3 or 1:1
 * canvas is wider than the block too (the Brick Pro's 1184, the R36S Plus's
 * 1056) and has no room beside a column */
static inline int canvas_wide(void)
{
	return canvas_w > canvasfit_grid((long)canvas_h * CANVAS_W, CANVAS_H);
}

/* The widest a panel over the screen is: the 4:3 block's width. A panel
 * over a game or a page (the in-game menu, MENU's pages) keeps its 4:3
 * width on a wider canvas, in the middle (my pick, 2026-11-20). */
static inline int canvas_panel_room(void) { return CANVAS_W; }

/* The 4:3 block in the canvas's middle: its left edge and its top. A
 * composition made as one piece for 1024 x 768 units (a page's picture
 * beside its words, a dialog's stage, the shelf's covers over their names)
 * goes there whole on a wider or a taller canvas; 0 and 0 on a 4:3 one.
 * What lines up with an edge of the screen (the top bar, the key hints at
 * the foot) keeps to that edge instead, and a list fills the room between
 * them with more rows. */
static inline int canvas_col_x(void) { return (canvas_w - CANVAS_W) / 2; }
static inline int canvas_row_y(void) { return (canvas_h - CANVAS_H) / 2; }

/* The height past the 4:3 block's, 0 on a 4:3 or a wider canvas: what a
 * part made for the block's foot moves down by to keep to the canvas's
 * bottom edge (the key hints at DS_FOOT_Y, Zyper's corner), and what a list
 * or a panel of rows grows by */
static inline int canvas_more_h(void) { return canvas_h - CANVAS_H; }

/* Every screen's foot: the key hints' middle (DS_FOOT_Y on the 4:3 block),
 * by the canvas's bottom edge on any canvas */
static inline int canvas_foot_y(void) { return DS_FOOT_Y + canvas_more_h(); }

/* How many cells `cell` wide a row `w` wide holds, `min_gap` at least
 * between them, from 1 to `max`. A wider canvas fills its room with more
 * cells, not with wider gaps: the Scraper's and the Downloads' runs show
 * three covers a row on a 4:3 canvas, five on the Smart Pro's. */
static inline int canvas_fit_cols(int w, int cell, int min_gap, int max)
{
	const int n = (w + min_gap) / (cell + min_gap);

	return n < 1 ? 1 : n > max ? max : n;
}

#endif
