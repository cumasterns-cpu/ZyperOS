/* SPDX-License-Identifier: GPL-3.0-only */
#include "update_screen.h"

#include "aout_route.h"
#include "app.h"
#include "design.h"
#include "linebreak.h"
#include "panel.h"
#include "place.h"
#include "theme.h"
#include "ui.h"
#include "ds/flex.h"     /* the page's bands, laid out by rules */
#include "ds/layout.h"
#include "ds/mark.h"      /* the more marks */
#include "uisound.h"
#include "zyperdraw.h"
#include "zypermark.h"
#include "levels.h"

#include <SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* MENU > System Update (src/sysupdate.h, docs/updates.md): the full page,
 * My pick in the update lab (2026-11-05), DESIGN.md 11.17. Zyper at the
 * left, the versions in **title**, the line under them in **meta**, the
 * release's What's New, one bar (or one line where it goes), and the
 * buttons at the foot. The work is the update program's, which goes on when
 * B leaves; this page starts it and draws what it says. */
#define UP_X       90                         /* the page's left and right edge */
#define UP_W       (ZYPEROS_SCREEN_W - 2 * UP_X)
/* What's New's more marks' middle: past its lines' end, in the margin */
#define UP_MORE_X  (UP_X + UP_W + DS_GRID + DS_MORE_W / 2)
/* The page is one column of bands between those edges, laid out by rules
 * (src/ds/flex.h, update_page_draw): the heading's, the versions' (Zyper at
 * its left), What's New taking what is left, the bar's, and the keys on
 * every screen's foot. Each band's height, and where its parts sit in it: */
#define UP_HEAD_H   132   /* the heading in its middle (66) */
#define UP_TOP_H    196   /* Zyper's middle 100 down, 68 in; the versions 68 down, 180 in; the line under them 138 down, 182 in */
#define UP_BAR_H    128   /* the bar 4 down, its words 58 down; a line where it goes ends 32 down */
#define UP_KEY_H    48    /* the keys' glyphs */
#define UP_LINE_IN  20    /* What's New's first line's middle from its band's top, and its last from the foot */

/* What's New: the release's own points, the list's "note" lines, signed with
 * it; the first UP_NOTES, each whole (a list from tools/update-pack.py since
 * 2026-11-11 carries them uncut; one before, cut at 110 with "...") */
int up_notes(char out[UP_NOTES][UP_NOTE_W])
{
	char p[512], line[UP_NOTE_W + 8];
	FILE *f;
	int n = 0;

	/* A system update's notes are in its own list */
	up_path(p, sizeof p, "latest-system.txt");
	if (access(p, R_OK)) up_path(p, sizeof p, "latest.txt");
	f = fopen(p, "r");
	while (f && n < UP_NOTES && fgets(line, sizeof line, f)) {
		if (strncmp(line, "note ", 5)) continue;
		line[strcspn(line, "\n")] = 0;
		snprintf(out[n++], UP_NOTE_W, "%s", line + 5);
	}
	if (f) fclose(f);
	return n;
}

/* What's New's "more above" (up) or "more below" mark: a small triangle in
 * **text-dim**, centered on x, its flat side at y */
static void up_arrow_v(SDL_Renderer *r, int x, int y, bool up)
{
	ds_more(r, (float)x, (float)y, up, UI_TEXT_DIM);
}

/* The arrow between the versions, drawn: the faces have no U+2192. A shaft
 * and a head, `w` long, centered on (x, mid), in **text-dim**. */
static void up_arrow(SDL_Renderer *r, int x, int mid, int w)
{
	SDL_Color c = UI_TEXT_DIM;
	SDL_Vertex v[3];
	int t = 6, hw = 16, hh = 15, i;
	SDL_Rect shaft = { x, mid - t / 2, w - hw + 2, t };

	ui_round_rect(r, &shaft, t / 2, c);
	v[0].position = (SDL_FPoint){ (float)(x + w - hw), (float)(mid - hh) };
	v[1].position = (SDL_FPoint){ (float)(x + w), (float)mid };
	v[2].position = (SDL_FPoint){ (float)(x + w - hw), (float)(mid + hh) };
	for (i = 0; i < 3; i++) { v[i].color = c; v[i].tex_coord = (SDL_FPoint){ 0, 0 }; }
	SDL_RenderGeometry(r, NULL, v, 3, NULL, 0);
}

/* The page's heading is the caller's: System Update's, or Install
 * PortMaster's, which is this page with its own words (src/pminstall.h).
 * `notes` are the points under the line, What's New on System Update's.
 * `icon`, PortMaster's (pm_icon_tex), stands where Zyper does, NULL for him. */
/* What's New's lines, from its first UP_LINE_IN under its band's top (348)
 * every UP_NOTE_STEP, as many as reach UP_LINE_IN over its foot (548), or
 * 56 over the bar's band's foot (640) where no bar or line takes it: a
 * point's lines balanced in **meta**, its lead
 * ("**USB Accessories:**" in the release notes, the words before its first
 * ": ") in **text** and the rest in **text-soft**, a dot at its first line,
 * and air between points. Scrolled a line at a time (up and down); an
 * arrow at the right says there is more above or below. */
#define UP_NOTE_STEP 42
#define UP_NOTE_GAP  14
#define UP_NOTE_LINES 8

typedef struct { const char *text; int len, lead, first; } up_note_line;

int g_up_scroll;           /* What's New's first line on screen */
static bool g_up_more;            /* ...and lines below the last on screen */

/* `text` filled onto lines of `maxw` a word at a time, as a page of text
 * is set (a balanced line, ui_balance_lines, is for a title or a message
 * of two or three: over seven lines it set a point narrow and ragged). A
 * word wider than a line goes on one of its own, cut there with the
 * fitter's ellipsis, which says so on a host (the fit check). The count. */
static int up_fill_lines(TTF_Font *f, const char *text, int maxw, int cap, char lines[][LB_LINE])
{
	char line[LB_LINE] = "", tryl[LB_LINE];
	const char *p = text;
	int n = 0;

	while (*p && n < cap) {
		const char *e;
		size_t wl;

		while (*p == ' ') p++;
		if (!*p) break;
		e = strchr(p, ' ');
		wl = e ? (size_t)(e - p) : strlen(p);
		snprintf(tryl, sizeof tryl, "%s%s%.*s", line, line[0] ? " " : "", (int)wl, p);
		/* A "word" wider than the line: Chinese or Japanese, set without
		 * spaces, which the line breaker breaks between characters */
		if (!line[0] && ui_text_width(f, tryl) > maxw)
			return ui_balance_lines(f, text, maxw, cap, lines);
		if (!line[0] || ui_text_width(f, tryl) <= maxw) {
			snprintf(line, sizeof line, "%s", tryl);
			p += wl;
			continue;
		}
		ui_fit_text(f, line, lines[n++], LB_LINE, maxw);
		line[0] = '\0';
	}
	if (line[0] && n < cap) ui_fit_text(f, line, lines[n++], LB_LINE, maxw);
	else if (*p) ui_fit_text(f, text, lines[n - 1], LB_LINE, 1);   /* more than cap lines: said */
	return n;
}

/* Every line of the points, in order, into out (up to cap), with where
 * each starts; the count */
static int up_note_lines(TTF_Font *fs, const char *const *notes, int nnotes,
                         char buf[][LB_LINE], up_note_line *out, int cap)
{
	int i, k, n = 0;

	for (i = 0; i < nnotes && n < cap; i++) {
		char lines[UP_NOTE_LINES][LB_LINE];
		const char *colon = strstr(notes[i], ": ");
		int lead = colon && colon - notes[i] <= 60 ? (int)(colon - notes[i]) + 1 : 0;
		int m = up_fill_lines(fs, notes[i], UP_W - 40, UP_NOTE_LINES, lines);

		for (k = 0; k < m && n < cap; k++, n++) {
			snprintf(buf[n], LB_LINE, "%s", lines[k]);
			out[n].text = buf[n];
			out[n].len = (int)strlen(buf[n]);
			out[n].first = k == 0;
			/* The lead on the first line: the whole line when it is longer */
			out[n].lead = k == 0 ? (lead < out[n].len ? lead : out[n].len) : 0;
		}
	}
	return n;
}

/* What the points' lines are made from: their words and the face (FNV-1a) */
static unsigned up_notes_key(TTF_Font *f, const char *const *notes, int nnotes)
{
	unsigned h = 2166136261u;
	uintptr_t fp = (uintptr_t)f;
	int i;

	for (i = 0; i < (int)sizeof fp; i++) h = (h ^ (unsigned char)(fp >> (8 * i))) * 16777619u;
	h = (h ^ (unsigned)TTF_FontHeight(f)) * 16777619u;
	for (i = 0; i < nnotes; i++) {
		const unsigned char *c = (const unsigned char *)notes[i];

		while (*c) h = (h ^ *c++) * 16777619u;
		h = (h ^ 0xffu) * 16777619u;      /* where one point ends */
	}
	return h;
}

void update_page_draw(app *a, const char *heading, const su_page *p,
                             const char *const *notes, int nnotes, SDL_Texture *icon)
{
	const ds_theme *thm = theme();
	SDL_Renderer *r = a->r;
	TTF_Font *ft = ui_font(UI_F_TITLE), *fl = ui_font(UI_F_LABEL),
	         *fm = ui_font(UI_F_MENU), *fs = ui_font(UI_F_META);
	SDL_Color warn = ui_col(thm->warning, 255);
	int x, i, w, y;
	static ds_flex F;
	SDL_Rect hb, tb, nb, bb, kb;

	{
		const int root = ds_flex_begin(&F, ZYPEROS_SCREEN_W, ZYPEROS_SCREEN_H,
		                               &(ds_box){ .dir = DS_COL,
		                                          .pad = { UP_X, 0, UP_X, CANVAS_H - DS_FOOT_Y - UP_KEY_H / 2 } });
		const int head = ds_flex_add(&F, root, &(ds_box){ .h = UP_HEAD_H });
		const int top = ds_flex_add(&F, root, &(ds_box){ .h = UP_TOP_H });
		const int news = ds_flex_add(&F, root, &(ds_box){ .grow = 1 });
		const int bar = ds_flex_add(&F, root, &(ds_box){ .h = UP_BAR_H });
		const int keys = ds_flex_add(&F, root, &(ds_box){ .h = UP_KEY_H });

		ds_flex_solve(&F);
		hb = ds_flex_rect(&F, head);
		tb = ds_flex_rect(&F, top);
		nb = ds_flex_rect(&F, news);
		bb = ds_flex_rect(&F, bar);
		kb = ds_flex_rect(&F, keys);
	}
	draw_background(a);
	ui_text(r, fl, heading, ZYPEROS_SCREEN_W / 2, ui_cap_y(fl, hb.y + hb.h / 2), 0, UI_TEXT_SOFT);
	if (icon) {
		/* Its 256 square drawn at 0.8, about Zyper's size */
		int iw, ih;

		SDL_QueryTexture(icon, NULL, NULL, &iw, &ih);
		iw = iw * 4 / 5;
		ih = ih * 4 / 5;
		/* A little over Zyper's middle, its quay clear of the points */
		SDL_RenderCopy(r, icon, NULL, &(SDL_Rect){ tb.x + 68 - iw / 2, tb.y + 84 - ih / 2, iw, ih });
	} else {
		draw_zyper(r, (float)(tb.x + 68), (float)(tb.y + 100), 150.0f, ZYPER_TILT_DEG, 1.0f, 0.0f, 255);
	}

	/* 0.1.0 → 0.2.0, or the installed version alone */
	x = tb.x + 180;
	x += ui_text(r, ft, p->from, x, ui_cap_y(ft, tb.y + 68), -1, UI_TEXT);
	if (p->to[0]) {
		up_arrow(r, x + 24, tb.y + 68, 52);
		ui_text(r, ft, p->to, x + 100, ui_cap_y(ft, tb.y + 68), -1, UI_TEXT);
	}
	/* The line under the versions wraps to a second line before it is cut
	 * (a long sentence in French or Portuguese); the second sits under it,
	 * clear of What's New at 348 */
	int sub_lines;
	{
		char sl[2][LB_LINE];
		int n = ui_balance_lines(fs, p->sub, tb.x + tb.w - (tb.x + 182), 2, sl), k;

		sub_lines = n;
		if (n > 1) ui_fit_drawn(p->sub);        /* drawn whole, in pieces */
		for (k = 0; k < n; k++)
			ui_text(r, fs, sl[k], tb.x + 182, ui_cap_y(fs, tb.y + 138 + k * 38), -1, p->sub_warn ? warn : UI_TEXT_DIM);
	}

	/* A problem, in full: **menu** **text**, up to three balanced lines from
	 * y 348 every 52, a **warning** bar beside them, where What's New goes;
	 * under a two-line sub a little lower, as What's New is, or the sub's
	 * second line sits on the bar and the problem's first line */
	if (p->warn[0]) {
		char lines[4][LB_LINE];
		int n = ui_balance_lines(fm, p->warn, UP_W - 34, 4, lines), k;
		const int y0 = nb.y + UP_LINE_IN + (sub_lines > 1 ? UP_NOTE_GAP : 0);
		SDL_Rect mark = { nb.x, y0 - 30, 8, (n - 1) * 52 + 60 };

		ui_round_rect(r, &mark, 4, warn);
		if (n > 1) ui_fit_drawn(p->warn);       /* drawn whole, in pieces */
		for (k = 0; k < n; k++)
			ui_text(r, fm, lines[k], nb.x + 34, ui_cap_y(fm, y0 + k * 52), -1, UI_TEXT);
	}
	g_up_more = false;
	/* What's New (UP_NOTE_STEP above) */
	if (p->notes && !p->warn[0] && nnotes > 0) {
		static char buf[UP_NOTES * UP_NOTE_LINES][LB_LINE];
		static up_note_line ln[UP_NOTES * UP_NOTE_LINES];
		static int at[UP_NOTES * UP_NOTE_LINES], n;
		static unsigned laid;
		/* Down to the bar's room, or to the buttons' when there is no bar
		 * and no line where it goes */
		int note_end = p->bar || p->line[0] ? nb.y + nb.h - UP_LINE_IN : bb.y + bb.h - 56;
		/* Under a two-line sub, a little lower, so the two read apart */
		int top = nb.y + UP_LINE_IN + (sub_lines > 1 ? UP_NOTE_GAP : 0);
		unsigned key = up_notes_key(fs, notes, nnotes);
		int fits, k;

		/* Each point drawn whole, in pieces when it wraps */
		for (k = 0; k < nnotes; k++) ui_fit_drawn(notes[k]);

		/* The points filled onto lines once, and again only when their
		 * words or the face change. Filled every frame, it measured each
		 * line a word at a time, about 550 widths a frame, too many for
		 * ui_text_width's memo: 39 ms a frame on a Mac, and on the Pixel 2
		 * What's New scrolled in steps while an update downloaded
		 * (2026-11-22). Each line's place from the first point's top, the
		 * air before each point after the first counted. */
		if (key != laid || !n) {
			n = up_note_lines(fs, notes, nnotes, buf, ln, UP_NOTES * UP_NOTE_LINES);
			for (k = 0, y = 0; k < n; k++) {
				if (k > 0 && ln[k].first) y += UP_NOTE_GAP;
				at[k] = y;
				y += UP_NOTE_STEP;
			}
			laid = key;
		}
		/* The scroll held to what shows the last line */
		for (fits = 0; fits < n && at[n - 1] - at[fits] > note_end - top; fits++) {}
		if (g_up_scroll > fits) g_up_scroll = fits;
		if (g_up_scroll < 0) g_up_scroll = 0;
		for (k = g_up_scroll; k < n; k++) {
			y = top + at[k] - at[g_up_scroll];
			if (y > note_end) break;
			/* A drawn dot, not the "·" glyph: Noto Sans SC's is full
			 * width, and in Chinese it ran into the point's first
			 * character */
			if (ln[k].first)
				ui_round_rect(r, &(SDL_Rect){ UP_X + 4, y - 5, 10, 10 }, 5, UI_TEXT_DIM);
			if (ln[k].lead > 0) {
				char lead[LB_LINE];

				snprintf(lead, sizeof lead, "%.*s", ln[k].lead, ln[k].text);
				x = UP_X + 40 + ui_text(r, fs, lead, UP_X + 40, ui_cap_y(fs, y), -1, UI_TEXT);
				if (ln[k].text[ln[k].lead])
					ui_text(r, fs, ln[k].text + ln[k].lead, x, ui_cap_y(fs, y), -1, UI_TEXT_SOFT);
			} else {
				ui_text(r, fs, ln[k].text, UP_X + 40, ui_cap_y(fs, y), -1, UI_TEXT_SOFT);
			}
		}
		/* More above, more below: the menus' arrows, at the right, in the
		 * page's margin a grid step past the lines' end (UP_X + UP_W),
		 * never in their column: a long last line in sight ran into the
		 * one below (Japanese on a canvas 888 high) */
		if (g_up_scroll > 0) up_arrow_v(r, UP_MORE_X, top - 30, true);
		if (k < n) up_arrow_v(r, UP_MORE_X, note_end + 4, false);
		g_up_more = k < n;
	}

	/* The bar, track with accent-ink over it, and its two words under it */
	if (p->bar) {
		SDL_Rect tr = { bb.x, bb.y + 4, bb.w, 18 };
		w = (int)((float)bb.w * p->frac + 0.5f);
		ds_bar_in(r, &tr, w, ui_col(thm->track, 255), ui_col(thm->accent_ink, 255));
		ui_text(r, fs, p->bar_left, bb.x, ui_cap_y(fs, bb.y + 58), -1, UI_TEXT_DIM);
		ui_text(r, fs, p->bar_right, bb.x + bb.w, ui_cap_y(fs, bb.y + 58), 1, UI_TEXT_DIM);
	} else if (p->line[0]) {
		/* Up to three lines, centered, the last where the one line stood */
		char ll[3][LB_LINE];
		int n = ui_balance_lines(fs, p->line, UP_W, 3, ll), k;

		if (n > 1) ui_fit_drawn(p->line);    /* drawn in lines, said whole to the host's check */
		for (k = 0; k < n; k++)
			ui_text(r, fs, ll[k], ZYPEROS_SCREEN_W / 2, ui_cap_y(fs, bb.y + 32 - (n - 1 - k) * 38), 0,
			        p->line_warn ? warn : UI_TEXT_DIM);
	}

	/* The buttons, glyph and word, centered as a row on every screen's foot (720; 714 until 1.0.6) */
	{
		int gs = UP_KEY_H, gap = 12, between = 40, total = 0, cx, cy = kb.y + kb.h / 2;
		for (i = 0; i < p->nkeys; i++)
			total += ui_button_width(p->keys[i].button, gs) + gap + ui_text_width(fs, p->keys[i].label);
		total += between * (p->nkeys > 1 ? p->nkeys - 1 : 0);
		cx = (ZYPEROS_SCREEN_W - total) / 2;
		for (i = 0; i < p->nkeys; i++) {
			int bw = ui_button_width(p->keys[i].button, gs);
			ui_button(r, p->keys[i].button, cx + bw / 2, cy, gs, UI_BUTTON_PLAIN);
			cx += bw + gap;
			cx += ui_text(r, fs, p->keys[i].label, cx, ui_cap_y(fs, cy), -1, UI_TEXT_SOFT) + between;
		}
	}
}

/* The button's action on this page, or SUA_NONE */
su_action update_page_key(const su_page *p, const char *button)
{
	int i;
	for (i = 0; i < p->nkeys; i++)
		if (!strcmp(p->keys[i].button, button)) return p->keys[i].act;
	return SUA_NONE;
}

static void update_screen_body(app *a);

/* The page said a folder from the computer was refused (su_page's
 * refused_said): once, so it goes when the page closes */
static bool g_up_refused_said;

void update_screen(app *a)
{
	g_up_shown = true;
	g_up_refused_said = false;
	update_screen_body(a);
	g_up_shown = false;
	if (g_up_refused_said) up_drive_refused_said();
}

static void update_screen_body(app *a)
{
	const su_view *v = up_view(true);

	char notes[UP_NOTES][UP_NOTE_W];
	const char *np[UP_NOTES];
	int nnotes = up_notes(notes), i;

	for (i = 0; i < UP_NOTES; i++) np[i] = notes[i];
	g_up_scroll = 0;
	unsigned notes_at = plat_now_ms();

	/* Opened with a network (or the folder from the computer) and nothing
	 * in hand: it looks now, one small request (a look within the last ten
	 * minutes stands) */
	if (!v->running && (v->wifi || v->drive) &&
	    (v->st.state == SU_IDLE || v->st.state == SU_UPTODATE || v->st.state == SU_ERROR) &&
	    (!v->st.time || time(NULL) - (time_t)v->st.time > 600))
		up_spawn("check");
	while (!want_quit && a->running) {
		su_page p;
		su_action act = SUA_NONE;

		v = up_view(false);
		su_page_build(v, &p);
		if (p.refused_said) g_up_refused_said = true;
		/* What's New comes with the list a look keeps: read again now and
		 * then, not every frame */
		if (plat_now_ms() - notes_at > 1000) { nnotes = up_notes(notes); notes_at = plat_now_ms(); }

		plat_input_poll(&a->in);
		mp4_poll();
		aout_apply(false);
		if (a->in.quit_requested) { a->running = false; return; }
		if (a->in.pressed[IN_POWER] || idle_due(a)) { power_off(a); return; }
		if (a->in.pressed[IN_SELECT]) mp4_open(a, NULL, NULL);
		levels_keys(&a->in, BOOST_HIDE);
		/* What's New, a line at a time: up and down (held, it goes on) */
		if (in_repeat(&a->in, IN_UP) && g_up_scroll > 0) { g_up_scroll--; moved_sound(a, IN_UP); }
		if (in_repeat(&a->in, IN_DOWN) && g_up_more) { g_up_scroll++; moved_sound(a, IN_DOWN); }
		if (a->in.pressed[IN_ACCEPT])      act = update_page_key(&p, "A");
		else if (a->in.pressed[IN_Y])      act = update_page_key(&p, "Y");
		if (a->in.pressed[IN_BACK] || a->in.pressed[IN_MENU]) {
			uisound_play(DS_SOUND_BACK);
			break;
		}
		if ((a->in.pressed[IN_ACCEPT] || a->in.pressed[IN_Y]) && act == SUA_NONE)
			uisound_play(DS_SOUND_DENY);
		switch (act) {
		case SUA_CHECK:
			uisound_play(DS_SOUND_ACCEPT);
			up_spawn("check");
			break;
		case SUA_DOWNLOAD:
			uisound_play(DS_SOUND_ACCEPT);
			up_spawn("download");
			break;
		case SUA_CANCEL:
			uisound_play(DS_SOUND_BACK);
			up_cancel();
			break;
		case SUA_ROLLBACK: {
			char msg[192], prog[512], dev[64];
			const char *slash = strrchr(P_USERDATA, '/');
			char *argv[] = { prog, "rollback", "--card", (char *)P_CARD, "--device", dev, NULL };

			uisound_play(DS_SOUND_ACCEPT);
			cq_text(CQ_ROLLBACK, msg, sizeof msg, v->prev);
			if (confirm_ask(a, CQ_ROLLBACK, msg)) {
				snprintf(prog, sizeof prog, "%s/zyperos-update", P_ROOT);
				snprintf(dev, sizeof dev, "%s", slash ? slash + 1 : P_USERDATA);
				plat_run(argv, NULL, P_ROOT);
				g_up_read_at = 0;
			}
			break;
		}
		case SUA_RESTART:
			/* As power_off, but the device comes back: launch.sh reboots,
			 * and the image's switch puts the new version in before
			 * anything runs */
			uisound_play(DS_SOUND_ACCEPT);
			remember_place(a);
			book_keep(true);
			plat_request_reboot();
			plat_backlight(false, "update restart");
			a->running = false;
			return;
		case SUA_BACK:
			uisound_play(DS_SOUND_BACK);
			return;
		default:
			break;
		}

		tick_tint(a);
		tick_theme(a);
		update_page_draw(a, T(S_UPDATEPAGE_TITLE), &p, np, nnotes, NULL);
		plat_draw_osd(a->r);
		plat_present();
		ui_frame_rest(16);
	}
}
