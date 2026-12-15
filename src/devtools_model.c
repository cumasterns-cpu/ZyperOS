/* SPDX-License-Identifier: GPL-3.0-only */
/* Developer Tools' 3D Model page (DESIGN.md 11.80): the handheld the
 * Controls tab and the tutorial draw (src/tourdevice.h, from this
 * handheld's model, src/device/td_model.h), turned by Left/Right, tilted by
 * Up/Down, larger and smaller by L2/R2 where the handheld has them and by
 * SELECT/START too, and on A each key it can light lit in turn, a second
 * each, with its name. A handheld with no model shows none, never
 * another's. */
#include "devtools_page.h"

#include "keyhints_draw.h"  /* keyhints_height: the foot's rows */
#include "panel.h"
#include "tourdevice.h"
#include "uisound.h"

#include <string.h>

#define MD_TURN_STEP  8.0f
#define MD_TURN_MAX   60.0f
#define MD_PITCH_MAX  30.0f
#define MD_LIGHT_MS   1000u

static const char *const KEY_NAME[TD_KEYS] = {
	[TD_DPAD] = "D-Pad", [TD_A] = "A", [TD_B] = "B", [TD_X] = "X", [TD_Y] = "Y", [TD_SELECT] = "SELECT",
	[TD_START] = "START", [TD_MENU] = "MENU", [TD_VOLUP] = "VOL+", [TD_VOLDN] = "VOL-", [TD_POWER] = "POWER",
	[TD_L1] = "L1", [TD_R1] = "R1", [TD_L2] = "L2", [TD_R2] = "R2", [TD_F1] = "F1", [TD_F2] = "F2",
	[TD_L3] = "L3", [TD_R3] = "R3",
};

static struct {
	float    deg, pitch, zoom;
	unsigned lit_at;           /* A's start of the lights' turn; 0 none */
	td_keep  keep;
	/* The view the model is turning to, from where it was, since when:
	 * each key lit turns it to the side that key is on (td_view_for, as
	 * the tutorial turns to a lesson's key), and the lights' end back to
	 * the player's own turn and tilt, in **turn**; `lit` the key it is
	 * turned for, -1 the player's own */
	td_view  from, to;
	unsigned turn_at;
	int      lit;
} g_md;

/* The keys the model has, in td_key's order */
static int keys_of(const td_model *m, td_key *out)
{
	int n = 0, k;

	for (k = 0; m && k < TD_KEYS; k++)
		if (td_part_of(m, (td_key)k)) out[n++] = (td_key)k;
	return n;
}

/* The turn's place now, -1 none (and the turn over); its key in *key */
static int lit_now(unsigned now, int *key)
{
	td_key ks[TD_KEYS];
	const int n = keys_of(plat_profile()->model, ks);
	unsigned k;

	*key = -1;
	if (!g_md.lit_at) return -1;
	k = (now - g_md.lit_at) / MD_LIGHT_MS;
	if (k >= (unsigned)n) return -1;
	*key = (int)ks[k];
	return (int)k;
}

/* Size's keys: L2 and R2 where the handheld has them, SELECT and START
 * where it has not (both work), so the foot stays one row: the R36S's
 * SELECT and START are printed with their words, and five hints with them
 * went to two rows over the line above them */
static const char *size_keys(void)
{
	const device_profile *p = plat_profile();

	return dev_button_of(p, IN_L2) && dev_button_of(p, IN_R2) ? "L2/R2" : "SELECT/START";
}

/* The view now, on its way from `from` to `to` (DS_MS_TURN) */
static td_view view_at(unsigned now)
{
	float k = (float)(now - g_md.turn_at) / (float)DS_MS_TURN;

	/* A shot is the page at rest: the turn arrived */
	if (dt_shooting()) return g_md.to;

	return td_view_mix(g_md.from, g_md.to, ds_turn(k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k));
}

static void body(app *a, const SDL_Rect *r)
{
	const ds_theme *t = theme();
	const td_model *m = plat_profile()->model;
	const unsigned now = plat_now_ms();
	const key_hint foot[] = { { "A", "Light Each" }, { KEYHINT_LEFT_RIGHT, "Turn" }, { size_keys(), "Size" },
	                          { "Y", "Snapshot" }, { "B", "Back" } };
	const int nfoot = (int)(sizeof foot / sizeof foot[0]);
	/* Over the foot however many rows it takes, never on it */
	const int bottom = r->y + r->h - keyhints_height(foot, nfoot, r->w) - 2 * DS_GRID - DT_ROW_H;
	int key;
	const int at = lit_now(now, &key);
	td_key ks[TD_KEYS];
	const int nkeys = keys_of(m, ks);
	char line[96];

	if (!m) {
		dt_line_draw(a, r->x + DT_ROW_IN, r->y, "This handheld has no model to draw", t->text_soft, -1);
	} else {
		td_pose p;
		const SDL_Rect box = { r->x, r->y, r->w, bottom - r->y };
		const float fit = (float)box.h * 0.8f / m->body_h < (float)box.w * 0.5f / m->body_w
		                  ? (float)box.h * 0.8f / m->body_h : (float)box.w * 0.5f / m->body_w;

		td_view want = { g_md.deg, m->front.s, g_md.pitch }, v;

		/* A key lit: the side it is on, turning there as it comes; the
		 * player's own view at once as Left, Right, Up and Down move it */
		if (key >= 0) want = td_view_for(m, 1u << key);
		if (key != g_md.lit) {
			g_md.from = view_at(now);
			g_md.to = want;
			g_md.turn_at = now;
			g_md.lit = key;
		} else if (key < 0) {
			g_md.from = g_md.to = want;
		}
		v = view_at(now);
		if (now - g_md.turn_at < DS_MS_TURN) redraw_at(now + 16);
		memset(&p, 0, sizeof p);
		p.model = m;
		p.cx = (float)(box.x + box.w / 2);
		p.cy = (float)(box.y + box.h / 2);
		p.scale = fit * g_md.zoom;
		p.deg = v.deg;
		p.pitch = v.pitch;
		p.op = 1.0f;
		if (key >= 0) p.on[key] = 1.0f;
		g_md.keep.box = box;
		td_make(a->r, &g_md.keep, &p);
		SDL_RenderSetClipRect(a->r, &box);
		td_draw(a->r, &g_md.keep, &p);
		SDL_RenderSetClipRect(a->r, NULL);
	}
	if (at >= 0) snprintf(line, sizeof line, "%s lit \xc2\xb7 %d of %d", KEY_NAME[key], at + 1, nkeys);
	else snprintf(line, sizeof line, "Turned %d\xc2\xb0 \xc2\xb7 tilted %d\xc2\xb0 \xc2\xb7 %d%%", (int)g_md.deg,
	              (int)g_md.pitch, (int)(g_md.zoom * 100.0f + 0.5f));
	dt_line_draw(a, r->x + r->w / 2, bottom, line, t->text_soft, 0);
	dt_foot(a, r, foot, nfoot);
}

static void enter(void)
{
	g_md.deg = 0.0f;
	g_md.pitch = 0.0f;
	g_md.zoom = 1.0f;
	g_md.lit_at = 0;
	g_md.lit = -1;
	g_md.turn_at = 0;
	memset(&g_md.from, 0, sizeof g_md.from);
	memset(&g_md.to, 0, sizeof g_md.to);
}

static void leave(void) { td_keep_free(&g_md.keep); }

/* Up and Down tilt the model, at the one pace as its turn: not a list
 * (in_repeat_even) */
static void keys(app *a)
{
	const int turn = in_repeat(&a->in, IN_LEFT) ? -1 : in_repeat(&a->in, IN_RIGHT) ? 1 : 0;
	const int tilt = in_repeat_even(&a->in, IN_UP) ? 1 : in_repeat_even(&a->in, IN_DOWN) ? -1 : 0;
	const int size = in_repeat(&a->in, IN_SELECT) || in_repeat(&a->in, IN_L2) ? -1
	                 : in_repeat(&a->in, IN_START) || in_repeat(&a->in, IN_R2) ? 1 : 0;

	if (turn) {
		const float to = g_md.deg + turn * MD_TURN_STEP;

		if (to < -MD_TURN_MAX || to > MD_TURN_MAX) uisound_play(DS_SOUND_EDGE);
		else { g_md.deg = to; uisound_play(DS_SOUND_MOVE); }
	}
	if (tilt) {
		const float to = g_md.pitch + tilt * MD_TURN_STEP / 2;

		if (to < 0.0f || to > MD_PITCH_MAX) uisound_play(DS_SOUND_EDGE);
		else { g_md.pitch = to; uisound_play(DS_SOUND_MOVE); }
	}
	if (size) {
		const float to = g_md.zoom + size * 0.1f;

		if (to < 0.5f - 0.01f || to > 1.5f + 0.01f) uisound_play(DS_SOUND_EDGE);
		else { g_md.zoom = to; uisound_play(DS_SOUND_MOVE); }
	}
	if (a->in.pressed[IN_ACCEPT]) {
		if (!plat_profile()->model) uisound_play(DS_SOUND_DENY);
		else {
			g_md.lit_at = plat_now_ms();
			uisound_play(DS_SOUND_ACCEPT);
		}
	}
}

static bool back(app *a) { (void)a; return false; }

static void snap(FILE *f)
{
	const td_model *m = plat_profile()->model;

	if (!m) {
		fprintf(f, "No model\n");
		return;
	}
	fprintf(f, "Model: %.1f x %.1f mm\nTurned %.0f, tilted %.0f, size %.0f%%\n", m->body_w, m->body_h, g_md.deg,
	        g_md.pitch, g_md.zoom * 100.0f);
}

static void line(char *out, size_t n)
{
	const td_model *m = plat_profile()->model;

	if (m) snprintf(out, n, "%.0f x %.0f mm", m->body_w, m->body_h);
	else snprintf(out, n, "No Model");
}

static unsigned tick(unsigned now)
{
	int key;
	const int at = lit_now(now, &key);

	if (at >= 0) redraw_at(g_md.lit_at + (unsigned)(at + 1) * MD_LIGHT_MS);
	else g_md.lit_at = 0;
	return (unsigned)((int)g_md.deg * 1000 + (int)g_md.pitch * 10) + (unsigned)(g_md.zoom * 100.0f) * 7u +
	       (unsigned)(key + 1) * 100003u;
}

static bool no_run(void) { return false; }

static bool shot(app *a, const char *what)
{
	if (strcmp(what, "model") && strcmp(what, "model-lit")) return false;
	enter();
	g_md.deg = -24.0f;
	g_md.pitch = 8.0f;
	if (!strcmp(what, "model-lit")) g_md.lit_at = plat_now_ms() - MD_LIGHT_MS - MD_LIGHT_MS / 2;
	dt_page_draw(a);
	g_md.lit_at = 0;
	return true;
}

const dt_page_ops devtools_model_ops = {
	.enter = enter, .leave = leave, .keys = keys, .back = back, .body = body, .snap = snap,
	.line = line, .tick = tick, .wants_run = no_run, .run = NULL, .shot = shot,
};
