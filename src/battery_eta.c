/* SPDX-License-Identifier: GPL-3.0-only */
/* Time left on the battery. See src/battery_eta.h. */
#include "battery_eta.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void batt_eta_note(batt_eta *e, uint32_t now, int pct, bool charging)
{
	if (charging) {
		/* On the cable: what was learned is about a discharge that is over */
		memset(e, 0, sizeof *e);
		return;
	}
	/* No reading this time (a failed read of the gauge): nothing to learn
	 * from, and nothing forgotten either; the next one carries on */
	if (pct < 0) return;
	if (!e->have) {
		/* The first reading of a start. What was kept from before the
		 * power-off holds if no charge came in between: then the average
		 * goes on, its trust where it was */
		if (e->kept && pct <= e->kept_pct) {
			e->rated = true;
			e->rated_at = now - e->kept_trust;
		} else {
			memset(e, 0, sizeof *e);
		}
		e->kept = false;
		/* The reading at start is somewhere inside a percent, so it is no
		 * edge; the first fall after it is */
		e->have = true;
		e->pct = pct;
		e->seg_at = now;
		return;
	}
	if (pct > e->pct) {
		/* Up with no cable: the gauge corrected itself. Start over from it */
		memset(e, 0, sizeof *e);
		e->have = true;
		e->pct = pct;
		e->seg_at = now;
		return;
	}
	if (pct == e->pct) return;

	e->pct = pct;
	if (!e->edge) {
		e->edge = true;
		e->first_at = e->edge_at = now;
		e->first_pct = e->edge_pct = pct;
		return;
	}
	/* Too soon after the last: the fall is counted in the next one, the
	 * edge staying where it was */
	if (now - e->edge_at < BETA_MIN_FALL_MS) return;   /* wraps with the clock; so does this */
	e->edge_at = now;
	e->edge_pct = pct;
	if (!e->rated) {
		e->rated = true;
		e->rated_at = now;
	}
}

/* The percents fallen since the cable came out and the time they took,
 * this start's whole falls and the ones kept from before */
static void since_charge(const batt_eta *e, double *falls, double *ms)
{
	*falls = e->bank_falls;
	*ms = e->bank_ms;
	if (e->edge) {
		*falls += e->first_pct - e->edge_pct;
		*ms += (double)(uint32_t)(e->edge_at - e->first_at);
	}
}

/* Since the last fall, or since the start's first reading with none yet
 * (somewhere inside a percent, as a fall leaves it half way) */
static uint32_t waited_ms(const batt_eta *e, uint32_t now)
{
	uint32_t waited = now - (e->edge ? e->edge_at : e->seg_at);

	return waited > 0x80000000u ? 0 : waited;   /* a clock read from before it */
}

/* The since-charge average at `now`, in percents a ms; 0 with none */
static double since_rate(const batt_eta *e, uint32_t now)
{
	double falls, ms, rate;
	uint32_t waited;

	if (!e->have || !e->rated) return 0.0;
	since_charge(e, &falls, &ms);
	if (!(falls > 0.0) || !(ms > 0.0)) return 0.0;
	rate = falls / ms;
	waited = waited_ms(e, now);
	if (waited > 0) {
		/* No fall for `waited` ms: under one more percent in that time,
		 * so the average since the charge is under this */
		double cap = (falls + 1.0) / (ms + (double)waited);

		if (cap < rate) rate = cap;
	}
	return rate;
}

/* The minutes left at `rate` percents a ms from the latest reading */
static int minutes_at(const batt_eta *e, uint32_t now, double rate, int floor_pct)
{
	double gone, left, minutes;

	if (!(rate > 0.0) || e->pct <= floor_pct) return -1;
	/* The gauge reads the nearest percent, so when it has just fallen to
	 * `pct` the charge is half a percent above it, and the part of a percent
	 * used since is taken off, never all of it */
	gone = rate * (double)waited_ms(e, now);
	if (gone > 0.99) gone = 0.99;
	left = (double)(e->pct - floor_pct) + 0.5 - gone;
	minutes = left / rate / 60000.0;
	if (!(minutes <= (double)BETA_MAX_MIN)) return -1;
	return minutes < 1.0 ? 1 : (int)(minutes + 0.5);
}

int batt_eta_minutes(const batt_eta *e, uint32_t now, int floor_pct)
{
	if (!e->have || !e->rated) return -1;
	return minutes_at(e, now, since_rate(e, now), floor_pct);
}

bool batt_use_valid(uint32_t ms_per_pct)
{
	return ms_per_pct >= BATT_USE_MIN_MS && ms_per_pct <= BATT_USE_MAX_MS;
}

uint32_t batt_use_learn(const batt_eta *e, uint32_t now, uint32_t known)
{
	double rate, ms;

	/* A few minutes' falls are no one's use: only an average the corner
	 * already trusts whole stands for it */
	if (batt_eta_weight(e, now) < 100) return known;
	rate = since_rate(e, now);
	if (!(rate > 0.0)) return known;
	ms = 1.0 / rate + 0.5;
	if (!(ms >= (double)BATT_USE_MIN_MS && ms <= (double)BATT_USE_MAX_MS)) return known;
	return (uint32_t)ms;
}

int batt_use_minutes(const batt_eta *e, uint32_t now, uint32_t ms_per_pct, int floor_pct)
{
	double rate;
	uint32_t waited;

	if (!e->have || !batt_use_valid(ms_per_pct)) return -1;
	rate = 1.0 / (double)ms_per_pct;
	/* No fall for `waited` ms: under one percent in that time, whatever
	 * the use was before */
	waited = waited_ms(e, now);
	if (waited > 0 && 1.0 / (double)waited < rate) rate = 1.0 / (double)waited;
	return minutes_at(e, now, rate, floor_pct);
}

int batt_left_now(int use_min, int gauge_min, int gauge_weight, int since_min, int since_weight)
{
	return batt_eta_blend(batt_eta_blend(use_min, gauge_min, gauge_weight), since_min, since_weight);
}

void batt_eta_save(const batt_eta *e, uint32_t now, char *out, size_t n)
{
	double falls, ms;
	uint32_t trust;

	if (n) out[0] = '\0';
	if (!e->have || !e->rated) return;
	since_charge(e, &falls, &ms);
	if (!(falls > 0.0) || !(ms > 0.0) || ms > 4e9) return;
	trust = now - e->rated_at;
	if (trust > 2u * BETA_TAU_MS) trust = 2u * BETA_TAU_MS;   /* all of it, or a clock from before */
	snprintf(out, n, "%d %d %u %u", e->pct, (int)falls, (unsigned)ms, (unsigned)trust);
}

void batt_eta_load(batt_eta *e, const char *saved)
{
	int pct, falls;
	unsigned ms, trust;

	memset(e, 0, sizeof *e);
	if (!saved || sscanf(saved, "%d %d %u %u", &pct, &falls, &ms, &trust) != 4) return;
	if (pct < 0 || pct > 100 || falls < 1 || falls > 100 || ms == 0 || trust > 2u * BETA_TAU_MS) return;
	e->kept = true;
	e->kept_pct = pct;
	e->bank_falls = falls;
	e->bank_ms = ms;
	e->kept_trust = trust;
}

void batt_cur_note(batt_cur *c, uint32_t now, int ma, bool ok, bool charging)
{
	if (charging) {
		memset(c, 0, sizeof *c);
		return;
	}
	if (!ok) return;
	if (c->have) {
		uint32_t dt = now - c->at;

		if (dt < 0x80000000u) {
			c->sum += (double)c->ma * (double)dt;
			c->ms += dt;
		}
	}
	c->have = true;
	c->ma = ma;
	c->at = now;
}

int batt_cur_mean(const batt_cur *c, uint32_t now)
{
	double sum;
	uint32_t ms, dt;

	if (!c->have) return 0;
	sum = c->sum;
	ms = c->ms;
	dt = now - c->at;
	if (dt < 0x80000000u) {
		/* the last read stands until now */
		sum += (double)c->ma * (double)dt;
		ms += dt;
	}
	if (!ms) return c->ma;
	return (int)(sum / (double)ms + (sum < 0 ? -0.5 : 0.5));
}

int batt_eta_round(int minutes)
{
	if (minutes < 1) return 1;
	if (minutes < 10) return minutes;
	if (minutes < 600) return (minutes + 2) / 5 * 5;
	return (minutes + 30) / 60 * 60;
}

int batt_gauge_left(int now_mah, int full_mah, int ma, int floor_pct)
{
	double usable, minutes;

	if (now_mah < 0 || ma > -BATT_GAUGE_MIN_MA) return -1;
	if (full_mah > 0 && now_mah > full_mah + full_mah / 5) return -1;
	usable = now_mah;
	if (full_mah > 0 && floor_pct > 0) usable -= (double)full_mah * floor_pct / 100.0;
	if (usable <= 0.0) return -1;
	minutes = usable / (double)(-ma) * 60.0;
	if (!(minutes <= (double)BETA_MAX_MIN)) return -1;
	return minutes < 1.0 ? 1 : (int)(minutes + 0.5);
}

int batt_gauge_to_full(int now_mah, int full_mah, int limit, int ma)
{
	double need, minutes;

	if (now_mah < 0 || full_mah <= 0 || ma < BATT_GAUGE_CHARGE_MIN_MA) return -1;
	need = full_mah;
	if (limit > 0 && limit < 100) need = (double)full_mah * limit / 100.0;
	need -= now_mah;
	if (need <= 0.0) return 0;
	minutes = need / (double)ma * 60.0;
	if (!(minutes <= (double)BETA_MAX_MIN)) return -1;
	return minutes < 1.0 ? 1 : (int)(minutes + 0.5);
}

int batt_ramp(uint32_t elapsed, uint32_t start, uint32_t span)
{
	if (elapsed > 0x80000000u) return 0;   /* a clock read from before */
	if (elapsed <= start) return 0;
	if (span == 0 || elapsed - start >= span) return 100;
	return (int)((uint64_t)(elapsed - start) * 100u / span);
}

int batt_cur_weight(const batt_cur *c, uint32_t now)
{
	uint32_t span, dt;

	if (!c->have) return 0;
	span = c->ms;
	dt = now - c->at;
	if (dt < 0x80000000u) span += dt;   /* the last read stands until now */
	return batt_ramp(span, 0, BETA_TAU_MS);
}

int batt_eta_weight(const batt_eta *e, uint32_t now)
{
	if (!e->have || !e->rated) return 0;
	return batt_ramp(now - e->rated_at, 0, 2u * BETA_TAU_MS);
}

int batt_eta_blend(int quick, int slow, int weight)
{
	if (weight < 0) weight = 0;
	if (weight > 100) weight = 100;
	if (quick < 0) return slow < 0 ? -1 : slow;
	if (slow < 0) return quick;
	return (int)(((long)slow * weight + (long)quick * (100 - weight) + 50) / 100);
}

corner_kind batt_corner_kind(const corner_in *in)
{
	if (in->charging && in->full) return CORNER_FULL;
	if (in->charging && in->held) return CORNER_HELD;
	if (in->minutes > 0) return CORNER_TIME;
	return in->expect ? CORNER_CALC : CORNER_PCT;
}

void batt_eta_text(int minutes, const char *fm, const char *fh, const char *fhm,
                   char *out, size_t n)
{
	int r = batt_eta_round(minutes);

	if (r < 60)           snprintf(out, n, fm, r);
	else if (r % 60 == 0) snprintf(out, n, fh, r / 60);
	else                  snprintf(out, n, fhm, r / 60, r % 60);
}
