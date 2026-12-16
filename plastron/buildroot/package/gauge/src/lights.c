/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See lights.h. */
#include "lights.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STEP_MS      400    /* the charging bar's pace */
#define LOW_EVERY_MS 5000   /* under LOW: one flash this often */
#define LOW_ON_MS    200
#define VLOW_EVERY_MS 2000  /* under VERY_LOW: two flashes this often */
#define VLOW_ON_MS   150    /* each, with as long between them */
#define ASK_MS       2000   /* L2+R2: four flashes in this long */
#define ASK_STEP_MS  250
#define HOLD_MS      1500   /* the level stays this long after its last change,
                             * as the screen's bar does (DESIGN.md hold-bar) */
#define PACE_MS      100    /* a step of the climb and the sparkle */
#define HALF_MS      250    /* a half step of the level: on this long, off as long */
#define MOVE_SLOW    1000000ULL    /* files moving: under this many bytes a second, */
#define MOVE_SLOW_MS 200           /* this long a step; */
#define MOVE_FAST    10000000ULL   /* at this many and more, */
#define MOVE_FAST_MS 60            /* this long; between them, PACE_MS */
#define MOVE_LATE_MS 1000   /* woken this much after a step was due: on from
                             * now, with no catching up */

/* Parts the setting file does not name are on after "auto" */
#define PARTS_AFTER_AUTO 1

/* n green lights from the bottom, n from 0 to 4 */
static int greens(int n)
{
	int bits = 0;

	for (int i = 0; i < n && i < 4; i++)
		bits |= L_GREEN << i;
	return bits;
}

/* One green light, 0 the bottom one */
static int dot(int i) { return L_GREEN << i; }

/* The same lights upside down: light i is light 3 - i */
static int upside_down(int bits)
{
	int out = bits & L_RED;

	for (int i = 0; i < 4; i++)
		if (bits & dot(i))
			out |= dot(3 - i);
	return out;
}

/* *w is the soonest the lights could change; ms from now is another */
static void soon(int *w, long ms)
{
	if (ms < 1)
		ms = 1;
	if (ms < *w)
		*w = (int)ms;
}

int lights_level_bits(int pct)
{
	if (pct >= 75) return greens(4);
	if (pct >= 50) return greens(3);
	if (pct >= 25) return greens(2);
	if (pct >= LOW) return greens(1);
	return L_RED;
}

/* "RRGGBB", six hex digits and nothing else: 1 and the colour in *rgb */
static int hex_rgb(const char *v, unsigned *rgb)
{
	unsigned x = 0;

	if (strlen(v) != 6)
		return 0;
	for (int i = 0; i < 6; i++) {
		char ch = v[i];
		int d = ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10
		      : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1;

		if (d < 0)
			return 0;
		x = x << 4 | (unsigned)d;
	}
	*rgb = x;
	return 1;
}

/* RGB lights' words (lights.h): "rest=", "rgb=", "glow=", "unlit=" */
static int rest_word(struct lights_cfg *c, const char *w)
{
	if (!strncmp(w, "rest=", 5)) {
		c->rest = !strcmp(w + 5, "steady") ? REST_STEADY : !strcmp(w + 5, "breathe") ? REST_BREATHE : REST_OFF;
		return 1;
	}
	if (!strncmp(w, "rgb=", 4)) {
		if (!hex_rgb(w + 4, &c->rgb))
			c->rgb = 0;
		return 1;
	}
	if (!strncmp(w, "glow=", 5)) {
		c->glow = !strcmp(w + 5, "low") ? GLOW_LOW : !strcmp(w + 5, "high") ? GLOW_HIGH : GLOW_MEDIUM;
		return 1;
	}
	if (!strncmp(w, "unlit=", 6)) {
		snprintf(c->unlit, sizeof c->unlit, "%s", w + 6);
		return 1;
	}
	return 0;
}

void lights_parse(struct lights_cfg *c, const char *text)
{
	char buf[256], *p, *save = NULL;
	int first = 1, more;

	snprintf(buf, sizeof buf, "%s", text ? text : "");
	c->bar = c->low = 1;
	c->battery = 0;   /* off whatever the first word, until a word says so */
	c->rest = REST_OFF;   /* dark at rest, as before */
	c->rgb = 0;
	c->glow = GLOW_MEDIUM;
	c->unlit[0] = '\0';
	more = PARTS_AFTER_AUTO;
	for (p = strtok_r(buf, " \t\r\n", &save); p; p = strtok_r(NULL, " \t\r\n", &save)) {
		int on = *p != '-';
		const char *w = on ? p : p + 1;

		if (first) {
			first = 0;
			if (!strcmp(p, "auto")) continue;
			if (!strcmp(p, "charging")) { c->low = 0; more = 0; continue; }
			if (!strcmp(p, "low"))      { c->bar = 0; more = 0; continue; }
			if (!strcmp(p, "off"))      { c->bar = c->low = 0; more = 0; continue; }
			/* not one of the four: auto, and the word is a part */
		}
		if (first == 0 && more >= 0) {
			c->level = c->done = c->cheer = more;
			more = -1;   /* the defaults are set; only words from here */
		}
		if (on && rest_word(c, w))
			continue;
		if (!strcmp(w, "bar"))   c->bar = on;
		else if (!strcmp(w, "low"))   c->low = on;
		else if (!strcmp(w, "level")) c->level = on;
		else if (!strcmp(w, "done"))  c->done = on;
		else if (!strcmp(w, "cheer")) c->cheer = on;
		else if (!strcmp(w, "battery")) c->battery = on;
	}
	if (more >= 0)
		c->level = c->done = c->cheer = more;
}

void lights_init(struct lights_state *s)
{
	memset(s, 0, sizeof *s);
	s->asked_at = -1;
	s->glow_now = GLOW_MEDIUM;
	s->rest_at = -1;
}

void lights_battery(struct lights_state *s, int pct, int plugged, int held, long now)
{
	plugged = plugged != 0;
	held = plugged && held;
	if (!s->known || plugged != s->plugged || held != s->held)
		s->bar_at = now;
	if (!s->known || plugged != s->plugged
	    || (s->pct >= LOW && pct < LOW) || (s->pct >= VERY_LOW && pct < VERY_LOW))
		s->low_at = now;
	s->pct = pct;
	s->plugged = plugged;
	s->held = held;
	s->known = 1;
}

/* ---- files moving -----------------------------------------------------------
 *
 * My picks in the transfer lights lab (2026-11-13; ZyperOS's DESIGN.md 11.27):
 * a wave that fills the four and empties them ("Fill and empty"), the way the
 * files go, as the Flash Drive screen's arrows point: from the top down while
 * they come in to the card, from the bottom up while they go out of it. Its
 * pace follows the speed ("Follows the speed"); with both ways moving, the
 * one moving more bytes shows ("The bigger one"), chosen again as each run
 * begins, so a run is never cut. Files and Covers in MENU turns it on and off
 * with the climb, one row for both (my pick). */

/* One run, for files coming in: top to bottom */
static const int WAVE_IN[] = {
	L_GREEN << 3,
	L_GREEN << 3 | L_GREEN << 2,
	L_GREEN << 3 | L_GREEN << 2 | L_GREEN << 1,
	L_ALL,
	L_GREEN << 2 | L_GREEN << 1 | L_GREEN,
	L_GREEN << 1 | L_GREEN,
	L_GREEN,
	0,
};
#define WAVE_STEPS ((int)(sizeof WAVE_IN / sizeof WAVE_IN[0]))

static long move_pace(unsigned long long bps)
{
	return bps < MOVE_SLOW ? MOVE_SLOW_MS : bps < MOVE_FAST ? PACE_MS : MOVE_FAST_MS;
}

/* The way that moves more bytes; files coming in when it is even */
static int move_way(const struct lights_state *s) { return s->mv_in >= s->mv_out ? MV_IN : MV_OUT; }

static unsigned long long move_rate(const struct lights_state *s)
{
	return s->mv_way == MV_IN ? s->mv_in : s->mv_out;
}

/* "move IN OUT": two counts of digits, a space between them, nothing after */
static int move_parse(const char *line, unsigned long long *in, unsigned long long *out)
{
	char a[21], b[21], more;
	int end = 0;

	if (sscanf(line, "move %20[0-9]%n %20[0-9] %c", a, &end, b, &more) != 2
	    || (line[end] != ' ' && line[end] != '\t'))
		return 0;
	*in = strtoull(a, NULL, 10);
	*out = strtoull(b, NULL, 10);
	return 1;
}

/* The wave now, stepping it on; -1 when it is over */
static int moving(const struct lights_cfg *c, struct lights_state *s, long now, int *w)
{
	if (!c->done || now - s->mv_last >= MOVE_HOLD_MS) {
		s->mv_on = 0;   /* turned off, or no line for a while */
		return -1;
	}
	if (now - s->mv_next > MOVE_LATE_MS)
		s->mv_next = now;
	while (now >= s->mv_next) {
		if (++s->mv_step >= WAVE_STEPS) {
			s->mv_step = 0;
			s->mv_way = move_way(s);
		}
		s->mv_next += move_pace(move_rate(s));
	}
	soon(w, s->mv_next - now);
	soon(w, s->mv_last + MOVE_HOLD_MS - now);
	return s->mv_way == MV_IN ? WAVE_IN[s->mv_step] : upside_down(WAVE_IN[s->mv_step]);
}

/* ---- previews --------------------------------------------------------------
 *
 * MENU > Side Lights: the row under the cursor shows its part on the lights,
 * in a loop, whether the part is on or off (Side Lights' own page is where
 * you look at them; 2026-11-13). Each loop is the part's own pattern, short:
 *
 *   bar      the bar filling from none to four, STEP_MS a light
 *   low      one red flash, then the two of the second stage
 *   level    up the eight steps, the half light blinking, then the red of
 *            silence
 *   done     the wave down, the wave up, then Done's climb
 *   cheer    the sparkle
 *   battery  the level as it is now, still, as Battery Level shows it
 */
static const char *const PREVIEW_WORD[] = { NULL, "bar", "low", "level", "done", "cheer", "battery" };
#define PV_LOW_MS   2600
#define PV_LEVEL_MS 500                  /* a step of the level's */
#define PV_DONE_MS  3000
#define PV_CHEER_MS 1500

/* The preview at t ms into it, and in *w the ms to its next change */
static int preview_bits(const struct lights_state *s, int part, long t, int *w)
{
	switch (part) {
	case PV_BATTERY:   /* still: it changes only with the battery */
		return s->known ? lights_level_bits(s->pct) : 0;
	case PV_BAR:
		soon(w, STEP_MS - t % STEP_MS);
		return greens((int)(t / STEP_MS % 5));
	case PV_LOW: {
		static const long edge[] = { LOW_ON_MS, 1000, 1000 + VLOW_ON_MS, 1000 + 2 * VLOW_ON_MS,
		                             1000 + 3 * VLOW_ON_MS, PV_LOW_MS };
		long u = t % PV_LOW_MS;

		for (int i = 0; i < 6; i++)
			if (u < edge[i]) {
				soon(w, edge[i] - u);
				return i == 0 || i == 2 || i == 4 ? L_RED : 0;
			}
		return 0;
	}
	case PV_LEVEL: {
		long u = t % (9 * PV_LEVEL_MS);
		int n = (int)(u / PV_LEVEL_MS) + 1;   /* eighths, 9 the silence */

		soon(w, HALF_MS - t % HALF_MS);
		if (n > 8)
			return L_RED;
		return greens(n / 2) | (n % 2 && u % PV_LEVEL_MS < HALF_MS ? dot(n / 2) : 0);
	}
	case PV_DONE: {
		long u = t % PV_DONE_MS;

		if (u >= 24 * PACE_MS) {
			soon(w, PV_DONE_MS - u);
			return 0;
		}
		soon(w, PACE_MS - u % PACE_MS);
		if (u < 8 * PACE_MS)
			return WAVE_IN[u / PACE_MS];
		if (u < 16 * PACE_MS)
			return upside_down(WAVE_IN[u / PACE_MS - 8]);
		return dot((int)(u / PACE_MS % 4));
	}
	case PV_CHEER: {
		long u = t % PV_CHEER_MS, step = PACE_MS * 3 / 2;

		if (u >= 6 * step) {
			soon(w, PV_CHEER_MS - u);
			return 0;
		}
		soon(w, step - u % step);
		return u / step % 2 ? dot(1) | dot(3) : dot(0) | dot(2);
	}
	}
	return 0;
}

/* "preview rest RRGGBB EFFECT GLOW": 1 and the look in s, else 0 */
static int preview_rest(struct lights_state *s, const char *line)
{
	char rgb[8], effect[12], glow[12], more;
	unsigned x;

	if (sscanf(line, "preview rest %7s %11s %11s %c", rgb, effect, glow, &more) != 3 || !hex_rgb(rgb, &x))
		return 0;
	s->pv_rgb = x;
	s->pv_rest = !strcmp(effect, "steady") ? REST_STEADY : !strcmp(effect, "breathe") ? REST_BREATHE : REST_OFF;
	s->pv_glow = !strcmp(glow, "low") ? GLOW_LOW : !strcmp(glow, "high") ? GLOW_HIGH : GLOW_MEDIUM;
	return 1;
}

/* "preview WORD": the part's number, PV_NONE for "off", -1 for anything else */
static int preview_parse(struct lights_state *s, const char *line)
{
	const char *w = line + 8;

	if (!strcmp(w, "off"))
		return PV_NONE;
	if (!strncmp(w, "rest ", 5))
		return preview_rest(s, line) ? PV_REST : -1;
	for (int i = PV_BAR; i <= PV_BATTERY; i++)
		if (!strcmp(w, PREVIEW_WORD[i]))
			return i;
	return -1;
}

void lights_line(struct lights_state *s, const struct lights_cfg *c, const char *line, long now)
{
	char kind[16];
	int a, b;
	unsigned long long in, out;

	if (!strncmp(line, "preview ", 8)) {
		int part = preview_parse(s, line);

		if (part < 0)
			return;
		if (part != s->pv_part)
			s->pv_at = now;
		s->pv_part = part;
		s->pv_last = now;
		return;
	}

	/* The FN switch's Lights Off: a state, kept until said otherwise */
	if (!strcmp(line, "dark on") || !strcmp(line, "dark off")) {
		s->dark = line[6] == 'n';
		return;
	}

	if (!strncmp(line, "move ", 5)) {
		if (!c->done || !move_parse(line, &in, &out))
			return;
		if (!in && !out) {
			s->mv_on = 0;
			return;
		}
		s->mv_in = in;
		s->mv_out = out;
		s->mv_last = now;
		if (!s->mv_on) {
			s->mv_on = 1;
			s->mv_step = 0;
			s->mv_way = move_way(s);
			s->mv_next = now + move_pace(move_rate(s));
		}
		return;
	}

	if (sscanf(line, "level %15s %d %d", kind, &a, &b) == 3) {
		int vol = !strcmp(kind, "volume");

		if (!c->level || b <= 0 || (!vol && strcmp(kind, "brightness")))
			return;
		if (s->ev != LE_LEVEL || s->ev_vol != vol) {
			s->ev = LE_LEVEL;
			s->ev_at = now;
			s->ev_vol = vol;
		}
		s->ev_last = now;
		s->ev_val = a < 0 ? 0 : a > b ? b : a;
		s->ev_max = b;
	} else if (!strcmp(line, "done")) {
		if (c->done) { s->ev = LE_DONE; s->ev_at = now; }
	} else if (!strcmp(line, "cheer")) {
		if (c->cheer) { s->ev = LE_CHEER; s->ev_at = now; }
	}
}

void lights_ask(struct lights_state *s, long now) { s->asked_at = now; }

/* The charging bar: the lights held for each full quarter, then one more each
 * STEP_MS up to all four, and again, in games as on the shelf. Still when
 * full; still at the level while the charger holds the battery at its limit. */
static int bar(const struct lights_state *s, long now, int *w)
{
	int held = s->pct >= 100 ? 4 : s->pct / 25;
	long t = now - s->bar_at;
	int steps;

	if (held >= 4)
		return greens(4);
	if (s->held)
		return greens(held > 1 ? held : 1);
	steps = 4 - held + 1;
	soon(w, STEP_MS - t % STEP_MS);
	return greens(held + (int)(t / STEP_MS % steps));
}

/* Battery Level: the level all the time, still, the picture L2+R2 flashes,
 * under everything else (from my test of 1.0.6, 2026-11-17: off the
 * cable the lights were dark although there was battery). Off the cable, and
 * on it when the bar is off: on and showing the level is what the row says.
 * Under LOW off the cable it gives way to Low Battery's flash, which says
 * the same and says how low; with Low Battery off it stays a steady red. */
static int level_still(const struct lights_cfg *c, const struct lights_state *s)
{
	if (!s->plugged && s->pct < LOW && c->low)
		return 0;
	return lights_level_bits(s->pct);
}

/* The pattern now showing, or -1 when it is over */
static int pattern(const struct lights_state *s, long now, int *w)
{
	long t = now - s->ev_at;

	switch (s->ev) {
	case LE_LEVEL: {
		long left = s->ev_last + HOLD_MS - now;
		int n;

		if (left <= 0)
			return -1;
		soon(w, left);
		if (s->ev_vol && s->ev_val <= 0)
			return L_RED;   /* silence */
		/* Eight steps: each light two, the one above the lit ones
		 * blinking for a half (my pick, 2026-11-06) */
		n = (8 * s->ev_val + s->ev_max - 1) / s->ev_max;
		if (n < 1)
			n = 1;
		if (n % 2 == 0)
			return greens(n / 2);
		soon(w, HALF_MS - t % HALF_MS);
		return greens(n / 2) | (t / HALF_MS % 2 ? 0 : dot(n / 2));
	}
	case LE_DONE:   /* one light runs up the four, twice */
		if (t >= 8 * PACE_MS)
			return -1;
		soon(w, PACE_MS - t % PACE_MS);
		return dot((int)(t / PACE_MS % 4));
	case LE_CHEER: {   /* two pairs take turns, three times each */
		long step = PACE_MS * 3 / 2;

		if (t >= 6 * step)
			return -1;
		soon(w, step - t % step);
		return t / step % 2 ? dot(1) | dot(3) : dot(0) | dot(2);
	}
	}
	return -1;
}

/* The red flash, off the cable: under LOW one every LOW_EVERY_MS, under
 * VERY_LOW two every VLOW_EVERY_MS. Its phase starts when it began, so the
 * first flash comes at once. */
static int low_red(const struct lights_cfg *c, const struct lights_state *s, long now, int *w)
{
	long t, u;

	if (!c->low || !s->known || s->plugged || s->pct >= LOW)
		return 0;
	t = now - s->low_at;
	if (t < 0)
		t = 0;
	if (s->pct < VERY_LOW) {
		static const long edge[] = { VLOW_ON_MS, 2 * VLOW_ON_MS, 3 * VLOW_ON_MS, VLOW_EVERY_MS };

		u = t % VLOW_EVERY_MS;
		for (int i = 0; i < 4; i++)
			if (u < edge[i]) {
				soon(w, edge[i] - u);
				return i == 0 || i == 2;
			}
		return 0;
	}
	u = t % LOW_EVERY_MS;
	soon(w, u < LOW_ON_MS ? LOW_ON_MS - u : LOW_EVERY_MS - u);
	return u < LOW_ON_MS;
}

/* Breathe: a breath's brightness at each BREATHE_STEP_MS, of 1000, from
 * dim to bright and back on a cosine, never quite dark */
static const short BREATHE[BREATHE_MS / BREATHE_STEP_MS] = {
	60, 66, 83, 111, 150, 198, 254, 317, 385, 456, 530, 604, 675, 743, 806, 862, 910, 949, 977, 994,
	1000, 994, 977, 949, 910, 862, 806, 743, 675, 604, 530, 456, 385, 317, 254, 198, 150, 111, 83, 66,
};

/* The rest colour this frame, `effect` its Effect: on, its colour and its
 * scale in s, and *w the next breath's step */
static void rest_show(struct lights_state *s, int effect, unsigned rgb, long now, int *w)
{
	long t;

	if (effect == REST_OFF) {
		s->rest_on = 0;
		s->rest_at = -1;
		return;
	}
	if (!s->rest_on || s->rest_at < 0)
		s->rest_at = now;
	s->rest_on = 1;
	s->rest_rgb = rgb;
	s->rest_scale = 1000;
	if (effect != REST_BREATHE)
		return;
	t = now - s->rest_at;
	if (t < 0)
		t = 0;
	s->rest_scale = BREATHE[t / BREATHE_STEP_MS % (BREATHE_MS / BREATHE_STEP_MS)];
	soon(w, BREATHE_STEP_MS - t % BREATHE_STEP_MS);
}

int lights_frame(const struct lights_cfg *c, struct lights_state *s, long now, int *wait)
{
	int bits = 0, w = IDLE_MS, previewing = 0;
	/* Something to say this frame, so no rest colour: the bar, the level,
	 * files moving, a pattern, a preview of a part, L2+R2, or the battery
	 * low enough for its flash (dark between two flashes too, so the red
	 * reads on its own) */
	int busy = 0;

	s->glow_now = c->glow;
	if (s->known && s->plugged && c->bar) {
		bits = bar(s, now, &w);
		busy = 1;
	} else if (s->known && c->battery) {
		bits = level_still(c, s);
		busy = 1;
	}
	if (c->low && s->known && !s->plugged && s->pct < LOW)
		busy = 1;

	/* Files moving, over the bar or the level, for as long as they move */
	if (s->mv_on) {
		int b = moving(c, s, now, &w);

		if (b >= 0) {
			bits = b;
			busy = 1;
		}
	}

	/* The newest pattern over the bar or the level, for its time */
	if (s->ev != LE_NONE) {
		int pw = IDLE_MS, b = pattern(s, now, &pw);

		if (b < 0) {
			s->ev = LE_NONE;
		} else {
			bits = b;
			busy = 1;
			soon(&w, pw);
		}
	}

	/* Dark (the FN switch's Lights Off): nothing of that shows, and nothing
	 * of it wakes the gauge. What is asked for, below, still does */
	if (s->dark) {
		bits = 0;
		w = IDLE_MS;
	}

	/* MENU > Side Lights' preview over all of that, the low red included:
	 * it is what you are looking at. The look at rest's (PV_REST) is the
	 * rest colour as its line says, over everything but L2+R2. */
	if (s->pv_part != PV_NONE) {
		if (now - s->pv_last >= PREVIEW_HOLD_MS) {
			s->pv_part = PV_NONE;
		} else if (s->pv_part == PV_REST) {
			bits = 0;
			busy = 0;
			s->glow_now = s->pv_glow;
			soon(&w, s->pv_last + PREVIEW_HOLD_MS - now);
			previewing = 1;
		} else {
			long t = now - s->pv_at;

			bits = preview_bits(s, s->pv_part, t < 0 ? 0 : t, &w);
			soon(&w, s->pv_last + PREVIEW_HOLD_MS - now);
			previewing = 1;
			busy = 1;
		}
	}

	/* Asked: four flashes of the level over the rest */
	if (s->asked_at >= 0) {
		long t = now - s->asked_at;

		if (t < ASK_MS && t >= 0) {
			bits = t / ASK_STEP_MS % 2 ? 0 : lights_level_bits(s->pct);
			soon(&w, ASK_STEP_MS - t % ASK_STEP_MS);
			busy = 1;
		} else {
			s->asked_at = -1;
		}
	}

	/* The red flash shows through everything: it is the bottom light's red,
	 * which no pattern uses but silence. Not dark: the player asked for
	 * no light at all */
	if (!s->dark && low_red(c, s, now, &w) && !previewing)
		bits |= L_RED;

	/* The rest colour, when nothing else has anything to say; none while
	 * dark (the FN switch's Lights Off), but its own preview, which is asked
	 * for */
	if (busy || (s->dark && s->pv_part != PV_REST))
		rest_show(s, REST_OFF, 0, now, &w);
	else if (s->pv_part == PV_REST)
		rest_show(s, s->pv_rest, s->pv_rgb, now, &w);
	else
		rest_show(s, c->rest, c->rgb, now, &w);

	*wait = w;
	return bits;
}

/* ---- one light, red or green -------------------------------------------- */

/* The preview of a part on one light at t ms into it (lights.h, lights_one) */
static int one_preview(int part, long t, int *w)
{
	switch (part) {
	case PV_BAR:   /* the four's loop: four steps filling, red; full, green */
		soon(w, STEP_MS - t % STEP_MS);
		return t / STEP_MS % 5 < 4 ? L_RED : 0;
	case PV_LOW:   /* the four's: the bottom light's red is this light's */
		return preview_bits(NULL, PV_LOW, t, w) & L_RED;
	case PV_DONE: {
		long u = t % PV_DONE_MS;

		if (u >= 24 * PACE_MS) {
			soon(w, PV_DONE_MS - u);
			return 0;
		}
		soon(w, PACE_MS - u % PACE_MS);
		if (u < 16 * PACE_MS)   /* the wave down, then up */
			return u / PACE_MS % 8 < 4 ? L_RED : 0;
		return u / PACE_MS % 4 == 3 ? L_RED : 0;   /* the climb at the top */
	}
	case PV_CHEER: {
		long u = t % PV_CHEER_MS, step = PACE_MS * 3 / 2;

		if (u >= 6 * step) {
			soon(w, PV_CHEER_MS - u);
			return 0;
		}
		soon(w, step - u % step);
		return u / step % 2 ? 0 : L_RED;
	}
	}
	return 0;   /* Battery Level, Volume and Brightness: not on one light */
}

int lights_one(const struct lights_cfg *c, struct lights_state *s, long now, int *wait)
{
	int red = 0, w = IDLE_MS, previewing = 0;

	/* On the cable: red while it charges, green when full or held */
	if (s->known && s->plugged && c->bar)
		red = s->pct < 100 && !s->held ? L_RED : 0;

	/* Files moving: the wave's run, red as it fills, green as it empties */
	if (s->mv_on && moving(c, s, now, &w) >= 0)
		red = s->mv_step < WAVE_STEPS / 2 ? L_RED : 0;

	/* The newest pattern for its time: Done and the sparkle (no level:
	 * lights_one_parts turns it off) */
	if (s->ev != LE_NONE) {
		int pw = IDLE_MS, b = pattern(s, now, &pw);
		long t = now - s->ev_at;

		if (b < 0) {
			s->ev = LE_NONE;
		} else if (s->ev == LE_DONE) {
			red = t / PACE_MS % 4 == 3 ? L_RED : 0;
			soon(&w, pw);
		} else {
			if (s->ev == LE_CHEER)
				red = t / (PACE_MS * 3 / 2) % 2 ? 0 : L_RED;
			soon(&w, pw);
		}
	}

	/* MENU > Side Lights' preview over all of that */
	if (s->pv_part != PV_NONE) {
		if (now - s->pv_last >= PREVIEW_HOLD_MS) {
			s->pv_part = PV_NONE;
		} else {
			long t = now - s->pv_at;

			red = one_preview(s->pv_part, t < 0 ? 0 : t, &w);
			soon(&w, s->pv_last + PREVIEW_HOLD_MS - now);
			previewing = 1;
		}
	}

	s->asked_at = -1;   /* L2+R2: not offered on one light */

	/* The low battery's red flash through everything but the preview */
	if (low_red(c, s, now, &w) && !previewing)
		red = L_RED;

	*wait = w;
	return red;
}

void lights_one_parts(struct lights_cfg *c) { c->level = c->battery = 0; }

int lights_default(const char *text, const char *key, char *out, unsigned long n)
{
	size_t len = strlen(key);

	if (!n)
		return 0;
	out[0] = '\0';
	for (const char *l = text; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
		const char *v, *end;
		unsigned long k = 0;

		if (strncmp(l, key, len) || l[len] != '=')
			continue;
		v = l + len + 1;
		end = strchr(v, '\n');
		if (!end)
			end = v + strlen(v);
		if (end > v && (*v == '"' || *v == '\'')) {
			char q = *v++;

			if (end > v && end[-1] == q)
				end--;
		}
		while (v < end && k + 1 < n)
			out[k++] = *v++;
		out[k] = '\0';
		return k > 0;
	}
	return 0;
}

/* A number at *p, digits only, its end in *p: -1 for none */
static int number(const char **p)
{
	int v = 0, digits = 0;

	for (; **p >= '0' && **p <= '9' && digits < 4; (*p)++, digits++)
		v = v * 10 + (**p - '0');
	return digits ? v : -1;
}

int lights_map_parse(struct lights_map *m, const char *groups, int count, int level)
{
	const char *p = groups ? groups : "";
	int light = 0;

	memset(m->light, FRAME_NONE, sizeof m->light);
	memset(m->zone, FRAME_NONE, sizeof m->zone);
	memset(m->zone_word, 0, sizeof m->zone_word);
	memset(m->levels, 0, sizeof m->levels);
	m->zones = 0;
	m->count = 0;
	m->level = 0;
	if (count < 1 || count > FRAME_LEDS_MAX || level < 1 || level > 255)
		return 0;
	while (*p) {
		while (*p == ' ' || *p == '\t')
			p++;
		if (!*p)
			break;
		if (light > 3)
			goto bad;
		for (;;) {
			int a = number(&p), b = a;

			if (a < 0)
				goto bad;
			if (*p == '-') {
				p++;
				if ((b = number(&p)) < a)
					goto bad;
			}
			if (b >= count)
				goto bad;
			for (int i = a; i <= b; i++) {
				if (m->light[i] != FRAME_NONE)
					goto bad;
				m->light[i] = (unsigned char)light;
			}
			if (*p != ',')
				break;
			p++;
		}
		if (*p && *p != ' ' && *p != '\t')
			goto bad;
		light++;
	}
	if (light != 4)
		goto bad;
	m->count = count;
	m->level = level;
	for (int i = 0; i < GLOW_LEVELS; i++)
		m->levels[i] = level;
	return 1;
bad:
	memset(m->light, FRAME_NONE, sizeof m->light);
	return 0;
}

int lights_map_levels(struct lights_map *m, const char *levels)
{
	const char *p = levels ? levels : "";
	int v[GLOW_LEVELS];

	for (int i = 0; i < GLOW_LEVELS; i++) {
		while (*p == ' ' || *p == '\t')
			p++;
		v[i] = number(&p);
		if (v[i] < 1 || v[i] > 255 || (i && v[i] < v[i - 1]))
			return 0;
	}
	while (*p == ' ' || *p == '\t')
		p++;
	if (*p)
		return 0;
	for (int i = 0; i < GLOW_LEVELS; i++)
		m->levels[i] = v[i];
	return 1;
}

int lights_map_zones(struct lights_map *m, const char *zones)
{
	const char *p = zones ? zones : "";
	int z = 0;

	memset(m->zone, FRAME_NONE, sizeof m->zone);
	memset(m->zone_word, 0, sizeof m->zone_word);
	m->zones = 0;
	while (*p) {
		size_t n = 0;

		while (*p == ' ' || *p == '\t')
			p++;
		if (!*p)
			break;
		if (z >= FRAME_ZONES_MAX)
			goto bad;
		while ((p[n] >= 'a' && p[n] <= 'z') || (p[n] >= 'A' && p[n] <= 'Z'))
			n++;
		if (!n || n >= FRAME_ZONE_WORD || p[n] != ':')
			goto bad;
		memcpy(m->zone_word[z], p, n);
		for (int k = 0; k < z; k++)
			if (!strcmp(m->zone_word[k], m->zone_word[z]))
				goto bad;
		p += n + 1;
		for (;;) {
			int a = number(&p), b = a;

			if (a < 0)
				goto bad;
			if (*p == '-') {
				p++;
				if ((b = number(&p)) < a)
					goto bad;
			}
			if (b >= m->count)
				goto bad;
			for (int i = a; i <= b; i++) {
				if (m->zone[i] != FRAME_NONE)
					goto bad;
				m->zone[i] = (unsigned char)z;
			}
			if (*p != ',')
				break;
			p++;
		}
		if (*p && *p != ' ' && *p != '\t')
			goto bad;
		z++;
	}
	m->zones = z;
	return 1;
bad:
	memset(m->zone, FRAME_NONE, sizeof m->zone);
	memset(m->zone_word, 0, sizeof m->zone_word);
	m->zones = 0;
	return 0;
}

unsigned lights_map_unlit(const struct lights_map *m, const char *words)
{
	const char *p = words ? words : "";
	unsigned off = 0;

	while (*p) {
		size_t n = strcspn(p, ",");

		for (int z = 0; z < m->zones; z++)
			if (strlen(m->zone_word[z]) == n && !strncmp(m->zone_word[z], p, n))
				off |= 1u << z;
		p += n;
		if (*p == ',')
			p++;
	}
	return off;
}

void lights_look_of(const struct lights_state *s, unsigned unlit, struct lights_look *out)
{
	out->glow = s->glow_now;
	out->rest = s->rest_on;
	out->rgb = s->rest_rgb;
	out->scale = s->rest_scale;
	out->unlit = unlit;
}

/* The light a colour's channel stands for, of 65535 (sRGB's curve). The
 * colour is the screen's, the launcher's accents, whose numbers are light
 * through sRGB's curve; an LED's channel is light itself, its PWM's duty.
 * Sent as the numbers were, every channel under the brightest got more
 * light than the screen gives it, so each colour went paler, towards
 * white: the red accent (ff7a70) at Medium was 40 19 18, where its light
 * is 40 8 6. */
static const unsigned short SRGB_LIGHT[256] = {
	    0,    20,    40,    60,    80,    99,   119,   139,   159,   179,   199,   219,
	  241,   264,   288,   313,   340,   367,   396,   427,   458,   491,   526,   562,
	  599,   637,   677,   718,   761,   805,   851,   898,   947,   997,  1048,  1101,
	 1156,  1212,  1270,  1330,  1391,  1453,  1517,  1583,  1651,  1720,  1790,  1863,
	 1937,  2013,  2090,  2170,  2250,  2333,  2418,  2504,  2592,  2681,  2773,  2866,
	 2961,  3058,  3157,  3258,  3360,  3464,  3570,  3678,  3788,  3900,  4014,  4129,
	 4247,  4366,  4488,  4611,  4736,  4864,  4993,  5124,  5257,  5392,  5530,  5669,
	 5810,  5953,  6099,  6246,  6395,  6547,  6700,  6856,  7014,  7174,  7335,  7500,
	 7666,  7834,  8004,  8177,  8352,  8528,  8708,  8889,  9072,  9258,  9445,  9635,
	 9828, 10022, 10219, 10417, 10619, 10822, 11028, 11235, 11446, 11658, 11873, 12090,
	12309, 12530, 12754, 12980, 13209, 13440, 13673, 13909, 14146, 14387, 14629, 14874,
	15122, 15371, 15623, 15878, 16135, 16394, 16656, 16920, 17187, 17456, 17727, 18001,
	18277, 18556, 18837, 19121, 19407, 19696, 19987, 20281, 20577, 20876, 21177, 21481,
	21787, 22096, 22407, 22721, 23038, 23357, 23678, 24002, 24329, 24658, 24990, 25325,
	25662, 26001, 26344, 26688, 27036, 27386, 27739, 28094, 28452, 28813, 29176, 29542,
	29911, 30282, 30656, 31033, 31412, 31794, 32179, 32567, 32957, 33350, 33745, 34143,
	34544, 34948, 35355, 35764, 36176, 36591, 37008, 37429, 37852, 38278, 38706, 39138,
	39572, 40009, 40449, 40891, 41337, 41785, 42236, 42690, 43147, 43606, 44069, 44534,
	45002, 45473, 45947, 46423, 46903, 47385, 47871, 48359, 48850, 49344, 49841, 50341,
	50844, 51349, 51858, 52369, 52884, 53401, 53921, 54445, 54971, 55500, 56032, 56567,
	57105, 57646, 58190, 58737, 59287, 59840, 60396, 60955, 61517, 62082, 62650, 63221,
	63795, 64372, 64952, 65535,
};

/* One channel of the rest colour: `c` of the colour's brightest `top`, as
 * light (SRGB_LIGHT), so the brightest is `level`, times `scale` of 1000 */
static int rest_channel(unsigned c, unsigned top, int level, int scale)
{
	unsigned long long l = SRGB_LIGHT[c & 0xff], t = SRGB_LIGHT[top & 0xff];

	return t ? (int)((l * (unsigned)level * (unsigned)scale + t * 500) / (t * 1000)) : 0;
}

unsigned long lights_frame_text(const struct lights_map *m, int bits, const struct lights_look *look,
                                char *out, unsigned long cap)
{
	unsigned long used = 0;
	int level = m->level;
	unsigned rr = 0, rg = 0, rb = 0, top = 0;

	if (!cap)
		return 0;
	out[0] = '\0';
	if ((unsigned long)m->count * 7 + 1 > cap)
		return 0;
	if (look && look->glow >= 0 && look->glow < GLOW_LEVELS && m->levels[look->glow] > 0)
		level = m->levels[look->glow];
	if (look && look->rest) {
		rr = look->rgb >> 16 & 0xff;
		rg = look->rgb >> 8 & 0xff;
		rb = look->rgb & 0xff;
		top = rr > rg ? rr : rg;
		top = rb > top ? rb : top;
	}
	for (int i = 0; i < m->count; i++) {
		int r = 0, g = 0, b = 0, light = m->light[i];

		if (light == 0) {
			r = bits & L_RED ? level : 0;
			g = bits & L_GREEN ? level : 0;
		} else if (light != FRAME_NONE && light <= 3) {
			g = bits & (L_GREEN << light) ? level : 0;
		}
		/* At rest the lights have nothing to say (bits 0): the colour on
		 * every LED of a zone that is on */
		if (top && !bits && (m->zone[i] == FRAME_NONE || !(look->unlit >> m->zone[i] & 1u))) {
			r = rest_channel(rr, top, level, look->scale);
			g = rest_channel(rg, top, level, look->scale);
			b = rest_channel(rb, top, level, look->scale);
		}
		used += (unsigned long)snprintf(out + used, cap - used, "%02x%02x%02x%c", r, g, b,
		                                i + 1 < m->count ? ' ' : '\n');
	}
	return used;
}
