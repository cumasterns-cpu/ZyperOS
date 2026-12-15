/* SPDX-License-Identifier: GPL-3.0-only */
/* Developer Tools' Buttons and Input page (DESIGN.md 11.80): the handheld
 * itself, its 3D model (src/tourdevice.h, the 3D Model page's and the
 * tutorial's), and its test, which presses each key on the model while it
 * is held, lit in the accent, its sticks leaning the way they are pushed,
 * the model turning to the side or the top a key pressed is on; shows what
 * the kernel sends; and lets nothing navigate or fire (src/devtools.h).
 * Nothing is read from the keys until A starts the test: before it the
 * model rests and the keys are the page's. A handheld with no model has the
 * flat picture of its controls instead. */
#include "devtools_page.h"

#include "ds/gauge.h"       /* ds_ring_fill */
#include "inengine.h"       /* ie_code */
#include "inmodel.h"        /* in_info_of */
#include "panel.h"
#include "stickcal.h"
#include "stickpad.h"       /* STICK_ON_PCT: a stick pushed, as the launcher counts one */
#include "tourdevice.h"
#include "uisound.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* The controls' picture at the body's left, and the column of rows beside
 * it. The picture is a drawing: its places below are its own shape (a
 * handheld's front, flattened), not places on the screen. Six rows stand
 * beside it, and the readout's line goes under both */
#define BT_PAD_W   400
#define BT_PAD_H   (6 * DT_ROW_H)
#define BT_COL_GAP (3 * DS_GRID)
/* The glyphs in the picture: the face buttons, the other keys, the d-pad,
 * a stick's gauge; and a log row's glyph */
#define BT_FACE    48
#define BT_KEY     44
#define BT_DPAD    108
#define BT_STICK   30
#define BT_DOT     7
#define BT_LOG     32

static struct {
	dt_capture cap;          /* the test, and how the last one ended */
	bool       start;        /* A asked for one */
	int        last_code, last_value;
	bool       last_seen;
	int        axis_ref[DEV_STICKS][2];   /* where each axis was at its last push */
	/* The model: its kept picture, each button's last down and let-go,
	 * and the turn it is on (from, to, since when) */
	td_keep    keep;
	bool       was[IN_COUNT];
	unsigned   down_at[IN_COUNT], up_at[IN_COUNT];
	/* Each stick pushed (sticks_step), its last push and let-go: the
	 * sticks read raw in the test make no button of the launcher's, so
	 * their own edges light them and turn the model to them */
	bool       stick_was[2];
	unsigned   stick_down[2], stick_up[2];
	td_view    from, to;
	unsigned   turn_at;
	td_pose    drawn;
	/* Its size and its middle's offset for the box, so every view it turns
	 * to stays whole in it (model_fit), and what they were worked out for */
	float      fit, ox, oy;
	const td_model *fit_m;
	int        fit_w, fit_h;
	/* What the model costs a frame, for the log at the test's end */
	unsigned   frames, made;
	double     ms, ms_max, made_ms, made_max;
} g_bt;

static const device_profile *prof(void) { return plat_profile(); }

static bool has(in_button b) { return dev_button_of(prof(), b) != NULL; }

/* Lit while the hand holds it, under the test alone */
static float lit(app *a, in_button b) { return g_bt.cap.on && a->in.held[b] ? 1.0f : 0.0f; }

static void glyph(app *a, in_button b, int cx, int cy, int size)
{
	ui_button_pressed(a->r, in_info_of(b)->name, cx, cy, size, UI_BUTTON_PLAIN, lit(a, b), 1.0f, 1.0f);
}

/* Where stick `i` is, of full scale each way (STICKCAL_FULL), as the kernel
 * last said; a shot's stand-in; false before it said */
static bool stick_at(int i, int *x, int *y)
{
	if (dt_shooting()) {
		*x = i ? -560 : 1240;
		*y = i ? 300 : -820;
		return true;
	}
	return plat_stick_at(i, x, y);
}

/* Each stick pushed or not, under the test alone, as the launcher counts a
 * stick's direction (src/stickpad.h): from half the way to its end, and let
 * go under a third, so one resting near the line does not flicker. Once a
 * frame, after the poll; its push and let-go times for the model */
static void sticks_step(unsigned now)
{
	int i;

	for (i = 0; i < 2; i++) {
		bool on = false;
		int x, y;

		if (g_bt.cap.on && i < DEV_STICKS && prof()->input.stick[i].present && stick_at(i, &x, &y)) {
			const int m = abs(x) > abs(y) ? abs(x) : abs(y);

			on = m * 100 >= STICKCAL_FULL * (g_bt.stick_was[i] ? STICK_OFF_PCT : STICK_ON_PCT);
		}
		if (on && !g_bt.stick_was[i]) g_bt.stick_down[i] = now;
		if (!on && g_bt.stick_was[i]) g_bt.stick_up[i] = now;
		g_bt.stick_was[i] = on;
	}
}

/* A stick: its well a ring in **edge**, the push a dot in **accent-ink**
 * where the kernel says it is, the ring lit in **accent-ink** while it is
 * pushed (sticks_step), thicker for its click */
static void stick_draw(app *a, int i, int cx, int cy, int rad)
{
	const ds_theme *t = theme();
	const bool click = lit(a, i ? IN_R3 : IN_L3) > 0.0f;
	const bool pushed = g_bt.cap.on && g_bt.stick_was[i];
	int x, y;

	ds_ring_fill(a->r, (float)cx, (float)cy, (float)rad, click ? 6.0f : 3.0f, 1.0f,
	             dt_col(click || pushed ? t->accent_ink : t->edge));
	/* where it is, under the test alone */
	if (g_bt.cap.on && stick_at(i, &x, &y)) {
		const float k = (float)rad / STICKCAL_FULL;
		const int dx = (int)(x * k), dy = (int)(y * k);

		ui_round_rect(a->r, &(SDL_Rect){ cx + dx - BT_DOT, cy + dy - BT_DOT, 2 * BT_DOT, 2 * BT_DOT }, BT_DOT,
		              dt_col(t->accent_ink));
	}
}

/* ---- the model ------------------------------------------------------------------ */

/* The picture's box: the readout's left, six rows tall */
static SDL_Rect pad_box(const SDL_Rect *r) { return (SDL_Rect){ r->x, r->y, BT_PAD_W, BT_PAD_H }; }

/* How far `b` is pressed now, 0 to 1: down in **press** from when it went
 * down, up in **press** from when it was let go, in quarters (each a
 * picture the kept texture holds, not one a frame) */
static float edge_k(bool was, unsigned down_at, unsigned up_at, unsigned now)
{
	float k = 0.0f;

	if (was) k = (float)(now - down_at) / (float)DS_MS_PRESS;
	else if (up_at) k = 1.0f - (float)(now - up_at) / (float)DS_MS_PRESS;
	k = k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : ds_out(k);
	return roundf(k * 4.0f) / 4.0f;
}

static float press_of(in_button b, unsigned now)
{
	return edge_k(g_bt.was[b], g_bt.down_at[b], g_bt.up_at[b], now);
}

/* A stick's key on the model: the left stick's cap is L3's, the right's R3's */
static td_key stick_key(int i) { return i ? TD_R3 : TD_L3; }

/* The keys the model turns to show (1u << td_key): those held now; with
 * none held, the one let go last, for hold-spin after it. Only those: a key
 * let go a moment ago is no reason to stop short of the side of the one
 * pressed now (POWER, then VOL+, turns all the way round to the volume
 * keys, not to the front between them) */
static unsigned keys_shown(unsigned now)
{
	unsigned bits = 0, last = 0, newest_at = 0;
	bool any = false;
	int b;

	/* the buttons, then the sticks pushed (sticks_step), as keys alike */
	for (b = 0; b < IN_COUNT + 2; b++) {
		const bool stick = b >= IN_COUNT;
		const td_key k = stick ? stick_key(b - IN_COUNT) : in_info_of((in_button)b)->key;
		const bool held = stick ? g_bt.stick_was[b - IN_COUNT] : g_bt.was[b];
		const unsigned up = stick ? g_bt.stick_up[b - IN_COUNT] : g_bt.up_at[b];

		if (k >= TD_KEYS) continue;
		if (held) bits |= 1u << k;
		else if (up && now - up < DS_MS_HOLD_SPIN && (!any || (int)(up - newest_at) > 0)) {
			any = true;
			newest_at = up;
			last = 1u << k;
		}
	}
	return bits ? bits : last;
}

/* A side's key held with a shoulder on the top (the Pixel 2's VOL, POWER or
 * MENU with L1): turned three quarters toward that side and tilted back as
 * the top's view is, so the side key and the shoulder both face the eye and
 * both light. The tutorial's view for them faces front, the side key a tab
 * out of its edge, which here read as the shoulder alone pressed. */
#define BT_LEAN 0.75f

static bool leans(const td_model *m) { return m->top.pitch != 0.0f; }

static td_view lean_to(const td_model *m, const td_view *side)
{
	return (td_view){ side->deg * BT_LEAN, side->s < m->top.s ? side->s : m->top.s, m->top.pitch };
}

/* The view for the keys shown: leaning for one side's keys with the top's
 * (no back ledge's), else the tutorial's (td_view_for) */
static td_view view_shown(const td_model *m, unsigned keys)
{
	unsigned faces = 0;
	bool right, left;
	int i;

	for (i = 0; i < m->n_parts; i++)
		if (keys >> m->parts[i].key & 1u) faces |= 1u << m->parts[i].face;
	right = faces >> TD_FACE_RIGHT & 1u;
	left = faces >> TD_FACE_LEFT & 1u;
	if (leans(m) && (faces >> TD_FACE_TOP & 1u) && !(faces >> TD_FACE_LEDGE & 1u) && right != left)
		return lean_to(m, right ? &m->right : &m->left);
	return td_view_for(m, keys);
}

/* The views the model turns to (view_shown gives one of these) */
#define BT_VIEWS 8
static void views_of(const td_model *m, td_view v[BT_VIEWS])
{
	v[0] = m->front; v[1] = m->right; v[2] = m->left; v[3] = m->both; v[4] = m->top; v[5] = m->back;
	v[6] = leans(m) ? lean_to(m, &m->right) : m->front;
	v[7] = leans(m) ? lean_to(m, &m->left) : m->front;
}

/* What every view reaches at `s` units a millimetre (the front's size; the
 * others' as much larger as the tutorial has them), every key lit and its
 * halo with it, about a middle at (0, 0): the box round all of them */
static void reach_at(const td_model *m, float s, float *x0, float *y0, float *x1, float *y1)
{
	td_view v[BT_VIEWS];
	int i, k;

	views_of(m, v);
	*x0 = *y0 = 1e9f;
	*x1 = *y1 = -1e9f;
	for (i = 0; i < BT_VIEWS; i++) {
		td_pose p;
		SDL_FRect b;

		memset(&p, 0, sizeof p);
		p.model = m;
		p.scale = s * (m->front.s > 0.0f ? v[i].s / m->front.s : 1.0f);
		p.deg = v[i].deg;
		p.pitch = v[i].pitch;
		p.op = 1.0f;
		for (k = 0; k < TD_KEYS; k++) p.on[k] = 1.0f;
		td_bounds(&p, &b);
		if (b.w < 0.0f) continue;
		if (b.x < *x0) *x0 = b.x;
		if (b.y < *y0) *y0 = b.y;
		if (b.x + b.w > *x1) *x1 = b.x + b.w;
		if (b.y + b.h > *y1) *y1 = b.y + b.h;
	}
}

/* The size that keeps the model whole in `box` in every view it turns to,
 * turned and tilted, its lit halos too (*2026-12-12, on a Pixel 2: tilted
 * to show a side, its top and bottom were cut*), and where its middle goes
 * so they are centered. Measured at two sizes (what is drawn grows with
 * the size, a halo's reach does not), once a model and a box */
static void model_fit(const td_model *m, const SDL_Rect *box)
{
	const float room_w = (float)box->w * 0.96f, room_h = (float)box->h * 0.96f;
	float a0, a1, b0, b1, c0, c1, d0, d1, sw, sh;

	if (g_bt.fit_m == m && g_bt.fit_w == box->w && g_bt.fit_h == box->h) return;
	reach_at(m, 1.0f, &a0, &b0, &c0, &d0);
	reach_at(m, 2.0f, &a1, &b1, &c1, &d1);
	/* each edge goes as a + b s: its width and height at 1 and at 2 */
	sw = (c1 - a1) > (c0 - a0) ? 1.0f + (room_w - (c0 - a0)) / ((c1 - a1) - (c0 - a0)) : 1.0f;
	sh = (d1 - b1) > (d0 - b0) ? 1.0f + (room_h - (d0 - b0)) / ((d1 - b1) - (d0 - b0)) : 1.0f;
	g_bt.fit = sw < sh ? sw : sh;
	if (g_bt.fit < 0.1f) g_bt.fit = 0.1f;
	/* the middle of what they reach, at that size, onto the box's middle */
	g_bt.ox = -((a0 + c0) / 2.0f + ((a1 + c1) / 2.0f - (a0 + c0) / 2.0f) * (g_bt.fit - 1.0f));
	g_bt.oy = -((b0 + d0) / 2.0f + ((b1 + d1) / 2.0f - (b0 + d0) / 2.0f) * (g_bt.fit - 1.0f));
	g_bt.fit_m = m;
	g_bt.fit_w = box->w;
	g_bt.fit_h = box->h;
}

/* The pose now: the keys pressed and lit, the d-pad's arms, the sticks
 * where they are (in eighths), and the turn toward the keys' side (the
 * tutorial's view for them, or leaning for a side's key with a shoulder,
 * view_shown) on its way in **turn** */
static void model_pose(app *a, const td_model *m, const SDL_Rect *box, unsigned now, td_pose *p)
{
	static const in_button ARM[4] = { IN_UP, IN_DOWN, IN_LEFT, IN_RIGHT };
	td_view want, at;
	float k;
	int b, i;

	/* each button's edges, under the test alone */
	for (b = 0; b < IN_COUNT; b++) {
		const bool held = g_bt.cap.on && a->in.held[b];

		if (held && !g_bt.was[b]) g_bt.down_at[b] = now;
		if (!held && g_bt.was[b]) g_bt.up_at[b] = now;
		g_bt.was[b] = held;
	}
	want = view_shown(m, keys_shown(now));
	if (want.deg != g_bt.to.deg || want.pitch != g_bt.to.pitch || want.s != g_bt.to.s) {
		k = g_bt.turn_at ? (float)(now - g_bt.turn_at) / (float)DS_MS_TURN : 1.0f;
		g_bt.from = td_view_mix(g_bt.from, g_bt.to, ds_turn(k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k));
		g_bt.to = want;
		g_bt.turn_at = now;
	}
	k = (float)(now - g_bt.turn_at) / (float)DS_MS_TURN;
	at = td_view_mix(g_bt.from, g_bt.to, ds_turn(k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k));
	model_fit(m, box);
	memset(p, 0, sizeof *p);
	p->model = m;
	p->cx = (float)box->x + (float)box->w / 2.0f + g_bt.ox;
	p->cy = (float)box->y + (float)box->h / 2.0f + g_bt.oy;
	p->scale = g_bt.fit * (m->front.s > 0.0f ? at.s / m->front.s : 1.0f);
	p->deg = at.deg;
	p->pitch = at.pitch;
	p->op = 1.0f;
	for (b = 0; b < IN_COUNT; b++) {
		const td_key key = in_info_of((in_button)b)->key;
		const float q = press_of((in_button)b, now);

		if (key >= TD_KEYS || key == TD_DPAD) continue;
		if (q > p->press[key]) p->press[key] = p->on[key] = q;
	}
	for (i = 0; i < 4; i++) {
		p->arm[i] = press_of(ARM[i], now);
		if (p->arm[i] > p->on[TD_DPAD]) p->on[TD_DPAD] = p->arm[i];
	}
	/* a stick pushed lights its cap, as a key held; it tilts below, and
	 * only its click presses it in */
	for (i = 0; i < 2; i++) {
		const float q = edge_k(g_bt.stick_was[i], g_bt.stick_down[i], g_bt.stick_up[i], now);

		if (q > p->on[stick_key(i)]) p->on[stick_key(i)] = q;
	}
	for (i = 0; g_bt.cap.on && i < DEV_STICKS && i < 2; i++) {
		int x, y;

		if (!prof()->input.stick[i].present || !stick_at(i, &x, &y)) continue;
		p->stick[i][0] = roundf(fmaxf(-1.0f, fminf(1.0f, (float)x / STICKCAL_FULL)) * 8.0f) / 8.0f;
		p->stick[i][1] = roundf(fmaxf(-1.0f, fminf(1.0f, (float)y / STICKCAL_FULL)) * 8.0f) / 8.0f;
	}
}

/* The handheld's model, its keys pressed as the hand holds them, and B's
 * hold ring round B where B is on it */
static void model_draw(app *a, const td_model *m, const SDL_Rect *r)
{
	const SDL_Rect box = pad_box(r);
	const unsigned now = dt_now();
	const Uint64 t0 = SDL_GetPerformanceCounter();
	td_pose p;
	double ms;
	bool moving;
	int k;

	model_pose(a, m, &box, now, &p);
	{
		const bool changed = memcmp(&p, &g_bt.drawn, sizeof p) != 0;

		g_bt.keep.box = box;
		td_make(a->r, &g_bt.keep, &p);
		td_draw(a->r, &g_bt.keep, &p);
		g_bt.drawn = p;
		ms = (double)(SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
		if (g_bt.cap.on) {
			g_bt.frames++;
			g_bt.ms += ms;
			if (ms > g_bt.ms_max) g_bt.ms_max = ms;
			if (changed) {
				g_bt.made++;
				g_bt.made_ms += ms;
				if (ms > g_bt.made_max) g_bt.made_max = ms;
			}
		}
	}
	/* B's hold: its ring filling round B on the model (DS_MS_HOLD_TEST_END),
	 * outside the ring the lit key has */
	if (g_bt.cap.on && g_bt.cap.b_down) {
		SDL_FRect b;

		if (td_key_spot(&p, TD_B, &b)) {
			const float rad = (b.w > b.h ? b.w : b.h) / 2.0f + 2.0f * DS_GRID + 4.0f;

			ds_ring_fill(a->r, b.x + b.w / 2.0f, b.y + b.h / 2.0f, rad, 6.0f, devtools_cap_ring(&g_bt.cap, now),
			             dt_col(theme()->accent_ink));
		}
	}
	/* while the model turns, a key goes up, or it waits to turn back after
	 * the test, the frames that show it (the test draws every frame) */
	moving = now - g_bt.turn_at < DS_MS_TURN || keys_shown(now) != 0;
	for (k = 0; k < TD_KEYS && !moving; k++) moving = p.press[k] > 0.0f;
	if (moving) redraw_at(now + 16);
}

/* Every control the handheld has, each lit while the hand holds it (the
 * engine's `held`, on every handheld alike): the shoulders over the d-pad,
 * SELECT, START and MENU, the face buttons; under them the volume keys,
 * POWER, and the sticks or the F keys */
static void pad_draw(app *a, int px, int py)
{
	const device_profile *p = prof();
	const int fx = px + 330, fy = py + 132, fd = 46, by = py + 250, rw = ui_rocker_width(BT_KEY);
	float arm[UI_DPAD_ARMS] = { lit(a, IN_UP), lit(a, IN_DOWN), lit(a, IN_LEFT), lit(a, IN_RIGHT) };

	glyph(a, IN_L2, px + 40, py + 24, BT_KEY);
	glyph(a, IN_L1, px + 122, py + 24, BT_KEY);
	glyph(a, IN_R1, px + 278, py + 24, BT_KEY);
	glyph(a, IN_R2, px + 360, py + 24, BT_KEY);
	ui_dpad(a->r, px + 70, fy, BT_DPAD, arm, 1.0f, 1.0f);
	/* SELECT, START and MENU down the middle, room for a word's pill */
	glyph(a, IN_SELECT, px + 196, fy - 52, BT_KEY);
	glyph(a, IN_START, px + 196, fy, BT_KEY);
	glyph(a, IN_MENU, px + 196, fy + 52, BT_KEY);
	glyph(a, IN_X, fx, fy - fd, BT_FACE);
	glyph(a, IN_Y, fx - fd, fy, BT_FACE);
	glyph(a, IN_ACCEPT, fx + fd, fy, BT_FACE);
	glyph(a, IN_BACK, fx, fy + fd, BT_FACE);
	/* B's hold under way: its ring fills round it (DS_MS_HOLD_TEST_END) */
	if (g_bt.cap.on)
		ds_ring_fill(a->r, (float)fx, (float)(fy + fd), BT_FACE / 2.0f + DS_GRID + 2.0f, 6.0f,
		             devtools_cap_ring(&g_bt.cap, dt_now()), dt_col(theme()->accent_ink));
	/* the volume rocker from the picture's left edge, POWER beside it */
	ui_rocker(a->r, px + rw / 2, by, BT_KEY, lit(a, IN_VOLDN), lit(a, IN_VOLUP), 1.0f, 1.0f);
	ui_power(a->r, px + rw + 2 * DS_GRID + BT_KEY / 2, by, BT_KEY, lit(a, IN_POWER), 1.0f, 1.0f);
	if (p->input.stick[DEV_STICK_L].present || p->input.stick[DEV_STICK_R].present) {
		if (p->input.stick[DEV_STICK_L].present) stick_draw(a, DEV_STICK_L, px + 278, by, BT_STICK);
		if (p->input.stick[DEV_STICK_R].present) stick_draw(a, DEV_STICK_R, px + 360, by, BT_STICK);
	} else {
		if (has(IN_BRIGHTDN)) glyph(a, IN_BRIGHTDN, px + 266, by, BT_KEY);
		if (has(IN_BRIGHTUP)) glyph(a, IN_BRIGHTUP, px + 346, by, BT_KEY);
		if (has(IN_L3)) glyph(a, IN_L3, px + 266, by, BT_KEY);
		if (has(IN_R3)) glyph(a, IN_R3, px + 346, by, BT_KEY);
	}
}

/* The facts beside the picture while no test runs; the first is the row A
 * starts the test on */
static int facts(dt_row *rows, char (*v)[64])
{
	const device_profile *p = prof();
	int n = 0, sticks = p->input.stick[0].present + p->input.stick[1].present;

	rows[n++] = (dt_row){ "Start Test", "", false };
	snprintf(v[n], 64, "%d", p->input.n_keys);
	rows[n] = (dt_row){ "Key Codes", v[n], false };
	n++;
	if (!sticks) snprintf(v[n], 64, "None");
	else snprintf(v[n], 64, "%d \xc2\xb7 %s", sticks, stickcal_kept(db_dev()) ? "Calibrated" : "Default");
	rows[n] = (dt_row){ "Sticks", v[n], false };
	n++;
	/* What the engine does with MENU on every handheld (src/inengine.h) */
	rows[n++] = (dt_row){ "MENU", "On Let Go", false };
	if (g_bt.cap.ended == DT_CAP_ON) snprintf(v[n], 64, "None Yet");
	else snprintf(v[n], 64, "%d \xc2\xb7 %s", g_bt.cap.ended_events,
	              g_bt.cap.ended == DT_CAP_END_HOLD ? "B Held" : "Idle 10 s");
	rows[n] = (dt_row){ "Last Test", v[n], false };
	return n + 1;
}

/* An event's button, as a log row draws it before its code; its width. The
 * volume keys are their own pills ("VOL+"), narrower than the rocker */
static int event_glyph(app *a, in_button b, int x, int mid)
{
	const char *name = in_info_of(b)->name;
	int w;

	switch (b) {
	case IN_UP: case IN_DOWN: case IN_LEFT: case IN_RIGHT:
		/* plain, as the other keys' glyphs are: the direction's arrow
		 * alone, no arm lit (the model shows what is held) */
		w = BT_LOG + 4;
		ui_dpad_dir(a->r, x + w / 2, mid, w,
		            b == IN_UP ? UI_DPAD_UP : b == IN_DOWN ? UI_DPAD_DOWN : b == IN_LEFT ? UI_DPAD_LEFT : UI_DPAD_RIGHT);
		return w;
	case IN_POWER:
		ui_power(a->r, x + BT_LOG / 2, mid, BT_LOG, 0.0f, 1.0f, 1.0f);
		return BT_LOG;
	default:
		w = ui_button_width(name, BT_LOG);
		ui_button(a->r, name, x + w / 2, mid, BT_LOG, UI_BUTTON_PLAIN);
		return w;
	}
}

static void body(app *a, const SDL_Rect *r)
{
	const ds_theme *t = theme();
	TTF_Font *f = ui_font(UI_F_META);
	const int cx = r->x + BT_PAD_W + BT_COL_GAP, cw = r->w - BT_PAD_W - BT_COL_GAP;
	const int bottom = r->y + BT_PAD_H, under = r->y + BT_PAD_H + DS_GRID;
	char line[160];
	int y, i;

	if (prof()->model) model_draw(a, prof()->model, r);
	else pad_draw(a, r->x, r->y);
	/* The readout under the picture and the rows: the last thing the kernel
	 * said, its name, its code and its value */
	if (g_bt.cap.on && g_bt.last_seen) {
		char code[64];

		devtools_code_text(g_bt.last_code, code, sizeof code);
		snprintf(line, sizeof line, "%s \xc2\xb7 %d", code, g_bt.last_value);
		dt_fits(f, line, r->w - 2 * DT_ROW_IN);
		dt_line_draw(a, r->x + DT_ROW_IN, under, line, t->text, -1);
	} else {
		dt_line_draw(a, r->x + DT_ROW_IN, under, g_bt.cap.on ? "Press any key" : "A starts the test",
		             t->text_soft, -1);
	}
	/* ...and under it, during the test, where the sticks are, raw */
	if (g_bt.cap.on) {
		int x[2] = { 0, 0 }, y[2] = { 0, 0 };
		bool l = prof()->input.stick[DEV_STICK_L].present && stick_at(DEV_STICK_L, &x[0], &y[0]);
		bool rs = prof()->input.stick[DEV_STICK_R].present && stick_at(DEV_STICK_R, &x[1], &y[1]);

		if (l || rs) {
			char sl[48] = "", sr[48] = "";

			if (l) snprintf(sl, sizeof sl, "L %d, %d", x[0], y[0]);
			if (rs) snprintf(sr, sizeof sr, "R %d, %d", x[1], y[1]);
			snprintf(line, sizeof line, "%s%s%s", sl, l && rs ? " \xc2\xb7 " : "", sr);
			dt_fits(f, line, r->w - 2 * DT_ROW_IN);
			dt_line_draw(a, r->x + DT_ROW_IN, under + 5 * DS_GRID, line, t->text_soft, -1);
		}
	}
	if (!g_bt.cap.on) {
		dt_row rows[8];
		char v[8][64];
		int n = facts(rows, v);

		for (i = 0, y = r->y; i < n && y + DT_ROW_H <= bottom; i++, y += DT_ROW_H)
			dt_row_draw(a, cx, y, cw, &rows[i], i == 0);
		dt_foot(a, r, (key_hint[]){ { "A", "Start Test" }, { "Y", "Snapshot" },
		                            { "L1/R1", "Page" }, { "B", "Back" } }, 4);
		return;
	}
	/* The test: its count, then what came, newest first */
	{
		const unsigned idle = dt_now() - g_bt.cap.last;

		snprintf(line, sizeof line, "%d event%s", g_bt.cap.events, g_bt.cap.events == 1 ? "" : "s");
		dt_line_draw(a, cx + DT_ROW_IN, r->y, line, t->text_soft, -1);
		/* the idle's last five seconds, counted down: nothing held */
		if (!g_bt.cap.b_down && !g_bt.cap.nheld && idle + 5000 > DS_MS_HOLD_TEST_IDLE && idle < DS_MS_HOLD_TEST_IDLE) {
			snprintf(line, sizeof line, "Stops in %u s", (DS_MS_HOLD_TEST_IDLE - idle + 999) / 1000);
			dt_line_draw(a, cx + cw - DT_ROW_IN, r->y, line, t->text_dim, 1);
		}
	}
	/* the codes in one column, past the widest glyph a row can have (the
	 * volume keys' pills) */
	const int wd = ui_button_width(in_info_of(IN_VOLDN)->name, BT_LOG),
	          wu = ui_button_width(in_info_of(IN_VOLUP)->name, BT_LOG), gw = wd > wu ? wd : wu;

	for (i = 0, y = r->y + DT_ROW_H; i < g_bt.cap.nlog && y + DT_ROW_H <= bottom; i++, y += DT_ROW_H) {
		const dt_event *e = &g_bt.cap.log[i];
		char code[24], val[48];
		int x = cx + DT_ROW_IN, mid = y + DT_ROW_H / 2;

		if (e->b != IN_NONE) event_glyph(a, e->b, x, mid);
		x += gw + 2 * DS_GRID;
		/* the code as evtest writes it, in decimal; the value as the
		 * kernel sends it, 1 down, 0 up, 2 a repeat, and its time */
		snprintf(code, sizeof code, "%d", e->code);
		ui_text_tabular(a->r, f, code, x, ui_cap_y(f, mid), -1, dt_col(t->text_soft));
		if (e->kind == DT_EV_DOWN) snprintf(val, sizeof val, "1");
		else snprintf(val, sizeof val, "%d \xc2\xb7 %u ms", e->kind == DT_EV_UP ? 0 : 2, e->ms);
		dt_fits(f, val, cx + cw - DT_ROW_IN - x - ui_text_tabular_width(f, code) - DT_ROW_IN);
		ui_text_tabular(a->r, f, val, cx + cw - DT_ROW_IN, ui_cap_y(f, mid), 1,
		                dt_col(e->kind == DT_EV_DOWN ? t->accent_ink : t->text));
	}
	dt_foot(a, r, (key_hint[]){ { "B", "Hold to Stop" } }, 1);
}

/* The model at rest, facing as the tutorial's front does */
static void model_rest(void)
{
	const td_model *m = prof()->model;

	memset(g_bt.was, 0, sizeof g_bt.was);
	memset(g_bt.down_at, 0, sizeof g_bt.down_at);
	memset(g_bt.up_at, 0, sizeof g_bt.up_at);
	if (m) g_bt.from = g_bt.to = m->front;
	g_bt.turn_at = 0;
}

static void enter(void)
{
	g_bt.start = false;
	model_rest();
}

static void leave(void)
{
	g_bt.start = false;
	td_keep_free(&g_bt.keep);
	memset(&g_bt.drawn, 0, sizeof g_bt.drawn);
}

static void keys(app *a)
{
	if (a->in.pressed[IN_ACCEPT]) {
		uisound_play(DS_SOUND_ACCEPT);
		g_bt.start = true;
	} else if (a->in.pressed[IN_UP] || a->in.pressed[IN_DOWN]) {
		/* one row to choose: its ends */
		uisound_play(DS_SOUND_EDGE);
	}
}

static bool back(app *a) { (void)a; return false; }

static void snap(FILE *f)
{
	const device_profile *p = prof();
	dt_row rows[8];
	char v[8][64];
	int n = facts(rows, v), i;

	for (i = 1; i < n; i++) fprintf(f, "%s: %s\n", rows[i].l, rows[i].v);
	fprintf(f, "\nKey codes (button, evdev code):\n");
	for (i = 0; i < p->input.n_keys; i++) {
		char code[64];

		devtools_code_text(p->input.keys[i].code, code, sizeof code);
		fprintf(f, "%s\t%s\n", in_info_of(p->input.keys[i].b)->name, code);
	}
	if (g_bt.cap.nlog) {
		fprintf(f, "\nThe last test, newest first (ms from its start, code, value):\n");
		for (i = 0; i < g_bt.cap.nlog; i++) {
			const dt_event *e = &g_bt.cap.log[i];
			char code[64], val[48];

			devtools_code_text(e->code, code, sizeof code);
			devtools_event_text(e, val, sizeof val);
			fprintf(f, "%u\t%s\t%s\n", e->at - g_bt.cap.start, code, val);
		}
	}
}

/* The codes it sends; its sticks are on the page (a page's name and its
 * line share a menu row) */
static void line(char *out, size_t n)
{
	snprintf(out, n, "%d Keys", prof()->input.n_keys);
}

static unsigned tick(unsigned now)
{
	(void)now;
	return (unsigned)g_bt.cap.ended * 1000u + (unsigned)g_bt.cap.ended_events;
}

/* ---- the test ------------------------------------------------------------------ */

/* What the handheld sends, as it comes (plat_in_capture) */
static void watch(int type, int code, int value)
{
	const device_profile *p = prof();
	const unsigned now = plat_now_ms();
	int i;

	if (type == 1) {
		const int was = g_bt.cap.events;

		devtools_cap_key(&g_bt.cap, code, ie_code(p, code), value, now);
		/* the line under the picture names what the log has: not the
		 * let-go of the A that started the test, which is no event */
		if (g_bt.cap.events != was) {
			g_bt.last_code = code;
			g_bt.last_value = value;
			g_bt.last_seen = true;
		}
		return;
	}
	/* A stick moved past its dead middle's width since it last counted:
	 * input, for the idle's clock (a resting stick's noise is not) */
	for (i = 0; type == 3 && i < DEV_STICKS; i++) {
		const dev_stick *s = &p->input.stick[i];
		int xy;

		if (!s->present || (code != s->axis_x && code != s->axis_y)) continue;
		xy = code == s->axis_y;
		if (abs(value - g_bt.axis_ref[i][xy]) > s->dead) {
			g_bt.axis_ref[i][xy] = value;
			devtools_cap_push(&g_bt.cap, now);
		}
	}
}

static bool wants_run(void) { return g_bt.start; }

/* The test's own loop, until B's hold or the idle ends it; true when POWER
 * was held its time, for the shell to turn the handheld off */
static bool run(app *a, int lv)
{
	bool power = false;
	float k;

	g_bt.start = false;
	plat_input_flush();
	memset(&a->in, 0, sizeof a->in);
	g_bt.last_seen = false;
	memset(g_bt.axis_ref, 0, sizeof g_bt.axis_ref);
	memset(g_bt.stick_was, 0, sizeof g_bt.stick_was);
	memset(g_bt.stick_down, 0, sizeof g_bt.stick_down);
	memset(g_bt.stick_up, 0, sizeof g_bt.stick_up);
	devtools_cap_start(&g_bt.cap, plat_now_ms());
	g_bt.frames = g_bt.made = 0;
	g_bt.ms = g_bt.ms_max = g_bt.made_ms = g_bt.made_max = 0.0;
	/* The sticks read as they are: no push of theirs is the d-pad */
	plat_sticks_raw(true);
	plat_in_capture(true, watch);
	fprintf(stderr, "devtools: button test on\n");
	while (!want_quit && a->running) {
		dt_cap_end end;

		/* The clock read after the poll: its events are stamped as they
		 * come (watch), and the idle counts from the last of them. Read
		 * before it, an event the poll took a millisecond later was
		 * "after now", and `now - last` came round to four billion: the
		 * test ended as idle while keys were being pressed, at once on a
		 * stick that moved (the R36S, 1.1.2-rc.2) */
		plat_input_poll(&a->in);
		dt_set_now(plat_now_ms());
		sticks_step(dt_now());
		if (a->in.quit_requested) { a->running = false; break; }
		/* POWER held its time (a press only shows, plat_in_capture) */
		if (a->in.pressed[IN_POWER]) {
			power = true;
			break;
		}
		end = devtools_cap_step(&g_bt.cap, dt_now());
		if (end != DT_CAP_ON) {
			fprintf(stderr, "devtools: button test off: %s, %d events\n",
			        end == DT_CAP_END_HOLD ? "B held" : "nothing pressed", g_bt.cap.ended_events);
			uisound_play(DS_SOUND_BACK);
			break;
		}
		if (!panel_frame(a, lv, &k)) continue;
		tick_theme(a);
		draw_shelf(a);
		ui_scrim_k(a->r, 0, k);
		dt_page_draw(a);
		plat_draw_osd(a->r);
		plat_present();
		ui_frame_rest(8);
	}
	g_bt.cap.on = false;
	/* What the model cost: a frame's copy of its kept picture, and a
	 * frame that drew it again (a key's press, the turn) */
	if (prof()->model && g_bt.frames)
		fprintf(stderr, "devtools: button test model: %u frames, %.2f ms each (most %.2f); %u drawn again, "
		        "%.2f ms each (most %.2f)\n", g_bt.frames, g_bt.ms / g_bt.frames, g_bt.ms_max, g_bt.made,
		        g_bt.made ? g_bt.made_ms / g_bt.made : 0.0, g_bt.made_max);
	plat_in_capture(false, NULL);
	plat_sticks_raw(false);
	plat_input_flush();
	memset(&a->in, 0, sizeof a->in);
	return power;
}

/* ---- its shots ------------------------------------------------------------------ */

/* A test under way: a few presses as the kernel sends them, a chord and a
 * repeat among them, A and R1 held, B held 2.25 s of its five */
static void shot_test(app *a)
{
	const device_profile *p = prof();
	const int up = dev_code_of(&p->input, IN_UP), b = dev_code_of(&p->input, IN_BACK);
	const int menu = dev_code_of(&p->input, IN_MENU), vol = dev_code_of(&p->input, IN_VOLUP);
	unsigned t = 1000;

	devtools_cap_start(&g_bt.cap, t);
	devtools_cap_key(&g_bt.cap, up, IN_UP, 1, t += 400);
	devtools_cap_key(&g_bt.cap, up, IN_UP, 0, t += 212);
	devtools_cap_key(&g_bt.cap, menu, IN_MENU, 1, t += 300);
	devtools_cap_key(&g_bt.cap, vol, IN_VOLUP, 1, t += 150);
	devtools_cap_key(&g_bt.cap, vol, IN_VOLUP, 2, t += 250);
	devtools_cap_key(&g_bt.cap, vol, IN_VOLUP, 0, t += 33);
	devtools_cap_key(&g_bt.cap, menu, IN_MENU, 0, t += 120);
	devtools_cap_key(&g_bt.cap, dev_code_of(&p->input, IN_R1), IN_R1, 1, t += 500);
	devtools_cap_key(&g_bt.cap, dev_code_of(&p->input, IN_ACCEPT), IN_ACCEPT, 1, t += 90);
	devtools_cap_key(&g_bt.cap, b, IN_BACK, 1, t += 400);
	dt_set_now(t + 2250);
	g_bt.last_code = b;
	g_bt.last_value = 1;
	g_bt.last_seen = true;
	a->in.held[IN_R1] = a->in.held[IN_ACCEPT] = a->in.held[IN_BACK] = true;
	/* on the model: pressed a while, and turned to R1 */
	g_bt.was[IN_R1] = g_bt.was[IN_ACCEPT] = g_bt.was[IN_BACK] = true;
	g_bt.down_at[IN_R1] = g_bt.down_at[IN_ACCEPT] = g_bt.down_at[IN_BACK] = t;
	if (p->model) {
		g_bt.from = g_bt.to = td_view_for(p->model, keys_shown(t + 2250));
		g_bt.turn_at = t;
	}
}

static bool shot(app *a, const char *what)
{
	const bool test = !strcmp(what, "buttons-test");

	if (!test && strcmp(what, "buttons")) return false;
	memset(&g_bt.cap, 0, sizeof g_bt.cap);
	model_rest();
	if (test) shot_test(a);
	dt_page_draw(a);
	if (test) {
		memset(a->in.held, 0, sizeof a->in.held);
		memset(&g_bt.cap, 0, sizeof g_bt.cap);
	}
	return true;
}

const dt_page_ops devtools_buttons_ops = {
	.enter = enter, .leave = leave, .keys = keys, .back = back, .body = body, .snap = snap,
	.line = line, .tick = tick, .wants_run = wants_run, .run = run, .shot = shot,
};
