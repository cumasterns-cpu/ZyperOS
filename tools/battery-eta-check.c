/* SPDX-License-Identifier: GPL-3.0-only */
/* make check-battery-eta
 *
 * The time left on the battery (src/battery_eta.h) against a simulated
 * gauge: a charge falling at a chosen rate, read as the nearest whole percent
 * every 5 seconds, as battery_poll reads the real one. What it holds:
 *   - no estimate before two falls, and none on the cable;
 *   - a constant load gives the true time to power-off, within a few percent,
 *     whatever the clock's value, including across its wrap;
 *   - a change of load moves it as the average since the cable came out
 *     moves, no single fall by more than a fifth, and it counts down
 *     smoothly between falls;
 *   - a power-off keeps that average for the next start, the time off not
 *     counted; a charge in between, or a start on the cable, clears it; and
 *     a start in the middle of a discharge shows the average at once, not
 *     one current sample (an R36S Plus at 85% said 23h after a start);
 *   - the gauge's current averaged by time, so one idle sample is not the
 *     draw;
 *   - a stall (no fall for much longer than the rate says) slows it;
 *   - a reading that rises with no cable, a missing gauge, a fall read late
 *     and two falls read at once do not make a wrong number;
 *   - the corner's rounding;
 *   - the handheld's last known average use: learned only from an average
 *     trusted whole, kept across a charge, and a number from the first
 *     reading of the next discharge on every gauge (the AXP2202's, with no
 *     current and no fall yet, too), which the gauge and the falls take
 *     over from with no jump.
 * No device, no SDL, no real-time sleeps. */
#include "../src/battery_eta.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(cond, what) do { \
	if (!(cond)) { printf("  FAIL: %s (line %d)\n", what, __LINE__); failures++; } \
} while (0)

#define FLOOR_PCT 2   /* BATT_EMPTY_PCT */

typedef struct {
	batt_eta e;
	uint32_t now;       /* ms, the clock the launcher reads */
	double   charge;    /* the true charge, percent */
	bool     cable;
	unsigned lcg;
} sim;

/* The gauge: the nearest percent */
static int reading(const sim *s) { return (int)(s->charge + 0.5); }

/* `secs` seconds at `per_min` percent a minute, read every `step` ms */
static void run(sim *s, double secs, double per_min, unsigned step)
{
	unsigned left = (unsigned)(secs * 1000.0);

	while (left) {
		unsigned dt = left < step ? left : step;

		s->now += dt;
		s->charge -= per_min * dt / 60000.0;
		left -= dt;
		batt_eta_note(&s->e, s->now, reading(s), s->cable);
	}
}

static void start(sim *s, uint32_t clock, double charge)
{
	*s = (sim){ .now = clock, .charge = charge };
	batt_eta_note(&s->e, s->now, reading(s), false);
}

/* The true minutes to power-off at this rate */
static double truth(const sim *s, double per_min)
{
	return (s->charge - FLOOR_PCT) / per_min;
}

static int mins(const sim *s) { return batt_eta_minutes(&s->e, s->now, FLOOR_PCT); }

static bool near(double got, double want, double tol)
{
	return fabs(got - want) <= want * tol + 0.51;
}

/* A constant load, from any clock: first no estimate, then the true one */
static void constant(uint32_t clock, double per_min, unsigned step)
{
	sim s;
	int first = -1, i;
	double worst = 0;

	start(&s, clock, 80.3);
	CHECK(mins(&s) < 0, "no estimate at start");
	/* until the second fall, whenever it comes */
	for (i = 0; i < 20000 && mins(&s) < 0; i++) run(&s, 1, per_min, step);
	first = mins(&s);
	CHECK(first > 0, "an estimate once two falls were seen");
	CHECK(near(first, truth(&s, per_min), 0.08), "the first estimate is the true time");
	/* and for the next two hours of falling, within 6% of the truth */
	for (i = 0; i < 7200 && s.charge > 10; i++) {
		double want, err;

		run(&s, 1, per_min, step);
		want = truth(&s, per_min);
		/* a minute of slack, for the whole minutes the corner counts in */
		err = fmax(fabs(mins(&s) - want) - 1.0, 0.0) / (want > 5 ? want : 5);
		if (err > worst) worst = err;
	}
	CHECK(worst < 0.06, "a constant load stays within 6% of the true time");
	if (worst >= 0.06) printf("    (%.2f %%/min from clock %u: worst %.3f)\n", per_min, clock, worst);
}

static void load_change(void)
{
	sim s;
	int i, before = 0, after, prev = -1, biggest = 0;
	double rate = 0.30;   /* 3 h 20 min a 1% in 200 s: a menu */
	double from, t0;

	start(&s, 1000, 90.2);
	from = s.charge;
	t0 = s.now;
	run(&s, 15 * 60, rate, 5000);
	before = mins(&s);
	CHECK(near(before, truth(&s, rate), 0.06), "settled on the first load");
	/* a game starts: 0.9 percent a minute. The estimate follows the average
	 * since the cable came out, and no second of it moves by more than a
	 * fifth in one step. */
	for (i = 0; i < 40 * 60; i++) {
		int m;

		run(&s, 1, 0.9, 5000);
		m = mins(&s);
		if (prev > 0 && m > 0) {
			int d = m > prev ? m - prev : prev - m;

			if (d * 5 > prev + 5 && d > biggest) biggest = d;
		}
		prev = m;
		if (s.charge <= 25) break;
	}
	CHECK(biggest == 0, "no second moves the estimate by a fifth");
	after = mins(&s);
	{
		/* the use since the charge: all of it fallen over all the time */
		double avg = (from - s.charge) / ((double)(s.now - t0) / 60000.0);

		CHECK(near(after, truth(&s, avg), 0.10), "after the change it is the average since the charge's time");
		CHECK(after > truth(&s, 0.9), "which is more than the new load alone would give");
	}
	CHECK(after < before / 2, "the heavier load shows much less time");
}

/* A power-off in the middle of a discharge: what is kept, and what clears it */
static void kept_over_power_off(void)
{
	sim s;
	batt_eta e2;
	char line[BATT_ETA_SAVED];
	int m_before, m_after, w_before, w_after;
	double per_min = 0.4;

	start(&s, 1000, 80.3);
	run(&s, 30 * 60, per_min, 5000);
	m_before = mins(&s);
	w_before = batt_eta_weight(&s.e, s.now);
	batt_eta_save(&s.e, s.now, line, sizeof line);
	CHECK(line[0], "a discharge with an average keeps a line at the power-off");
	CHECK(strlen(line) < BATT_ETA_SAVED, "the line fits its size");

	/* Off for 20 minutes (a little lost, as a gauge's start may), then on
	 * with another clock: the average goes on at once */
	s.charge -= 0.3;
	s.now += 123456789u;
	batt_eta_load(&s.e, line);
	CHECK(mins(&s) < 0, "nothing before the start's first reading");
	batt_eta_note(&s.e, s.now, reading(&s), false);
	m_after = mins(&s);
	w_after = batt_eta_weight(&s.e, s.now);
	CHECK(m_after > 0 && near(m_after, truth(&s, per_min), 0.08), "at once after the start: the average kept");
	CHECK(near(m_after, m_before, 0.05), "about where it was before the power-off");
	CHECK(w_after == w_before, "its trust where it was");
	run(&s, 30 * 60, per_min, 5000);
	CHECK(near(mins(&s), truth(&s, per_min), 0.06), "and on through the next falls");

	/* The time off is not use: a drop while off is no fall */
	start(&s, 1000, 80.3);
	run(&s, 30 * 60, per_min, 5000);
	batt_eta_save(&s.e, s.now, line, sizeof line);
	s.charge -= 3.0;
	s.now += 1000;
	batt_eta_load(&s.e, line);
	batt_eta_note(&s.e, s.now, reading(&s), false);
	CHECK(near(mins(&s), truth(&s, per_min), 0.08), "three percent gone while off do not count as use");

	/* A charge while off: the reading over the one kept clears it */
	start(&s, 1000, 60.3);
	run(&s, 30 * 60, per_min, 5000);
	batt_eta_save(&s.e, s.now, line, sizeof line);
	s.charge += 20.0;
	batt_eta_load(&s.e, line);
	batt_eta_note(&s.e, s.now, reading(&s), false);
	CHECK(mins(&s) < 0 && batt_eta_weight(&s.e, s.now) == 0, "charged while off: a new discharge, nothing kept");

	/* A start on the cable clears it, and so does the cable after */
	start(&s, 1000, 60.3);
	run(&s, 30 * 60, per_min, 5000);
	batt_eta_save(&s.e, s.now, line, sizeof line);
	batt_eta_load(&s.e, line);
	batt_eta_note(&s.e, s.now, reading(&s), true);
	batt_eta_note(&s.e, s.now + 5000, reading(&s), false);
	CHECK(mins(&s) < 0, "a start on the cable: nothing kept");

	/* Nothing to keep, and lines that are none */
	memset(&e2, 0, sizeof e2);
	batt_eta_save(&e2, 1000, line, sizeof line);
	CHECK(!line[0], "no average, no line");
	start(&s, 1000, 60.3);
	run(&s, 30 * 60, per_min, 5000);
	batt_eta_note(&s.e, s.now, reading(&s), true);
	batt_eta_save(&s.e, s.now, line, sizeof line);
	CHECK(!line[0], "on the cable, no line");
	batt_eta_load(&e2, "nonsense");
	CHECK(!e2.kept, "a line it cannot read is nothing");
	batt_eta_load(&e2, NULL);
	CHECK(!e2.kept, "no line is nothing");
	batt_eta_load(&e2, "80 5 0 0");
	CHECK(!e2.kept, "no time is nothing");
}

/* The report (2026-12-12, an R36S Plus, 3000 mAh): a discharge from 99% over
 * eight starts at about 650 mA (its own counter: 99% to 85% in about 35
 * minutes on), and at the start at 85% the gauge's one current sample read
 * about 108 mA, an idle instant: 23h. The average kept over the starts says
 * the true time at once. */
static void plus_report(void)
{
	const double full = 3000.0, ma = 650.0;
	const double per_min = ma / full * 100.0 / 60.0;
	sim s;
	char line[BATT_ETA_SAVED] = "";
	int k, gauge, shown, fresh, want;
	batt_eta was;

	start(&s, 5000, 99.4);
	for (k = 0; k < 7; k++) {
		run(&s, 5 * 60, per_min, 5000);
		batt_eta_save(&s.e, s.now, line, sizeof line);
		s.now += 30000;                   /* off, and the next start */
		batt_eta_load(&s.e, line);
		batt_eta_note(&s.e, s.now, reading(&s), false);
	}
	CHECK(reading(&s) <= 89, "the discharge came down over the starts");
	run(&s, (reading(&s) - 85.4) / per_min * 60.0, per_min, 5000);
	batt_eta_save(&s.e, s.now, line, sizeof line);
	s.now += 30000;
	was = s.e;
	batt_eta_load(&s.e, line);
	batt_eta_note(&s.e, s.now, reading(&s), false);
	gauge = batt_gauge_left((int)(full * s.charge / 100.0), (int)full, -108, FLOOR_PCT);
	shown = batt_eta_blend(gauge, mins(&s), batt_eta_weight(&s.e, s.now));
	want = (int)truth(&s, per_min);
	/* what each start did before: the history gone, the gauge's sample alone */
	memset(&was, 0, sizeof was);
	batt_eta_note(&was, s.now, reading(&s), false);
	fresh = batt_eta_blend(gauge, batt_eta_minutes(&was, s.now, FLOOR_PCT), batt_eta_weight(&was, s.now));
	printf("  the R36S Plus at %d%%: true %d min; one 108 mA sample %d min; a start with nothing kept %d; "
	       "with the average kept %d\n", reading(&s), want, gauge, fresh, shown);
	CHECK(gauge > 20 * 60, "the report's number: a 108 mA sample at 85% is over 20 hours");
	CHECK(fresh == gauge, "a start with nothing kept shows that sample");
	CHECK(shown > 0 && near(shown, want, 0.10), "with the average kept, the start shows the true time");
}

/* The gauge's current averaged by time: an idle sample among busy ones */
static void current_mean(void)
{
	batt_cur c;
	uint32_t t = 0xFFFFFFFFu - 20000u;   /* across the clock's wrap too */
	int i;

	memset(&c, 0, sizeof c);
	CHECK(batt_cur_mean(&c, t) == 0, "no read, no current");
	batt_cur_note(&c, t, -600, true, false);
	CHECK(batt_cur_mean(&c, t) == -600, "the first read alone at first");
	/* 8 s samples, read every 2 s: busy, busy, busy, idle */
	for (i = 0; i < 4 * 60; i++) {
		int ma = (i / 4) % 4 == 3 ? -108 : -650;

		t += 2000;
		batt_cur_note(&c, t, ma, true, false);
	}
	CHECK(batt_cur_mean(&c, t) < -500 && batt_cur_mean(&c, t) > -560,
	      "one idle sample in four: the mean is near the true draw, not the idle one");
	batt_cur_note(&c, t + 2000, 0, false, false);
	CHECK(batt_cur_mean(&c, t + 2000) < -500, "a read with no current is skipped");
	batt_cur_note(&c, t + 4000, 900, true, true);
	CHECK(batt_cur_mean(&c, t + 4000) == 0, "the cable clears it");
}

/* No single fall moves the number much: the estimate just before a fall and
 * the one just after it differ by little at a steady load with the gauge's
 * 5 s reading, and the clock itself counts it down in between */
static void smooth(void)
{
	sim s;
	int i, jumps = 0;
	int prev = -1;
	double per_min = 0.4;
	int at_t0 = 0, at_t1 = 0;

	start(&s, 5000, 70.1);
	run(&s, 20 * 60, per_min, 5000);
	for (i = 0; i < 1800; i++) {
		int m;

		run(&s, 1, per_min, 1000);
		m = mins(&s);
		if (prev > 0 && m > 0 && (m - prev > 2 || prev - m > 3)) jumps++;
		prev = m;
	}
	CHECK(jumps == 0, "the estimate falls with the clock, at most a few minutes at a time");

	/* a minute of waiting takes a minute off, near enough */
	start(&s, 5000, 60.1);
	run(&s, 12 * 60, per_min, 5000);
	at_t0 = mins(&s);
	run(&s, 60, per_min, 5000);
	at_t1 = mins(&s);
	CHECK(at_t0 - at_t1 >= 0 && at_t0 - at_t1 <= 3, "a minute of use is about a minute off the time");
}

static void stall(void)
{
	sim s;
	int at_fall, later;
	double per_min = 0.4;   /* a fall every 150 s */

	start(&s, 77, 70.1);
	run(&s, 15 * 60, per_min, 5000);
	/* hold the reading: the true charge stops falling (a lull, a gauge
	 * stuck) so no fall comes for 10 minutes */
	at_fall = mins(&s);
	{
		unsigned i;
		for (i = 0; i < 10 * 60 * 1000 / 5000; i++) {
			s.now += 5000;
			batt_eta_note(&s.e, s.now, s.e.pct, false);
		}
	}
	later = mins(&s);
	/* nothing fell for 10 minutes at a rate that says a fall every 2.5: the
	 * rate was too high, so the time left is more than it was, not less */
	CHECK(later >= at_fall + 30, "a stall pushes the time out");
}

/* Near the floor a percent is a large part of what is left, and the half a
 * percent the gauge's rounding hides is a minute or more: the estimate there
 * is within a minute of the truth */
static void low_end(double per_min)
{
	sim s;
	double worst = 0;
	int seen = 0;

	start(&s, 40, 20.3);
	while (s.charge > FLOOR_PCT + 1.2) {
		int m;

		run(&s, 1, per_min, 1000);
		m = mins(&s);
		if (m > 0) {
			double err = fabs(m - truth(&s, per_min));

			seen++;
			if (err > worst) worst = err;
		}
	}
	CHECK(seen > 100, "an estimate all the way down to the floor");
	CHECK(worst < 0.9, "within a minute of the true time near the floor");
	if (worst >= 0.9) printf("    (%.2f %%/min: worst %.2f min)\n", per_min, worst);
}

static void cable_and_gauge(void)
{
	sim s;
	int m;

	/* The cable: nothing on it, and a start from nothing after it */
	start(&s, 9, 60.1);
	run(&s, 12 * 60, 0.4, 5000);
	CHECK(mins(&s) > 0, "an estimate before the cable");
	s.cable = true;
	run(&s, 60, -0.8, 5000);
	CHECK(mins(&s) < 0, "none on the cable");
	s.cable = false;
	run(&s, 60, 0.4, 5000);
	CHECK(mins(&s) < 0, "none a minute after the cable came out");
	run(&s, 12 * 60, 0.4, 5000);
	m = mins(&s);
	CHECK(m > 0 && near(m, truth(&s, 0.4), 0.1), "an estimate again after a few falls");

	/* A reading that rises with no cable: start over from it */
	start(&s, 9, 60.1);
	run(&s, 12 * 60, 0.4, 5000);
	CHECK(mins(&s) > 0, "an estimate before the gauge corrects itself");
	batt_eta_note(&s.e, s.now + 5000, reading(&s) + 4, false);
	s.now += 5000;
	CHECK(mins(&s) < 0, "a reading that rises clears the estimate");

	/* A failed read of the gauge (-1) is ignored: it forgets nothing */
	start(&s, 9, 60.1);
	run(&s, 12 * 60, 0.4, 5000);
	m = mins(&s);
	batt_eta_note(&s.e, s.now + 1, -1, false);
	CHECK(batt_eta_minutes(&s.e, s.now, FLOOR_PCT) == m, "a failed read changes nothing");
	run(&s, 12 * 60, 0.4, 5000);
	CHECK(near(mins(&s), truth(&s, 0.4), 0.1), "and the estimate carries on after it");
	/* never any reading: nothing */
	{
		batt_eta none = { 0 };

		batt_eta_note(&none, 5, -1, false);
		CHECK(batt_eta_minutes(&none, 6, FLOOR_PCT) < 0, "no gauge at all, no estimate");
	}

	/* At or under the floor: powering off, there is no time to show */
	start(&s, 9, 12.1);
	run(&s, 12 * 60, 0.4, 5000);
	CHECK(mins(&s) > 0, "an estimate above the floor");
	run(&s, 30 * 60, 0.4, 5000);
	CHECK(s.e.pct <= FLOOR_PCT && mins(&s) < 0, "none at the floor");
}

static void odd_reads(void)
{
	sim s;
	int m;

	/* A fall read late: the gauge asked only every minute, then every 4, so
	 * each read finds one or two percent gone. The rate is the same, a
	 * little less sure, as it must be on so few falls. */
	start(&s, 3000, 80.1);
	run(&s, 30 * 60, 0.45, 60000);
	m = mins(&s);
	CHECK(m > 0 && near(m, truth(&s, 0.45), 0.10), "a gauge read every minute is as good");
	start(&s, 3000, 80.1);
	run(&s, 30 * 60, 0.45, 240000);
	m = mins(&s);
	CHECK(m > 0 && near(m, truth(&s, 0.45), 0.25), "a gauge read every 4 minutes is near");

	/* Two falls in the same second (a jittery read): the second is counted
	 * in the next, not as a rate of a hundred percent an hour */
	start(&s, 3000, 80.1);
	run(&s, 10 * 60, 0.3, 5000);
	batt_eta_note(&s.e, s.now + 2000, s.e.pct - 1, false);
	s.now += 2000;
	run(&s, 10 * 60, 0.3, 5000);
	m = mins(&s);
	CHECK(m > 0 && near(m, truth(&s, 0.3), 0.5), "two falls close together are not a rate");

	/* Barely moving: more than a day is none */
	start(&s, 3000, 90.1);
	run(&s, 4 * 3600, 0.0166, 5000);   /* 1% an hour: 88 hours */
	CHECK(mins(&s) < 0, "more than a day is no estimate");
	/* and 1% in 20 min, 3 h 40 min of it, is */
	start(&s, 3000, 40.1);
	run(&s, 2 * 3600, 0.05, 5000);
	m = mins(&s);
	CHECK(m > 0 && near(m, truth(&s, 0.05), 0.1), "a light load's time, long as it is");

	/* A clock read from before the fall is not a wrapped one */
	start(&s, 3000, 60.1);
	run(&s, 12 * 60, 0.4, 5000);
	m = batt_eta_minutes(&s.e, s.e.edge_at - 1000, FLOOR_PCT);
	CHECK(m > 0, "a clock a second before the fall still answers");
}

static void rounding(void)
{
	CHECK(batt_eta_round(0) == 1, "0 shows 1");
	CHECK(batt_eta_round(1) == 1, "1 is 1");
	CHECK(batt_eta_round(9) == 9, "to the minute under 10");
	CHECK(batt_eta_round(10) == 10, "10 is 10");
	CHECK(batt_eta_round(12) == 10, "12 is 10");
	CHECK(batt_eta_round(13) == 15, "13 is 15");
	CHECK(batt_eta_round(62) == 60, "62 is 60");
	CHECK(batt_eta_round(63) == 65, "63 is 65");
	CHECK(batt_eta_round(200) == 200, "to 5 under 10 hours");
	CHECK(batt_eta_round(597) == 595, "597 is 595");
	CHECK(batt_eta_round(598) == 600, "598 is 600: 10 hours");
	CHECK(batt_eta_round(629) == 600, "from 600 to the hour");
	CHECK(batt_eta_round(630) == 660, "630 is 660");
	CHECK(batt_eta_round(1440) == 1440, "a day is 24 hours");
	{
		int m;

		for (m = 1; m <= 1440; m++) {
			int r = batt_eta_round(m);

			if (r >= 600 && r % 60) { CHECK(0, "600 and up is whole hours"); break; }
			if (r < 600 && r >= 10 && r % 5) { CHECK(0, "10 to 599 is whole fives"); break; }
			if (r < 1) { CHECK(0, "never under 1"); break; }
		}
	}
}

/* The time as the corner writes it, short (2026-12-11): "2h 15m", "45m",
 * "3h", rounded first, with English's formats (res/strings/corner.txt) */
static int text_is(int minutes, const char *want)
{
	char got[32];

	batt_eta_text(minutes, "%dm", "%dh", "%dh %dm", got, sizeof got);
	if (strcmp(got, want)) printf("    %d minutes: \"%s\", not \"%s\"\n", minutes, got, want);
	return !strcmp(got, want);
}

static void text(void)
{
	CHECK(text_is(135, "2h 15m"), "2 hours 15 minutes is 2h 15m");
	CHECK(text_is(133, "2h 15m"), "rounded to 5 first: 133 is 2h 15m");
	CHECK(text_is(45, "45m"), "under an hour, the minutes alone: 45m");
	CHECK(text_is(7, "7m"), "to the minute under 10: 7m");
	CHECK(text_is(0, "1m"), "never under 1m");
	CHECK(text_is(180, "3h"), "on the hour, the hours alone: 3h");
	CHECK(text_is(62, "1h"), "62 is 60: 1h");
	CHECK(text_is(63, "1h 5m"), "63 is 65: 1h 5m");
	CHECK(text_is(595, "9h 55m"), "9h 55m, the widest");
	CHECK(text_is(605, "10h"), "from 10 hours, the hours alone: 10h");
	CHECK(text_is(1440, "24h"), "a day is 24h");
	{
		char got[4];

		batt_eta_text(595, "%dm", "%dh", "%dh %dm", got, sizeof got);
		CHECK(!strcmp(got, "9h "), "a short buffer is cut, never overrun");
	}
}


/* ---- the gauge's own estimate, from the first read ------------------------- */

/* Off the cable: the charge over the current, less the charge under the
 * floor. My Pixel 2, 2026-11-08: 1353124 of 1730000 uAh at 78%. */
static void gauge_discharge(void)
{
	/* 1353 mAh at 500 mA, 2% of 1730 (35 mAh) under the floor: 2 h 38 min */
	int m = batt_gauge_left(1353, 1730, -500, FLOOR_PCT);
	int twice = batt_gauge_left(1353, 1730, -1000, FLOOR_PCT);

	CHECK(m == 158, "1353 mAh less the floor at 500 mA is 158 min");
	CHECK(batt_gauge_left(1353, 1730, -500, 0) == 162, "no floor, 162 min");
	CHECK(batt_gauge_left(1353, 1730, 500, FLOOR_PCT) < 0, "current into the battery is no discharge");
	CHECK(batt_gauge_left(1353, 1730, 0, FLOOR_PCT) < 0, "zero current is no estimate");
	CHECK(batt_gauge_left(1353, 1730, -(BATT_GAUGE_MIN_MA - 1), FLOOR_PCT) < 0, "a current under the minimum is none");
	CHECK(batt_gauge_left(1353, 1730, -BATT_GAUGE_MIN_MA, FLOOR_PCT) < 0, "20 mA would be days: over a day, none");
	CHECK(batt_gauge_left(-1, 1730, -500, FLOOR_PCT) < 0, "no charge file, no estimate");
	CHECK(batt_gauge_left(1353, -1, -500, FLOOR_PCT) == 162, "no full file: no floor to take off, still a number");
	CHECK(batt_gauge_left(30, 1730, -500, FLOOR_PCT) < 0, "under the floor, none");
	CHECK(batt_gauge_left(34, 1730, -500, FLOOR_PCT) < 0, "at the floor, none");
	CHECK(batt_gauge_left(36, 1730, -3000, FLOOR_PCT) == 1, "never under 1");
	CHECK(batt_gauge_left(5000, 1730, -500, FLOOR_PCT) < 0, "a charge far over full is a broken gauge");
	CHECK(twice == 79, "double the current, half the time");
}

/* On the cable: what is left to the target over the current going in */
static void gauge_charge(void)
{
	/* 1353 of 1730 mAh at 1567 mA, to full: 377 mAh, 14.4 min */
	CHECK(batt_gauge_to_full(1353, 1730, 0, 1567) == 14, "to full at 1567 mA, 14 min");
	CHECK(batt_gauge_to_full(1353, 1730, 100, 1567) == 14, "a limit of 100 is no limit");
	/* to 85%: 1470.5 - 1353 = 117.5 mAh, 4.5 min */
	CHECK(batt_gauge_to_full(1353, 1730, 85, 1567) == 4, "to 85%, 4.5 min is 4");
	/* to 80%: 1384 - 1353 = 31 mAh, 1.2 min */
	CHECK(batt_gauge_to_full(1353, 1730, 80, 1567) == 1, "to 80%, a minute");
	/* 3000 mAh at 40%, to 85%: 1350 mAh at 1500 mA, 54 min */
	CHECK(batt_gauge_to_full(1200, 3000, 85, 1500) == 54, "to 85% from 1200 of 3000 at 1500 mA: 54 min");
	CHECK(batt_gauge_to_full(1400, 1730, 80, 1567) == 0, "past the limit: 0, there already");
	CHECK(batt_gauge_to_full(1353, 1730, 0, 0) < 0, "zero current going in is no estimate");
	CHECK(batt_gauge_to_full(1353, 1730, 0, BATT_GAUGE_CHARGE_MIN_MA - 1) < 0, "a trickle is none");
	CHECK(batt_gauge_to_full(1353, 1730, 0, -400) < 0, "current out of the battery is none");
	CHECK(batt_gauge_to_full(-1, 1730, 0, 1567) < 0, "no charge file");
	CHECK(batt_gauge_to_full(1353, -1, 0, 1567) < 0, "no full file");
	CHECK(batt_gauge_to_full(1353, 1730, 0, 50) == 452, "50 mA is the least that gives a number");
	CHECK(batt_gauge_to_full(100, 1730, 0, 50) < 0, "over a day is none");
}

/* The blend: nothing jumps as the falls take over, and a missing half is
 * the other half alone */
static void blend(void)
{
	batt_eta e = { 0 };

	CHECK(batt_eta_blend(100, 200, 0) == 100, "no weight: the quick one");
	CHECK(batt_eta_blend(100, 200, 100) == 200, "all weight: the slow one");
	CHECK(batt_eta_blend(100, 200, 50) == 150, "half and half");
	CHECK(batt_eta_blend(-1, 200, 0) == 200, "no quick one: the slow, whatever the weight");
	CHECK(batt_eta_blend(100, -1, 100) == 100, "no slow one: the quick, whatever the weight");
	CHECK(batt_eta_blend(-1, -1, 50) == -1, "neither: none");
	CHECK(batt_eta_blend(100, 200, 500) == 200 && batt_eta_blend(100, 200, -5) == 100,
	      "the weight is held to 0..100");

	CHECK(batt_eta_weight(&e, 1000) == 0, "no reading, no weight");
	e.have = true;
	CHECK(batt_eta_weight(&e, 1000) == 0, "no rate, no weight");
	e.rated = true;
	e.rated_at = 1000;
	CHECK(batt_eta_weight(&e, 1000) == 0, "a rate just read starts at none");
	CHECK(batt_eta_weight(&e, 1000 + BETA_TAU_MS) == 50, "half of it after one time constant");
	CHECK(batt_eta_weight(&e, 1000 + 2 * BETA_TAU_MS) == 100, "all of it after two");
	CHECK(batt_eta_weight(&e, 1000 + 10 * BETA_TAU_MS) == 100, "and stays");
	CHECK(batt_eta_weight(&e, 500) == 0, "a clock from before the rate is none, not 100");
	e.rated_at = 0xFFFFFFFFu - 1000;
	CHECK(batt_eta_weight(&e, BETA_TAU_MS - 1000) == 50, "across the clock's wrap");

	CHECK(batt_ramp(0, 30000, 30000) == 0 && batt_ramp(30000, 30000, 30000) == 0, "the ramp waits out its start");
	CHECK(batt_ramp(45000, 30000, 30000) == 50 && batt_ramp(60000, 30000, 30000) == 100, "then rises in a line");
}

/* Both estimates at the same load: the gauge at the very first read, the
 * falls after two. A 1730 mAh battery from 78% drawing `ma` mA; `bias` is the
 * gauge's current's error as a share (1.0 true). The numbers are printed. */
static void compare(double ma, double bias)
{
	const double full = 1730.0;
	double per_min = ma / full * 100.0 / 60.0;   /* percent a minute */
	sim s;
	int first_fall = -1, after2 = -1, gauge, t;
	double truth_min;

	start(&s, 1000, 78.0);
	truth_min = (s.charge - FLOOR_PCT) / per_min;
	gauge = batt_gauge_left((int)(full * s.charge / 100.0), (int)full, -(int)(ma * bias), FLOOR_PCT);
	for (t = 0; t < 120 * 60; t++) {
		int m;

		run(&s, 1, per_min, 1000);
		m = mins(&s);
		if (m >= 0 && first_fall < 0) first_fall = t + 1;
		if (m >= 0 && after2 < 0 && s.e.rated) after2 = m;
		if (first_fall >= 0 && after2 >= 0) break;
	}
	printf("  %4.0f mA (current read %3.0f%%): true %3.0f min; gauge at the first read %3d min; "
	       "falls: first number after %d s: %d min (true then %.0f)\n",
	       ma, bias * 100.0, truth_min, gauge, first_fall, after2, truth(&s, per_min));
	CHECK(gauge > 0, "the gauge gives a number at once");
	if (bias == 1.0)
		CHECK(near(gauge, truth_min, truth_min * 0.05 + 1), "the gauge is near the truth with a true current");
	CHECK(first_fall > 0 && after2 > 0, "the falls give one in the end");
	CHECK(first_fall > 0 && near(after2, truth(&s, per_min), truth(&s, per_min) * 0.15 + 2),
	      "and it is near the truth");
}

/* The state machine: calculating, an estimate, held, full, the percentage */
static void corner(void)
{
	corner_in in = { .minutes = -1 };
	sim s;
	int prev, step, worst = 0, t;
	double per_min = 500.0 / 1730.0 * 100.0 / 60.0;   /* 500 mA, percent a minute */

	CHECK(batt_corner_kind(&in) == CORNER_PCT, "no estimate and none coming: the percentage");
	in.expect = true;
	CHECK(batt_corner_kind(&in) == CORNER_CALC, "none yet, one coming: calculating");
	in.minutes = 42;
	CHECK(batt_corner_kind(&in) == CORNER_TIME, "an estimate beats the dots");
	in.minutes = 0;
	CHECK(batt_corner_kind(&in) == CORNER_CALC, "0 is no estimate");
	in = (corner_in){ .charging = true, .minutes = -1, .expect = true };
	CHECK(batt_corner_kind(&in) == CORNER_CALC, "calculating on the cable too, in its first seconds");
	in.minutes = 12;
	CHECK(batt_corner_kind(&in) == CORNER_TIME, "calculating to a time on the cable");
	in.held = true;
	CHECK(batt_corner_kind(&in) == CORNER_HELD, "held at the limit: held, not a time");
	in.minutes = -1;
	CHECK(batt_corner_kind(&in) == CORNER_HELD, "held beats calculating, so the dots never go on for ever");
	in.full = true;
	CHECK(batt_corner_kind(&in) == CORNER_FULL, "full beats held");
	in = (corner_in){ .charging = false, .full = true, .held = true, .minutes = 30 };
	CHECK(batt_corner_kind(&in) == CORNER_TIME, "off the cable, full and held mean nothing");

	/* A walk through it, off the cable: calculating until the first number,
	 * which comes from the gauge at once; the falls blended in over 20
	 * minutes with no step in the shown time. */
	start(&s, 5000, 78.0);
	in = (corner_in){ .minutes = mins(&s), .expect = true };
	CHECK(batt_corner_kind(&in) == CORNER_CALC, "no falls yet and no gauge: calculating");
	in.minutes = batt_eta_blend(batt_gauge_left(1350, 1730, -500, FLOOR_PCT), mins(&s),
	                            batt_eta_weight(&s.e, s.now));
	CHECK(batt_corner_kind(&in) == CORNER_TIME, "the gauge's number ends it at the first read");
	prev = in.minutes;
	for (t = 0; t < 40 * 60; t++) {
		int g, m;

		run(&s, 1, per_min, 1000);
		g = batt_gauge_left((int)(1730.0 * s.charge / 100.0), 1730, -500, FLOOR_PCT);
		m = batt_eta_blend(g, mins(&s), batt_eta_weight(&s.e, s.now));
		CHECK(m > 0, "a number all the way");
		step = m > prev ? m - prev : prev - m;
		if (step > worst) worst = step;
		prev = m;
	}
	printf("  largest one-second step in the blended time over 40 minutes: %d min\n", worst);
	CHECK(worst <= 3, "the blended time does not jump");
}

/* The time as the corner shows it off the cable (battery_minutes_left_with):
 * the last known use, the gauge's (-1 for none) and the since-charge
 * average, each by its trust */
static int shown(const sim *s, uint32_t use, int gauge, int gauge_weight)
{
	return batt_left_now(batt_use_minutes(&s->e, s->now, use, FLOOR_PCT), gauge, gauge_weight, mins(s),
	                     batt_eta_weight(&s->e, s->now));
}

/* The handheld's last known average use (battery_eta.h, batt_use_*) */
static void last_known_use(uint32_t clock)
{
	sim s;
	uint32_t use;
	int first, prev, m, t, worst = 0, at_fall2 = -1;
	double rate = 0.4;   /* percent a minute, a fall every 150 s */

	/* A discharge teaches it only once its average is trusted whole */
	start(&s, clock, 95.2);
	run(&s, 10 * 60, rate, 5000);
	CHECK(s.e.rated && batt_eta_weight(&s.e, s.now) < 100, "ten minutes in: a rate, not yet trusted whole");
	CHECK(batt_use_learn(&s.e, s.now, 0) == 0, "a rate not trusted whole is not learned");
	CHECK(batt_use_learn(&s.e, s.now, 123456) == 123456, "and the use known before stays");
	run(&s, 30 * 60, rate, 5000);
	CHECK(batt_eta_weight(&s.e, s.now) == 100, "forty minutes in: trusted whole");
	use = batt_use_learn(&s.e, s.now, 0);
	CHECK(batt_use_valid(use), "then it is learned");
	CHECK(near(use / 1000.0, 60.0 / rate, 0.05), "the true time a percent lasts");

	/* The cable comes (the average goes) and goes again: the next discharge
	 * shows the time at its first reading, before any fall of its own */
	batt_eta_note(&s.e, s.now + 1000, reading(&s), true);
	CHECK(mins(&s) < 0, "the cable clears the since-charge average");
	start(&s, s.now + 3600000u, 90.2);
	CHECK(mins(&s) < 0, "a new discharge: no average of its own yet");
	first = batt_use_minutes(&s.e, s.now, use, FLOOR_PCT);
	CHECK(first > 0 && near(first, truth(&s, rate), 0.05), "the last known use gives the true time at the first reading");
	CHECK(batt_use_minutes(&s.e, s.now, 0, FLOOR_PCT) < 0, "none known: none");
	CHECK(shown(&s, use, -1, 0) == first, "a gauge with no current (the AXP2202's): the corner shows it at once");
	CHECK(shown(&s, 0, -1, 0) < 0, "and with none known, nothing until the falls, as before");

	/* The same load: the falls take over with no jump, a number all along */
	prev = shown(&s, use, -1, 0);
	for (t = 0; t < 60 * 60; t++) {
		run(&s, 1, rate, 5000);
		m = shown(&s, use, -1, 0);
		CHECK(m > 0, "a number all the way");
		if (s.e.rated && at_fall2 < 0) at_fall2 = m;
		if (abs(m - prev) > worst) worst = abs(m - prev);
		prev = m;
	}
	printf("  last known use, same load: first %d min (true %.0f), at the second fall %d, largest one-second step %d min\n",
	       first, (90.2 - FLOOR_PCT) / rate, at_fall2, worst);
	CHECK(worst <= 3, "the shown time does not jump as the falls come in");
	CHECK(near(prev, truth(&s, rate), 0.06), "and an hour on it is the true time");

	/* A heavier load than the one known: it starts at the known use's time,
	 * which is too long, and moves to the true one as the falls earn trust */
	start(&s, clock + 7777u, 90.2);
	first = shown(&s, use, -1, 0);
	worst = 0;
	prev = first;
	for (t = 0; t < 45 * 60; t++) {
		run(&s, 1, 2.0 * rate, 5000);
		m = shown(&s, use, -1, 0);
		if (prev > 0 && m > 0 && abs(m - prev) * 5 > prev + 5) worst++;
		prev = m;
	}
	CHECK(first > truth(&s, 2.0 * rate), "twice the load: the known use's time is longer at first");
	CHECK(worst == 0, "no second moves it by a fifth on its way");
	CHECK(near(prev, truth(&s, 2.0 * rate), 0.08), "forty-five minutes on it is the new load's");

	/* A fall that is late lowers the rate the known use gives, as it waits */
	start(&s, clock + 99u, 50.4);
	first = batt_use_minutes(&s.e, s.now, 150000u, FLOOR_PCT);
	s.now += 600000u;
	CHECK(batt_use_minutes(&s.e, s.now, 150000u, FLOOR_PCT) > first,
	      "ten minutes with no fall at a known 150 s a percent: more time, not less");
	start(&s, clock, 2.3);
	CHECK(batt_use_minutes(&s.e, s.now, use, FLOOR_PCT) < 0, "at the floor: none");
	CHECK(!batt_use_valid(0) && !batt_use_valid(BATT_USE_MIN_MS - 1) && !batt_use_valid(BATT_USE_MAX_MS + 1) &&
	      batt_use_valid(BATT_USE_MIN_MS) && batt_use_valid(BATT_USE_MAX_MS), "a kept value is held to its range");
	{
		batt_eta none;

		memset(&none, 0, sizeof none);
		CHECK(batt_use_minutes(&none, 1000, use, FLOOR_PCT) < 0, "no reading yet: none");
	}
}

/* The gauge's current earns trust over the last known use as its average
 * grows, and the three fold into one (batt_left_now) */
static void use_and_gauge(void)
{
	batt_cur c;
	sim s;
	uint32_t use = 150000u;   /* 0.4 percent a minute */
	int first, m, prev, t, worst = 0, g;

	memset(&c, 0, sizeof c);
	CHECK(batt_cur_weight(&c, 1000) == 0, "no current read: no weight");
	batt_cur_note(&c, 1000, -500, true, false);
	CHECK(batt_cur_weight(&c, 1000) == 0, "one sample: none yet");
	batt_cur_note(&c, 1000 + BETA_TAU_MS / 2, -500, true, false);
	CHECK(batt_cur_weight(&c, 1000 + BETA_TAU_MS / 2) == 50, "half after half the time constant");
	CHECK(batt_cur_weight(&c, 1000 + BETA_TAU_MS) == 100, "all of it after one, the last read standing till now");
	batt_cur_note(&c, 1000 + BETA_TAU_MS, -500, true, true);
	CHECK(batt_cur_weight(&c, 2000 + BETA_TAU_MS) == 0, "the cable clears it");

	CHECK(batt_left_now(100, -1, 0, -1, 0) == 100, "the known use alone is itself");
	CHECK(batt_left_now(-1, 200, 0, -1, 0) == 200, "the gauge alone is itself, as with no use known");
	CHECK(batt_left_now(-1, -1, 0, 300, 0) == 300, "the falls alone are themselves");
	CHECK(batt_left_now(100, 200, 0, -1, 0) == 100, "a gauge not trusted yet: the known use");
	CHECK(batt_left_now(100, 200, 50, -1, 0) == 150 && batt_left_now(100, 200, 100, -1, 0) == 200,
	      "the gauge takes over by its weight");
	CHECK(batt_left_now(100, 200, 50, 300, 100) == 300, "the falls trusted whole beat both");
	CHECK(batt_left_now(-1, -1, 0, -1, 0) == -1, "none: none");

	/* An RK817 at a start: one idle sample would say far too long (an R36S
	 * Plus said 23h); the known use shows first, and the averaged current
	 * takes over with no jump */
	start(&s, 4242, 85.0);
	memset(&c, 0, sizeof c);
	batt_cur_note(&c, s.now, -108, true, false);
	g = batt_gauge_left((int)(3000.0 * s.charge / 100.0), 3000, batt_cur_mean(&c, s.now), FLOOR_PCT);
	first = shown(&s, use, g, batt_cur_weight(&c, s.now));
	CHECK(g > 10 * 60, "the idle sample alone says more than ten hours");
	CHECK(first > 0 && near(first, truth(&s, 0.4), 0.05), "the known use's time at the first read instead");
	prev = first;
	for (t = 0; t < 30 * 60; t++) {
		run(&s, 1, 0.4, 5000);
		/* 0.4 percent a minute of 3000 mAh: 720 mA, read every 8 s */
		if (t % 8 == 0) batt_cur_note(&c, s.now, -720, true, false);
		g = batt_gauge_left((int)(3000.0 * s.charge / 100.0), 3000, batt_cur_mean(&c, s.now), FLOOR_PCT);
		m = shown(&s, use, g, batt_cur_weight(&c, s.now));
		CHECK(m > 0, "a number all the way, with the gauge");
		if (abs(m - prev) > worst) worst = abs(m - prev);
		prev = m;
	}
	printf("  last known use with an RK817: idle sample %d min, first shown %d min, largest one-second step %d min\n",
	       batt_gauge_left(2550, 3000, -108, FLOOR_PCT), first, worst);
	CHECK(worst <= 3, "and no jump as the gauge and the falls take over");
}

int main(void)
{
	constant(0, 0.4, 5000);          /* a fall every 150 s */
	constant(0, 0.15, 5000);         /* a light load, a fall every 400 s */
	constant(0, 1.2, 5000);          /* a heavy one, every 50 s */
	constant(1234567, 0.5, 1000);    /* read every second */
	/* the clock's wrap, an hour and a half before it */
	constant(0xFFFFFFFFu - 90u * 60u * 1000u, 0.4, 5000);
	constant(0xFFFFFFFFu - 5000u, 0.4, 5000);
	load_change();
	kept_over_power_off();
	plus_report();
	current_mean();
	smooth();
	stall();
	low_end(0.4);
	low_end(0.8);
	cable_and_gauge();
	odd_reads();
	rounding();
	text();
	gauge_discharge();
	gauge_charge();
	blend();
	corner();
	last_known_use(1000);
	last_known_use(0xFFFFFFFFu - 20u * 60u * 1000u);   /* across the clock's wrap */
	use_and_gauge();
	printf("the gauge's first number against the falls':\n");
	compare(500, 1.0);
	compare(900, 1.0);
	compare(250, 1.0);
	compare(500, 0.8);

	if (failures) {
		printf("check-battery-eta: %d failure(s)\n", failures);
		return 1;
	}
	printf("check-battery-eta: ok\n");
	return 0;
}
