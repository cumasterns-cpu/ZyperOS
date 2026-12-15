/* SPDX-License-Identifier: GPL-3.0-only */
/* Developer Tools' rules (src/devtools.h), on a clock the check moves by
 * hand.
 *
 *     make check-devtools
 *
 * The button test: every key each handheld sends is taken, its downs, ups
 * and repeats with their times, and none of them ends the test but B held
 * for five seconds; a short B is tested as any key; nothing pressed or
 * pushed for ten seconds ends it, and B held is not nothing. The engine
 * under the test, every handheld's: MENU's chords and the battery's fire
 * nothing. The groups and their pages: every page in one group, a group with
 * no page no tab. What A does on each page: a write always asks first, and
 * no page in the table writes without its question.
 *
 * The GPIO tables, every handheld's: each line once, in its group, its pin
 * and its number agreeing, a key's button one the handheld sends; and the
 * kernel's list of GPIOs read as it writes it, on the RK3326's 7.1 kernel
 * and the Brick's 4.9.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/design.h"
#include "../src/devtools.h"
#include "../src/inengine.h"
#include "../src/inmodel.h"
#include "../src/menubutton.h"

static int failures;

#define CHECK(cond, ...)                                                      \
	do {                                                                      \
		if (!(cond)) {                                                        \
			printf("  FAIL: ");                                               \
			printf(__VA_ARGS__);                                              \
			printf("\n        at %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
			failures++;                                                       \
		}                                                                     \
	} while (0)

/* ---- the button test -------------------------------------------------------- */

/* A press of `code` (button `b`) at *t, held `ms`, through the test */
static void tap(dt_capture *c, int code, in_button b, unsigned *t, unsigned ms)
{
	devtools_cap_key(c, code, b, 1, *t);
	CHECK(devtools_cap_step(c, *t) == DT_CAP_ON, "a press of 0x%x ended the test", code);
	*t += ms;
	devtools_cap_key(c, code, b, 0, *t);
	CHECK(devtools_cap_step(c, *t) == DT_CAP_ON, "a let-go of 0x%x ended the test", code);
	*t += 50;
}

static void check_every_key(const device_profile *p)
{
	dt_capture c;
	unsigned t = 5000;
	int i, events;

	memset(&c, 0, sizeof c);
	devtools_cap_start(&c, t);
	for (i = 0; i < p->input.n_keys; i++) {
		const dev_code *k = &p->input.keys[i];

		tap(&c, k->code, k->b, &t, 120);
		CHECK(c.log[0].code == k->code && c.log[0].kind == DT_EV_UP && c.log[0].ms == 120,
		      "%s: %s's let-go is logged with how long it was held", p->id, in_info_of(k->b)->name);
		CHECK(c.log[1].code == k->code && c.log[1].kind == DT_EV_DOWN,
		      "%s: %s's press is logged", p->id, in_info_of(k->b)->name);
		CHECK(c.on, "%s: %s ended the test", p->id, in_info_of(k->b)->name);
	}
	events = c.events;
	CHECK(events == 2 * p->input.n_keys, "%s: %d events for %d keys", p->id, events, p->input.n_keys);
	/* Hotkey chords: MENU held under another key, both taken as keys */
	{
		int menu = dev_code_of(&p->input, IN_MENU), x = dev_code_of(&p->input, IN_X);

		devtools_cap_key(&c, menu, IN_MENU, 1, t);
		devtools_cap_key(&c, x, IN_X, 1, t + 40);
		devtools_cap_key(&c, x, IN_X, 0, t + 200);
		devtools_cap_key(&c, menu, IN_MENU, 0, t + 260);
		CHECK(devtools_cap_step(&c, t + 300) == DT_CAP_ON && c.events == events + 4,
		      "%s: MENU and X together are four events and no end", p->id);
		CHECK(c.log[0].code == menu && c.log[0].ms == 260, "%s: MENU's hold through a chord", p->id);
		t += 300;
	}
	/* A repeat: its gap since the last */
	{
		int up = dev_code_of(&p->input, IN_UP);

		devtools_cap_key(&c, up, IN_UP, 1, t);
		devtools_cap_key(&c, up, IN_UP, 2, t + 300);
		devtools_cap_key(&c, up, IN_UP, 2, t + 333);
		CHECK(c.log[0].kind == DT_EV_REPEAT && c.log[0].ms == 33 && c.log[1].ms == 300,
		      "%s: a repeat says the time since the last", p->id);
		devtools_cap_key(&c, up, IN_UP, 0, t + 400);
		CHECK(c.log[0].kind == DT_EV_UP && c.log[0].ms == 400, "%s: held 400 ms in all", p->id);
	}
	CHECK(c.nlog <= DT_LOG, "the log keeps at most DT_LOG");
	/* The A that started the test, let go after it started: no event */
	{
		const int a = dev_code_of(&p->input, IN_ACCEPT);

		events = c.events;
		devtools_cap_start(&c, t);
		devtools_cap_key(&c, a, IN_ACCEPT, 2, t + 30);
		devtools_cap_key(&c, a, IN_ACCEPT, 0, t + 60);
		CHECK(c.events == 0 && c.nlog == 0 && c.last == t + 60,
		      "%s: A's let-go from before the test is input and no event", p->id);
	}
}

static void check_b(void)
{
	dt_capture c;
	unsigned t = 1000;
	const int b = 0x131;

	printf("  the way out:\n");
	CHECK(DS_MS_HOLD_TEST_END == 5000 && DS_MS_HOLD_TEST_IDLE == 10000,
	      "B's hold is five seconds and the idle ten");
	memset(&c, 0, sizeof c);
	devtools_cap_start(&c, t);
	/* A short B: tested, logged, and the test goes on */
	tap(&c, b, IN_BACK, &t, 300);
	CHECK(c.on && c.log[0].code == b && c.log[1].code == b, "a short B is tested as any key");
	CHECK(devtools_cap_ring(&c, t) == 0.0f, "no ring with B up");
	/* B held 4.9 s: no end, the ring nearly full */
	devtools_cap_key(&c, b, IN_BACK, 1, t);
	CHECK(devtools_cap_step(&c, t + 4900) == DT_CAP_ON, "B held 4.9 s ended it");
	CHECK(devtools_cap_ring(&c, t + 2500) > 0.49f && devtools_cap_ring(&c, t + 2500) < 0.51f,
	      "the ring half full at 2.5 s");
	/* ...let go: no end, the ring gone */
	devtools_cap_key(&c, b, IN_BACK, 0, t + 4900);
	CHECK(devtools_cap_step(&c, t + 4950) == DT_CAP_ON && devtools_cap_ring(&c, t + 4950) == 0.0f,
	      "B let go at 4.9 s: no end, no ring");
	t += 5000;
	/* B held across the idle's ten seconds still ends at five, by B */
	devtools_cap_key(&c, b, IN_BACK, 1, t);
	CHECK(devtools_cap_step(&c, t + 4999) == DT_CAP_ON, "ended before five seconds");
	CHECK(devtools_cap_step(&c, t + 5000) == DT_CAP_END_HOLD && !c.on && c.ended == DT_CAP_END_HOLD,
	      "B held five seconds ends it");
	CHECK(devtools_cap_step(&c, t + 6000) == DT_CAP_ON, "an ended test ends once");
	/* Other keys under B do not stop its hold */
	t += 10000;
	devtools_cap_start(&c, t);
	devtools_cap_key(&c, b, IN_BACK, 1, t);
	devtools_cap_key(&c, 0x130, IN_ACCEPT, 1, t + 1000);
	devtools_cap_key(&c, 0x130, IN_ACCEPT, 0, t + 2000);
	CHECK(devtools_cap_step(&c, t + 5000) == DT_CAP_END_HOLD, "A pressed under B: B's hold still ends it");
}

static void check_idle(void)
{
	dt_capture c;
	unsigned t = 1000;

	printf("  the idle:\n");
	memset(&c, 0, sizeof c);
	devtools_cap_start(&c, t);
	CHECK(devtools_cap_step(&c, t + 9999) == DT_CAP_ON, "ended before ten seconds of nothing");
	CHECK(devtools_cap_step(&c, t + 10000) == DT_CAP_END_IDLE && c.ended == DT_CAP_END_IDLE,
	      "ten seconds of nothing ends it");
	/* A press starts the ten seconds again; a push of a stick too */
	devtools_cap_start(&c, t);
	devtools_cap_key(&c, 0x13a, IN_SELECT, 1, t + 8000);
	devtools_cap_key(&c, 0x13a, IN_SELECT, 0, t + 8100);
	CHECK(devtools_cap_step(&c, t + 17000) == DT_CAP_ON, "a press starts the idle's ten seconds again");
	devtools_cap_push(&c, t + 17000);
	CHECK(devtools_cap_step(&c, t + 26999) == DT_CAP_ON, "a stick's push starts them again");
	CHECK(devtools_cap_step(&c, t + 27000) == DT_CAP_END_IDLE, "ten seconds after the push it ends");
	/* B held is a hold under way, not nothing: B's five seconds end it */
	devtools_cap_start(&c, t);
	devtools_cap_key(&c, 0x131, IN_BACK, 1, t + 9000);
	CHECK(devtools_cap_step(&c, t + 13000) == DT_CAP_ON, "B held past the idle's ten seconds ended it as idle");
	CHECK(devtools_cap_step(&c, t + 14000) == DT_CAP_END_HOLD, "...and B's own five end it");
	/* What the last one was is kept for the next start's row */
	devtools_cap_start(&c, t + 20000);
	CHECK(c.ended == DT_CAP_END_HOLD && c.events == 0 && c.nlog == 0,
	      "a new test starts empty and keeps how the last ended");
	/* Another key held is a hand on the handheld too (a repeat being
	 * timed): no idle under it, and the ten seconds from its let-go */
	devtools_cap_start(&c, t);
	devtools_cap_key(&c, 0x220, IN_UP, 1, t + 1000);
	CHECK(devtools_cap_step(&c, t + 20000) == DT_CAP_ON, "a key held past ten seconds ended the test as idle");
	devtools_cap_key(&c, 0x220, IN_UP, 0, t + 20000);
	CHECK(devtools_cap_step(&c, t + 29999) == DT_CAP_ON, "ended before ten seconds after the let-go");
	CHECK(devtools_cap_step(&c, t + 30000) == DT_CAP_END_IDLE, "ten seconds after the let-go it ends");
	/* An event stamped a moment after the step's clock (the poll that
	 * read it ran past a millisecond) is input of now, not ten seconds
	 * ago: `now - last` came round to four billion and ended the test as
	 * idle, at once on a stick that moved (the R36S, 1.1.2-rc.2) */
	devtools_cap_start(&c, t);
	devtools_cap_key(&c, 0x220, IN_UP, 1, t + 3000);
	devtools_cap_key(&c, 0x220, IN_UP, 0, t + 3002);
	CHECK(devtools_cap_step(&c, t + 3001) == DT_CAP_ON, "a let-go stamped after the step's clock ended it as idle");
	devtools_cap_push(&c, t + 4005);
	CHECK(devtools_cap_step(&c, t + 4000) == DT_CAP_ON, "a stick's push stamped after the step's clock ended it");
	CHECK(devtools_cap_step(&c, t + 14004) == DT_CAP_ON && devtools_cap_step(&c, t + 14005) == DT_CAP_END_IDLE,
	      "ten seconds after that push it ends, not before");
}

/* ---- the engine under the test (ie_capture) ---------------------------------------- */

static struct { int presses, sets, battery; bool held[IN_COUNT]; } g_sink;

static void s_set(void *c, in_button b, bool down) { (void)c; (void)b; if (down) g_sink.sets++; }
static void s_hold(void *c, in_button b, bool down) { (void)c; (void)b; (void)down; }
static void s_press(void *c, in_button b) { (void)c; (void)b; g_sink.presses++; }
static void s_hand(void *c, in_button b, bool down) { (void)c; g_sink.held[b] = down; }
/* MENU's chords take every button, as the launcher's take X, Y, START... */
static bool take_all(in_button b) { (void)b; return true; }
static void battery(void) { g_sink.battery++; }

/* MENU and X together, then L2 and R2 together, on `p`'s keys: what fired */
static void chords(const device_profile *p, bool capture, in_button *due)
{
	const ie_sink s = { NULL, s_set, s_hold, s_press, s_hand };
	const int menu = dev_code_of(&p->input, IN_MENU), x = dev_code_of(&p->input, IN_X);
	const int l2 = dev_code_of(&p->input, IN_L2), r2 = dev_code_of(&p->input, IN_R2);
	inengine e;

	memset(&e, 0, sizeof e);
	memset(&g_sink, 0, sizeof g_sink);
	e.take = take_all;
	e.battery = battery;
	ie_init(&e, p);
	ie_capture(&e, capture);
	ie_key(&e, &s, menu, 1);
	ie_key(&e, &s, x, 1);
	CHECK(g_sink.held[IN_MENU] && g_sink.held[IN_X], "%s: MENU and X held are both lit", p->id);
	ie_key(&e, &s, x, 0);
	ie_key(&e, &s, menu, 0);
	*due = ie_due(&e);
	ie_key(&e, &s, l2, 1);
	ie_key(&e, &s, r2, 1);
	CHECK(g_sink.held[IN_L2] && g_sink.held[IN_R2], "%s: L2 and R2 held are both lit", p->id);
	ie_key(&e, &s, l2, 0);
	ie_key(&e, &s, r2, 0);
}

/* MENU's stand-in (src/menubutton.h) under the test: SELECT held past its
 * hold, R3 or L3 pressed, each lights itself and not MENU; without the
 * test each is MENU (the check's own premise). `as` IN_SELECT, IN_R3 or
 * IN_L3 */
static void stand_in(const device_profile *p, in_button as, bool capture, bool *menu, bool *self)
{
	const ie_sink s = { NULL, s_set, s_hold, s_press, s_hand };
	const int code = dev_code_of(&p->input, as);
	inengine e;

	memset(&e, 0, sizeof e);
	memset(&g_sink, 0, sizeof g_sink);
	e.take = take_all;
	e.battery = battery;
	ie_init(&e, p);
	ie_menu_as(&e, &s, as);
	ie_capture(&e, capture);
	ie_tick(&e, &s, 1000);
	ie_key(&e, &s, code, 1);
	ie_tick(&e, &s, 1000 + MB_HOLD_MS + 50);
	*menu = g_sink.held[IN_MENU];
	*self = g_sink.held[as];
	ie_key(&e, &s, code, 0);
}

static void check_engine(void)
{
	int i;

	printf("  under the test, no chord fires (ie_capture):\n");
	for (i = 0; plat_profile_at(i); i++) {
		const device_profile *p = plat_profile_at(i);
		in_button due;

		if (!strcmp(p->id, "desktop")) continue;
		/* A handheld with no MENU key (the R36H) has MENU's stand-in alone,
		 * below */
		if (dev_code_of(&p->input, IN_MENU) < 0) goto stand_ins;
		chords(p, false, &due);
		CHECK(due == IN_X, "%s: without the test MENU+X is MENU's chord (the check's own premise)", p->id);
		CHECK(g_sink.battery == (p->chords.battery_chord ? 1 : 0), "%s: without the test L2+R2 is the battery's",
		      p->id);
		chords(p, true, &due);
		CHECK(due == IN_NONE, "%s: under the test MENU+X fired a chord", p->id);
		CHECK(g_sink.battery == 0, "%s: under the test L2+R2 showed the battery", p->id);
stand_ins:
		{
			static const in_button AS[] = { IN_SELECT, IN_R3, IN_L3 };
			size_t k;

			for (k = 0; k < sizeof AS / sizeof AS[0]; k++) {
				bool menu, self;

				if (dev_code_of(&p->input, AS[k]) < 0) continue;
				stand_in(p, AS[k], false, &menu, &self);
				/* SELECT's hand stays on SELECT as its hold turns MENU;
				 * a stick's press is MENU's alone */
				CHECK(menu && (AS[k] == IN_SELECT || !self),
				      "%s: without the test %s as MENU's stand-in is MENU (the premise)", p->id,
				      AS[k] == IN_SELECT ? "SELECT held" : AS[k] == IN_R3 ? "R3" : "L3");
				stand_in(p, AS[k], true, &menu, &self);
				CHECK(!menu && self, "%s: under the test %s lit MENU, not itself", p->id,
				      AS[k] == IN_SELECT ? "SELECT held" : AS[k] == IN_R3 ? "R3" : "L3");
			}
		}
	}
}

/* ---- the groups, the pages, and what A does ---------------------------------------- */

/* What the pages read, from the kernel's own text */
static void check_reads(void)
{
	int f[8], n;
	long t, av, ca, rss;
	char name[24];

	printf("  what the pages read:\n");
	n = devtools_freqs("408000 600000 816000 1008000 1200000 1296000 \n", 1000, f, 8);
	CHECK(n == 6 && f[0] == 408 && f[5] == 1296, "cpufreq's kHz list as MHz (%d steps)", n);
	n = devtools_freqs("200000000 300000000 400000000 480000000", 1000000, f, 8);
	CHECK(n == 4 && f[0] == 200 && f[3] == 480, "devfreq's Hz list as MHz");
	n = devtools_freqs("1 2 3 4 5 6 7 8 9 10", 1, f, 8);
	CHECK(n == 8, "a list longer than the room stops at it");
	CHECK(devtools_freqs("", 1000, f, 8) == 0, "an empty list has no steps");
	CHECK(devtools_meminfo("MemTotal:        1013540 kB\nMemFree:          402112 kB\n"
	                       "MemAvailable:     611204 kB\nBuffers: 1 kB\nCached:           187440 kB\n"
	                       "SwapCached: 0 kB\n", &t, &av, &ca) &&
	      t == 1013540 && av == 611204 && ca == 187440,
	      "meminfo's total, available and cached (not SwapCached)");
	CHECK(devtools_meminfo("MemTotal: 2048 kB\nMemFree: 1024 kB\n", &t, &av, &ca) && av == 1024,
	      "an old kernel's free as available");
	CHECK(!devtools_meminfo("nothing\n", &t, &av, &ca), "no total, no reading");
	CHECK(devtools_proc_status("Name:\tzyperos\nState:\tS\nVmRSS:\t   61240 kB\n", name, sizeof name, &rss) &&
	      !strcmp(name, "zyperos") && rss == 61240, "a process's name and memory");
	CHECK(devtools_proc_status("Name:\tkworker/0:1\nState:\tI\n", name, sizeof name, &rss) && rss == 0,
	      "a kernel thread holds none");
	CHECK(!devtools_proc_status("State:\tS\nXName:\tx\n", name, sizeof name, &rss), "no Name line, no process");
	CHECK(devtools_long("-412000\n", &t) && t == -412000, "a current out of the battery");
	CHECK(!devtools_long("", &t) && !devtools_long(NULL, &t), "no number, none read");
	CHECK(devtools_contrast(0x000000, 0xffffff) == 2100 && devtools_contrast(0xffffff, 0x000000) == 2100,
	      "black on white is 21:1 either way");
	CHECK(devtools_contrast(0x777777, 0x777777) == 100, "a color on itself is 1:1");
	CHECK(devtools_contrast(0x767676, 0xffffff) >= 450, "#767676 on white passes 4.5:1 (%d)",
	      devtools_contrast(0x767676, 0xffffff));
}

/* A file of `n` bytes: lines "line NNNN\n" of ten bytes, the last cut to
 * fit; its path */
static const char *file_of(size_t n)
{
	static char path[64];
	FILE *f;
	size_t i;

	snprintf(path, sizeof path, "/tmp/devtools-check-%d.txt", (int)getpid());
	if (!(f = fopen(path, "w"))) return path;
	for (i = 0; i < n; i++) {
		const size_t at = i % 10;
		char line[16];

		snprintf(line, sizeof line, "line %04d\n", (int)(i / 10 % 10000));
		fputc(line[at], f);
	}
	fclose(f);
	return path;
}

/* Logs' reads: a file's tail and the Restart text, into buffers exactly as
 * big as they say (malloc'd, so an address sanitizer sees one byte past) */
static void check_tail(void)
{
	enum { CAP = 64 };
	char *buf = malloc(CAP), *one = malloc(1);
	const size_t sizes[] = { 0, 9, 10, CAP - 2, CAP - 1, CAP, CAP + 1, 10 * CAP, 1000 * CAP };
	size_t k;
	long n;

	printf("  Logs' reads, bounded by their buffers:\n");
	if (!buf || !one) {
		CHECK(0, "no memory for the buffers");
		return;
	}
	for (k = 0; k < sizeof sizes / sizeof sizes[0]; k++) {
		const char *path = file_of(sizes[k]);
		char whole[16];

		memset(buf, 'x', CAP);
		n = devtools_tail(path, buf, CAP);
		CHECK(n >= 0 && (size_t)n <= CAP - 1 && buf[n] == '\0' && strlen(buf) == (size_t)n,
		      "a file of %d bytes: %ld read, ended inside the %d", (int)sizes[k], n, CAP);
		if (sizes[k] <= CAP - 1)
			CHECK((size_t)n == sizes[k], "a file of %d bytes fits whole (%ld)", (int)sizes[k], n);
		else {
			/* the tail from a line's start, and the file's very end */
			CHECK(n == 0 || !strncmp(buf, "line ", 5), "a file of %d bytes: cut at a line's start (\"%.10s\")",
			      (int)sizes[k], buf);
			snprintf(whole, sizeof whole, "line %04d\n", (int)((sizes[k] - 1) / 10 % 10000));
			CHECK(sizes[k] % 10 != 0 || (n >= 10 && !strcmp(buf + n - 10, whole)),
			      "a file of %d bytes: its last line last", (int)sizes[k]);
		}
		memset(buf, 'x', CAP);
		n = (long)devtools_restart_text("L1-W", path, buf, CAP);
		CHECK((size_t)n <= CAP - 1 && buf[n] == '\0' && !strncmp(buf, "code L1-W\n", 10),
		      "Restart's text over a summary of %d bytes: its code first, %ld in %d", (int)sizes[k], n, CAP);
		unlink(path);
	}
	memset(buf, 'x', CAP);
	CHECK(devtools_tail("/nonexistent/devtools-check", buf, CAP) == -1 && buf[0] == '\0',
	      "a file that is not there: -1 and nothing");
	one[0] = 'x';
	CHECK(devtools_tail(file_of(100), one, 0) == 0 && one[0] == 'x', "no room: nothing read, nothing written");
	CHECK(devtools_restart_text("L1-W", file_of(100), one, 1) == 0 && one[0] == '\0',
	      "one byte of room: the text is only its end");
	memset(buf, 'x', CAP);
	n = (long)devtools_restart_text("a code longer than the whole of the room it is given here, and then some",
	                                file_of(100), buf, 16);
	CHECK(n == 15 && buf[15] == '\0' && buf[16] == 'x', "a header longer than the room is cut to it (%ld)", n);
	unlink(file_of(0));
	free(buf);
	free(one);
}

static void check_pages(void)
{
	dt_group groups[DT_GROUPS];
	dt_page pages[DT_PAGES];
	int seen[DT_PAGES] = { 0 }, n, g, i, k, nacts;
	const dt_act *acts = devtools_acts(&nacts);

	printf("  the groups and their pages:\n");
	n = devtools_groups(groups);
	CHECK(n >= 1, "no group has a page");
	for (g = 0; g < n; g++) {
		k = devtools_group_pages(groups[g], pages);
		CHECK(k > 0, "%s is a tab with no page", devtools_group_name(groups[g]));
		for (i = 0; i < k; i++) {
			seen[pages[i]]++;
			CHECK(devtools_page_group(pages[i]) == groups[g], "%s in the wrong group",
			      devtools_page_name(pages[i]));
		}
	}
	for (i = 0; i < DT_PAGES; i++) {
		int a, as = 0;

		CHECK(seen[i] == 1, "%s is in %d groups", devtools_page_name((dt_page)i), seen[i]);
		CHECK(devtools_page_name((dt_page)i)[0] && devtools_page_id((dt_page)i)[0], "page %d has no name", i);
		for (a = 0; a < nacts; a++)
			if (acts[a].page == (dt_page)i) as++;
		CHECK(as == 1, "%s's A is stated %d times", devtools_page_name((dt_page)i), as);
	}
	printf("  nothing changes without A asking first:\n");
	for (i = 0; i < nacts; i++) {
		CHECK(acts[i].what && acts[i].what[0], "an A with no words");
		if (acts[i].kind == DT_ACT_WRITE)
			CHECK(acts[i].ask && acts[i].ask[0], "%s's %s writes without asking",
			      devtools_page_name(acts[i].page), acts[i].what);
		else
			CHECK(!acts[i].ask, "%s's %s asks, and changes nothing", devtools_page_name(acts[i].page),
			      acts[i].what);
	}
	/* The tests are the Output group's alone: the motor, the lights, a
	 * pattern, a tone; every other A reads */
	for (i = 0; i < nacts; i++)
		if (acts[i].kind == DT_ACT_TEST)
			CHECK(devtools_page_group(acts[i].page) == DT_OUTPUT || acts[i].page == DT_BUTTONS,
			      "%s's A is a test outside Output", devtools_page_name(acts[i].page));
	/* GPIO reads only, as its page says (Read Only) */
	for (i = 0; i < nacts; i++)
		if (acts[i].page == DT_GPIO) CHECK(acts[i].kind == DT_ACT_READ, "GPIO's A does more than read");
}

/* ---- the GPIO tables, and the kernel's list ------------------------------------------ */

static void check_gpio_table(const device_profile *p)
{
	int i, j;

	for (i = 0; i < p->n_gpio; i++) {
		const dev_gpio *g = &p->gpio[i];

		CHECK(g->number >= 0 && g->number < 512, "%s: %s's number %d", p->id, g->name, g->number);
		CHECK(g->pin && g->pin[0] && g->name && g->name[0] && g->owner && g->owner[0],
		      "%s: line %d is not named", p->id, g->number);
		CHECK(g->group >= 0 && g->group < DEV_GPIO_GROUPS, "%s: %s has no group", p->id, g->name);
		for (j = 0; j < i; j++)
			CHECK(p->gpio[j].number != g->number, "%s: line %d twice", p->id, g->number);
		/* A key is a button the handheld has, read by its input table */
		if (g->group == DEV_GPIO_KEYS) {
			CHECK(g->key != IN_NONE && dev_code_of(&p->input, g->key) >= 0,
			      "%s: key line %s is no button the handheld sends", p->id, g->name);
			CHECK(!g->out, "%s: key line %s is an output", p->id, g->name);
		} else {
			CHECK(g->key == IN_NONE, "%s: %s is a button outside Keys", p->id, g->name);
		}
		/* The pin's name and its number agree: Rockchip "gpioB PXn" is
		 * B x 32 + X x 8 + n, Allwinner "PXn" is X x 32 + n */
		if (!strncmp(g->pin, "gpio", 4)) {
			int bank = g->pin[4] - '0', port = g->pin[7] - 'A', pin = atoi(g->pin + 8);

			CHECK(g->pin[5] == ' ' && g->pin[6] == 'P' && bank * 32 + port * 8 + pin == g->number,
			      "%s: %s is %s, not %d", p->id, g->name, g->pin, g->number);
		} else {
			int port = g->pin[1] - 'A', pin = atoi(g->pin + 2);

			CHECK(g->pin[0] == 'P' && port * 32 + pin == g->number, "%s: %s is %s, not %d", p->id, g->name,
			      g->pin, g->number);
		}
	}
	/* Every button the handheld's GPIOs carry is there, once */
	{
		int b;

		for (b = 0; b < IN_COUNT; b++) {
			int n = 0;

			for (i = 0; i < p->n_gpio; i++)
				if (p->gpio[i].group == DEV_GPIO_KEYS && p->gpio[i].key == (in_button)b) n++;
			CHECK(n <= 1, "%s: %s on %d lines", p->id, in_info_of((in_button)b)->name, n);
		}
	}
}

static void check_gpio_parse(void)
{
	/* The RK3326's 7.1 kernel (gpiolib_seq_show and gpiolib_dbg_show, read
	 * in the R36S's linux-7.1.2): each chip's lines from 0, its label the
	 * bank */
	static const char *const RK =
		"gpiochip0: 32 GPIOs, parent: platform/ff040000.gpio, gpio0:\n"
		" gpio-3   (                    |cd                  ) in  hi IRQ ACTIVE LOW\n"
		" gpio-15  (                    |rumble-off          ) out lo \n"
		"\n"
		"gpiochip1: 32 GPIOs, parent: platform/ff250000.gpio, gpio1:\n"
		" gpio-10  (                    |battery0            ) out hi ACTIVE LOW\n"
		" gpio-12  (                    |battery1            ) out ?   ACTIVE LOW\n"
		"\n"
		"gpiochip3: 32 GPIOs, parent: platform/ff260000.gpio, gpio3, can sleep:\n"
		" gpio-13  (                    |DPAD-UP             ) in  lo IRQ ACTIVE LOW\n"
		" gpio-14  (named-only          )\n"
		"\n"
		"gpiochip5: 8 GPIOs, parent: platform/rk817-gpio, rk817-gpio:\n"
		" gpio-1   (                    |pmic thing          ) out hi \n";
	/* The Brick's 4.9 kernel: the whole system's numbers */
	static const char *const BRICK =
		"gpiochip0: GPIOs 0-287, parent: platform/300b000.pinctrl, 300b000.pinctrl:\n"
		" gpio-237 (                    |pmu vbus det        ) in  hi    \n"
		" gpio-243 (                    |sysfs               ) in  lo    \n";
	dt_gpio_now g;
	dt_gpio_chip c;
	dev_gpio rows[5] = {
		{ 109, "gpio3 PB5", "DPAD-UP", DEV_GPIO_KEYS, false, true, DEV_PULL_UP, "joypad", IN_UP },
		{ 42, "gpio1 PB2", "battery0", DEV_GPIO_LIGHTS, true, true, DEV_PULL_NONE, "gpio-leds", IN_NONE },
		{ 44, "gpio1 PB4", "battery1", DEV_GPIO_LIGHTS, true, true, DEV_PULL_NONE, "gpio-leds", IN_NONE },
		{ 45, "gpio1 PB5", "battery2", DEV_GPIO_LIGHTS, true, true, DEV_PULL_NONE, "gpio-leds", IN_NONE },
		{ 110, "gpio3 PB6", "named-only", DEV_GPIO_OTHER, false, false, DEV_PULL_NONE, "x", IN_NONE },
	};
	dt_gpio_now now[5];
	dev_gpio brick[2] = {
		{ 237, "PH13", "pmu_vbus_det", DEV_GPIO_POWER, false, false, DEV_PULL_NONE, "axp2202", IN_NONE },
		{ 243, "PH19", "mute switch", DEV_GPIO_OTHER, false, false, DEV_PULL_NONE, "sysfs", IN_NONE },
	};
	FILE *f;

	printf("  the kernel's list of GPIOs:\n");
	CHECK(devtools_gpio_chip("gpiochip3: 32 GPIOs, parent: platform/ff260000.gpio, gpio3:\n", &c) &&
	      c.from_zero && c.bank == 3 && devtools_gpio_soc(&c, 13) == 109,
	      "a 7.1 chip's line 13 of gpio3 is 109");
	CHECK(devtools_gpio_chip("gpiochip2: 32 GPIOs, parent: platform/ff258000.gpio, gpio2, can sleep:", &c) &&
	      c.bank == 2, "a chip that can sleep, its bank still read");
	CHECK(devtools_gpio_chip("gpiochip5: 8 GPIOs, parent: platform/rk817-gpio, rk817-gpio:", &c) &&
	      c.bank == -1 && devtools_gpio_soc(&c, 1) == -1, "a chip that is no bank's: no row");
	CHECK(devtools_gpio_chip("gpiochip0: GPIOs 0-287, parent: platform/300b000.pinctrl, 300b000.pinctrl:", &c) &&
	      !c.from_zero && devtools_gpio_soc(&c, 237) == 237, "a 4.9 chip's numbers are the system's");
	CHECK(!devtools_gpio_chip(" gpio-13  (                    |DPAD-UP             ) in  lo", &c) &&
	      !devtools_gpio_chip("", &c), "a line is no heading");
	CHECK(devtools_gpio_parse(" gpio-13  (                    |DPAD-UP             ) in  lo IRQ ACTIVE LOW", &g) &&
	      g.number == 13 && !g.out && g.level == 0 && g.active_low && !strcmp(g.consumer, "DPAD-UP"),
	      "a key held, active low, read");
	CHECK(devtools_gpio_parse(" gpio-15  (                    |rumble-off          ) out lo ", &g) &&
	      g.number == 15 && g.out && g.level == 0 && !g.active_low && !strcmp(g.consumer, "rumble-off"),
	      "an output read");
	CHECK(devtools_gpio_parse(" gpio-12  (                    |battery1            ) out ?   ACTIVE LOW", &g) &&
	      g.out && g.level == -1, "a level the chip could not read is unknown, not low");
	CHECK(devtools_gpio_parse(" gpio-237 (                    |pmu vbus det        ) in  hi    ", &g) &&
	      g.number == 237 && !g.out && g.level == 1 && !strcmp(g.consumer, "pmu vbus det"),
	      "the 4.9 kernel's line read");
	/* Active, not the pin: a key held on an active-low line reads 1, by the
	 * kernel's flag or, where the kernel writes none (4.9), the tree's */
	{
		const dev_gpio low = { 109, "gpio3 PB5", "DPAD-UP", DEV_GPIO_KEYS, false, true, DEV_PULL_UP, "gpio-keys", IN_UP };
		const dev_gpio high = { 15, "gpio0 PB7", "rumble", DEV_GPIO_OTHER, true, false, DEV_PULL_NONE, "pwm", IN_NONE };
		dt_gpio_now k;

		devtools_gpio_parse(" gpio-13  (                    |DPAD-UP             ) in  lo IRQ ACTIVE LOW", &k);
		CHECK(devtools_gpio_active(&k, &high) == 1, "a key held on an active-low line (the kernel's flag) is active");
		devtools_gpio_parse(" gpio-13  (                    |DPAD-UP             ) in  hi IRQ ACTIVE LOW", &k);
		CHECK(devtools_gpio_active(&k, &low) == 0, "an active-low key let go is not active");
		devtools_gpio_parse(" gpio-237 (                    |key                 ) in  lo    ", &k);
		CHECK(devtools_gpio_active(&k, &low) == 1, "no flag from the kernel (4.9): the tree's active-low");
		devtools_gpio_parse(" gpio-15  (                    |rumble-off          ) out hi ", &k);
		CHECK(devtools_gpio_active(&k, &high) == 1, "an active-high output driven high is active");
		devtools_gpio_parse(" gpio-12  (                    |battery1            ) out ?   ACTIVE LOW", &k);
		CHECK(devtools_gpio_active(&k, &high) == -1, "no level read: unknown");
		memset(&k, 0, sizeof k);
		CHECK(devtools_gpio_active(&k, &low) == -1, "a line no driver holds: unknown");
	}
	CHECK(!devtools_gpio_parse(" gpio-14  (named-only          )", &g) && !devtools_gpio_parse("", &g) &&
	      !devtools_gpio_parse(" gpio-12 (x|y) sideways", &g),
	      "a line no driver holds, an empty line or a broken one is no held GPIO");
	f = tmpfile();
	if (f) {
		fputs(RK, f);
		rewind(f);
		CHECK(devtools_gpio_read(f, rows, 5, now) == 3, "three of the five rows found");
		CHECK(now[0].known && now[0].number == 109 && now[0].level == 0 && now[1].known && now[1].out &&
		      now[1].level == 1 && now[2].known && now[2].level == -1 && !now[3].known && !now[4].known,
		      "each row its own line, by bank and line; a line no driver holds unknown");
		fclose(f);
	}
	f = tmpfile();
	if (f) {
		fputs(BRICK, f);
		rewind(f);
		CHECK(devtools_gpio_read(f, brick, 2, now) == 2 && now[0].level == 1 && now[1].level == 0,
		      "the Brick's two lines by their numbers");
		fclose(f);
	}
	CHECK(devtools_gpio_read(NULL, rows, 3, now) == 0 && !now[0].known && now[0].number == 109,
	      "no list: nothing known, the numbers kept");
}

int main(void)
{
	int i;

	printf("Developer Tools (src/devtools.h):\n");
	printf("  the button test, every key of every handheld:\n");
	for (i = 0; plat_profile_at(i); i++) {
		const device_profile *p = plat_profile_at(i);

		if (!strcmp(p->id, "desktop")) continue;
		check_every_key(p);
		CHECK(p->n_gpio > 0 && p->gpio, "%s states no GPIO lines", p->id);
		check_gpio_table(p);
	}
	check_b();
	check_idle();
	check_engine();
	check_pages();
	check_reads();
	check_tail();
	check_gpio_parse();
	{
		char s[48];
		dt_event e = { 0x131, IN_BACK, DT_EV_UP, 0, 212 };

		devtools_code_text(0x130, s, sizeof s);
		CHECK(!strcmp(s, "BTN_SOUTH 304"), "a code's name: %s", s);
		devtools_code_text(0x2ff, s, sizeof s);
		CHECK(!strcmp(s, "767"), "an unknown code alone: %s", s);
		devtools_event_text(&e, s, sizeof s);
		CHECK(!strcmp(s, "Up \xc2\xb7 212 ms"), "a let-go's value: %s", s);
	}
	if (failures) {
		printf("check-devtools: %d failure%s\n", failures, failures == 1 ? "" : "s");
		return 1;
	}
	printf("check-devtools: ok\n");
	return 0;
}
