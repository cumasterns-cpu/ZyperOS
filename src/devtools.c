/* SPDX-License-Identifier: GPL-3.0-only */
/* Developer Tools' rules, plain: src/devtools.h. */
#include "devtools.h"

#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "design.h"
#include "device/evcode.h"

/* ---- the groups and their pages ------------------------------------------ */

static const char *const GROUP_NAME[DT_GROUPS] = {
	"Input", "Output", "Hardware", "System", "Design",
};

/* Each group's pages in their order, the group by its first */
static const struct { const char *name, *id; dt_group group; } PAGE[DT_PAGES] = {
	[DT_BUTTONS] = { "Buttons and Input", "buttons", DT_INPUT },
	[DT_GPIO]    = { "GPIO",              "gpio",    DT_INPUT },
	[DT_HWCHECK] = { "Hardware Check",    "hwcheck", DT_OUTPUT },
	[DT_SCREEN]  = { "Screen",            "screen",  DT_OUTPUT },
	[DT_SOUND]   = { "Sound",             "sound",   DT_OUTPUT },
	[DT_POWER]   = { "Power and USB",     "power",   DT_HARDWARE },
	[DT_CLOCKS]  = { "Clocks",            "clocks",  DT_HARDWARE },
	[DT_MEMORY]  = { "Memory and Card",   "memory",  DT_HARDWARE },
	[DT_NETWORK] = { "Network",           "network", DT_SYSTEM },
	[DT_LOGS]    = { "Logs",              "logs",    DT_SYSTEM },
	[DT_DSYS]    = { "Design System",     "design",  DT_DESIGN },
	[DT_GLYPHS]  = { "Glyphs",            "glyphs",  DT_DESIGN },
	[DT_MODEL]   = { "3D Model",          "model",   DT_DESIGN },
	[DT_TEXT]    = { "Text",              "text",    DT_DESIGN },
};

const char *devtools_group_name(dt_group g)
{
	return g >= 0 && g < DT_GROUPS ? GROUP_NAME[g] : "";
}

const char *devtools_page_name(dt_page p)
{
	return p >= 0 && p < DT_PAGES ? PAGE[p].name : "";
}

const char *devtools_page_id(dt_page p)
{
	return p >= 0 && p < DT_PAGES ? PAGE[p].id : "";
}

dt_group devtools_page_group(dt_page p)
{
	return p >= 0 && p < DT_PAGES ? PAGE[p].group : DT_GROUPS;
}

int devtools_group_pages(dt_group g, dt_page out[DT_PAGES])
{
	int p, n = 0;

	for (p = 0; p < DT_PAGES; p++)
		if (PAGE[p].group == g) out[n++] = (dt_page)p;
	return n;
}

int devtools_groups(dt_group out[DT_GROUPS])
{
	dt_page pages[DT_PAGES];
	int g, n = 0;

	for (g = 0; g < DT_GROUPS; g++)
		if (devtools_group_pages((dt_group)g, pages) > 0) out[n++] = (dt_group)g;
	return n;
}

/* ---- what A does ----------------------------------------------------------- */

static const dt_act ACTS[] = {
	/* The test reads the keys and changes nothing: no question */
	{ DT_BUTTONS, "Start Test", DT_ACT_TEST, NULL },
	/* A line's facts; nothing is ever written to a line from here */
	{ DT_GPIO,    "Details",    DT_ACT_READ, NULL },
	/* Output's are tests, put back as they end: the motor once at the
	 * level shown or the lights one at a time, a pattern on the whole
	 * screen (the backlight's steps there put back), a tone */
	{ DT_HWCHECK, "Buzz, or Walk the Lights", DT_ACT_TEST, NULL },
	{ DT_SCREEN,  "Show",       DT_ACT_TEST, NULL },
	{ DT_SOUND,   "Play",       DT_ACT_TEST, NULL },
	/* Hardware's: live already, A reads nothing more on two; the card
	 * read for its speed on the third */
	{ DT_POWER,   "Nothing",    DT_ACT_READ, NULL },
	{ DT_CLOCKS,  "Nothing",    DT_ACT_READ, NULL },
	{ DT_MEMORY,  "Measure Card", DT_ACT_READ, NULL },
	/* System's: the internet asked, a crash report opened */
	{ DT_NETWORK, "Check Internet", DT_ACT_READ, NULL },
	{ DT_LOGS,    "Open",       DT_ACT_READ, NULL },
	/* Design's: drawn, nothing more */
	{ DT_DSYS,    "Play",       DT_ACT_READ, NULL },
	{ DT_GLYPHS,  "Nothing",    DT_ACT_READ, NULL },
	{ DT_MODEL,   "Light Each", DT_ACT_READ, NULL },
	{ DT_TEXT,    "Wide Only",  DT_ACT_READ, NULL },
};

const dt_act *devtools_acts(int *n)
{
	*n = (int)(sizeof ACTS / sizeof ACTS[0]);
	return ACTS;
}

/* ---- what the pages read ---------------------------------------------------- */

int devtools_freqs(const char *text, long per, int *out, int max)
{
	const char *p = text;
	int n = 0;

	while (p && *p && n < max) {
		char *end;
		long v = strtol(p, &end, 10);

		if (end == p) {
			p++;
			continue;
		}
		if (v > 0 && per > 0) out[n++] = (int)((v + per / 2) / per);
		p = end;
	}
	return n;
}

/* The number after `key` at a line's start, in kB, -1 for none */
static long field(const char *text, const char *key)
{
	const size_t k = strlen(key);
	const char *p = text;

	while (p && *p) {
		if (!strncmp(p, key, k)) return strtol(p + k, NULL, 10);
		p = strchr(p, '\n');
		if (p) p++;
	}
	return -1;
}

bool devtools_meminfo(const char *text, long *total, long *avail, long *cached)
{
	*total = field(text, "MemTotal:");
	*avail = field(text, "MemAvailable:");
	*cached = field(text, "Cached:");
	if (*avail < 0) *avail = field(text, "MemFree:");
	return *total > 0;
}

bool devtools_proc_status(const char *text, char *name, size_t n, long *rss)
{
	const char *p = strstr(text, "Name:");
	size_t len;

	if (!n || !p || (p != text && p[-1] != '\n')) return false;
	p += 5;
	while (*p == ' ' || *p == '\t') p++;
	len = strcspn(p, "\n");
	if (len >= n) len = n - 1;
	memcpy(name, p, len);
	name[len] = '\0';
	*rss = field(text, "VmRSS:");
	if (*rss < 0) *rss = 0;
	return true;
}

long devtools_tail(const char *path, char *buf, size_t cap)
{
	FILE *f;
	long size, from;
	size_t got;
	char *nl;

	if (!cap) return 0;
	buf[0] = '\0';
	if (!path || !(f = fopen(path, "r"))) return -1;
	if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) < 0) {
		fclose(f);
		return -1;
	}
	from = size > (long)(cap - 1) ? size - (long)(cap - 1) : 0;
	if (fseek(f, from, SEEK_SET) != 0) {
		fclose(f);
		return -1;
	}
	got = fread(buf, 1, cap - 1, f);
	fclose(f);
	buf[got] = '\0';
	/* cut inside the file: from the next line's start, in place */
	if (from > 0 && (nl = memchr(buf, '\n', got))) {
		got -= (size_t)(nl + 1 - buf);
		memmove(buf, nl + 1, got + 1);
	}
	return (long)got;
}

size_t devtools_restart_text(const char *code, const char *path, char *buf, size_t cap)
{
	int head;
	size_t off;
	long tail;

	if (!cap) return 0;
	head = snprintf(buf, cap, "code %s\n", code ? code : "-");
	/* snprintf says what it would have written; the room is what it did */
	off = head < 0 ? 0 : (size_t)head < cap ? (size_t)head : cap - 1;
	buf[off] = '\0';
	tail = devtools_tail(path, buf + off, cap - off);
	return off + (tail > 0 ? (size_t)tail : 0);
}

bool devtools_long(const char *text, long *out)
{
	char *end;

	if (!text) return false;
	*out = strtol(text, &end, 10);
	return end != text;
}

static double lum_channel(unsigned c)
{
	const double v = (double)c / 255.0;

	return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4);
}

static double lum(unsigned rgb)
{
	return 0.2126 * lum_channel(rgb >> 16 & 0xff) + 0.7152 * lum_channel(rgb >> 8 & 0xff) +
	       0.0722 * lum_channel(rgb & 0xff);
}

int devtools_contrast(unsigned a, unsigned b)
{
	const double la = lum(a), lb = lum(b), hi = la > lb ? la : lb, lo = la > lb ? lb : la;

	return (int)((hi + 0.05) / (lo + 0.05) * 100.0 + 0.5);
}

/* ---- the button test ------------------------------------------------------ */

void devtools_cap_start(dt_capture *c, unsigned now)
{
	dt_cap_end ended = c->ended;
	int seen = c->ended_events;

	memset(c, 0, sizeof *c);
	c->ended = ended;
	c->ended_events = seen;
	c->on = true;
	c->start = c->last = now;
}

static void cap_log(dt_capture *c, const dt_event *e)
{
	if (c->nlog < DT_LOG) c->nlog++;
	memmove(&c->log[1], &c->log[0], (size_t)(c->nlog - 1) * sizeof c->log[0]);
	c->log[0] = *e;
	c->events++;
}

/* The key `code` held now: its place in c->held, -1 for none */
static int held_at(const dt_capture *c, int code)
{
	int i;

	for (i = 0; i < c->nheld; i++)
		if (c->held[i].code == code) return i;
	return -1;
}

void devtools_cap_key(dt_capture *c, int code, in_button b, int value, unsigned now)
{
	dt_event e = { code, b, DT_EV_DOWN, now, 0 };
	int i;

	if (!c->on) return;
	c->last = now;
	i = held_at(c, code);
	/* A key that went down before the test (the A that started it): its
	 * repeats and its let-go are no event of the test's, which knows
	 * neither when it went down nor how long it was held */
	if (value != 1 && i < 0) return;
	if (value == 1) {
		/* A down while down already (a lost up) starts it again */
		if (i < 0 && c->nheld < (int)(sizeof c->held / sizeof c->held[0])) i = c->nheld++;
		if (i >= 0) {
			c->held[i].code = code;
			c->held[i].since = c->held[i].last = now;
		}
	} else if (value == 2) {
		e.kind = DT_EV_REPEAT;
		if (i >= 0) {
			e.ms = now - c->held[i].last;
			c->held[i].last = now;
		}
	} else {
		e.kind = DT_EV_UP;
		if (i >= 0) {
			e.ms = now - c->held[i].since;
			c->held[i] = c->held[--c->nheld];
		}
	}
	cap_log(c, &e);
	/* B: its hold is the way out, and a short one is tested as any key */
	if (b == IN_BACK) {
		if (value == 1) {
			c->b_down = true;
			c->b_since = now;
		} else if (value == 0) {
			c->b_down = false;
		}
	}
}

void devtools_cap_push(dt_capture *c, unsigned now)
{
	if (c->on) c->last = now;
}

dt_cap_end devtools_cap_step(dt_capture *c, unsigned now)
{
	dt_cap_end end = DT_CAP_ON;

	if (!c->on) return DT_CAP_ON;
	if (c->b_down && now - c->b_since >= DS_MS_HOLD_TEST_END) end = DT_CAP_END_HOLD;
	/* A key held is input too, B's hold or another's (a repeat being
	 * timed): not idle. The ten seconds count from the last let-go; one
	 * stamped after `now` is input of now, never four billion ms ago */
	else if (!c->b_down && !c->nheld && (int)(now - c->last) >= (int)DS_MS_HOLD_TEST_IDLE) end = DT_CAP_END_IDLE;
	if (end != DT_CAP_ON) {
		c->on = false;
		c->ended = end;
		c->ended_events = c->events;
		c->b_down = false;
	}
	return end;
}

float devtools_cap_ring(const dt_capture *c, unsigned now)
{
	unsigned t;

	if (!c->on || !c->b_down) return 0.0f;
	t = now - c->b_since;
	return t >= DS_MS_HOLD_TEST_END ? 1.0f : (float)t / DS_MS_HOLD_TEST_END;
}

/* ---- names ---------------------------------------------------------------- */

static const struct { int code; const char *name; } CODES[] = {
	{ EVC_KEY_VOLUMEDOWN, "KEY_VOLUMEDOWN" }, { EVC_KEY_VOLUMEUP, "KEY_VOLUMEUP" },
	{ EVC_KEY_POWER, "KEY_POWER" },
	{ EVC_BTN_SOUTH, "BTN_SOUTH" }, { EVC_BTN_EAST, "BTN_EAST" },
	{ 0x132, "BTN_C" },
	{ EVC_BTN_NORTH, "BTN_NORTH" }, { EVC_BTN_WEST, "BTN_WEST" },
	{ 0x135, "BTN_Z" },
	{ EVC_BTN_TL, "BTN_TL" }, { EVC_BTN_TR, "BTN_TR" },
	{ EVC_BTN_TL2, "BTN_TL2" }, { EVC_BTN_TR2, "BTN_TR2" },
	{ EVC_BTN_SELECT, "BTN_SELECT" }, { EVC_BTN_START, "BTN_START" },
	{ EVC_BTN_MODE, "BTN_MODE" },
	{ EVC_BTN_THUMBL, "BTN_THUMBL" }, { EVC_BTN_THUMBR, "BTN_THUMBR" },
	{ EVC_BTN_DPAD_UP, "BTN_DPAD_UP" }, { EVC_BTN_DPAD_DOWN, "BTN_DPAD_DOWN" },
	{ EVC_BTN_DPAD_LEFT, "BTN_DPAD_LEFT" }, { EVC_BTN_DPAD_RIGHT, "BTN_DPAD_RIGHT" },
	{ EVC_BTN_TRIGGER_HAPPY1, "BTN_TRIGGER_HAPPY1" },
	{ 0x2c1, "BTN_TRIGGER_HAPPY2" }, { 0x2c2, "BTN_TRIGGER_HAPPY3" },
	{ 0x2c3, "BTN_TRIGGER_HAPPY4" },
	{ 103, "KEY_UP" }, { 108, "KEY_DOWN" }, { 105, "KEY_LEFT" }, { 106, "KEY_RIGHT" },
	{ 28, "KEY_ENTER" }, { 1, "KEY_ESC" }, { 139, "KEY_MENU" },
	{ 224, "KEY_BRIGHTNESSDOWN" }, { 225, "KEY_BRIGHTNESSUP" },
};

const char *devtools_code_name(int code)
{
	size_t i;

	for (i = 0; i < sizeof CODES / sizeof CODES[0]; i++)
		if (CODES[i].code == code) return CODES[i].name;
	return NULL;
}

void devtools_code_text(int code, char *out, size_t n)
{
	const char *name = devtools_code_name(code);

	if (name) snprintf(out, n, "%s %d", name, code);
	else snprintf(out, n, "%d", code);
}

void devtools_event_text(const dt_event *e, char *out, size_t n)
{
	switch (e->kind) {
	case DT_EV_DOWN:   snprintf(out, n, "Down"); break;
	case DT_EV_UP:     snprintf(out, n, "Up \xc2\xb7 %u ms", e->ms); break;
	case DT_EV_REPEAT: snprintf(out, n, "Repeat \xc2\xb7 %u ms", e->ms); break;
	}
}

/* ---- GPIO ------------------------------------------------------------------ */

bool devtools_gpio_chip(const char *line, dt_gpio_chip *c)
{
	const char *colon, *p, *end, *label;
	char name[48];
	size_t len;

	memset(c, 0, sizeof *c);
	c->bank = -1;
	if (!line[0] || line[0] == ' ' || !(colon = strchr(line, ':')) || !strstr(line, "GPIOs")) return false;
	/* "gpiochip3: 32 GPIOs" (from zero) or "gpiochip0: GPIOs 0-287" */
	p = colon + 1;
	while (*p == ' ') p++;
	c->from_zero = *p >= '0' && *p <= '9';
	/* The label: the last ", X" before the closing colon, past ", can sleep" */
	end = line + strlen(line);
	while (end > line && (end[-1] == '\n' || end[-1] == ' ')) end--;
	if (end > line && end[-1] == ':') end--;
	len = (size_t)(end - line);
	if (len >= 11 && !strncmp(end - 11, ", can sleep", 11)) end -= 11;
	for (label = end; label > line && !(label[-1] == ' ' && label - 1 > line && label[-2] == ','); label--) ;
	len = (size_t)(end - label);
	if (label == line || len >= sizeof name) return true;
	memcpy(name, label, len);
	name[len] = '\0';
	if (!strncmp(name, "gpio", 4) && name[4] >= '0' && name[4] <= '9' && !name[5]) c->bank = name[4] - '0';
	return true;
}

int devtools_gpio_soc(const dt_gpio_chip *c, int number)
{
	if (number < 0) return -1;
	if (!c->from_zero) return number;
	return c->bank >= 0 && number < 32 ? c->bank * 32 + number : -1;
}

bool devtools_gpio_parse(const char *line, dt_gpio_now *g)
{
	const char *p = line, *open, *bar, *close;
	char *end;
	long num;
	size_t len;

	memset(g, 0, sizeof *g);
	g->number = -1;
	while (*p == ' ' || *p == '\t') p++;
	if (strncmp(p, "gpio-", 5)) return false;
	num = strtol(p + 5, &end, 10);
	if (end == p + 5 || num < 0) return false;
	/* "(name|label)": the label after the bar; a line with no bar is one
	 * no driver holds, named by the tree alone */
	if (!(open = strchr(end, '(')) || !(close = strchr(open, ')'))) return false;
	if (!(bar = memchr(open, '|', (size_t)(close - open)))) return false;
	p = bar + 1;
	while (p < close && *p == ' ') p++;
	len = (size_t)(close - p);
	while (len > 0 && p[len - 1] == ' ') len--;
	if (len >= sizeof g->consumer) len = sizeof g->consumer - 1;
	memcpy(g->consumer, p, len);
	g->consumer[len] = '\0';
	p = close + 1;
	while (*p == ' ') p++;
	if (!strncmp(p, "out", 3)) g->out = true;
	else if (strncmp(p, "in", 2)) return false;
	p += g->out ? 3 : 2;
	while (*p == ' ') p++;
	if (!strncmp(p, "hi", 2)) g->level = 1;
	else if (!strncmp(p, "lo", 2)) g->level = 0;
	else if (*p == '?') g->level = -1;
	else return false;
	g->active_low = strstr(p, "ACTIVE LOW") != NULL;
	g->number = (int)num;
	g->known = true;
	return true;
}

int devtools_gpio_read(FILE *f, const dev_gpio *rows, int n, dt_gpio_now *now)
{
	dt_gpio_chip chip = { false, -1 };
	char line[256];
	int i, found = 0;

	for (i = 0; i < n; i++) {
		memset(&now[i], 0, sizeof now[i]);
		now[i].number = rows[i].number;
		now[i].level = -1;
	}
	while (f && fgets(line, sizeof line, f)) {
		dt_gpio_now g;
		dt_gpio_chip head;
		int soc;

		if (devtools_gpio_chip(line, &head)) {
			chip = head;
			continue;
		}
		if (!devtools_gpio_parse(line, &g)) continue;
		soc = devtools_gpio_soc(&chip, g.number);
		for (i = 0; soc >= 0 && i < n; i++)
			if (rows[i].number == soc && !now[i].known) {
				now[i] = g;
				now[i].number = soc;
				found++;
			}
	}
	return found;
}

int devtools_gpio_active(const dt_gpio_now *k, const dev_gpio *g)
{
	if (!k->known || k->level < 0) return -1;
	return k->level ^ (k->active_low || (g && g->active_low) ? 1 : 0);
}

const char *devtools_gpio_group_name(dev_gpio_group g)
{
	switch (g) {
	case DEV_GPIO_KEYS:   return "Keys";
	case DEV_GPIO_POWER:  return "Power";
	case DEV_GPIO_LIGHTS: return "Lights";
	case DEV_GPIO_OTHER:  return "Other";
	case DEV_GPIO_GROUPS: break;
	}
	return "";
}

const char *devtools_pull_name(dev_pull p)
{
	switch (p) {
	case DEV_PULL_UP:   return "Up";
	case DEV_PULL_DOWN: return "Down";
	case DEV_PULL_NONE: break;
	}
	return "None";
}
