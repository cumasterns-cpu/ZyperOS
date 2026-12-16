/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef ZYPEROS_STORAGE_PAGE_H
#define ZYPEROS_STORAGE_PAGE_H

/* MENU > Storage's page, as it is drawn (DESIGN.md 11.32): the heading, the
 * room used and free, one stacked bar and its legend, a list of rows with
 * the focused one's facts under it; or, the first time, Zyper over the
 * measuring. What the rows are and what A does is src/main.c's
 * (storage_screen); the numbers are src/storage.h's. Everything here draws
 * from a page the caller fills, so a shot draws exactly what the screen
 * does. */
#include <SDL.h>
#include <stdbool.h>

#include "ds/tabs.h"

#define SP_PARTS   8
#define SP_VALUE   32
#define SP_CAPTION 256

typedef enum {
	SP_ICON_NONE,     /* a game: its name at the row's start */
	SP_ICON_TEX,      /* a design's still (res/system-icons), 128 square */
	SP_ICON_ZYPER,    /* Zyper's face: ZyperOS */
	SP_ICON_SPARK,    /* a recommendation */
	SP_ICON_GLYPH     /* a stroke mark (src/ds/glyph.h), 48 square: Eject */
} sp_icon;

typedef struct {
	const char *name;
	char value[SP_VALUE];
	char caption[SP_CAPTION];   /* the line under the list while it is focused */
	sp_icon icon;
	SDL_Texture *tex;
	int glyph;                  /* SP_ICON_GLYPH's ui_glyph */
	bool ink;                   /* the value in **accent-ink**: a switch that is Off */
	bool rule_after;            /* the recommendations end under it */
	int kind, index;            /* the caller's: what A does here */
} sp_row;

/* A part of the bar, and its legend's dot */
typedef struct {
	unsigned long long bytes;
	SDL_Color col;
	bool stripes;               /* not measured yet */
	const char *name;           /* NULL: in the bar, not the legend */
	char value[SP_VALUE];       /* the legend's size, or empty */
} sp_part;

typedef struct {
	const char *heading;
	char heading_right[SP_VALUE];   /* the card's size, meta, at the heading's right */
	const char *used_fmt;           /* "%s used": the number drawn as a title */
	char used[SP_VALUE];
	char right[48];                 /* "7.4 GB free", "116 games" */
	SDL_Texture *head_tex;          /* a design's still, left of the numbers */
	const char *sort_label;         /* the list's order, beside X under it */
	sp_part part[SP_PARTS];
	int nparts;
	unsigned long long whole;       /* the bar's whole: the card, or the system */
	sp_row *rows;
	int nrows, sel;
	/* The first measure: Zyper, the line under him and the system it is in */
	bool measuring;
	const char *measure_line;
	char measure_at[96];
	const char *note;               /* the foot line when there is no list */
	/* Zyper, drawn by the caller (src/zyperdraw.c, which the checks that
	 * link this file do not): about (cx, cy), `h` tall, his head at `tilt`,
	 * his shadow under him when `shadow` */
	void (*zyper)(SDL_Renderer *r, float cx, float cy, float h, float tilt, bool shadow);
	/* A page with a tab for each card (DESIGN.md 11.32): the tab row in
	 * place of the heading, heading_right beside R1, everything under it
	 * SP_TAB_OFF lower, and the list sliding in on a turn, at `tabs_p` of
	 * the move (ds_tabs_p). NULL: the heading. */
	const ds_tabs *tabs;
	float tabs_p;
	/* A card's tab with nothing to measure (no card, ejected, being read):
	 * its mark (a ui_glyph) at 96, its line, the line under it, and its
	 * keys at the foot, in place of the numbers and the list */
	const char *blank, *blank_sub;
	int blank_mark;
	const char *const *foot_keys;
	const char *const *foot_words;
	int nfoot;
	/* The time between the repeats of the Up or Down held (in_held_every),
	 * 0 for a press: the list held goes faster the longer it is held, and
	 * the fill and the window glide as much quicker, as every list's do
	 * (DESIGN.md 11.3) */
	unsigned every;
} sp_page;

/* Where the list is: the focus fill and the window, gliding to the cursor;
 * `every`, the held repeat the last move came on (repeat_paced) */
typedef struct {
	int sel;
	float fill_from, fill_to, top_from, top_to;
	unsigned t0, sel_at, every;
	bool ready;
} sp_motion;

/* Rows that fit the window, for the caller's scrolling */
int sp_rows_fit(void);

/* The page, over the ground the caller has cleared */
void sp_draw(SDL_Renderer *r, const sp_page *p, sp_motion *m, unsigned now);

/* True while the fill or the window is still moving, for the redraw clock */
bool sp_moving(const sp_motion *m, unsigned now);

/* How many lines a row's caption takes under the list, up to 3: the page
 * draws two at most */
int sp_caption_lines(const char *text);

#endif
