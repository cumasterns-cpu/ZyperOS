/* SPDX-License-Identifier: GPL-3.0-only */
#include "tour_screen.h"
#include "menukeys_screen.h"

#include "aout_route.h"
#include "app.h"
#include "bgm.h"
#include "panel.h"
#include "shelf_draw.h"
#include "stickcal.h"
#include "stickcal_screen.h"
#include "tour.h"
#include "tourdraw.h"
#include "uisound.h"
#include "wdog.h"
#include "wifi.h"
#include "wifi_menu.h"
#include "zyperdraw.h"
#include "zypermark.h"
#include "levels.h"

#include <SDL.h>
#include <SDL_image.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include <unistd.h>

/* ---------- the tutorial -------------------------------------------------- */

/* DESIGN.md 11.10: the first thing a new handheld shows, and again from MENU >
 * Show Tutorial. The steps are src/tour.c's and the screens src/tourdraw.c's;
 * this is the loop that reads the buttons, plays the sounds, turns the real
 * volume and brightness, and lends the drawing Zyper. */

/* Zyper as the tutorial poses him, by the menu's draw_zyper_pose, and on
 * Beard his shadow first, where he stands, so a hop or a breath lifts him
 * off it; popping in, his cells a few at a time. */
void tour_zyper_draw(void *ctx, float cx, float cy, float h, const tour_zyper *z)
{
	app *a = ctx;

	SDL_SetRenderDrawBlendMode(a->r, SDL_BLENDMODE_BLEND);
	if (z->shadow > 0.0f)
		zyper_shadow_draw(a->r, cx, cy, h, z->pose.tilt, z->shadow * (1.0f - z->dim));
	if (z->scale != 1.0f)
		draw_zyper_scaled(a->r, cx, cy, h, &z->pose, z->scale, z->dim, z->alpha);
	else
		draw_zyper_pose(a->r, cx, cy, h, &z->pose, z->dim, z->alpha);
}

/* The power step's stage plays the power-off's own frames, small. */
void tour_poweroff_draw(void *ctx, unsigned t, float cx, float cy, float h,
                        float from_x, Uint8 alpha)
{
	poweroff_zyper((app *)ctx, t, cx, cy, h, from_x, alpha);
}

/* A sound the tutorial asks for (DESIGN.md 9): accept for the welcome's and
 * the finish's A, move or edge for the first move, reward for each lesson,
 * deny for a wrong press and back for START; TOUR_QUIET for none. */
static void tour_sound(int s)
{
	if (s != TOUR_QUIET) uisound_play((ds_sound)s);
}

/* ---- the sticks step ----------------------------------------------------------- *
 *
 * The calibration's measure (src/stickcal.h), run here while the step is
 * on, as Calibrate Sticks runs it (src/stickcal_screen.c): the gains in
 * force read first, every direction at 100, the sticks read as they are;
 * kept and applied once both are done, the step's reward; the gains put
 * back if the step is left before (START skips, POWER). Its gauge is the
 * stage's (tour_hooks' sticks). */
static struct {
	bool         on, saved;
	stickcal_run run;
	int          raw[2][2];
	int          before[STICKCAL_DIRS];
	bool         have_before;
} g_ts;

static void sticks_stage(void *ctx, SDL_Renderer *r, float x, float y, float w, float h, float op, uint32_t now)
{
	const int stick = g_ts.run.stage == SC_REST ? 0 : g_ts.run.stick;
	ds_gauge g;

	(void)ctx;
	/* Over the step's glyph, which stands on the stage's foot half in it */
	stickcal_gauge_of(&g_ts.run, stick, g_ts.raw[stick], now, x + w / 2, y + (h - TOUR_GLYPH_IN) / 2,
	                  (h - TOUR_GLYPH_IN) / 2 - DS_GAUGE_MARGIN, &g);
	g.op = op;
	ds_gauge_draw(r, &g);
}

static void sticks_begin(uint32_t now)
{
	g_ts.have_before = stickcal_read(g_ts.before);
	stickcal_measure();
	plat_sticks_raw(true);
	stickcal_begin(&g_ts.run, g_ts.have_before ? g_ts.before : NULL, now);
	memset(g_ts.raw, 0, sizeof g_ts.raw);
	g_ts.on = true;
	g_ts.saved = false;
}

static void sticks_end(void)
{
	if (!g_ts.on) return;
	if (!g_ts.saved) {
		if (g_ts.have_before) stickcal_write(g_ts.before);
		else stickcal_apply(db_dev());
	}
	plat_sticks_raw(false);
	g_ts.on = false;
}

/* One frame of the measure: its sounds, and the step's reward once kept.
 * Y, from a stick's spin on, skips the stick being measured: the other
 * one's turn, the step's end with nothing kept when it was the last. */
static void sticks_frame(tour *t, const bool pressed[IN_COUNT], uint32_t now)
{
	sc_event e = SC_EV_NONE;
	int i;

	if (pressed[IN_Y] && g_ts.run.stage != SC_REST) {
		fprintf(stderr, "tour: the %s stick skipped\n", g_ts.run.stick ? "right" : "left");
		e = stickcal_skip(&g_ts.run, now);
	}
	for (i = 0; i < 2; i++)
		if (!plat_stick_at(i, &g_ts.raw[i][0], &g_ts.raw[i][1])) g_ts.raw[i][0] = g_ts.raw[i][1] = 0;
	if (e == SC_EV_NONE) e = stickcal_step(&g_ts.run, g_ts.raw[0], g_ts.raw[1], now);
	tour_sticks_at(t, g_ts.run.stage == SC_REST ? 0 : g_ts.run.stage == SC_GO ? 1 : 2, g_ts.run.stick);
	if (e == SC_EV_RESTED) uisound_play(DS_SOUND_MOVE);
	else if (e == SC_EV_WAY) uisound_cue((uis_cue){ DS_SOUND_MOVE, DS_SOUND_HELD_LEVEL });
	else if (e == SC_EV_NEXT) uisound_play(DS_SOUND_ACCEPT);
	else if (e == SC_EV_DONE) {
		const int n = stickcal_finish(&g_ts.run, db_dev(), g_ts.have_before ? g_ts.before : NULL);

		if (!n) {
			/* Both skipped: nothing kept, the step left as it is passed */
			fprintf(stderr, "tour: both sticks skipped, nothing kept\n");
			tour_sound(tour_sticks_skipped(t, now));
			return;
		}
		g_ts.saved = true;
		fprintf(stderr, "tour: the sticks calibrated and kept\n");
		tour_sound(tour_sticks_done(t, now));
	}
}

/* ---- Get Online ------------------------------------------------------------------- *
 *
 * DESIGN.md 11.10, my picks in the first start lab (2026-12-16): after the
 * buttons, one step. On a handheld with Wi-Fi of its own, or an adapter in,
 * the networks on the stage: UP and DOWN move, A joins (the handheld's
 * keyboard for a password, over the tutorial), Y scans again, B is Later.
 * The radio is the Wi-Fi screen's (src/menu_runner.c's wifi_screen): the
 * same scan, the same join, the same saving of the network and of the
 * radio's setting; a radio the step turned on and left with no network is
 * turned off again, as it was. On a handheld whose Wi-Fi is a USB adapter
 * and has none in, the adapter step (src/tourdraw.c draws it) waits for one
 * to be plugged in, and goes on to the join. Run here, as the sticks' measure
 * is. */
#define NET_LOOK_MS   500     /* the radio or an adapter looked for: a fork, not every frame */
#define NET_ROWS      4       /* the networks the stage shows at once */
#define NET_ROW_H     72
#define NET_JOINED_MS 1200    /* "Connected to" shown before the reward */

static struct {
	bool     on;              /* the step's run is going */
	bool     turned;          /* the radio was turned on for it */
	bool     joined;
	bool     clicked;         /* the adapter's click heard */
	wifi_ui  w;
	int      sel, top;
	uint32_t look_at;
	char     ssid[WIFI_SSID_MAX];   /* the network joined, or the one that failed */
} g_tn;

/* Which way Get Online goes on this handheld (tour_set_net): none on one
 * with no way to a network, or with a network saved already (a card
 * updated, or one that joined before: nothing to ask); the join where the
 * radio is there (its own, or an adapter in), the adapter step where the
 * Wi-Fi is a USB adapter and none is in. */
static tour_net net_way(void)
{
	const device_profile *p = plat_profile();
	char conf[512], line[256];
	FILE *f;
	bool saved = false;

	if (p->wifi == DEV_WIFI_NONE) return TOUR_NET_NONE;
	snprintf(conf, sizeof conf, "%s/wifi/wpa_supplicant.conf", P_USERDATA);
	if ((f = fopen(conf, "r"))) {
		while (!saved && fgets(line, sizeof line, f))
			if (strstr(line, "network={")) saved = true;
		fclose(f);
	}
	if (saved) return TOUR_NET_NONE;
	return p->wifi == DEV_WIFI_BUILTIN || plat_has_wifi() ? TOUR_NET_JOIN : TOUR_NET_ADAPTER;
}

/* The join's radio: on already, the scan at once; off, turned on without
 * waiting for it (wifi_turn), and looked at until it answers */
static void net_radio(tour *t, uint32_t now)
{
	if (wifi_status(NULL, 0, NULL, 0) == WIFI_OFF) {
		wifi_turn(true);
		g_tn.turned = true;
		tour_net_at(t, TOUR_NET_WAIT, now);
		g_tn.look_at = now;
		return;
	}
	wifi_begin_scan(&g_tn.w);
	g_tn.sel = g_tn.top = 0;
	tour_net_at(t, TOUR_NET_LIST, now);
}

static void net_begin(tour *t, uint32_t now)
{
	memset(&g_tn, 0, sizeof g_tn);
	g_tn.on = true;
	g_tn.look_at = now;
	if (t->net == TOUR_NET_JOIN) net_radio(t, now);
	else tour_net_at(t, TOUR_PLUG_WAIT, now);
}

/* Left, by Later, a skip, the join's reward or POWER: a radio turned on for
 * the step and left with no network goes off again */
static void net_end(void)
{
	if (!g_tn.on) return;
	if (g_tn.turned && !g_tn.joined) wifi_turn(false);
	g_tn.on = false;
}

/* The keyboard over the tutorial: the step drawn behind its scrim, the
 * panel coming in from 96% in move */
typedef struct { app *a; tour *t; const tour_hooks *hk; uint32_t at; } net_kb;

static kb_pose net_kb_panel(void *ctx, kb_stage stage, bool pressed)
{
	net_kb *k = ctx;
	const uint32_t now = plat_now_ms();
	float e;

	(void)pressed;
	if (stage != KB_PANEL_FRAME) return (kb_pose){ 1.0f, 0.0f, false };
	tick_theme(k->a);
	tour_draw(k->a->r, k->t, now, k->hk);
	ui_scrim(k->a->r, 0);
	e = tour_ease(TC_OUT, now, k->at, DS_MS_MOVE);
	return (kb_pose){ 0.96f + 0.04f * e, e, e < 1.0f };
}

static bool net_kb_idle(void *ctx)
{
	return idle_due(((net_kb *)ctx)->a);
}

/* A, on the network under the cursor: its password on the keyboard where it
 * has one and is not saved, then the join, the step's words saying so on a
 * frame of its own first, as the Wi-Fi screen's wait panel does. False when
 * POWER (or Auto Off) came in the keyboard: the caller turns it off. */
static bool net_join(app *a, tour *t, const tour_hooks *hk)
{
	const wifi_net *n = &g_tn.w.nets[g_tn.sel];
	char psk[80] = "";
	uint32_t now;
	bool ok;

	if (n->secured && !n->known) {
		net_kb k = { a, t, hk, plat_now_ms() };
		kb_result kr = kb_prompt(a->r, &a->in, n->ssid, psk, (int)sizeof psk, net_kb_panel, net_kb_idle, &k);

		if (a->in.quit_requested) a->running = false;
		memset(&a->in, 0, sizeof a->in);
		if (kr == KB_POWER) return false;
		if (kr != KB_ACCEPT) return true;
	}
	snprintf(g_tn.ssid, sizeof g_tn.ssid, "%s", n->ssid);
	now = plat_now_ms();
	tour_net_at(t, TOUR_NET_CONNECTING, now);
	tour_draw(a->r, t, now, hk);
	plat_present();
	wdog_hold("Wi-Fi");
	ok = wifi_connect(g_tn.ssid, psk[0] ? psk : NULL);
	wdog_release();
	memset(psk, 0, sizeof psk);
	now = plat_now_ms();
	if (ok) {
		wifi_pref_save(true);
		g_tn.joined = true;
		fprintf(stderr, "tour: joined %s\n", g_tn.ssid);
	} else {
		fprintf(stderr, "tour: could not join %s\n", g_tn.ssid);
	}
	tour_net_at(t, ok ? TOUR_NET_JOINED : TOUR_NET_FAILED, now);
	return true;
}

/* One frame of the step: the radio, the scan, an adapter plugged in, and
 * the player's keys. False when POWER came in the keyboard. */
static bool net_frame(app *a, tour *t, const tour_hooks *hk, uint32_t now)
{
	const bool *pr = a->in.pressed;
	const bool keys = (int32_t)(now - t->step_at) >= 250;   /* the last step's thumb, as tour.c's DEAF_MS */

	if (t->done) return true;
	if (keys && pr[IN_BACK] && (t->net == TOUR_NET_ADAPTER ? t->net_stage == TOUR_PLUG_WAIT
	                         : t->net_stage == TOUR_NET_WAIT || t->net_stage == TOUR_NET_LIST)) {
		fprintf(stderr, "tour: Get Online left for later\n");
		uisound_play((ds_sound)tour_net_later(t, now));
		return true;
	}
	if (t->net == TOUR_NET_ADAPTER) {
		if (t->net_stage == TOUR_PLUG_WAIT && (int32_t)(now - g_tn.look_at) >= NET_LOOK_MS) {
			g_tn.look_at = now;
			if (plat_has_wifi()) {
				fprintf(stderr, "tour: a Wi-Fi adapter is in\n");
				tour_net_at(t, TOUR_PLUG_IN, now);
			}
		}
		/* Its click heard as the drawing's adapter goes in; the join once
		 * its arcs have come and the radio has had its moment */
		if (t->net_stage == TOUR_PLUG_IN) {
			const tour_plug_at p = tour_plug_now(t, now);

			if (p.clicked && !g_tn.clicked) {
				uisound_play(DS_SOUND_ACCEPT);
				g_tn.clicked = true;
			}
			if ((int32_t)(now - t->net_at) >= TOUR_PLUG_LOOP_MS) {
				tour_set_net(t, TOUR_NET_JOIN);
				net_radio(t, now);
			}
		}
		return true;
	}
	if (t->net_stage == TOUR_NET_WAIT) {
		if ((int32_t)(now - g_tn.look_at) >= NET_LOOK_MS) {
			g_tn.look_at = now;
			if (wifi_status(NULL, 0, NULL, 0) != WIFI_OFF) net_radio(t, now);
		}
		return true;
	}
	if (t->net_stage == TOUR_NET_LIST) {
		wifi_ui *w = &g_tn.w;

		if (w->scanning && wifi_scan_poll() == 1) {
			const int got = wifi_scan_take(w->nets, WIFI_MAX_NETS);

			w->scanning = false;
			w->scanned = true;
			if (got >= 0) w->n = got;
			wifi_label(w);
			if (g_tn.sel >= w->n) g_tn.sel = g_tn.top = 0;
		}
		if (!keys) return true;
		if ((pr[IN_UP] || pr[IN_DOWN]) && w->n > 0) {
			const int to = g_tn.sel + (pr[IN_UP] ? -1 : 1);

			g_tn.sel = (to + w->n) % w->n;
			if (g_tn.sel < g_tn.top) g_tn.top = g_tn.sel;
			if (g_tn.sel >= g_tn.top + NET_ROWS) g_tn.top = g_tn.sel - NET_ROWS + 1;
			uisound_play(g_tn.sel != to ? DS_SOUND_EDGE : DS_SOUND_MOVE);
		} else if (pr[IN_Y]) {
			uisound_play(DS_SOUND_ACCEPT);
			wifi_begin_scan(w);
		} else if (pr[IN_ACCEPT]) {
			if (w->n <= 0) { uisound_play(DS_SOUND_DENY); return true; }
			uisound_play(DS_SOUND_ACCEPT);
			return net_join(a, t, hk);
		}
		return true;
	}
	if (t->net_stage == TOUR_NET_JOINED && (int32_t)(now - t->net_at) >= NET_JOINED_MS) {
		tour_sound(tour_net_done(t, now));
		return true;
	}
	/* A join that failed: said for hold-short, then the list again, the
	 * network still under the cursor for another try, as the Wi-Fi screen
	 * stays on its list */
	if (t->net_stage == TOUR_NET_FAILED && (int32_t)(now - t->net_at) >= DS_MS_HOLD_SHORT) {
		wifi_label(&g_tn.w);
		tour_net_at(t, TOUR_NET_LIST, now);
	}
	return true;
}

/* The join's stage: the networks, four at a time, the one under the cursor
 * filled in the accent as a menu's row is, its words in on-accent; or where
 * the radio, the scan or the join is, in the stage's middle, the join's
 * sweep under it (sweep, 1200 on turn) and the joined network's check */
void tour_net_stage_draw(SDL_Renderer *r, const tour *t, const wifi_ui *wl, int sel, int top, const char *ssid,
                         float x, float y, float w, float h, float op, uint32_t now)
{
	const ds_theme *th = theme();
	TTF_Font *fm = ui_font(UI_F_MENU), *fs = ui_font(UI_F_META);
	const SDL_Color soft = ui_fade(ui_col(th->text_soft, 255), op), dim = ui_fade(ui_col(th->text_dim, 255), op);
	const int cx = (int)lroundf(x + w / 2.0f), cy = (int)lroundf(y + h / 2.0f);
	char say[160];
	int i;

	if (!fm || !fs) return;
	if (t->net_stage == TOUR_NET_LIST && wl->n > 0) {
		const int rx = (int)lroundf(x + 26.0f), rw = (int)lroundf(w - 52.0f);

		for (i = top; i < wl->n && i < top + NET_ROWS; i++) {
			const int ry = (int)lroundf(y + 26.0f) + (i - top) * NET_ROW_H, mid = ry + NET_ROW_H / 2;
			const bool f = i == sel;
			const SDL_Color c = f ? ui_fade(ui_col(th->on_accent, 255), op) : soft;

			if (f) ui_round_rect(r, &(SDL_Rect){ rx, ry, rw, NET_ROW_H }, DS_RADIUS_ROW, ui_fade(ui_col(th->accent, 255), op));
			ui_text(r, fm, wl->nets[i].ssid, rx + 26, ui_cap_y(fm, mid), -1, c);
			ui_text(r, fm, wl->vals[i], rx + rw - 26, ui_cap_y(fm, mid), 1, f ? c : dim);
		}
		return;
	}
	if (t->net_stage == TOUR_NET_JOINED) {
		snprintf(say, sizeof say, T(S_WIFI_CONNECTED_TO), ssid);
		ui_text(r, fm, say, cx, ui_cap_y(fm, cy), 0, soft);
		return;
	}
	if (t->net_stage == TOUR_NET_FAILED) {
		snprintf(say, sizeof say, T(S_WIFI_CONNECT_FAILED), ssid);
		ui_text(r, fm, say, cx, ui_cap_y(fm, cy), 0, ui_fade(ui_col(th->warning, 255), op));
		return;
	}
	ui_text(r, fs, t->net_stage == TOUR_NET_CONNECTING ? T(S_WIFI_CONNECTING)
	               : t->net_stage == TOUR_NET_WAIT ? T(S_WIFI_TURNING_ON)
	               : wl->scanning ? T(S_WIFIMENU_SCANNING) : T(S_WIFIMENU_NONE_FOUND),
	        cx, ui_cap_y(fs, cy - 24), 0, soft);
	if (t->net_stage == TOUR_NET_CONNECTING || t->net_stage == TOUR_NET_WAIT || wl->scanning) {
		const int bw = 420, bx = cx - bw / 2, by = cy + 24;
		const float k = (float)((now - t->net_at) % DS_MS_SWEEP) / DS_MS_SWEEP;
		const float e = k < 0.5f ? 4.0f * k * k * k : 1.0f - powf(-2.0f * k + 2.0f, 3.0f) / 2.0f;

		ui_round_rect(r, &(SDL_Rect){ bx, by, bw, 8 }, 4, ui_fade(ui_col(th->track, 255), op));
		ui_round_rect(r, &(SDL_Rect){ bx + (int)lroundf(e * bw * 0.75f), by, bw / 4, 8 }, 4,
		              ui_fade(ui_col(th->accent_ink, 255), op));
	}
}

static const tour *g_tn_tour;

static void net_stage(void *ctx, SDL_Renderer *r, float x, float y, float w, float h, float op, uint32_t now)
{
	(void)ctx;
	if (g_tn_tour) tour_net_stage_draw(r, g_tn_tour, &g_tn.w, g_tn.sel, g_tn.top, g_tn.ssid, x, y, w, h, op, now);
}

/* "Show Tutorial is in MENU." over the shelf, after a skip at the first
 * start: for hold-short, in in move and out in fade-out, as a one-line
 * message is (8.2, 11.8). Any press but the levels' puts it away at once,
 * from where it is, and is taken by it: nothing waits on a message. */
static void tour_skip_message(app *a)
{
	const char *s = T(S_TOURRUN_SKIP_MESSAGE);
	const uint32_t at = plat_now_ms();
	uint32_t out = at + DS_MS_HOLD_SHORT, now;

	while (a->running && !want_quit &&
	       (int32_t)((now = plat_now_ms()) - out) < DS_MS_FADE_OUT) {
		float op;
		int b;

		plat_input_poll(&a->in);
		/* As tour_run follows them, and menu_run_body */
		mp4_poll();
		aout_apply(false);
		if (a->in.quit_requested) { a->running = false; return; }
		if (a->in.pressed[IN_POWER] || idle_due(a)) { power_off(a); return; }
		levels_keys(&a->in, BOOST_HIDE);
		for (b = 0; b < IN_COUNT; b++)
			if (a->in.pressed[b] && b != IN_VOLUP && b != IN_VOLDN &&
			    b != IN_BRIGHTUP && b != IN_BRIGHTDN && (int32_t)(now - out) < 0) {
				uisound_play(DS_SOUND_BACK);
				out = now;
			}
		op = tour_ease(TC_OUT, now, at, DS_MS_MOVE)
		   * (1.0f - fminf(1.0f, fmaxf(0.0f, (float)(int32_t)(now - out) / DS_MS_FADE_OUT)));
		tick_tint(a);
		tick_theme(a);
		draw_shelf(a);
		tour_message(a->r, s, op);
		plat_draw_osd(a->r);
		plat_present();
		ui_frame_rest(6);
	}
	redraw_now();
}

/* The tutorial, from its welcome until it is finished or skipped, or POWER
 * turns the handheld off in the middle of it, which leaves it to run again
 * at the next start. `first`: the first start's, which after a skip says
 * where to find it again; from the menu, the player knows. */
/* The tutorial's choices (DESIGN.md 11.10): the settings as they are, as
 * tour_choice_name's indexes, for its steps to start on. */
void tour_settings(const app *a, int at[TOUR_CHOICES])
{
	at[0] = theme_index() == DS_DARK ? 1 : 0;
	at[1] = (int)a->home_layout;          /* Spotlight, Gallery, Grid: home_layout's order */
	at[2] = uisound_setting();
	at[3] = bgm_on() ? 0 : 1;
}

/* Choice `c`'s `v` applied, to be seen and heard as it is looked at, and
 * with `save` written to the key MENU's row writes, as it is kept. The home
 * screen's layout is only previewed until it is kept. */
static void tour_apply(app *a, int c, int v, bool save)
{
	if (c == 0) {
		const appearance k = v ? APPEAR_DARK : APPEAR_LIGHT;
		const int was = theme_index();

		theme_init(k);
		if (save) {
			db_set_str(db_dev(), "appearance", appearance_id(k));
			boot_theme_changed();
		}
		if (theme_index() != was) theme_changed(a);
	} else if (c == 1 && save) {
		a->home_layout = v == 2 ? HOME_GRID : v ? HOME_GALLERY : HOME_SPOTLIGHT;
		db_set_str(db_dev(), "home", home_id(a->home_layout));
		home_reset(&a->home, a->sys_cursor, a->sys.count, plat_now_ms());
	} else if (c == 2) {
		uisound_set(v);
		if (save) db_set_str(db_dev(), "uisounds", uisound_setting_id(v));
	} else if (c == 3) {
		/* Heard while On is looked at: at the first start the music waits
		 * for the shelf, which comes after the tutorial, so it is let go */
		bgm_set_on(v == 0);
		if (v == 0) bgm_hold(BGM_HOLD_START, false);
		if (save) db_set_str(db_dev(), "bgm", bgm_on_id(v == 0));
	}
}

void tour_run(app *a, bool first)
{
	const tour_hooks hk = { tour_zyper_draw, tour_poweroff_draw, a, P_ROOT, sticks_stage, net_stage };
	tour t;
	bool saved = false, shown = false, kept[TOUR_CHOICES] = { false };
	int snd[IN_COUNT], n, i, at[TOUR_CHOICES], looked[TOUR_CHOICES];
	tour_step was_step = TOUR_WELCOME;
	tour_step said_step = TOUR_STEPS;
	/* What Appearance was, Auto too, for a theme looked at and not kept */
	const appearance look_was = theme_appearance();

	bool lang_kept = false;

	/* MENU's chords as MENU > System > Hotkeys has them, for its lesson
	 * and the lock's, and how long SELECT and START open the lock. The
	 * lock's chord is the tutorial's while it runs: its lesson locks a
	 * stand-in on the stage, never the handheld (mk_tour). */
	unsigned locks = mk_tour_locks(), shots = mk_tour_shots();
	{
		const mk_table *m = mk_now();
		char shot[16], lock[16];

		mk_chord(m, MK_SHOT, shot, sizeof shot);
		mk_chord(m, MK_LOCK, lock, sizeof lock);
		tour_menu_keys(mk_in_of(m->key[MK_SHOT]), mk_in_of(m->key[MK_LOCK]), shot, lock);
		tour_lock_hold(m->hold_ms);
	}
	tour_menu_word(mk_menu_word());
	tour_menu_held(mk_menu_held());
	mk_tour(true);
	tour_start(&t, plat_now_ms(), &plat_profile()->chords,
	           dev_tutorial_model(plat_profile(), &plat_profile()->chords));
	tour_lang_from(&t, (int)i18n_lang());
	/* The sticks step where the sticks can be calibrated (the R36S's) */
	tour_set_sticks(&t, plat_stick_tuning_here());
	/* Get Online, as this handheld gets online (net_way), and the adapter's
	 * port as it is printed, from its drawing's bottom edge */
	tour_set_net(&t, net_way());
	{
		const td_model *m = dev_tutorial_model(plat_profile(), &plat_profile()->chords);
		int k;

		for (k = 0; m && m->ports && k < m->n_ports; k++)
			if (m->ports[k].adapter) tour_net_port(&t, m->ports[k].otg);
	}
	g_tn_tour = &t;
	tour_settings(a, at);
	tour_choices_from(&t, at);
	memcpy(looked, at, sizeof looked);
	while (!t.over && a->running && !want_quit) {
		uint32_t now;

		plat_input_poll(&a->in);
		/* Where the sound goes, and MP4's answers, as menu_run_body follows
		 * them: a cable or a headset during the tour is heard at once - its
		 * sounds' route is set here before its first press, at boot too -
		 * and an album playing under MENU > Show Tutorial goes on to its
		 * next track (#45). */
		mp4_poll();
		aout_apply(false);
		if (a->in.quit_requested) { a->running = false; break; }
		now = plat_now_ms();
		if (idle_due(a)) { power_off(a); break; }
		/* POWER is the tutorial's in its own step, so it can be tried, and
		 * anywhere else turns the handheld off as on every screen. */
		if (a->in.pressed[IN_POWER]) {
			if (!tour_takes_power(&t)) { power_off(a); break; }
			tour_sound(tour_press(&t, TK_POWER, now));
		}
		/* The levels' keys work in every step, as on every screen, and
		 * answer their own. */
		levels_keys(&a->in, BOOST_HIDE);
		/* MENU and its button during that poll: the lock lesson's press
		 * (and nothing in any other step), the launcher's lock left out;
		 * the screenshot, taken, Settings' MENU (and nothing elsewhere) */
		if (mk_tour_locks() != locks) {
			locks = mk_tour_locks();
			tour_sound(tour_press(&t, TK_LOCK, now));
		}
		if (mk_tour_shots() != shots) {
			shots = mk_tour_shots();
			tour_sound(tour_press(&t, TK_SHOT, now));
		}
		/* SELECT and START held together: the unlock lesson's hold */
		tour_sound(tour_hold(&t, a->in.down[IN_SELECT], a->in.down[IN_START], now));
		tour_set_music(&t, bgm_count() > 0);
		n = tour_buttons(&t, a->in.pressed, a->in.order, a->in.presses, now, snd);
		/* A choice looked at is applied before its press is heard, so the
		 * sounds' step plays in the voice it lands on; a kept one is saved */
		{
			const int c = tour_choice_of(t.step);

			/* The menu music plays from the moment its step comes on, on
			 * the On it starts on (My note: the menu music plays in that
			 * step while it is on) */
			if (t.step != was_step && t.step == TOUR_MUSIC) tour_apply(a, c, t.pick[c], false);
			was_step = t.step;
			if (c >= 0 && t.pick[c] != looked[c]) {
				tour_apply(a, c, t.pick[c], false);
				looked[c] = t.pick[c];
			}
			if (c >= 0 && t.done && !kept[c]) {
				tour_apply(a, c, t.kept[c], true);
				kept[c] = true;
			}
			/* Skipped with one looked at and not kept: what was saved */
			if (c >= 0 && t.over && !t.done && looked[c] != t.kept[c]) {
				if (c == 0) {
					const int was = theme_index();

					theme_init(look_was);
					if (theme_index() != was) theme_changed(a);
				} else {
					tour_apply(a, c, t.kept[c], false);
				}
				looked[c] = t.kept[c];
			}
		}
		for (i = 0; i < n; i++) tour_sound(snd[i]);
		/* The glyphs light from what the hand holds, the same engine's
		 * as the presses the answers read (src/inengine.h) */
		tour_hands(&t, a->in.held, now);
		tour_tick(&t, now);
		/* The sticks step's measure, from the frame it comes on until it
		 * is left */
		if (t.step == TOUR_STICKS && !t.over && !g_ts.on) sticks_begin(now);
		if (g_ts.on && (t.step != TOUR_STICKS || t.over)) sticks_end();
		if (g_ts.on && !t.done) sticks_frame(&t, a->in.pressed, now);
		/* Get Online's run, from the frame it comes on until it is left */
		if (t.step == TOUR_ONLINE && !t.over && !g_tn.on) net_begin(&t, now);
		if (g_tn.on && (t.step != TOUR_ONLINE || t.over)) net_end();
		if (g_tn.on && !net_frame(a, &t, &hk, now)) {
			net_end();
			power_off(a);
			break;
		}
		/* Each step as it comes on, for the checks that press through it
		 * (check-menukeys) */
		if (t.step != said_step) {
			said_step = t.step;
			fprintf(stderr, "tour: the %s step\n", TOUR_STEP_NAMES[t.step]);
		}
		/* The language step (DESIGN.md 11.30): the screen in the language
		 * under the cursor from the frame the player moves it there, and
		 * the one kept saved once A leaves the step or START skips the
		 * rest */
		if (t.step == TOUR_LANG && !t.over) {
			const lang f = (lang)tour_lang_focus(&t);

			if (f != i18n_lang()) language_apply(a, f, false);
		} else if (!lang_kept) {
			language_apply(a, (lang)tour_lang_kept(&t), true);
			lang_kept = true;
		}
		tick_theme(a);
		/* Seen once past the power step's press, so the second POWER in
		 * its reward, which turns the handheld off, leaves it seen */
		if (!saved && tour_seen(&t)) {
			tour_save(db_dev(), &t);
			saved = true;
		}
		if (t.over) break;
		/* A whole frame, which the menu it was opened from is not on: that
		 * panel is gone, not left for the shelf to draw leaving */
		g_frame_no++;
		tour_draw(a->r, &t, now, &hk);
		plat_draw_osd(a->r);
		plat_present();
		/* Said once it is on the screen, which check-tour-shots waits for */
		if (!shown) fprintf(stderr, "tour: %s, on the screen\n", first ? "the first start's" : "again");
		shown = true;
		ui_frame_rest(6);
	}
	sticks_end();
	net_end();
	g_tn_tour = NULL;
	mk_tour(false);
	tour_draw_free();
	if (!saved) tour_save(db_dev(), &t);
	if (t.over && t.skipped && first) tour_skip_message(a);
	redraw_now();
}
