/* A list held, without a screen: Up or Down repeats sooner the longer it is
 * held (src/keyrepeat.h's repeat_list_rate, in_repeat's clock through
 * repeat_take), stops at the end with the edge sound once, starts slow again
 * after a let-go, and the focus fill and the list's give keep up with it at
 * every pace (repeat_glide). The game lists too: a shelf's List and Grid,
 * the home's Grid and Storage's list glide from where they are on each step,
 * timed from its start (repeat_paced), and keep up as much. A jump along a
 * row keeps the one pace (in_repeat_even). The real launcher's lists held
 * are check-listhold-games (tools/listhold-games-check.py).
 *
 * A hold is walked a frame at a time, at 60 frames a second and slower, as
 * the launcher reads it: one in_repeat a frame, the step on a list
 * (src/menu.c), its sound (src/uisound.c), the plate and the give
 * (src/tween.c), each the launcher's own code.
 *
 * Links those and NOT SDL. Run from the repository's root: it reads
 * src/shelf_keys.c.
 */
#include "../src/keyrepeat.h"
#include "../src/menu.h"
#include "../src/tween.h"
#include "../src/uisound.h"
#include "../src/design.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;

static void ck(int cond, const char *what)
{
	if (!cond) { printf("  FAIL %s\n", what); fails++; }
}

#define MAXSTEPS 2048
#define ROW      74.0f    /* a menu row, in units; any size will do */

typedef struct {
	unsigned at[MAXSTEPS];      /* each step's time after the press */
	unsigned every[MAXSTEPS];   /* the time between repeats it came on (0: the press) */
	int      sel[MAXSTEPS];     /* the row it left the cursor on */
	uis_cue  cue[MAXSTEPS];
	int      n;
	float    plate_late;        /* the most the plate was off its row before a step, in rows */
	float    give_late;         /* ...and the list's give */
} hold_run;

/* `ms` of a direction held at `fps`, from row `from` of a list of `rows`
 * (rows NULL: a plain index, menu_step_index; else menu_step_sel's rows),
 * on a list's clock or the one pace; the plate and the give glide in
 * repeat_glide's time, or in quick with `flat_glide` */
static void hold(hold_run *r, unsigned fps, unsigned ms, int list, int n, const menu_row *rows,
                 int from, int dir, int flat_glide)
{
	const unsigned T0 = 100000;
	unsigned last = 0, every = 0, k;
	uis_steps steps = { false };
	tween plate, give;
	int sel = from;

	memset(r, 0, sizeof *r);
	tween_snap(&plate, sel * ROW);
	tween_snap(&give, 0.0f);
	for (k = 0;; k++) {
		unsigned now = T0 + k * 1000u / fps, glide;
		int fresh = k == 0, to;

		if (now - T0 > ms) break;
		if (!fresh && !repeat_take(now, T0, &last, &every, list)) continue;
		if (r->n) {
			/* where the plate and the rows are as this step comes: the
			 * frame before it, as the last one drawn */
			float p = fabsf(tween_at(&plate, now - 1) - r->sel[r->n - 1] * ROW) / ROW;
			float g = fabsf(tween_at(&give, now - 1)) / ROW;

			if (p > r->plate_late) r->plate_late = p;
			if (g > r->give_late) r->give_late = g;
		}
		to = rows ? (fresh ? menu_step_round(rows, n, sel, dir) : menu_step_sel(rows, n, sel, dir))
		          : menu_step_index(n, sel, dir, fresh);
		if (r->n < MAXSTEPS) {
			r->at[r->n] = now - T0;
			r->every[r->n] = fresh ? 0 : every;
			r->sel[r->n] = to;
			r->cue[r->n] = uisound_step(&steps, to != sel, !fresh);
			r->n++;
		}
		glide = flat_glide ? DS_MS_QUICK : repeat_glide(DS_MS_QUICK, fresh ? 0 : every);
		tween_to(&plate, to * ROW, glide, now);
		if (to != sel) tween_kick(&give, ROW, glide, now);
		sel = to;
	}
}

/* Steps a second between `a` and `b` ms after the press */
static float pace(const hold_run *r, unsigned a, unsigned b)
{
	int i, first = -1, lastk = -1;

	for (i = 0; i < r->n; i++)
		if (r->at[i] >= a && r->at[i] <= b) { if (first < 0) first = i; lastk = i; }
	if (first < 0 || lastk <= first) return 0.0f;
	return 1000.0f * (lastk - first) / (float)(r->at[lastk] - r->at[first]);
}

static int file_has(const char *path, const char *what)
{
	FILE *f = fopen(path, "rb");
	static char buf[1 << 20];
	size_t n;

	if (!f) return -1;
	n = fread(buf, 1, sizeof buf - 1, f);
	fclose(f);
	buf[n] = 0;
	return strstr(buf, what) != NULL;
}

int main(void)
{
	static hold_run a, b;
	char what[200];
	unsigned t, top = repeat_list_rate(60000), speeds = 1, reached = 0;
	int i, ok;

	printf("the curve (repeat_list_rate):\n");
	ok = 1;
	for (t = 0; t < 60000; t++) {
		if (repeat_list_rate(t + 1) > repeat_list_rate(t)) ok = 0;
		if (repeat_list_rate(t + 1) != repeat_list_rate(t)) { speeds++; reached = t + 1; }
	}
	ck(ok, "it never slows while held");
	ck(repeat_list_rate(0) == REPEAT_RATE_MS && repeat_list_rate(REPEAT_FASTER_MS - 1) == REPEAT_RATE_MS,
	   "it starts at the one pace, every REPEAT_RATE_MS, until REPEAT_FASTER_MS held");
	snprintf(what, sizeof what, "it speeds up 2 or 3 times (%u paces), the last by about 2 s held (%u ms)",
	         speeds, reached);
	ck(speeds >= 3 && speeds <= 4 && reached >= 1500 && reached <= 2500, what);
	snprintf(what, sizeof what, "to a top 3 to 4 times the first pace (%u ms against %u)", top, REPEAT_RATE_MS);
	ck(REPEAT_RATE_MS >= 3 * top && REPEAT_RATE_MS <= 4 * top, what);
	ck(top > 1000 / 60, "and a row stays lit 2 frames at least at 60 a second: still a list seen moving");

	printf("a list held, a frame at a time:\n");
	/* A long list, held 6 s from its top: it does not reach the end */
	hold(&a, 60, 6000, 1, 1000, NULL, 0, +1, 0);
	hold(&b, 60, 6000, 0, 1000, NULL, 0, +1, 0);
	ok = 1;
	for (i = 0; i < a.n && a.at[i] < REPEAT_FASTER_MS; i++)
		if (i >= b.n || a.at[i] != b.at[i]) ok = 0;
	ck(ok && i > 3, "its first second is the one pace's, step for step: today's hold");
	ok = 1;
	for (i = 2; i < a.n; i++)
		if (a.at[i] - a.at[i - 1] > a.at[i - 1] - a.at[i - 2] + 1000 / 60) ok = 0;
	ck(ok, "the steps never come further apart while it is held");
	{
		float slow = pace(&a, REPEAT_DELAY_MS, REPEAT_FASTER_MS - 1);
		float fast = pace(&a, REPEAT_FASTEST_MS + 200, 6000);

		snprintf(what, sizeof what, "at 60 frames a second, %.1f rows a second at first and %.1f past "
		         "REPEAT_FASTEST_MS: %.1f times as fast", slow, fast, fast / slow);
		ck(slow > 0 && fast / slow >= 2.9f && fast / slow <= 4.1f, what);
	}
	ok = 1;
	for (i = 1; i < b.n; i++)
		if (b.every[i] != REPEAT_RATE_MS) ok = 0;
	ck(ok && b.n > 50, "the one pace (in_repeat_even: a jump along a row, the keyboard's grid) keeps REPEAT_RATE_MS "
	   "however long it is held");
	{
		/* in_repeat as it was before lists sped up: 300 ms, then 90 */
		unsigned last = 0, k, n = 0, same = 1;

		for (k = 1; 100000 + k * 1000u / 60 - 100000 <= 6000; k++) {
			unsigned now = 100000 + k * 1000u / 60;

			if (now - 100000 < REPEAT_DELAY_MS || now - last < REPEAT_RATE_MS) continue;
			last = now;
			n++;
			if (n >= (unsigned)b.n || b.at[n] != now - 100000) same = 0;
		}
		ck(same && n + 1 == (unsigned)b.n, "and repeats on the very frames it did before lists sped up");
	}

	/* The plate and the give: on their row before every next step, at
	 * every pace, at 60 frames a second and at slower ones */
	{
		static const unsigned FPS[] = { 120, 60, 50, 45, 40, 30, 24 };
		size_t f;

		for (f = 0; f < sizeof FPS / sizeof FPS[0]; f++) {
			hold(&a, FPS[f], 6000, 1, 1000, NULL, 0, +1, 0);
			snprintf(what, sizeof what, "at %u frames a second the focus fill is within 1%% of its row before "
			         "each next step (%.2f%% at most)", FPS[f], 100.0f * a.plate_late);
			ck(a.plate_late <= 0.01f, what);
			snprintf(what, sizeof what, "and the list's give within 1%% of a row (%.2f%%)", 100.0f * a.give_late);
			ck(a.give_late <= 0.01f, what);
		}
		hold(&a, 60, 6000, 1, 1000, NULL, 0, +1, 1);
		snprintf(what, sizeof what, "in quick unshortened it would trail at the top pace (%.0f%% of a row): "
		         "the shorter glide is what keeps up", 100.0f * a.plate_late);
		ck(a.plate_late > 0.05f, what);
		ck(repeat_glide(DS_MS_QUICK, REPEAT_RATE_MS) == DS_MS_QUICK && repeat_glide(DS_MS_QUICK, 0) == DS_MS_QUICK,
		   "at the first pace and on a press the glide is quick, as it was");
	}

	printf("the end of a list (DESIGN.md 11.3):\n");
	/* 40 rows from the top: the end comes at the top pace */
	hold(&a, 60, 6000, 1, 40, NULL, 0, +1, 0);
	{
		int wrapped = 0, edges = 0, heard_edges = 0, at_end = -1, moves_ok = 1;

		for (i = 1; i < a.n; i++) {
			if (a.sel[i] < a.sel[i - 1]) wrapped = 1;
			if (a.cue[i].sound == DS_SOUND_EDGE) {
				edges++;
				if (a.cue[i].level > 0.0f) heard_edges++;
				if (at_end < 0) at_end = i;
			} else if (a.cue[i].level != DS_SOUND_HELD_LEVEL) {
				moves_ok = 0;
			}
		}
		ck(a.sel[a.n - 1] == 39 && !wrapped, "Down held stops on the last row, and never goes round");
		snprintf(what, sizeof what, "it got there at the top pace (step %d, %u ms held, every %u ms)",
		         at_end, at_end > 0 ? a.at[at_end - 1] : 0, at_end > 0 ? a.every[at_end - 1] : 0);
		ck(at_end > 0 && a.every[at_end - 1] == top, what);
		ck(a.cue[0].sound == DS_SOUND_MOVE && a.cue[0].level == 1.0f && moves_ok,
		   "the press plays move, every step held after it move at the held level");
		snprintf(what, sizeof what, "held against the end, edge is heard once (%d of %d repeats there)",
		         heard_edges, edges);
		ck(edges > 10 && heard_edges == 1 && a.cue[at_end].level == 1.0f, what);
		ck(menu_step_index(40, 39, +1, true) == 0, "and the next press goes round, as any press does");
	}
	{
		/* Up on a menu's rows, a dead row at the top: it stops on the
		 * first row that can be selected */
		static menu_row rows[30];

		for (i = 0; i < 30; i++) rows[i] = (menu_row){ "row", NULL, i != 0 };
		hold(&a, 60, 4000, 1, 30, rows, 29, -1, 0);
		ok = 1;
		for (i = 1; i < a.n; i++) if (a.sel[i] > a.sel[i - 1]) ok = 0;
		ck(a.sel[a.n - 1] == 1 && ok, "Up held on a menu's rows stops on its first live row, never round");
	}

	printf("let go, and again:\n");
	{
		/* Held 3 s, let go, pressed again 200 ms later. The pace is the
		 * time since this press: even the last hold's clock, left as it
		 * was, gives the new one the first pace */
		unsigned last = 0, every = 0, down = 100000, now, first = 0, second = 0;

		for (now = down; now <= down + 3000; now += 16) repeat_take(now, down, &last, &every, 1);
		ck(every == top, "held 3 s, a list is at its top pace");
		down += 3200;
		for (now = down; now <= down + 1000 && !second; now++)
			if (repeat_take(now, down, &last, &every, 1)) {
				if (!first) first = now;
				else second = now;
			}
		snprintf(what, sizeof what, "let go and held again, its first repeat comes at REPEAT_DELAY_MS and the "
		         "next REPEAT_RATE_MS after (%u, %u)", first - down, second - first);
		ck(first - down == REPEAT_DELAY_MS && second - first == REPEAT_RATE_MS && every == REPEAT_RATE_MS, what);
	}

	printf("the game lists:\n");
	{
		/* repeat_paced is repeat_glide timed from the glide's start: the
		 * same place at every moment, for move and quick, at every pace,
		 * to the ms (`worst`: the most apart, in ms of the glide's own) */
		static const unsigned MS[] = { DS_MS_QUICK, DS_MS_MOVE }, EV[] = { 0, 30, 50, 90, 120 };
		float worst = 0.0f;
		size_t m, e;

		for (m = 0; m < 2; m++)
			for (e = 0; e < sizeof EV / sizeof EV[0]; e++)
				for (t = 0; t < 400; t++) {
					/* repeat_glide's length before it is cut to whole ms */
					float g = EV[e] && EV[e] < REPEAT_RATE_MS ? (float)MS[m] * EV[e] / REPEAT_RATE_MS
					                                          : (float)MS[m];
					float off = fabsf((float)repeat_paced(t, EV[e]) - (float)t * MS[m] / g);

					if (g - repeat_glide(MS[m], EV[e]) >= 1.0f) off = 99.0f;
					if (off > worst) worst = off;
				}
		snprintf(what, sizeof what, "repeat_paced places a glide where repeat_glide does (%.2f ms apart at most)", worst);
		ck(worst < 1.0f, what);
		ck(repeat_paced(1234, 0) == 1234 && repeat_paced(1234, REPEAT_RATE_MS) == 1234 &&
		   repeat_paced(100, 30) == 300 && repeat_paced(0xfffffff0u, 30) == 0xffffffffu,
		   "a press and the first pace keep the glide's own time, and a long rest never wraps round");
	}
	{
		/* The shelf's List and Grid and the home's Grid (src/gamelist.c,
		 * gamegrid.c, home.c): on a step the plate glides in **move** from
		 * where it is to its new row, its clock from the step. Held 6 s
		 * down a long list at 60 frames a second: before each next step it
		 * is as near its row at the top pace as at the first */
		static const unsigned FPS[] = { 60, 30 };
		size_t f;

		for (f = 0; f < 2; f++) {
			float late[2][2] = { { 0 } };   /* [paced][first pace, top pace] */
			int paced;

			for (paced = 0; paced < 2; paced++) {
				unsigned last = 0, every = 0, k, moved = 0, kept = 0;
				float from = 0, to = 0;

				for (k = 0;; k++) {
					unsigned now = 100000 + k * 1000u / FPS[f], since;
					int fresh = k == 0;
					float at;

					if (now - 100000 > 6000) break;
					if (!fresh && !repeat_take(now, 100000, &last, &every, 1)) continue;
					since = paced ? repeat_paced(now - 1 - moved, kept) : now - 1 - moved;
					at = from + (to - from) * ds_out((float)since / DS_MS_MOVE);
					if (!fresh) {
						int top = now - 100000 > REPEAT_FASTEST_MS + 200;
						float off = fabsf(at - to);

						if (now - 100000 < REPEAT_FASTER_MS || top)
							if (off > late[paced][top]) late[paced][top] = off;
					}
					from = at;
					to += 1.0f;
					moved = now;
					kept = paced && !fresh ? every : 0;
				}
			}
			snprintf(what, sizeof what, "at %u frames a second a game list's plate is as near its row before each "
			         "step at the top pace as at the first (%.2f against %.2f of a row)",
			         FPS[f], late[1][1], late[1][0]);
			ck(late[1][1] <= late[1][0] + 0.02f, what);
			snprintf(what, sizeof what, "and in move unshortened it would trail at the top pace (%.2f of a row)",
			         late[0][1]);
			ck(late[0][1] > late[0][0] + 0.2f, what);
		}
	}
	ck(file_has("src/shelf_keys.c", "in_repeat(&a->in, back)") == 1 &&
	   file_has("src/shelf_keys.c", "in_repeat(&a->in, IN_DOWN)") == 1 &&
	   file_has("src/shelf_keys.c", "in_repeat_axis(&a->in, IN_UP, IN_DOWN)") == 1,
	   "the shelf's List and Grid and the home's Grid step on a list's clock (src/shelf_keys.c: in_repeat)");
	ck(file_has("src/shelf_keys.c", "in_repeat_axis_even(&a->in, IN_UP, IN_DOWN)") == 1 &&
	   file_has("src/shelf_keys.c", "in_repeat_even(&a->in, jdn)") == 1,
	   "the home's row and the cover row jump a group or a letter at the one pace (in_repeat_even)");
	ck(file_has("src/storage_screen.c", "in_repeat(&a->in, IN_UP)") == 1 &&
	   file_has("src/storage_screen.c", "in_repeat_even(") == 0 &&
	   file_has("src/home.h", "home_held_step") == 0,
	   "Storage's list steps a row on a list's clock, as every list, and goes no further on a hold");

	if (fails) {
		printf("listhold: %d failed\n", fails);
		return 1;
	}
	printf("listhold: ok\n");
	return 0;
}
