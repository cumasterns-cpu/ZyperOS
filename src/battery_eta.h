/* SPDX-License-Identifier: GPL-3.0-only */
/* Time left on the battery, for MENU > Battery Icon > Time Left.
 *
 * The time is the battery's use since it was last charged, averaged: from
 * the moment the cable came out (the highest charge of this discharge), the
 * percent fallen over the time it took. Over a whole discharge that is the
 * player's own mix of menus, games and music, not the last few minutes of
 * it, so the number moves little when a game starts or ends, and a quiet
 * minute on a menu does not promise a day (2026-12-12: an R36S Plus at 85%
 * showed 23h after a start, where its own gauge's counter had fallen about
 * 650 mA's worth an hour since the charge).
 *
 * The gauge answers in whole percent, so the average is read from the falls:
 * from the first fall after the cable came out (the reading before it is
 * somewhere inside a percent, so it is no edge) to the latest, the percents
 * fallen over the time between. Between two falls the part of a percent
 * already gone is counted (the time left counts down as the clock does; the
 * gauge reads the nearest percent, so a reading that has just fallen is half
 * a percent above its number), and a fall that is late lowers the average as
 * it waits: no fall for X ms means under one more percent in that time.
 *
 * A power-off in between keeps it (batt_eta_save at the power-off,
 * batt_eta_load at the next start): the falls and the time they took go on
 * from there, the time off not counted and the reading at the start again no
 * edge. A start on the cable, or with a reading over the one kept (a charge
 * while off, which the R36S's DC charger and the others' chargers give), is
 * a new charge, and starts again.
 *
 * The time is to power-off, not to 0%: at BATT_EMPTY_PCT the launcher saves
 * the game and turns the handheld off (src/status.h), so that is where the
 * charge a player can use ends. The caller says which percent.
 *
 * Right after a charge there is no fall yet: a few minutes, longer at a light
 * load. So the first number comes from the gauge instead (batt_gauge_left,
 * batt_gauge_to_full): the charge it holds in mAh over the current it is
 * drawing or taking, which is there from the first read, and which the
 * since-charge average takes over from as it earns trust (batt_eta_blend,
 * batt_eta_weight). The gauge's current is no average: rk817_charger reads
 * one sample of the battery's current (its BAT_CUR registers) every 8 s, so
 * the caller averages its reads since the cable came out (batt_cur_note) and
 * hands batt_gauge_left that. The cable clears all of it, and so does a
 * reading that rises with no cable (a gauge correcting itself), since what
 * was learned was about another charge.
 *
 * Before either, from the first reading, the handheld's last known average
 * use (batt_use_learn, batt_use_minutes): the since-charge average as it
 * stood, trusted whole, when the last discharge ended at the cable or a
 * power-off, kept on the card per handheld across charges. It is the
 * player's own mix again, so the time shows from the first second on every
 * handheld, the AXP2202's too, whose gauge says no current and whose
 * average needs two falls; the gauge's current, as its average earns trust
 * (batt_cur_weight), and the since-charge average, as it does, take over
 * from it (batt_left_now).
 *
 * What the corner writes left of the battery is batt_corner_kind's: the
 * time ("2h 15m", batt_eta_text), "On hold" at the charge limit, "Charged"
 * when full, and nothing while there is no time yet or none can come.
 *
 * Plain C, no SDL, no files; the caller gives the millisecond clock (a
 * uint32_t that wraps, as plat_now_ms is) and the readings, and keeps the
 * saved text, so tools/battery-eta-check.c holds every rule. */
#ifndef ZYPEROS_BATTERY_ETA_H
#define ZYPEROS_BATTERY_ETA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* How long the since-charge average takes to be trusted over the gauge's
 * number, from its first rate: the shown time moves into it over 2 x this
 * (batt_eta_weight), 10 minutes, a few falls at the loads the handheld sees */
#define BETA_TAU_MS      (10u * 60u * 1000u)
/* Two falls closer than this are one: the gauge was read late, and a rate of
 * more than 6 percent a minute is no battery's. The fall is kept and counted
 * in the next one. */
#define BETA_MIN_FALL_MS 10000u
/* More than a day is no estimate: the reading has barely moved */
#define BETA_MAX_MIN     (24 * 60)

typedef struct {
	bool     have;       /* a reading to compare the next with */
	int      pct;        /* the last reading */
	uint32_t seg_at;     /* when this start's (or this cable-out's) first reading came */
	bool     edge;       /* a fall has been seen since then: first_* and edge_* */
	int      first_pct;  /* the first fall's reading, and when it came */
	uint32_t first_at;
	int      edge_pct;   /* the latest fall counted, and when it came */
	uint32_t edge_at;
	/* Before this start, since the cable came out: whole percents fallen and
	 * the time they took, kept over a power-off (batt_eta_save) */
	int      bank_falls;
	uint32_t bank_ms;
	bool     rated;      /* a fall's worth of time is known: an average */
	uint32_t rated_at;   /* when it was first known (back-dated at a start by
	                      * the trust kept: batt_eta_weight) */
	/* Taken back at a start (batt_eta_load) and waiting for its first
	 * reading, which says whether a charge came in between */
	bool     kept;
	int      kept_pct;
	uint32_t kept_trust;
} batt_eta;

/* One reading, at `now` ms, whenever one is made (the corner's poll): `pct`
 * from the gauge, or -1 for none (ignored: a failed read changes nothing),
 * and `charging` for the cable in. */
void batt_eta_note(batt_eta *e, uint32_t now, int pct, bool charging);

/* The minutes of use left at `now` before the reading reaches `floor_pct`,
 * at the average since the cable came out, or -1 when there is no estimate:
 * no fall's worth of time yet since then, the reading already at the floor,
 * or more than BETA_MAX_MIN. At least 1. */
int batt_eta_minutes(const batt_eta *e, uint32_t now, int floor_pct);

/* What is kept over a power-off, as a short line of text into `out` (at
 * least BATT_ETA_SAVED bytes), at `now`: the last reading, the percents
 * fallen since the cable came out and the time they took, and how far the
 * trust in them had come. "" when there is nothing to keep (no average yet,
 * or on the cable) */
#define BATT_ETA_SAVED 48
void batt_eta_save(const batt_eta *e, uint32_t now, char *out, size_t n);
/* At a start, before the first reading: `e` from the line batt_eta_save
 * wrote (NULL or a line it cannot read: nothing, as a new charge). The first
 * reading then says whether it holds: on the cable, or over the reading
 * kept, it is dropped; otherwise the average goes on from it at once. */
void batt_eta_load(batt_eta *e, const char *saved);

/* The minutes as the corner shows them, so a number changes when it means
 * something: to the minute under 10, to 5 minutes under 10 hours, and to the
 * hour from there. A multiple of 60 from 600 up, which the caller writes as
 * hours alone. */
int batt_eta_round(int minutes);

/* The minutes as the corner writes them, rounded by batt_eta_round, into
 * `out`: `fm` under an hour ("%dm", "45m"), `fh` on the hour ("%dh", "3h"),
 * `fhm` the hours then the minutes ("%dh %dm", "2h 15m"); the formats are
 * the language's (res/strings/corner.txt) */
void batt_eta_text(int minutes, const char *fm, const char *fh, const char *fhm,
                   char *out, size_t n);

/* ---- the gauge's own estimate, from the first read ------------------------- */

/* A current under this, in mA, is no current: a gauge at rest or one that
 * cannot say (a missing file reads 0), and the quotient would be days */
#define BATT_GAUGE_MIN_MA        20
/* The same on the cable, where the PMIC's own "not charging" is 50 mA
 * (CH_MA_CHARGING in charging.h) */
#define BATT_GAUGE_CHARGE_MIN_MA 50

/* The gauge's current averaged by time since the cable came out (or the
 * start), each read weighing as long as it stood: rk817_charger's
 * current_avg is one sample, refreshed every 8 s, so a single read can be an
 * idle instant's or a busy one's. `ma` as batt_gauge_left takes it; a read
 * with no current (`ok` false) is skipped. Cleared by the cable. */
typedef struct {
	bool     have;
	int      ma;         /* the last read */
	uint32_t at;         /* when it came */
	double   sum;        /* mA x ms, from the first read to the last */
	uint32_t ms;
} batt_cur;

void batt_cur_note(batt_cur *c, uint32_t now, int ma, bool ok, bool charging);
/* The average so far, in mA: the first read alone at first; 0 with none */
int batt_cur_mean(const batt_cur *c, uint32_t now);

/* Minutes of use left off the cable, from the charge in the battery and the
 * current it draws: `now_mah` and `full_mah` in mAh (-1 for unknown), `ma`
 * into the battery, so negative while it empties (the rk817's current_avg).
 * The charge under `floor_pct` of `full_mah` is not counted (where the
 * launcher powers off), as batt_eta_minutes does not. -1 with no charge
 * number, a current near zero or into the battery, a charge at or under the
 * floor, a charge well over full, or more than BETA_MAX_MIN; else at least 1. */
int batt_gauge_left(int now_mah, int full_mah, int ma, int floor_pct);

/* Minutes to full on the cable, or to `limit` percent when it is 1 to 99, at
 * the current `ma` into the battery. 0 when it is there already; -1 with no
 * charge numbers, a current under BATT_GAUGE_CHARGE_MIN_MA, or more than
 * BETA_MAX_MIN; else at least 1. A straight line: the charging screen's own
 * (src/charging.h) knows the CV tail, which the gauge's first read does not. */
int batt_gauge_to_full(int now_mah, int full_mah, int limit, int ma);

/* How much of the gauge's averaged current to trust over the last known
 * average use, 0 to 100: a straight line over BETA_TAU_MS of reads since the
 * cable came out (or the start), so one sample at a start (an idle instant's
 * or a busy one's) does not stand for the player's use; 0 with none */
int batt_cur_weight(const batt_cur *c, uint32_t now);

/* How much of the since-charge average to trust, 0 to 100: none until it
 * has a rate, then rising in a straight line over 2 x BETA_TAU_MS from the
 * first rate, so the shown time moves into it a little at a time; after a
 * start it goes on from where it was at the power-off */
int batt_eta_weight(const batt_eta *e, uint32_t now);

/* Percent along a ramp: 0 until `elapsed` passes `start` ms, then a straight
 * line to 100 over `span` ms. For the charging estimate, which has no state
 * of its own to say how sure it is: it settles for CH_SETTLE_MS from the
 * cable's coming and is blended in over as long again */
int batt_ramp(uint32_t elapsed, uint32_t start, uint32_t span);

/* The two minutes (-1 for none) as one: `slow` by `weight` percent, `quick`
 * by the rest; the one that exists when only one does, -1 when neither */
int batt_eta_blend(int quick, int slow, int weight);

/* ---- the handheld's last known average use, from the first reading -------- */

/* Kept as the ms one percent lasted, 0 for none: a percent in 10 s to a day */
#define BATT_USE_MIN_MS  BETA_MIN_FALL_MS
#define BATT_USE_MAX_MS  ((uint32_t)BETA_MAX_MIN * 60000u)

/* Whether `ms_per_pct` is one batt_use_learn could have given (a value read
 * back from the card is checked with it) */
bool batt_use_valid(uint32_t ms_per_pct);

/* The last known average use at `now`: the since-charge average's, as
 * batt_eta_minutes reads it, once it is trusted whole (batt_eta_weight at
 * 100), else `known` as it was. The caller asks at the end of a discharge
 * (the cable coming, a power-off) and keeps the result. */
uint32_t batt_use_learn(const batt_eta *e, uint32_t now, uint32_t known);

/* The minutes left at `now` before `floor_pct`, from the latest reading at
 * the last known average use, `ms_per_pct`: the part of a percent already
 * gone counted as batt_eta_minutes counts it, and a fall that is late
 * lowering it as it waits (no fall for X ms is under one percent in X ms).
 * -1 with no reading or no known use, at the floor, or past BETA_MAX_MIN;
 * else at least 1. */
int batt_use_minutes(const batt_eta *e, uint32_t now, uint32_t ms_per_pct, int floor_pct);

/* The time the corner shows off the cable, from the three, each -1 for
 * none: the last known use's (`use_min`), taken over by the gauge's
 * (`gauge_min`) by `gauge_weight` percent, and that by the since-charge
 * average's (`since_min`) by `since_weight` percent. One alone is itself;
 * none is -1. */
int batt_left_now(int use_min, int gauge_min, int gauge_weight, int since_min, int since_weight);

/* ---- what the corner writes ------------------------------------------------ */

typedef enum {
	CORNER_PCT,    /* nothing: no time can come */
	CORNER_CALC,   /* nothing yet: a time is coming */
	CORNER_TIME,   /* the time, `minutes` of it */
	CORNER_HELD,   /* "On hold": the cable in and held at the charge limit */
	CORNER_FULL,   /* "Charged": the cable in and the battery full */
} corner_kind;

typedef struct {
	bool charging;   /* the cable in */
	bool full;       /* the gauge says full (read on the cable) */
	bool held;       /* held off at the charge limit */
	int  minutes;    /* the blended estimate, -1 for none */
	/* No estimate yet, and one is coming: off the cable above the floor, or
	 * on it with a current to read from, in its first seconds */
	bool expect;
} corner_in;

/* Full beats held (a full battery is not waiting on a limit), both beat a
 * time, and a time beats a time on its way. */
corner_kind batt_corner_kind(const corner_in *in);

/* A step of three dots filling in turn: Cover and Video's dots while it asks
 * a source (src/media_screen.c), at the pace the corner's dots had */
#define CORNER_DOT_MS     400u

#endif
