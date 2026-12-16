/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef ZYPEROS_KEYREPEAT_H
#define ZYPEROS_KEYREPEAT_H

/* Hold-to-repeat: the first repeat REPEAT_DELAY_MS after a key goes down,
 * then one every REPEAT_RATE_MS for as long as it stays down (a list's Up
 * and Down sooner the longer they are held: repeat_list_rate below). Short
 * delay and a quick rate: this is a shelf you sweep along, and waiting on a
 * key repeat is the most obvious kind of slow.
 *
 * The launcher's (in_repeat, src/platform.c), and portkeys' too: a volume key
 * held over a port repeats on this clock (tools/pkkeys.c), so a hold does the
 * same thing over Stardew Valley as on the shelf. Diatom keeps a copy of the
 * two numbers for a hold in a game (diatom/src/levels.c); change one, change
 * the other. Plain defines and no SDL, so portkeys can include it. */
#define REPEAT_DELAY_MS 300
#define REPEAT_RATE_MS  90

/* A hold that goes further the longer it lasts: a step on the repeats
 * before REPEAT_FAR_MS held, a longer one up to REPEAT_FARTHER_MS, and a
 * longer again after. The clock stays the one above; each repeat covers
 * more. MP4's seek alone (src/seekstep.h: ten seconds, a minute, five
 * minutes, each kept under a share of the track a second), which is no
 * list: a list goes faster on the clock below, a row at a time. */
#define REPEAT_FAR_MS     1000
#define REPEAT_FARTHER_MS 3000

static inline int repeat_stage(unsigned held_ms)
{
	return held_ms < REPEAT_FAR_MS ? 0 : held_ms < REPEAT_FARTHER_MS ? 1 : 2;
}

/* A list held goes faster the longer it is held (DESIGN.md 11.3): Up or
 * Down repeats every REPEAT_RATE_MS until REPEAT_FASTER_MS held, then every
 * REPEAT_FASTER_RATE_MS until REPEAT_FASTEST_MS, then every
 * REPEAT_FASTEST_RATE_MS for as long as it stays down. At 60 frames a
 * second that is a row every 6 frames, then every 3, then every 2: 10, 20
 * and 30 rows a second, still a list seen moving. Let go, and the next hold
 * starts at REPEAT_RATE_MS again.
 *
 * in_repeat's clock for Up and Down (src/platform.c), so every list has it,
 * the game lists too: a shelf's List and the rows of its Grid, the home's
 * Grid, Storage's list. What is not a list keeps the one pace above
 * (in_repeat_even): a jump along a row (Up and Down on the home's
 * Spotlight and Gallery and on the cover row, a group or a letter at a
 * time), the keyboard's grid, a model's tilt. */
#define REPEAT_FASTER_MS       1000
#define REPEAT_FASTER_RATE_MS  50
#define REPEAT_FASTEST_MS      2000
#define REPEAT_FASTEST_RATE_MS 30

/* The time between two repeats of a list's Up or Down held `held_ms` */
static inline unsigned repeat_list_rate(unsigned held_ms)
{
	return held_ms < REPEAT_FASTER_MS ? REPEAT_RATE_MS
	     : held_ms < REPEAT_FASTEST_MS ? REPEAT_FASTER_RATE_MS : REPEAT_FASTEST_RATE_MS;
}

/* A held button's repeat, read at `now`: 1 when one is due, and its clock
 * moved on (`*last`, its last repeat, 0 from its press), on a list's clock
 * (`list`) or the one pace. `*every` is the soonest the next repeat can
 * come, which a glide started now has to fit in: the pace now, or the next
 * one's where it starts before then (a step at 1960 ms held comes on the
 * 50 ms pace, and the next at 2000 on the 30 ms one, 40 ms later).
 * in_repeat's whole rule past the press (src/platform.c), and what
 * tools/listhold-check.c holds. */
static inline int repeat_take(unsigned now, unsigned down_since, unsigned *last,
                              unsigned *every, int list)
{
	unsigned held = now - down_since;
	unsigned e = list ? repeat_list_rate(held) : REPEAT_RATE_MS;

	if (held < REPEAT_DELAY_MS || now - *last < e) return 0;
	*last = now;
	*every = list ? repeat_list_rate(held + e) : e;
	return 1;
}

/* A glide of `ms` (the focus fill's **quick**) while the repeats come every
 * `every_ms`: as long as it is at REPEAT_RATE_MS, and as much shorter as the
 * repeats come sooner, so it is on its row before the next one as it is at
 * REPEAT_RATE_MS (tools/listhold-check.c). 0, no repeat yet: `ms`. */
static inline unsigned repeat_glide(unsigned ms, unsigned every_ms)
{
	return every_ms && every_ms < REPEAT_RATE_MS ? ms * every_ms / REPEAT_RATE_MS : ms;
}

/* The same rule for a glide timed from its start: `since` ms into a glide
 * begun on a repeat that came every `every_ms` is as far along as this many
 * ms of it at REPEAT_RATE_MS, so every glide of a motion (the window's in
 * **move**, the focus's in **quick**, the tiles' weights) is made shorter by
 * one number kept with it: what repeat_glide(ms, every_ms) is to `ms`. 0, a
 * press: `since`. */
static inline unsigned repeat_paced(unsigned since, unsigned every_ms)
{
	unsigned long long t;

	if (!every_ms || every_ms >= REPEAT_RATE_MS) return since;
	t = (unsigned long long)since * REPEAT_RATE_MS / every_ms;
	return t > 0xffffffffull ? 0xffffffffu : (unsigned)t;
}

#endif
