/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Host checks for lights.c, the side lights' rules:
 *
 *   cc -Wall -Wextra -o /tmp/gauge-check check.c lights.c && /tmp/gauge-check
 *
 * (plastron's `make gauge-check` runs it.) Every check states the rule it
 * holds, so a failure says which one broke.
 */
#include <stdio.h>
#include <string.h>

#include "lights.h"

static int fails, checks;

#define CHECK(cond, ...) do { \
	checks++; \
	if (!(cond)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

#define G(i) (L_GREEN << (i))   /* one green light, 0 the bottom one */
#define BAR(n) ((n) == 0 ? 0 : (n) == 1 ? G(0) : (n) == 2 ? G(0) | G(1) : (n) == 3 ? G(0) | G(1) | G(2) : L_ALL)

static struct lights_cfg cfg(const char *text)
{
	struct lights_cfg c;

	memset(&c, 0x55, sizeof c);   /* nothing left from before */
	lights_parse(&c, text);
	return c;
}

static int at(const struct lights_cfg *c, struct lights_state *s, long now)
{
	int w;

	return lights_frame(c, s, now, &w);
}

static struct lights_state battery(int pct, int plugged, int held)
{
	struct lights_state s;

	lights_init(&s);
	lights_battery(&s, pct, plugged, held, 0);
	return s;
}

static void parse(void)
{
	struct lights_cfg c;

	c = cfg(NULL);
	CHECK(c.bar && c.low && c.level && c.done && c.cheer, "no file: every part");
	c = cfg("auto\n");
	CHECK(c.bar && c.low && c.level && c.done && c.cheer, "a bare auto (today's cards): every part");
	c = cfg("charging\n");
	CHECK(c.bar && !c.low && !c.level && !c.done && !c.cheer, "charging: the bar only, as it said");
	c = cfg("low");
	CHECK(!c.bar && c.low && !c.level && !c.done, "low: the red flash only");
	c = cfg("off");
	CHECK(!c.bar && !c.low && !c.level && !c.done && !c.cheer, "off: nothing");
	c = cfg("auto -level -cheer\n");
	CHECK(c.bar && c.low && !c.level && c.done && !c.cheer, "auto with two parts off");
	c = cfg("off level done");
	CHECK(!c.bar && !c.low && c.level && c.done && !c.cheer, "off with two parts on");
	c = cfg("charging low -bar");
	CHECK(!c.bar && c.low && !c.level, "a later bar or low word wins over the first");
	c = cfg("auto shiny -done game");
	CHECK(c.level && !c.done && c.cheer, "an unknown word is left alone");
	c = cfg("rainbow");
	CHECK(c.bar && c.low && c.level, "an unknown first word reads as auto");

	/* Battery Level: off whatever the first word, until a word says so */
	CHECK(!cfg(NULL).battery && !cfg("auto").battery && !cfg("auto level done cheer").battery &&
	      !cfg("charging").battery && !cfg("off").battery && !cfg("rainbow").battery,
	      "Battery Level: off unless the file says so");
	c = cfg("auto level done cheer battery\n");
	CHECK(c.bar && c.low && c.level && c.done && c.cheer && c.battery, "every part, Battery Level too");
	c = cfg("off -level -done -cheer battery");
	CHECK(!c.bar && !c.low && !c.level && !c.done && !c.cheer && c.battery, "Battery Level alone");
	c = cfg("auto -level done -cheer -battery");
	CHECK(c.bar && c.low && !c.level && c.done && !c.battery, "-battery: off");
	c = cfg("battery");
	CHECK(c.bar && c.low && c.level && c.battery, "battery as the first word: auto, and the part on");
}

static void charging_bar(void)
{
	struct lights_cfg c = cfg("auto");
	struct lights_state s;
	int w;

	s = battery(50, 1, 0);
	CHECK(at(&c, &s, 0) == BAR(2), "50%%: two held");
	CHECK(at(&c, &s, 400) == BAR(3), "then one more each 400 ms");
	CHECK(at(&c, &s, 800) == BAR(4), "up to all four");
	CHECK(at(&c, &s, 1200) == BAR(2), "and again");
	lights_frame(&c, &s, 100, &w);
	CHECK(w == 300, "wakes at the next step, not before (%d)", w);

	s = battery(100, 1, 0);
	CHECK(at(&c, &s, 0) == L_ALL && at(&c, &s, 400) == L_ALL, "full: all four, still");
	lights_frame(&c, &s, 0, &w);
	CHECK(w == IDLE_MS, "full and still: nothing to wake for (%d)", w);

	s = battery(85, 1, 1);
	CHECK(at(&c, &s, 0) == BAR(3) && at(&c, &s, 400) == BAR(3), "held at the limit: the level, still");
	s = battery(10, 1, 1);
	CHECK(at(&c, &s, 0) == BAR(1), "still under 25%%: one light, not none");

	s = battery(30, 1, 0);
	lights_line(&s, &c, "game 1", 0);
	CHECK(at(&c, &s, 1200) != at(&c, &s, 1600), "a game changes nothing: moving (my pick)");

	lights_battery(&s, 30, 0, 0, 2000);
	CHECK(at(&c, &s, 2000) == 0, "the cable out: dark");
	lights_battery(&s, 30, 1, 0, 2300);
	CHECK(at(&c, &s, 2300) == BAR(1), "the cable in: the bar starts from its held lights");

	c = cfg("low");
	s = battery(50, 1, 0);
	CHECK(at(&c, &s, 0) == 0, "bar off: nothing on the cable");
}

static void low_battery(void)
{
	struct lights_cfg c = cfg("auto");
	struct lights_state s;
	int w;

	s = battery(9, 0, 0);
	CHECK(at(&c, &s, 0) == L_RED, "under 10%%: the red flash at once");
	CHECK(at(&c, &s, 199) == L_RED && at(&c, &s, 200) == 0, "200 ms long");
	CHECK(at(&c, &s, 5000) == L_RED, "every 5 s");
	lights_frame(&c, &s, 300, &w);
	CHECK(w == 4700, "sleeps to the next flash (%d)", w);

	s = battery(4, 0, 0);
	CHECK(at(&c, &s, 0) == L_RED && at(&c, &s, 150) == 0 && at(&c, &s, 300) == L_RED
	      && at(&c, &s, 450) == 0 && at(&c, &s, 2000) == L_RED, "under 5%%: twice every 2 s");

	s = battery(12, 0, 0);
	CHECK(at(&c, &s, 1000) == 0, "12%%: dark");
	lights_battery(&s, 9, 0, 0, 1234);
	CHECK(at(&c, &s, 1234) == L_RED, "falling under 10%%: the first flash at once");

	s = battery(9, 1, 0);
	CHECK(at(&c, &s, 0) != L_RED && !(at(&c, &s, 0) & L_RED), "on the cable: no red");

	c = cfg("charging");
	s = battery(9, 0, 0);
	CHECK(at(&c, &s, 0) == 0, "low off: no red");
	c = cfg("off level");
	s = battery(9, 0, 0);
	lights_line(&s, &c, "level volume 10 20", 0);
	CHECK(!(at(&c, &s, 0) & L_RED), "off with the level on: still no red");

	/* never hidden */
	c = cfg("auto");
	s = battery(9, 0, 0);
	lights_line(&s, &c, "done", 0);
	CHECK(at(&c, &s, 0) & L_RED, "under a pattern the red still flashes");
	lights_line(&s, &c, "level volume 20 20", 5000);
	CHECK((at(&c, &s, 5000) & L_RED) && (at(&c, &s, 5000) & L_ALL) == L_ALL, "with the level shown too");
	lights_ask(&s, 10000);
	CHECK(at(&c, &s, 10000) == L_RED, "asked under 10%%: red");
}

static void level(void)
{
	struct lights_cfg c = cfg("auto");
	struct lights_state s = battery(60, 0, 0);
	int w;

	/* Eight steps: two a light, the light above the lit ones blinking for
	 * a half, 250 ms on and 250 off from the first change */
	lights_line(&s, &c, "level volume 1 20", 0);
	CHECK(at(&c, &s, 0) == G(0) && at(&c, &s, 250) == 0 && at(&c, &s, 500) == G(0),
	      "1 of 20: the bottom light blinks, a half");
	lights_frame(&c, &s, 100, &w);
	CHECK(w == 150, "wakes for the blink (%d)", w);
	lights_line(&s, &c, "level volume 5 20", 600);
	CHECK(at(&c, &s, 600) == BAR(1) && at(&c, &s, 750) == BAR(1), "5 of 20: one light, still");
	lights_frame(&c, &s, 600, &w);
	CHECK(w == 1500, "nothing blinks: wakes when it ends (%d)", w);
	lights_line(&s, &c, "level volume 6 20", 700);
	CHECK(at(&c, &s, 700) == (BAR(1) | G(1)) && at(&c, &s, 750) == BAR(1), "6 of 20: one, and the second blinking");
	lights_line(&s, &c, "level volume 16 20", 1100);
	CHECK(at(&c, &s, 1100) == (BAR(3) | G(3)) && at(&c, &s, 1250) == BAR(3), "16 of 20: three, the top one blinking");
	lights_line(&s, &c, "level volume 20 20", 1200);
	CHECK(at(&c, &s, 1200) == BAR(4) && at(&c, &s, 1250) == BAR(4), "20 of 20: all four, still");
	lights_line(&s, &c, "level volume 0 20", 1300);
	CHECK(at(&c, &s, 1300) == L_RED, "silence: the bottom one red");
	lights_frame(&c, &s, 1300, &w);
	CHECK(w == 1500, "held 1.5 s after the last change (%d)", w);
	CHECK(at(&c, &s, 2799) == L_RED && at(&c, &s, 2800) == 0, "then dark");

	lights_line(&s, &c, "level brightness 0 11", 3000);
	CHECK(at(&c, &s, 3000) == G(0) && at(&c, &s, 3250) == 0, "the dimmest brightness: a half, never red");
	lights_line(&s, &c, "level brightness 11 11", 3100);
	CHECK(at(&c, &s, 3100) == BAR(4), "the brightest: four");
	lights_line(&s, &c, "level brightness 99 11", 3200);
	CHECK(at(&c, &s, 3200) == BAR(4), "a level over its top reads as the top");
	lights_line(&s, &c, "level brightness 3 0", 3300);
	CHECK(at(&c, &s, 3300) == BAR(4), "a line with no top is left alone");
	lights_line(&s, &c, "level volume 10 20", 3400);
	CHECK(at(&c, &s, 3400) == BAR(2), "volume after brightness: its own, from its first change");

	c = cfg("auto -level");
	s = battery(60, 0, 0);
	lights_line(&s, &c, "level volume 10 20", 0);
	CHECK(at(&c, &s, 0) == 0, "level off: nothing");
}

static void events(void)
{
	struct lights_cfg c = cfg("auto");
	struct lights_state s = battery(60, 0, 0);
	int w;

	lights_line(&s, &c, "game 1", 0);
	CHECK(at(&c, &s, 0) == 0, "a game: no light of its own (my pick)");
	lights_frame(&c, &s, 0, &w);
	CHECK(w == IDLE_MS, "nothing lit, nothing to wake for (%d)", w);

	lights_line(&s, &c, "done", 1000);
	for (int k = 0; k < 8; k++)
		CHECK(at(&c, &s, 1000 + k * 100) == G(k % 4), "done: step %d is light %d", k, k % 4);
	lights_frame(&c, &s, 1050, &w);
	CHECK(w == 50, "wakes at each step (%d)", w);
	CHECK(at(&c, &s, 1800) == 0, "0.8 s, then dark");
	CHECK(s.ev == LE_NONE, "and the pattern is over");

	lights_line(&s, &c, "cheer", 2000);
	CHECK(at(&c, &s, 2000) == (G(0) | G(2)) && at(&c, &s, 2150) == (G(1) | G(3)), "cheer: pairs take turns");
	CHECK(at(&c, &s, 2899) == (G(1) | G(3)) && at(&c, &s, 2900) == 0, "0.9 s, then dark");

	lights_line(&s, &c, "done", 3000);
	lights_line(&s, &c, "level volume 20 20", 3050);
	CHECK(at(&c, &s, 3050) == L_ALL, "the newest pattern on top");
	lights_line(&s, &c, "done", 3100);
	CHECK(at(&c, &s, 3100) == G(0), "and again: a pattern ends the level's hold");

	/* on the cable */
	s = battery(40, 1, 0);
	lights_line(&s, &c, "done", 0);
	CHECK(at(&c, &s, 0) == G(0) && at(&c, &s, 300) == G(3), "a pattern over the charging bar");
	CHECK(at(&c, &s, 800) == BAR(1) || at(&c, &s, 800) == BAR(2) || at(&c, &s, 800) == BAR(3) || at(&c, &s, 800) == BAR(4),
	      "then the bar again");

	c = cfg("auto -done -cheer");
	s = battery(60, 0, 0);
	lights_line(&s, &c, "done", 0);
	lights_line(&s, &c, "cheer", 10);
	CHECK(at(&c, &s, 10) == 0, "parts off: nothing");
	lights_line(&s, &c, "nonsense 1 2", 20);
	lights_line(&s, &c, "", 20);
	lights_line(&s, &c, "level", 20);
	lights_line(&s, &c, "level volume x 20", 20);
	CHECK(at(&c, &s, 20) == 0, "a line it does not know: nothing");
}

/* Files moving (my picks in the transfer lights lab, 2026-11-13): a wave
 * that fills the four and empties them, from the top down for files coming
 * in to the card, from the bottom up for files going out of it */
static const int WIN[8] = { G(3), G(3) | G(2), G(3) | G(2) | G(1), L_ALL, G(2) | G(1) | G(0), G(1) | G(0), G(0), 0 };
static const int WOUT[8] = { G(0), G(0) | G(1), G(0) | G(1) | G(2), L_ALL, G(1) | G(2) | G(3), G(2) | G(3), G(3), 0 };

/* A step's length for a speed: the second step's time after a line at 0 */
static long pace_of(const char *line)
{
	struct lights_cfg c = cfg("auto");
	struct lights_state s = battery(60, 0, 0);
	long t;
	int first;

	lights_line(&s, &c, line, 0);
	first = at(&c, &s, 0);
	for (t = 1; t < 400 && at(&c, &s, t) == first; t++) { }
	return t;
}

static void moving(void)
{
	struct lights_cfg c = cfg("auto");
	struct lights_state s = battery(60, 0, 0);
	int w;

	/* Download at 4.2 MB/s, a line a second as Flash Drive sends them */
	for (int k = 0; k < 24; k++) {
		if (k % 10 == 0) lights_line(&s, &c, "move 4200000 0", k * 100);
		CHECK(at(&c, &s, k * 100) == WIN[k % 8], "download: step %d", k);
	}
	lights_frame(&c, &s, 2330, &w);
	CHECK(w == 70, "wakes at each step (%d)", w);
	for (long t = 2350; t < 3499; t += 50) at(&c, &s, t);
	CHECK(at(&c, &s, 3499) == WIN[34 % 8], "still moving 1.5 s after the last line");
	CHECK(at(&c, &s, 3500) == 0 && !s.mv_on, "then over: dark off the cable");
	lights_frame(&c, &s, 3600, &w);
	CHECK(w == IDLE_MS, "and nothing to wake for (%d)", w);

	/* Upload: the same wave upside down */
	s = battery(60, 0, 0);
	lights_line(&s, &c, "move 0 4200000", 0);
	for (int k = 0; k < 10; k++)
		CHECK(at(&c, &s, k * 100) == WOUT[k % 8], "upload: step %d", k);

	/* The pace follows the speed of the way that shows */
	CHECK(pace_of("move 600000 0") == 200, "600 KB/s: 200 ms (%ld)", pace_of("move 600000 0"));
	CHECK(pace_of("move 999999 0") == 200, "under 1 MB/s: 200 ms");
	CHECK(pace_of("move 1000000 0") == 100, "1 MB/s: 100 ms");
	CHECK(pace_of("move 9999999 0") == 100, "under 10 MB/s: 100 ms");
	CHECK(pace_of("move 10000000 0") == 60, "10 MB/s: 60 ms");
	CHECK(pace_of("move 0 24000000") == 60, "24 MB/s out: 60 ms");
	CHECK(pace_of("move 500000 24000000") == 60, "both: the pace of the way that shows");

	/* Both ways: the bigger one, chosen as each run begins */
	s = battery(60, 0, 0);
	lights_line(&s, &c, "move 3000000 20000000", 0);
	CHECK(at(&c, &s, 0) == WOUT[0], "more out than in: the upload wave");
	s = battery(60, 0, 0);
	lights_line(&s, &c, "move 20000000 3000000", 0);
	CHECK(at(&c, &s, 0) == WIN[0], "more in than out: the download wave");
	s = battery(60, 0, 0);
	lights_line(&s, &c, "move 5000000 5000000", 0);
	CHECK(at(&c, &s, 0) == WIN[0], "as much each way: the download wave");
	s = battery(60, 0, 0);
	lights_line(&s, &c, "move 9000000 1000000", 0);
	for (long t = 0; t <= 350; t += 50) at(&c, &s, t);
	lights_line(&s, &c, "move 1000000 9000000", 350);
	CHECK(at(&c, &s, 400) == WIN[4], "a run is never cut");
	for (long t = 450; t < 700; t += 50) at(&c, &s, t);
	CHECK(at(&c, &s, 700) == WIN[7], "a run is never cut, to its end");
	CHECK(at(&c, &s, 800) == WOUT[0], "the next run takes the bigger way");

	/* "move 0 0": over at once */
	lights_line(&s, &c, "move 0 0", 850);
	CHECK(at(&c, &s, 850) == 0 && !s.mv_on, "move 0 0 ends it");

	/* Over the charging bar, and the bar back after */
	s = battery(40, 1, 0);
	CHECK(at(&c, &s, 0) == BAR(1), "the bar first");
	lights_line(&s, &c, "move 18000000 0", 100);
	CHECK(at(&c, &s, 100) == WIN[0] && at(&c, &s, 160) == WIN[1], "the wave over the bar");
	CHECK(at(&c, &s, 520) == 0, "its dark step dark on the cable too");
	lights_line(&s, &c, "move 0 0", 1000);
	{
		int b = at(&c, &s, 1000);

		CHECK(b == BAR(1) || b == BAR(2) || b == BAR(3) || b == BAR(4), "then the bar again (%x)", b);
	}

	/* The newest pattern on top, then the wave again */
	s = battery(60, 0, 0);
	for (long t = 0; t <= 2000; t += 50) {
		if (t % 1000 == 0) lights_line(&s, &c, "move 4200000 0", t);
		if (t == 300) lights_line(&s, &c, "level volume 20 20", t);
		if (t == 300) CHECK(at(&c, &s, t) == L_ALL, "a level over the wave");
		if (t == 1850) CHECK(at(&c, &s, t) == WIN[18 % 8], "the wave once the level's hold is over");
		at(&c, &s, t);
	}
	lights_line(&s, &c, "done", 2000);
	CHECK(at(&c, &s, 2000) == G(0) && at(&c, &s, 2300) == G(3), "Done over the wave");

	/* The low-battery red shows through; L2+R2 over everything */
	s = battery(8, 0, 0);
	lights_line(&s, &c, "move 4200000 0", 0);
	CHECK(at(&c, &s, 0) == (WIN[0] | L_RED), "the red through the wave");
	s = battery(80, 0, 0);
	lights_line(&s, &c, "move 4200000 0", 0);
	lights_ask(&s, 0);
	CHECK(at(&c, &s, 0) == L_ALL && at(&c, &s, 250) == 0, "asked: over the wave");

	/* Files and Covers off: nothing, and off while it moves: gone */
	c = cfg("auto -done");
	s = battery(60, 0, 0);
	lights_line(&s, &c, "move 4200000 0", 0);
	CHECK(at(&c, &s, 0) == 0 && !s.mv_on, "the part off: nothing");
	c = cfg("off");
	lights_line(&s, &c, "move 4200000 0", 0);
	lights_frame(&c, &s, 0, &w);
	CHECK(!s.mv_on && w == IDLE_MS, "every part off: nothing, nothing to wake for");
	c = cfg("auto");
	lights_line(&s, &c, "move 4200000 0", 0);
	c = cfg("auto -done");   /* MENU, then SIGHUP */
	CHECK(at(&c, &s, 100) == 0 && !s.mv_on, "turned off while it moves: gone");

	/* Lines it does not take */
	c = cfg("auto");
	s = battery(60, 0, 0);
	lights_line(&s, &c, "move", 0);
	lights_line(&s, &c, "move 5", 0);
	lights_line(&s, &c, "move -5 3", 0);
	lights_line(&s, &c, "move x 3", 0);
	lights_line(&s, &c, "move 1 2 3", 0);
	lights_line(&s, &c, "move 1 2x", 0);
	lights_line(&s, &c, "move 123456789012345678901234 0", 0);
	lights_line(&s, &c, "move 123456789012345678901", 0);
	CHECK(!s.mv_on && at(&c, &s, 0) == 0, "a line that is not two numbers: nothing");
	lights_line(&s, &c, "move 7 0\n", 0);
	CHECK(s.mv_on && s.mv_in == 7, "a line with its newline still read");

	/* Even again at a run's end: files coming in */
	s = battery(60, 0, 0);
	lights_line(&s, &c, "move 0 9000000", 0);
	for (long t = 0; t <= 700; t += 50) at(&c, &s, t);
	lights_line(&s, &c, "move 9000000 9000000", 700);
	CHECK(at(&c, &s, 800) == WIN[0], "as much each way at a run's end: the download wave");

	/* Files and Covers off: "move 0 0" leaves nothing on either */
	c = cfg("auto -done");
	lights_line(&s, &c, "move 0 0", 850);
	CHECK(at(&c, &s, 850) == 0 && !s.mv_on, "the part off and move 0 0: nothing left on");
	c = cfg("auto");

	/* Woken late: on from there, no catching up and no wait under 1 ms */
	lights_line(&s, &c, "move 24000000 0", 0);
	lights_line(&s, &c, "move 24000000 0", 1400);
	lights_frame(&c, &s, 1450, &w);
	CHECK(w >= 1 && w <= 60, "a late wake waits a step at most (%d)", w);
}

/* Battery Level: the level all the time, still, the picture L2+R2 flashes,
 * under everything else, which shows over it as before and gives it back */
static void battery_level(void)
{
	struct lights_cfg c = cfg("auto level done cheer battery"), off = cfg("auto");
	struct lights_state s;
	int w;

	s = battery(60, 0, 0);
	CHECK(at(&off, &s, 0) == 0 && at(&off, &s, 5000) == 0, "Battery Level off: dark off the cable, as before");
	CHECK(at(&c, &s, 0) == BAR(3) && at(&c, &s, 400) == BAR(3) && at(&c, &s, 60000) == BAR(3),
	      "60%%: three lights, still");
	lights_frame(&c, &s, 0, &w);
	CHECK(w == IDLE_MS, "still: nothing to wake for (%d)", w);
	s = battery(100, 0, 0);
	CHECK(at(&c, &s, 0) == L_ALL, "100%%: all four");
	s = battery(74, 0, 0);
	CHECK(at(&c, &s, 0) == BAR(3), "74%%: three");
	s = battery(25, 0, 0);
	CHECK(at(&c, &s, 0) == BAR(2), "25%%: two");
	s = battery(10, 0, 0);
	CHECK(at(&c, &s, 0) == BAR(1), "10%%: one green");
	for (int p = 0; p <= 100; p++) {
		s = battery(p, 0, 0);
		CHECK(at(&c, &s, 0) == (p < LOW ? L_RED : lights_level_bits(p)),
		      "%d%%: the same picture L2+R2 shows", p);
	}
	s = battery(60, 0, 0);
	lights_battery(&s, 49, 0, 0, 1000);
	CHECK(at(&c, &s, 1000) == BAR(2), "falling under 50%%: two, at once");
	lights_init(&s);
	CHECK(at(&c, &s, 0) == 0, "the battery not read yet: dark");

	/* Under 10%, off the cable: Low Battery's flash says it, as before */
	s = battery(9, 0, 0);
	CHECK(at(&c, &s, 0) == L_RED && at(&c, &s, 199) == L_RED && at(&c, &s, 200) == 0 &&
	      at(&c, &s, 4999) == 0 && at(&c, &s, 5000) == L_RED, "under 10%%: the flash, not a steady red");
	lights_frame(&c, &s, 300, &w);
	CHECK(w == 4700, "under 10%%: sleeps to the next flash (%d)", w);
	s = battery(4, 0, 0);
	CHECK(at(&c, &s, 0) == L_RED && at(&c, &s, 150) == 0 && at(&c, &s, 300) == L_RED &&
	      at(&c, &s, 450) == 0 && at(&c, &s, 2000) == L_RED, "under 5%%: twice every 2 s, as before");
	s = battery(12, 0, 0);
	CHECK(at(&c, &s, 0) == BAR(1), "12%%: one green");
	lights_battery(&s, 9, 0, 0, 1000);
	CHECK(at(&c, &s, 1000) == L_RED && at(&c, &s, 1200) == 0, "falling under 10%%: the flash at once");
	{
		struct lights_cfg nolow = cfg("charging level done cheer battery");

		s = battery(9, 0, 0);
		CHECK(at(&nolow, &s, 0) == L_RED && at(&nolow, &s, 200) == L_RED && at(&nolow, &s, 3000) == L_RED,
		      "under 10%% with Low Battery off: a steady red");
	}

	/* The cable: the bar over it while it charges, then the level again */
	s = battery(60, 1, 0);
	CHECK(at(&c, &s, 0) == BAR(2) && at(&c, &s, 400) == BAR(3) && at(&c, &s, 800) == BAR(4),
	      "on the cable: the bar moves, as before");
	lights_battery(&s, 60, 0, 0, 1000);
	CHECK(at(&c, &s, 1000) == BAR(3) && at(&c, &s, 1400) == BAR(3), "the cable out: the level, still");
	{
		struct lights_cfg nobar = cfg("low level done cheer battery");

		s = battery(60, 1, 0);
		CHECK(at(&nobar, &s, 0) == BAR(3) && at(&nobar, &s, 400) == BAR(3),
		      "on the cable with the bar off: the level, still");
		s = battery(9, 1, 0);
		CHECK(at(&nobar, &s, 0) == L_RED && at(&nobar, &s, 300) == L_RED,
		      "on the cable under 10%% with the bar off: red, still (no flash on the cable)");
	}

	/* Every pattern over it, then the level back */
	s = battery(60, 0, 0);
	lights_line(&s, &c, "level volume 10 20", 0);
	CHECK(at(&c, &s, 0) == BAR(2), "the volume over it");
	CHECK(at(&c, &s, 1500) == BAR(3), "1.5 s after the last change: the level back");
	lights_line(&s, &c, "level volume 0 20", 2000);
	CHECK(at(&c, &s, 2000) == L_RED && at(&c, &s, 3500) == BAR(3), "silence's red over it, then the level");
	lights_line(&s, &c, "done", 4000);
	CHECK(at(&c, &s, 4000) == G(0) && at(&c, &s, 4300) == G(3) && at(&c, &s, 4800) == BAR(3),
	      "Done's climb over it, then the level");
	lights_line(&s, &c, "cheer", 5000);
	CHECK(at(&c, &s, 5000) == (G(0) | G(2)) && at(&c, &s, 5150) == (G(1) | G(3)) && at(&c, &s, 5900) == BAR(3),
	      "the sparkle over it, then the level");
	lights_line(&s, &c, "move 4200000 0", 6000);
	CHECK(at(&c, &s, 6000) == WIN[0] && at(&c, &s, 6300) == WIN[3], "the wave over it");
	CHECK(at(&c, &s, 7500) == BAR(3), "1.5 s past the last move line: the level");
	lights_line(&s, &c, "move 4200000 0", 8000);
	lights_line(&s, &c, "move 0 0", 8200);
	CHECK(at(&c, &s, 8200) == BAR(3), "move 0 0: the level at once");
	lights_ask(&s, 9000);
	CHECK(at(&c, &s, 9000) == BAR(3) && at(&c, &s, 9250) == 0 && at(&c, &s, 9500) == BAR(3) &&
	      at(&c, &s, 9750) == 0, "L2+R2 over it: four flashes, so it still shows a press");
	CHECK(at(&c, &s, 11000) == BAR(3) && s.asked_at < 0, "then the level, still");

	/* A part turned off is not shown over it, as before */
	{
		struct lights_cfg quiet = cfg("auto -level -done -cheer battery");

		s = battery(60, 0, 0);
		lights_line(&s, &quiet, "level volume 10 20", 0);
		lights_line(&s, &quiet, "done", 0);
		lights_line(&s, &quiet, "cheer", 0);
		CHECK(at(&quiet, &s, 0) == BAR(3) && at(&quiet, &s, 300) == BAR(3), "the other parts off: only the level");
	}
}

/* MENU > Side Lights: the row under the cursor plays its part on the lights,
 * in a loop, On or Off, over everything but L2+R2 */
static void previews(void)
{
	struct lights_cfg c = cfg("auto");
	struct lights_state s = battery(60, 0, 0);
	int w;

	/* Charging Bar: filling from none to four, 400 ms a light, again */
	lights_line(&s, &c, "preview bar", 0);
	CHECK(at(&c, &s, 0) == 0 && at(&c, &s, 400) == BAR(1) && at(&c, &s, 800) == BAR(2) &&
	      at(&c, &s, 1200) == BAR(3) && at(&c, &s, 1600) == L_ALL && at(&c, &s, 2000) == 0, "bar preview");
	lights_frame(&c, &s, 2100, &w);
	CHECK(w == 300, "bar preview: wakes at its next step (%d)", w);

	/* Low Battery: one red flash, then two */
	s = battery(60, 0, 0);
	lights_line(&s, &c, "preview low", 0);
	CHECK(at(&c, &s, 0) == L_RED && at(&c, &s, 199) == L_RED && at(&c, &s, 200) == 0 && at(&c, &s, 999) == 0 &&
	      at(&c, &s, 1000) == L_RED && at(&c, &s, 1150) == 0 && at(&c, &s, 1300) == L_RED &&
	      at(&c, &s, 1450) == 0, "low preview");
	lights_line(&s, &c, "preview low", 2000);
	CHECK(at(&c, &s, 2599) == 0 && at(&c, &s, 2600) == L_RED,
	      "low preview: again from 2.6 s, the same part said again not restarting it");

	/* Volume and Brightness: up the eight steps, half a light blinking, then
	 * the bottom red for silence */
	s = battery(60, 0, 0);
	lights_line(&s, &c, "preview level", 0);
	CHECK(at(&c, &s, 0) == G(0) && at(&c, &s, 250) == 0, "level preview: a half, blinking");
	CHECK(at(&c, &s, 500) == BAR(1) && at(&c, &s, 1500) == BAR(2), "level preview: up the steps");
	lights_line(&s, &c, "preview level", 2000);
	CHECK(at(&c, &s, 3500) == L_ALL, "level preview: all four at the top");
	CHECK(at(&c, &s, 4000) == L_RED, "level preview: silence");
	lights_line(&s, &c, "preview level", 4000);
	CHECK(at(&c, &s, 4500) == G(0), "level preview: and again");

	/* Files and Covers: the wave down, the wave up, then Done */
	s = battery(60, 0, 0);
	lights_line(&s, &c, "preview done", 0);
	CHECK(at(&c, &s, 0) == WIN[0] && at(&c, &s, 300) == WIN[3], "files preview: the wave down");
	CHECK(at(&c, &s, 800) == WOUT[0] && at(&c, &s, 1100) == WOUT[3], "files preview: the wave up");
	CHECK(at(&c, &s, 1600) == G(0) && at(&c, &s, 1900) == G(3), "files preview: Done");
	lights_line(&s, &c, "preview done", 2000);
	CHECK(at(&c, &s, 2300) == G(3) && at(&c, &s, 2400) == 0 && at(&c, &s, 2999) == 0, "files preview: a rest");
	CHECK(at(&c, &s, 3000) == WIN[0], "files preview: and again");

	/* Achievements: the sparkle, a rest, again */
	s = battery(60, 0, 0);
	lights_line(&s, &c, "preview cheer", 0);
	CHECK(at(&c, &s, 0) == (G(0) | G(2)) && at(&c, &s, 150) == (G(1) | G(3)) && at(&c, &s, 900) == 0 &&
	      at(&c, &s, 1500) == (G(0) | G(2)), "cheer preview");

	/* A part turned off still previews: the row is there to show it */
	c = cfg("off");
	s = battery(60, 0, 0);
	lights_line(&s, &c, "preview cheer", 0);
	CHECK(at(&c, &s, 0) == (G(0) | G(2)), "a preview with every part off");
	c = cfg("auto");

	/* Battery Level: the level as it is now, still, On or Off */
	s = battery(60, 0, 0);
	lights_line(&s, &c, "preview battery", 0);
	CHECK(at(&c, &s, 0) == BAR(3) && at(&c, &s, 400) == BAR(3) && at(&c, &s, 2000) == BAR(3),
	      "battery preview: the level, still, with Battery Level off");
	lights_frame(&c, &s, 100, &w);
	CHECK(w == 2400, "battery preview: wakes only at its end (%d)", w);
	CHECK(at(&c, &s, 2500) == 0, "battery preview over: dark again, the part being off");
	s = battery(60, 1, 0);
	lights_line(&s, &c, "preview battery", 0);
	CHECK(at(&c, &s, 0) == BAR(3) && at(&c, &s, 400) == BAR(3) && at(&c, &s, 800) == BAR(3),
	      "battery preview on the cable: the level, still, not the bar");
	s = battery(8, 0, 0);
	lights_line(&s, &c, "preview battery", 0);
	CHECK(at(&c, &s, 0) == L_RED && at(&c, &s, 200) == L_RED && at(&c, &s, 1000) == L_RED,
	      "battery preview under 10%%: L2+R2's red, still");
	s = battery(60, 0, 0);
	lights_line(&s, &c, "preview battery", 0);
	lights_line(&s, &c, "preview cheer", 500);
	CHECK(at(&c, &s, 500) == (G(0) | G(2)), "from the battery preview to the next row at once");

	/* Another row: its own, from its start */
	s = battery(60, 0, 0);
	lights_line(&s, &c, "preview bar", 0);
	at(&c, &s, 500);
	lights_line(&s, &c, "preview cheer", 500);
	CHECK(at(&c, &s, 500) == (G(0) | G(2)) && at(&c, &s, 650) == (G(1) | G(3)), "the next row from its start");

	/* Over the bar, a wave and a pattern; the low red hidden under it;
	 * L2+R2 over it */
	s = battery(40, 1, 0);
	lights_line(&s, &c, "move 4200000 0", 0);
	lights_line(&s, &c, "done", 0);
	lights_line(&s, &c, "preview cheer", 0);
	CHECK(at(&c, &s, 0) == (G(0) | G(2)), "the preview over everything");
	s = battery(8, 0, 0);
	lights_line(&s, &c, "preview cheer", 0);
	CHECK(at(&c, &s, 0) == (G(0) | G(2)), "the low red hidden under a preview");
	lights_ask(&s, 100);
	CHECK(at(&c, &s, 100) == L_RED, "L2+R2 over a preview (the level at 8%%: red)");

	/* Its end: 2.5 s past the last line, or "preview off" at once; then
	 * what was there before */
	s = battery(40, 1, 0);
	lights_line(&s, &c, "preview cheer", 0);
	CHECK(at(&c, &s, 2499) == 0, "the preview at 2.5 s less a ms (the sparkle's rest)");
	{
		int b = at(&c, &s, 2500);

		CHECK(s.pv_part == PV_NONE && (b == BAR(1) || b == BAR(2) || b == BAR(3) || b == BAR(4)),
		      "2.5 s with no line: the bar again (%x)", b);
	}
	lights_line(&s, &c, "preview level", 3000);
	lights_line(&s, &c, "preview off", 3100);
	CHECK(s.pv_part == PV_NONE, "preview off ends it at once");

	/* Lines it does not take */
	s = battery(60, 0, 0);
	lights_line(&s, &c, "preview", 0);
	lights_line(&s, &c, "preview shiny", 0);
	lights_line(&s, &c, "preview bar x", 0);
	lights_line(&s, &c, "previewbar", 0);
	CHECK(s.pv_part == PV_NONE && at(&c, &s, 0) == 0, "a preview line it does not know: nothing");
}

static void asked(void)
{
	struct lights_cfg c = cfg("off");
	struct lights_state s = battery(60, 1, 0);

	lights_ask(&s, 0);
	CHECK(at(&c, &s, 0) == BAR(3) && at(&c, &s, 250) == 0 && at(&c, &s, 500) == BAR(3), "asked: shows even when off");
	CHECK(at(&c, &s, 2000) == 0 && s.asked_at < 0, "two seconds");
	CHECK(lights_level_bits(100) == L_ALL && lights_level_bits(74) == BAR(3) && lights_level_bits(25) == BAR(2)
	      && lights_level_bits(10) == BAR(1) && lights_level_bits(9) == L_RED, "the level's lights");

	c = cfg("auto");
	s = battery(80, 0, 0);
	lights_line(&s, &c, "level volume 1 20", 0);
	lights_ask(&s, 0);
	CHECK(at(&c, &s, 0) == L_ALL, "asked: over the patterns");
}

/* "dark on" (ZyperOS's FN switch on Lights Off): nothing shows, not the bar,
 * the level, a pattern, files moving or the low red, until "dark off"; a
 * preview and L2+R2, which are asked for, still do */
static void dark(void)
{
	struct lights_cfg c = cfg("auto battery");
	struct lights_state s = battery(60, 1, 0);
	int w;

	CHECK(at(&c, &s, 0) != 0, "dark: the bar shows before");
	lights_line(&s, &c, "dark on", 0);
	CHECK(s.dark && at(&c, &s, 0) == 0 && at(&c, &s, 400) == 0 && at(&c, &s, 1200) == 0, "dark: no bar");
	lights_frame(&c, &s, 1300, &w);
	CHECK(w == IDLE_MS, "dark: the bar wakes nothing (%d)", w);
	s.plugged = 0;
	CHECK(at(&c, &s, 1400) == 0, "dark: no battery level");
	lights_line(&s, &c, "level volume 10 20", 1500);
	lights_line(&s, &c, "cheer", 1500);
	lights_line(&s, &c, "move 2000000 0", 1500);
	CHECK(at(&c, &s, 1500) == 0 && at(&c, &s, 1650) == 0, "dark: no level, sparkle or wave");
	s = battery(3, 0, 0);
	lights_line(&s, &c, "dark on", 0);
	CHECK(at(&c, &s, 0) == 0 && at(&c, &s, 150) == 0 && at(&c, &s, 300) == 0, "dark: not even the low red");
	lights_line(&s, &c, "preview bar", 500);
	CHECK(at(&c, &s, 900) == BAR(1), "dark: a preview still shows");
	lights_line(&s, &c, "preview off", 1000);
	lights_ask(&s, 1000);
	CHECK(at(&c, &s, 1000) == L_RED, "dark: L2+R2 still flashes the level");
	lights_line(&s, &c, "dark off", 4000);
	CHECK(!s.dark && (at(&c, &s, 4000) & L_RED), "dark off: the low red is back");
	lights_line(&s, &c, "dark maybe", 4100);
	CHECK(!s.dark, "dark: another word changes nothing");
}

/* No wake of zero ms anywhere: the gauge would spin */
static void never_spins(void)
{
	struct lights_cfg c = cfg("auto");
	struct lights_state s = battery(3, 0, 0);
	int w, worst = IDLE_MS;

	for (long t = 0; t < 20000; t += 7) {
		if (t == 3000) lights_line(&s, &c, "done", t);
		if (t == 7000) lights_line(&s, &c, "level volume 3 20", t);
		if (t == 9000) lights_ask(&s, t);
		if (t == 12000) lights_battery(&s, 30, 1, 0, t);
		if (t >= 14000 && t < 17000 && t % 1000 < 7)
			lights_line(&s, &c, t < 15000 ? "move 600000 0" : t < 16000 ? "move 0 24000000" : "move 9000000 9000000", t);
		if (t >= 17000 && t < 19500 && t % 500 < 7) {
			static const char *const PV[] = { "preview bar", "preview low", "preview level", "preview done", "preview cheer" };

			lights_line(&s, &c, PV[(t - 17000) / 500 % 5], t);
		}
		lights_frame(&c, &s, t, &w);
		if (w < worst) worst = w;
		CHECK(w >= 1 && w <= IDLE_MS, "wake in range at %ld (%d)", t, w);
	}
	CHECK(worst >= 1, "the shortest wake is %d ms", worst);

	/* The same with Battery Level on, its preview included */
	c = cfg("auto level done cheer battery");
	s = battery(3, 0, 0);
	worst = IDLE_MS;
	for (long t = 0; t < 22000; t += 7) {
		if (t == 3000) lights_line(&s, &c, "done", t);
		if (t == 5000) lights_battery(&s, 9, 0, 0, t);
		if (t == 6000) lights_battery(&s, 60, 0, 0, t);
		if (t == 7000) lights_line(&s, &c, "level volume 3 20", t);
		if (t == 9000) lights_ask(&s, t);
		if (t == 12000) lights_battery(&s, 30, 1, 0, t);
		if (t == 13000) lights_battery(&s, 30, 0, 0, t);
		if (t >= 14000 && t < 17000 && t % 1000 < 7)
			lights_line(&s, &c, t < 15000 ? "move 600000 0" : "move 0 24000000", t);
		if (t >= 17000 && t < 21000 && t % 500 < 7) {
			static const char *const PV[] = { "preview bar", "preview low", "preview battery", "preview level",
			                                  "preview done", "preview cheer" };

			lights_line(&s, &c, PV[(t - 17000) / 500 % 6], t);
		}
		lights_frame(&c, &s, t, &w);
		if (w < worst) worst = w;
		CHECK(w >= 1 && w <= IDLE_MS, "Battery Level on: wake in range at %ld (%d)", t, w);
	}
	CHECK(worst >= 1, "Battery Level on: the shortest wake is %d ms", worst);
}


/* A board's own facts (/etc/default/gauge), and the Brick's LEDs as a frame */
static void board(void)
{
	static const char brick[] =
		"# the TrimUI Brick\n"
		"BATTERY=/sys/class/power_supply/axp2202-battery/capacity\n"
		"MODE=\"/mnt/SDCARD/.userdata/brick/side-lights\"\n"
		"FRAME_LIGHTS='0-5 6-11 12-17 18-22'\n"
		"FRAME_LEDS=23\n";
	struct lights_map m;
	char v[128], text[FRAME_LEDS_MAX * 7 + 1];
	unsigned long len;

	CHECK(lights_default(brick, "BATTERY", v, sizeof v) && !strcmp(v, "/sys/class/power_supply/axp2202-battery/capacity"),
	      "a plain value: %s", v);
	CHECK(lights_default(brick, "MODE", v, sizeof v) && !strcmp(v, "/mnt/SDCARD/.userdata/brick/side-lights"),
	      "a value in double quotes, without them: %s", v);
	CHECK(lights_default(brick, "FRAME_LIGHTS", v, sizeof v) && !strcmp(v, "0-5 6-11 12-17 18-22"),
	      "a value in single quotes, without them: %s", v);
	CHECK(!lights_default(brick, "FRAME", v, sizeof v) && !v[0], "FRAME is not FRAME_LIGHTS or FRAME_LEDS");
	CHECK(!lights_default("", "BATTERY", v, sizeof v) && !v[0], "no file: no value");

	CHECK(lights_map_parse(&m, "0-5 6-11 12-17 18-22", 23, 40) && m.count == 23 && m.level == 40,
	      "the Brick's four groups over its 23 LEDs");
	CHECK(m.light[0] == 0 && m.light[5] == 0 && m.light[6] == 1 && m.light[17] == 2 && m.light[22] == 3,
	      "each LED its light, bottom to top");
	/* The Smart Pro's (board/smartpro): the centre light at the bottom, then
	 * its two rings of 11 in three runs, both rings together */
	CHECK(lights_map_parse(&m, "0 1-4,12-15 5-8,16-19 9-11,20-22", 23, 40) && m.count == 23,
	      "the Smart Pro's four groups over its 23 LEDs");
	CHECK(m.light[0] == 0 && m.light[1] == 1 && m.light[12] == 1 && m.light[15] == 1 && m.light[8] == 2 &&
	      m.light[16] == 2 && m.light[11] == 3 && m.light[22] == 3,
	      "the centre light alone at the bottom, each ring's runs in both rings");
	{
		int lit = 0;

		for (int i = 0; i < 23; i++)
			lit += m.light[i] != FRAME_NONE;
		CHECK(lit == 23, "every one of the Smart Pro's 23 LEDs in a light: %d", lit);
	}
	/* The Smart Pro S's (board/smartpros): its middle light at the bottom,
	 * then its two rings of 8 in three runs, both rings together, over its
	 * 17 LEDs */
	CHECK(lights_map_parse(&m, "0 1-3,9-11 4-6,12-14 7-8,15-16", 17, 40) && m.count == 17,
	      "the Smart Pro S's four groups over its 17 LEDs");
	CHECK(m.light[0] == 0 && m.light[1] == 1 && m.light[9] == 1 && m.light[11] == 1 && m.light[4] == 2 &&
	      m.light[14] == 2 && m.light[8] == 3 && m.light[16] == 3,
	      "the middle light alone at the bottom, each ring's runs in both rings");
	{
		int lit = 0;

		for (int i = 0; i < 17; i++)
			lit += m.light[i] != FRAME_NONE;
		CHECK(lit == 17, "every one of the Smart Pro S's 17 LEDs in a light: %d", lit);
	}
	CHECK(lights_map_parse(&m, "3 2 1 0", 23, 40) && m.light[3] == 0 && m.light[0] == 3 && m.light[10] == FRAME_NONE,
	      "single LEDs, and the rest of the chain dark");
	CHECK(lights_map_parse(&m, "0,2 4-5,7 9 10", 12, 1) && m.light[2] == 0 && m.light[7] == 1 && m.light[1] == FRAME_NONE,
	      "lists and ranges together");
	CHECK(!lights_map_parse(&m, "0-5 6-11 12-17", 23, 40), "three groups are not four lights");
	CHECK(!lights_map_parse(&m, "0-5 6-11 12-17 18-22 23", 24, 40), "five groups are not four lights");
	CHECK(!lights_map_parse(&m, "0-5 6-11 12-17 18-23", 23, 40), "an LED past the chain");
	CHECK(!lights_map_parse(&m, "0-5 5-11 12-17 18-22", 23, 40), "one LED in two lights");
	CHECK(!lights_map_parse(&m, "0-5 6-11 12-17 22-18", 23, 40), "a range the wrong way round");
	CHECK(!lights_map_parse(&m, "0-5 6-11 12-17 18-22", 23, 0), "no level");
	CHECK(!lights_map_parse(&m, "0-5 6-11 12-17 x", 23, 40) && m.light[0] == FRAME_NONE, "a word that is no LED, all dark");
	CHECK(!lights_map_parse(&m, NULL, 23, 40), "no groups");

	lights_map_parse(&m, "0 1 2 3", 5, 40);
	len = lights_frame_text(&m, 0, NULL, text, sizeof text);
	CHECK(len == 35 && !strcmp(text, "000000 000000 000000 000000 000000\n"), "dark: every word 0: %s", text);
	lights_frame_text(&m, L_RED, NULL, text, sizeof text);
	CHECK(!strcmp(text, "280000 000000 000000 000000 000000\n"), "the red flash: the bottom light red: %s", text);
	lights_frame_text(&m, L_GREEN | (L_GREEN << 2), NULL, text, sizeof text);
	CHECK(!strcmp(text, "002800 000000 002800 000000 000000\n"), "greens at the level, by light: %s", text);
	lights_frame_text(&m, L_RED | L_GREEN, NULL, text, sizeof text);
	CHECK(!strcmp(text, "282800 000000 000000 000000 000000\n"), "red and green together: amber: %s", text);
	lights_frame_text(&m, L_ALL, NULL, text, sizeof text);
	CHECK(!strcmp(text, "002800 002800 002800 002800 000000\n"), "all four: an LED in no light stays dark: %s", text);
	CHECK(!lights_frame_text(&m, L_ALL, NULL, text, 20) && !text[0], "a frame that does not fit: nothing");
}

/* RGB lights at rest (lights.h): MENU > LED Lights' Color, Effect,
 * Brightness and zones on a frame board. The rest colour shows only when
 * the lights have nothing else to say; any part shows over it in its own
 * colours, the LEDs it does not light dark. */
static struct lights_look look_at(const struct lights_cfg *c, struct lights_state *s, long now,
                                  unsigned unlit, int *bits)
{
	struct lights_look l;
	int w;

	*bits = lights_frame(c, s, now, &w);
	lights_look_of(s, unlit, &l);
	return l;
}

static void rest(void)
{
	static const char smartpro[] =
		"FRAME_LIGHTS=\"0 1-4,12-15 5-8,16-19 9-11,20-22\"\n"
		"FRAME_LEVELS=\"20 40 60\"\n"
		"FRAME_ZONES=\"center:0 left:1-11 right:12-22\"\n";
	struct lights_cfg c;
	struct lights_state s;
	struct lights_map m;
	struct lights_look l;
	char v[128], text[FRAME_LEDS_MAX * 7 + 1];
	int bits, w, lit;

	/* The words, and an old line's look: dark at rest, Medium */
	c = cfg("auto level done cheer -battery");
	CHECK(c.rest == REST_OFF && c.glow == GLOW_MEDIUM && !c.unlit[0] && c.bar && c.done,
	      "a line with no rest words: dark at rest, Medium, the parts as they were");
	c = cfg("auto -battery rest=steady rgb=BEF23C glow=high unlit=left,right");
	CHECK(c.rest == REST_STEADY && c.rgb == 0xbef23c && c.glow == GLOW_HIGH && !strcmp(c.unlit, "left,right") &&
	      c.bar && c.low && c.level && c.done && c.cheer && !c.battery,
	      "rest, rgb, glow and unlit read, the parts left as they say");
	c = cfg("auto rest=breathe rgb=ff94c8 glow=low");
	CHECK(c.rest == REST_BREATHE && c.rgb == 0xff94c8 && c.glow == GLOW_LOW, "breathe, lower-case hex, low");
	c = cfg("auto rest=sparkle rgb=12345 glow=dazzling");
	CHECK(c.rest == REST_OFF && c.rgb == 0 && c.glow == GLOW_MEDIUM, "words it does not know: dark, Medium");
	c = cfg("off rest=steady rgb=00ff00");
	CHECK(!c.bar && !c.low && !c.level && c.rest == REST_STEADY && c.rgb == 0x00ff00,
	      "every part off and the rest colour on: they are apart");
	c = cfg("auto -rest=steady");
	CHECK(c.rest == REST_OFF, "a rest word with a minus is no word");

	/* The board: Brightness's three levels and the Smart Pro's zones */
	lights_default(smartpro, "FRAME_LIGHTS", v, sizeof v);
	CHECK(lights_map_parse(&m, v, 23, 40) && m.levels[GLOW_LOW] == 40 && m.levels[GLOW_HIGH] == 40 && m.zones == 0,
	      "no FRAME_LEVELS or FRAME_ZONES: every Brightness the level, no zones");
	lights_default(smartpro, "FRAME_LEVELS", v, sizeof v);
	CHECK(lights_map_levels(&m, v) && m.levels[GLOW_LOW] == 20 && m.levels[GLOW_MEDIUM] == 40 &&
	      m.levels[GLOW_HIGH] == 60, "Low, Medium, High: 20, 40, 60");
	CHECK(!lights_map_levels(&m, "40 20 60") && m.levels[GLOW_LOW] == 20, "levels going down: refused, kept");
	CHECK(!lights_map_levels(&m, "20 40") && !lights_map_levels(&m, "20 40 60 80") &&
	      !lights_map_levels(&m, "0 40 60") && !lights_map_levels(&m, "20 40 300") && !lights_map_levels(&m, NULL),
	      "two, four, a dark one, one past 255, none: refused");
	lights_default(smartpro, "FRAME_ZONES", v, sizeof v);
	CHECK(lights_map_zones(&m, v) && m.zones == 3 && !strcmp(m.zone_word[0], "center") &&
	      !strcmp(m.zone_word[2], "right") && m.zone[0] == 0 && m.zone[1] == 1 && m.zone[11] == 1 &&
	      m.zone[12] == 2 && m.zone[22] == 2, "the Smart Pro's centre light and two rings");
	for (int i = 0, n = 0; i <= 23; i++) {
		if (i == 23) {
			CHECK(n == 23, "every one of its LEDs in a zone: %d", n);
			break;
		}
		n += m.zone[i] != FRAME_NONE;
	}
	CHECK(lights_map_unlit(&m, "left,right") == 6 && lights_map_unlit(&m, "center") == 1 &&
	      lights_map_unlit(&m, "") == 0 && lights_map_unlit(&m, "top,right") == 4,
	      "the setting's words as zone bits, a word the board has not left alone");
	{
		struct lights_map z;

		lights_map_parse(&z, "0 1 2 3", 5, 40);
		CHECK(!lights_map_zones(&z, "a:0 b:0") && z.zones == 0, "one LED in two zones");
		CHECK(!lights_map_zones(&z, "a:0 a:1"), "one word twice");
		CHECK(!lights_map_zones(&z, "a:0-5"), "an LED past the chain");
		CHECK(!lights_map_zones(&z, "a 0"), "a zone with no LEDs");
		CHECK(!lights_map_zones(&z, "a:0 b:1 c:2 d:3 e:4 f:0"), "an LED twice past the first");
		CHECK(lights_map_zones(&z, "") && z.zones == 0, "none: no zones");
	}

	/* At rest: the colour, its brightest channel at the level, on every
	 * LED of a zone that is on */
	lights_map_parse(&m, "0 1 2 3", 5, 40);
	lights_map_levels(&m, "20 40 60");
	lights_map_zones(&m, "a:0-1 b:2-4");
	c = cfg("auto -battery rest=steady rgb=ff8000");
	s = battery(60, 0, 0);
	l = look_at(&c, &s, 0, 0, &bits);
	CHECK(!bits && l.rest && l.rgb == 0xff8000 && l.scale == 1000 && l.glow == GLOW_MEDIUM,
	      "off the cable, nothing to say: the rest colour, steady");
	lights_frame_text(&m, bits, &l, text, sizeof text);
	CHECK(!strcmp(text, "280900 280900 280900 280900 280900\n"), "orange at 40, its green as light: %s", text);
	l.unlit = 2;
	lights_frame_text(&m, bits, &l, text, sizeof text);
	CHECK(!strcmp(text, "280900 280900 000000 000000 000000\n"), "a zone turned off stays dark: %s", text);
	c.glow = GLOW_HIGH;
	l = look_at(&c, &s, 0, 0, &bits);
	lights_frame_text(&m, bits, &l, text, sizeof text);
	CHECK(!strcmp(text, "3c0d00 3c0d00 3c0d00 3c0d00 3c0d00\n"), "High: the brightest channel 60: %s", text);
	/* The colour is the screen's, sRGB: each channel the light its number
	 * stands for, so an LED shows what the screen does. The red accent
	 * (ff7a70) at Medium is 40 8 6, not its numbers' 40 19 18, which paled
	 * it towards white; a grey stays grey, a channel at the brightest stays
	 * the level, and one at 0 dark */
	{
		static const struct { unsigned rgb; const char *want; } light[] = {
			{ 0xff7a70, "280806" }, { 0x74b0ff, "071128" }, { 0xb59bff, "120d28" },
			{ 0xbef23c, "172802" }, { 0x808080, "282828" }, { 0x0000ff, "000028" },
			{ 0x010000, "280000" }, { 0xff0101, "280000" },
		};
		struct lights_look one = l;

		one.glow = GLOW_MEDIUM;
		one.scale = 1000;
		one.unlit = 0;
		for (unsigned i = 0; i < sizeof light / sizeof light[0]; i++) {
			one.rgb = light[i].rgb;
			lights_frame_text(&m, 0, &one, text, sizeof text);
			CHECK(!strncmp(text, light[i].want, 6), "%06x at Medium as light: %.6s, not %s", light[i].rgb,
			      text, light[i].want);
		}
	}
	/* The FN switch's Lights Off ("dark on"): the rest colour goes dark
	 * too, and comes back at "dark off" */
	lights_line(&s, &c, "dark on", 0);
	l = look_at(&c, &s, 0, 0, &bits);
	CHECK(!bits && !l.rest, "dark on: no rest colour either");
	lights_line(&s, &c, "dark off", 0);
	l = look_at(&c, &s, 0, 0, &bits);
	CHECK(!bits && l.rest && l.rgb == 0xff8000, "dark off: the rest colour is back");
	c.glow = GLOW_LOW;
	lights_line(&s, &c, "cheer", 100);
	l = look_at(&c, &s, 100, 0, &bits);
	lights_frame_text(&m, bits, &l, text, sizeof text);
	CHECK(bits && !l.rest && !strcmp(text, "001400 000000 001400 000000 000000\n"),
	      "a sparkle over it, in its own green at Low's 20, the rest dark: %s", text);
	l = look_at(&c, &s, 1100, 0, &bits);
	CHECK(!bits && l.rest, "the sparkle over: the rest colour again");

	/* Anything to say, and no rest colour */
	c = cfg("auto -battery rest=steady rgb=ffffff");
	s = battery(60, 1, 0);
	l = look_at(&c, &s, 0, 0, &bits);
	CHECK(bits && !l.rest, "on the cable: the bar, no rest colour");
	c = cfg("charging -battery rest=steady rgb=ffffff");
	l = look_at(&c, &s, 0, 0, &bits);
	CHECK(bits && !l.rest, "and full: the bar still, no rest colour");
	c = cfg("auto battery rest=steady rgb=ffffff");
	s = battery(60, 0, 0);
	l = look_at(&c, &s, 0, 0, &bits);
	CHECK(bits == BAR(3) && !l.rest, "Battery Level on: the level, no rest colour");
	c = cfg("auto -battery rest=steady rgb=ffffff");
	s = battery(8, 0, 0);
	lit = 0;
	for (long t = 0; t < 6000; t += 100) {
		l = look_at(&c, &s, t, 0, &bits);
		lit += l.rest;
	}
	CHECK(!lit, "under 10%% off the cable: dark between the red flashes, never the rest colour");
	c = cfg("auto -low -battery rest=steady rgb=ffffff");
	l = look_at(&c, &s, 0, 0, &bits);
	CHECK(!bits && l.rest, "with Low Battery off, the rest colour at 8%% too");
	c = cfg("auto -battery rest=steady rgb=ffffff");
	s = battery(60, 0, 0);
	lights_line(&s, &c, "level volume 10 20", 0);
	CHECK(!look_at(&c, &s, 0, 0, &bits).rest && look_at(&c, &s, 1600, 0, &bits).rest,
	      "the volume's level, then the rest colour after its hold");
	lights_line(&s, &c, "move 2000000 0", 2000);
	CHECK(!look_at(&c, &s, 2000, 0, &bits).rest && look_at(&c, &s, 3600, 0, &bits).rest,
	      "files moving, then the rest colour once they stop");
	lights_ask(&s, 4000);
	CHECK(!look_at(&c, &s, 4300, 0, &bits).rest, "L2+R2's dark half: still no rest colour");
	CHECK(look_at(&c, &s, 6100, 0, &bits).rest, "L2+R2 over: the rest colour");
	lights_line(&s, &c, "preview bar", 7000);
	CHECK(!look_at(&c, &s, 7000, 0, &bits).rest, "a part's preview: no rest colour");

	/* Breathe: dim to bright and back over BREATHE_MS, from when it began */
	c = cfg("auto -battery rest=breathe rgb=00ff00");
	s = battery(60, 0, 0);
	l = look_at(&c, &s, 500, 0, &bits);
	CHECK(l.rest && l.scale == 60, "a breath starts dim: %d", l.scale);
	CHECK(look_at(&c, &s, 500 + BREATHE_MS / 2, 0, &bits).scale == 1000, "bright at its middle");
	CHECK(look_at(&c, &s, 500 + BREATHE_MS, 0, &bits).scale == 60, "and dim again");
	lights_frame(&c, &s, 600, &w);
	CHECK(w >= 1 && w <= BREATHE_STEP_MS, "breathing wakes for each step: %d", w);
	c = cfg("auto -battery rest=steady rgb=00ff00");
	lights_frame(&c, &s, 700, &w);
	CHECK(w == IDLE_MS, "steady sleeps: %d", w);
	c = cfg("auto -battery");
	l = look_at(&c, &s, 800, 0, &bits);
	CHECK(!l.rest && !bits, "Off: dark at rest, as before");

	/* The rest look's preview, over everything but L2+R2 */
	s = battery(3, 1, 0);
	lights_line(&s, &c, "preview rest 74B0FF breathe high", 0);
	l = look_at(&c, &s, 0, 0, &bits);
	CHECK(!bits && l.rest && l.rgb == 0x74b0ff && l.glow == GLOW_HIGH && l.scale == 60,
	      "the preview's colour, Breathe and High, over the charging bar");
	lights_line(&s, &c, "preview rest 74B0FF off low", 100);
	l = look_at(&c, &s, 100, 0, &bits);
	CHECK(!bits && !l.rest && l.glow == GLOW_LOW, "the preview of Off: dark, at Low");
	lights_line(&s, &c, "preview rest nothex steady low", 200);
	CHECK(s.pv_rest == REST_OFF, "a preview line that is not a colour is left alone");
	CHECK(look_at(&c, &s, 100 + PREVIEW_HOLD_MS, 0, &bits).glow == GLOW_MEDIUM && bits,
	      "the preview held 2.5 s past its last line, then the bar at the setting's Brightness");
	lights_line(&s, &c, "preview rest 74B0FF steady medium", 5000);
	lights_line(&s, &c, "preview off", 5100);
	CHECK(!look_at(&c, &s, 5100, 0, &bits).rest, "preview off: the bar again");
}

/* One light, red or green and never dark: the R36S's (lights.h, lights_one).
 * L_RED is red, 0 green. */
static int one(const struct lights_cfg *c, struct lights_state *s, long now)
{
	int w;

	return lights_one(c, s, now, &w);
}

static struct lights_cfg one_cfg(const char *text)
{
	struct lights_cfg c = cfg(text);

	lights_one_parts(&c);
	return c;
}

static void one_light(void)
{
	struct lights_cfg c = one_cfg("auto battery level");
	struct lights_state s = battery(60, 0, 0);
	int w;

	CHECK(c.level == 0 && c.battery == 0 && c.bar && c.low && c.done && c.cheer,
	      "one light: no Battery Level, no Volume and Brightness, whatever the line says");
	CHECK(one(&c, &s, 0) == 0, "off the cable with battery: green");
	lights_one(&c, &s, 0, &w);
	CHECK(w == IDLE_MS, "and nothing to wake for (%d)", w);
	c = one_cfg("charging battery");
	s = battery(5, 0, 0);
	CHECK(one(&c, &s, 0) == 0 && one(&c, &s, 2000) == 0,
	      "Battery Level's steady red under 10%%, Low Battery off, is not one of its parts");
	c = one_cfg("auto battery level");

	/* The charging: red while it charges, green full or held */
	s = battery(40, 1, 0);
	CHECK(one(&c, &s, 0) == L_RED && one(&c, &s, 999) == L_RED, "on the cable, charging: red, still");
	s = battery(100, 1, 0);
	CHECK(one(&c, &s, 0) == 0, "full: green");
	s = battery(80, 1, 1);
	CHECK(one(&c, &s, 0) == 0, "held at the charge limit: green");
	c = one_cfg("low");
	s = battery(40, 1, 0);
	CHECK(one(&c, &s, 0) == 0, "Charging Bar off: green on the cable");

	/* The low battery: the four's red flash, the same times */
	c = one_cfg("auto");
	s = battery(8, 0, 0);
	CHECK(one(&c, &s, 0) == L_RED && one(&c, &s, 199) == L_RED && one(&c, &s, 200) == 0 &&
	      one(&c, &s, 4999) == 0 && one(&c, &s, 5000) == L_RED, "under 10%%: red 200 ms every 5 s");
	s = battery(3, 0, 0);
	CHECK(one(&c, &s, 0) == L_RED && one(&c, &s, 150) == 0 && one(&c, &s, 300) == L_RED &&
	      one(&c, &s, 450) == 0 && one(&c, &s, 2000) == L_RED, "under 5%%: twice every 2 s");
	for (long t = 0; t < 6000; t += 50)
		CHECK(one(&c, &s, t) == ((at(&c, &s, t) & L_RED) ? L_RED : 0), "the same flash as the four's at %ld", t);
	c = one_cfg("charging");
	s = battery(8, 0, 0);
	CHECK(one(&c, &s, 0) == 0, "Low Battery off: green");

	/* Done: red as the climb reaches the top, twice; the sparkle in turn */
	c = one_cfg("auto");
	s = battery(60, 0, 0);
	lights_line(&s, &c, "done", 1000);
	for (int k = 0; k < 8; k++)
		CHECK(one(&c, &s, 1000 + k * 100) == (k % 4 == 3 ? L_RED : 0), "done: step %d", k);
	CHECK(one(&c, &s, 1800) == 0 && s.ev == LE_NONE, "0.8 s, then green");
	lights_line(&s, &c, "cheer", 2000);
	for (int k = 0; k < 6; k++)
		CHECK(one(&c, &s, 2000 + k * 150) == (k % 2 ? 0 : L_RED), "cheer: step %d red and green in turn", k);
	CHECK(one(&c, &s, 2900) == 0, "0.9 s, then green");
	lights_line(&s, &c, "done", 3000);
	lights_line(&s, &c, "level volume 0 20", 3050);
	CHECK(s.ev == LE_DONE && one(&c, &s, 3300) == L_RED, "a level line does not cut Done short");

	/* Files moving: red as each run of the wave fills, green as it empties */
	s = battery(60, 0, 0);
	lights_line(&s, &c, "move 5000000 0", 0);
	for (int k = 0; k < 16; k++)
		CHECK(one(&c, &s, k * 100) == (k % 8 < 4 ? L_RED : 0), "files coming in: step %d", k);
	lights_line(&s, &c, "move 0 0", 1600);
	CHECK(one(&c, &s, 1600) == 0, "stopped: green");
	s = battery(40, 1, 0);
	lights_line(&s, &c, "move 0 500000", 0);
	CHECK(one(&c, &s, 0) == L_RED && one(&c, &s, 800) == 0, "over the charging red, files going out, 200 ms a step");

	/* MENU > Side Lights' previews of its four, over the low red */
	s = battery(3, 0, 0);
	lights_line(&s, &c, "preview bar", 0);
	CHECK(one(&c, &s, 0) == L_RED && one(&c, &s, 1599) == L_RED && one(&c, &s, 1600) == 0,
	      "the bar: four steps red, full green");
	lights_line(&s, &c, "preview low", 2000);
	CHECK(one(&c, &s, 2000) == L_RED && one(&c, &s, 2200) == 0 && one(&c, &s, 3000) == L_RED,
	      "low: the flash, then the two");
	lights_line(&s, &c, "preview done", 4000);
	CHECK(one(&c, &s, 4000) == L_RED && one(&c, &s, 4400) == 0 && one(&c, &s, 5900) == L_RED &&
	      one(&c, &s, 6500) == 0, "done: the wave down and up, then the climb's top");
	lights_line(&s, &c, "preview cheer", 7000);
	CHECK(one(&c, &s, 7000) == L_RED && one(&c, &s, 7150) == 0, "cheer: red and green in turn");
	lights_line(&s, &c, "preview off", 7200);
	CHECK(one(&c, &s, 8000) == L_RED && one(&c, &s, 8150) == 0, "off: the low red again (3%%, twice every 2 s)");

	/* L2+R2 is not offered on one light: nothing, and never left set */
	s = battery(60, 0, 0);
	lights_ask(&s, 0);
	CHECK(one(&c, &s, 0) == 0 && s.asked_at == -1, "asked: nothing on one light");

	/* Never a wake of 0 ms */
	s = battery(3, 1, 0);
	lights_line(&s, &c, "move 1 1", 0);
	lights_line(&s, &c, "cheer", 0);
	for (long t = 0; t < 5000; t += 7) {
		lights_one(&c, &s, t, &w);
		CHECK(w >= 1, "one light: a wake of %d ms at %ld", w, t);
	}
}

int main(void)
{
	parse();
	board();
	charging_bar();
	low_battery();
	level();
	events();
	moving();
	battery_level();
	previews();
	asked();
	dark();
	never_spins();
	one_light();
	rest();
	printf("gauge-check: %d checks, %d failed\n", checks, fails);
	return fails != 0;
}
