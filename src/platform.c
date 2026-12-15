/* SPDX-License-Identifier: GPL-3.0-only */
/* The portable half of the platform layer: what every device shares. The
 * settings the library database holds for games, the input helpers, running
 * and spawning children, the power-off request and the volume and brightness
 * line. The device itself is in src/device/<name>.c, chosen at build time,
 * and the Diatom transport is in resident.c. */
#include "coreopts.h"   /* the defaults under the player's own */
#include "db.h"
#include "device.h"
#include "dslang.h"
#include "homehold.h" /* MENU+START's hold, the way Home: its pill */
#include "i18n.h"
#include "inengine.h" /* the one engine from a handheld's codes to its buttons */
#include "keyrepeat.h" /* hold-to-repeat's 300 ms and 90 ms, which portkeys repeats on too */
#include "platform.h"
#include "spawn.h"
#include "stickcal.h" /* plat_stick_tuning_here: the handheld's stick reader */

#include "levels.h"
#include "menubutton.h" /* SELECT held as MENU: its hold and its mark */
#include "osdbar.h" /* the volume and brightness bar, drawn here and elsewhere */
#include "powerhold.h"
#include "rumble.h" /* the motor's tap as a hold is done, at MENU's Rumble */
#include "theme.h"  /* which theme the bar is drawn in */
#include "wdog.h"   /* fed while a program has the screen */
#include "ui.h"     /* the muted bar's word */

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/ioctl.h>
#include <linux/rtc.h>
#endif

/* ---- core options, read once from the library database ------------------- */
/* Lines before any [SECTION] apply to every game; a [TAG] section applies only
 * to that system, keyed on the same tag systems.cfg uses for saves and states.
 *
 * The per-system half exists because mgba_gb_model cannot be set globally.
 * Autodetect is right for Game Boy Color and GBA and wrong only for Game Boy,
 * where it reads the SGB flag and boots a Super Game Boy - a SNES accessory -
 * so a DMG cartridge comes out colorized and framed in a border, on a shelf
 * that says Game Boy. Pinning the model globally would force GBC titles into
 * DMG mode too, and a 0xC0 cartridge would refuse to boot. */
#define COREOPT_MAX 96
static coreopt coreopts[COREOPT_MAX];
static int  ncoreopts = -1;   /* -1 = not read yet */

void plat_coreopts_invalidate(void)
{
	ncoreopts = -1;
}

/* A row of the player's. Refused whole, not stored short: half a key=value
 * pair is still a valid-looking one, and it would be sent to a core as
 * though someone meant it. */
static bool coreopt_row(const char *key, const char *value, void *ctx)
{
	(void)ctx;
	if (ncoreopts >= COREOPT_MAX) return false;
	if (!coreopt_add(coreopts, &ncoreopts, COREOPT_MAX, key, value) && strchr(key + strlen("coreopt."), '.'))
		fprintf(stderr, "coreopts: entry too long, ignoring: %.40s\n", key);
	return true;
}

/* Keys are "coreopt.<tag>.<option>", with an empty tag for a global - so
 * "coreopt..mgba_sgb_borders" is global and "coreopt.GB.mgba_gb_model" is not.
 * The empty segment looks odd and is the point: one prefix scan brings back
 * both kinds, and coreopt_nth still decides precedence. The player's rows
 * first, then the defaults under them (src/coreopts.h): the device's, then
 * every device's. */
static void coreopts_load(void)
{
	const device_profile *p = plat_profile();

	ncoreopts = 0;
	db_each_prefix(db_lib(), "coreopt.", coreopt_row, NULL);
	coreopt_defaults(coreopts, &ncoreopts, COREOPT_MAX, p->coreopts);
}

/* The one opinion that is not a stored setting: a Nintendo DS game's language
 * is the shelf's Game Language, Auto being MENU > Language (src/dslang.h),
 * which can change between two games, so it is made when asked and not read
 * once with the rest. It goes first,
 * so an entry of the same key in the database, sent after it, wins. */
static const char *derived_coreopt(const char *tag)
{
	static char kv[48];
	char word[16];

	if (!tag || strcmp(tag, DSLANG_TAG)) return NULL;
	db_get_str(db_dev(), DSLANG_SETTING, word, sizeof word, "auto");
	snprintf(kv, sizeof kv, "%s=%s", DSLANG_KEY, dslang_option(dslang_parse(word), i18n_lang()));
	return kv;
}

int plat_coreopt_count(const char *tag)
{
	int n = 0;
	if (ncoreopts < 0) coreopts_load();
	while (coreopt_nth(coreopts, ncoreopts, tag, n, NULL)) n++;
	return n + (derived_coreopt(tag) ? 1 : 0);
}

const char *plat_coreopt(const char *tag, int i)
{
	const char *kv = "", *own = derived_coreopt(tag);
	if (ncoreopts < 0) coreopts_load();
	if (own) {
		if (i == 0) return own;
		i--;
	}
	coreopt_nth(coreopts, ncoreopts, tag, i, &kv);
	return kv;
}

const char *plat_coreopt_default(const char *tag, const char *option)
{
	const char *v = coreopt_default(plat_profile()->coreopts, tag, option);
	const char *own = v ? NULL : derived_coreopt(tag);
	size_t len = option ? strlen(option) : 0;

	/* The derived one goes first, so a default in the set is sent after it
	 * and wins; it stands only where the set has none */
	if (own && len && !strncmp(own, option, len) && own[len] == '=') v = own + len + 1;
	return v;
}

/* ---- turbo, read once from the library database -------------------------- */
/* One canonical map per system tag, handed to Diatom after RUN. Diatom makes a
 * pulse a property of a BINDING, so `x:a~3,y:b~3` is the whole feature: X
 * becomes a turbo A and Y a turbo B, three frames pressed and three released.
 *
 * Per system because it is only safe where those two buttons are SPARE. Seven of
 * the eleven consoles here have two face buttons; a Genesis 6-button pad and a
 * SNES pad use X and Y for real, and turbo would take them away.
 *
 * A file rather than a table in the binary because the rate is exactly the sort
 * of thing a player wants to change, and because a remap screen would one day
 * write this same field over the same protocol. */
#define TURBO_MAX 16
static struct { char tag[8]; char map[96]; } turbos[TURBO_MAX];
static int nturbos = -1;                     /* -1 = not read yet */

static bool turbo_row(const char *key, const char *value, void *ctx)
{
	const char *tag = key + strlen("turbo.");

	(void)ctx;
	if (nturbos >= TURBO_MAX) return false;
	/* Refused, not stored short. Half a map is a map nobody wrote, and Diatom
	 * rejects a bad one whole - after the game is already up, where the
	 * refusal is invisible. */
	if (strlen(tag) >= sizeof turbos[0].tag ||
	    strlen(value) >= sizeof turbos[0].map) {
		fprintf(stderr, "turbo: entry too long, ignoring: %.32s\n", tag);
		return true;
	}
	snprintf(turbos[nturbos].tag, sizeof turbos[0].tag, "%s", tag);
	snprintf(turbos[nturbos].map, sizeof turbos[0].map, "%s", value);
	nturbos++;
	return true;
}

static void turbos_load(void)
{
	nturbos = 0;
	db_each_prefix(db_lib(), "turbo.", turbo_row, NULL);
}

/* The map for this system, or NULL for one that wants none. */
const char *plat_turbo_map(const char *tag)
{
	int i;

	if (nturbos < 0) turbos_load();
	if (!tag) return NULL;
	for (i = 0; i < nturbos; i++)
		if (!strcmp(turbos[i].tag, tag)) return turbos[i].map;
	return NULL;
}

void paths_init(void)
{
	const char *v;
	if ((v = getenv("ZYPEROS_ROOT"))) P_ROOT = v;
	if ((v = getenv("ZYPEROS_CARD"))) P_CARD = v;
	if ((v = getenv("ZYPEROS_ROMS"))) P_ROMS = v;
	if ((v = getenv("ZYPEROS_USERDATA"))) P_USERDATA = v;
	if ((v = getenv("ZYPEROS_SHARED"))) P_SHARED = v;
	if ((v = getenv("ZYPEROS_WEB")))    P_WEB = v;
	if ((v = getenv("ZYPEROS_FONT"))) P_FONT = v;
}

unsigned plat_now_ms(void) { return SDL_GetTicks(); }

/* ---- POWER: a press or a hold turns the handheld off (src/powerhold.h) ----
 *
 * One state for the one key, whichever loop reads its events: a screen's
 * plat_input_poll (plat_set_btn below) or the watch over a game or a program
 * (device_power_pressed). in.pressed[IN_POWER] is the turn-off - the press in
 * Press mode, the hold done in Hold mode - which is what every screen asks
 * it for; in.power_tap is the key going down, whatever the mode, for the
 * charging screen, where a press starts the handheld as from off. The hold
 * shows as the settings pill's power kind for as long as it is under way. */
static powerhold g_power;
static bool      g_power_pill;      /* the pill shows this hold */

static void power_pill(void)
{
	int pm = powerhold_permille(&g_power, SDL_GetTicks());

	if (pm >= 0) {
		/* Said once a hold, as POWER pressed is (klog.h) */
		if (!g_power_pill) fprintf(stderr, "power: a hold under way, its pill up\n");
		plat_osd_show(OSDBAR_POWER, pm * OSDBAR_POWER_STEPS / 1000, OSDBAR_POWER_STEPS);
		g_power_pill = true;
	} else if (g_power_pill) {
		g_power_pill = false;
		fprintf(stderr, g_power.fired ? "power: the hold done\n" : "power: let go before the hold was done\n");
		/* Done, it stays full for its hold and fades as the volume's does;
		 * let go early, it goes at once */
		if (g_power.fired) plat_osd_show(OSDBAR_POWER, OSDBAR_POWER_STEPS, OSDBAR_POWER_STEPS);
		else plat_osd_fade();
	}
}

/* Music playing (src/powerhold.h): asked as POWER goes down; and what a
 * click of it then does, on a screen of the launcher's (plat_menu_after) */
static bool (*g_power_music)(void);
static void (*g_power_click)(in_state *st);
/* Developer Tools' button test (plat_in_capture), and what it is told */
static bool g_capture;
static void (*g_watch)(int type, int code, int value);

void plat_power_on_music(bool (*playing)(void), void (*click)(in_state *st))
{
	g_power_music = playing;
	g_power_click = click;
}

bool plat_power_event(bool down)
{
	/* Asked only as it goes down, and not again for a repeat */
	const bool music = down && !g_power.down && g_power_music && g_power_music();
	/* The button test: a hold whatever the mode, as with music playing,
	 * and its click locks nothing (forgotten below) */
	bool off = powerhold_key_music(&g_power, down, SDL_GetTicks(), music || g_capture);

	if (music) fprintf(stderr, "power: music playing: a click locks, a hold turns off\n");
	if (g_capture && !down) powerhold_clicked(&g_power);
	power_pill();
	return off;
}

bool plat_power_clicked(void)
{
	if (!powerhold_clicked(&g_power)) return false;
	fprintf(stderr, "power: clicked with music playing\n");
	return true;
}

bool plat_power_by_music(void) { return g_power.music; }

bool plat_music_plays(void) { return g_power_music && g_power_music(); }

bool plat_power_due(void)
{
	bool due = powerhold_due(&g_power, SDL_GetTicks());

	power_pill();
	return due;
}

int plat_power_hold(void) { return powerhold_permille(&g_power, SDL_GetTicks()); }
void plat_power_consume(void) { powerhold_consume(&g_power); power_pill(); }

static void press(in_state *st, in_button b);

void plat_power_poll(in_state *st)
{
	if (plat_power_due()) press(st, IN_POWER);
}

unsigned plat_power_wait(unsigned ms)
{
	/* The pill's next segment, or the end of the hold */
	int left = powerhold_next_ms(&g_power, SDL_GetTicks(), OSDBAR_POWER_STEPS);

	return left >= 0 && (unsigned)left < ms ? (unsigned)left : ms;
}

static unsigned (*g_wait_hook)(unsigned ms);

void plat_on_input_wait(unsigned (*hook)(unsigned ms)) { g_wait_hook = hook; }

static inengine *engine(void);

static int menu_pill_next(void);
static int home_pill_next(void);

unsigned plat_input_wait_hook(unsigned ms)
{
	/* SELECT held as MENU's stand-in: woken when the hold is MENU, which
	 * no event marks (src/menubutton.h), and for its pill's next segment;
	 * and for Home's pill's (MENU+START) */
	const int hold = ie_wait(engine(), SDL_GetTicks()), seg = menu_pill_next(), home = home_pill_next();

	if (hold >= 0 && (unsigned)hold < ms) ms = (unsigned)hold;
	if (seg >= 0 && (unsigned)seg < ms) ms = (unsigned)seg;
	if (home >= 0 && (unsigned)home < ms) ms = (unsigned)home;
	return g_wait_hook ? g_wait_hook(ms) : ms;
}

/* ---- the buttons: the one engine (src/inengine.h) --------------------------
 *
 * Every device file gives the engine what its handheld reports, and a
 * keyboard or desk mode its buttons; the engine says the presses, MENU's
 * chords and what the hand holds into in_state, the same way on every
 * handheld, from the profile in force. */

static bool (*g_menu_take)(in_button b);
static void (*g_menu_run)(in_state *st, in_button b);
static inengine g_in;
static void (*g_battery)(void);
/* MENU's stand-in (plat_menu_as), kept for an engine made again */
static in_button g_menu_as = IN_NONE;

void plat_set_menu_keys(bool (*take)(in_button b), void (*run)(in_state *st, in_button b))
{
	g_menu_take = take;
	g_menu_run = run;
	g_in.take = take;
}

void plat_in_battery(void (*fn)(void))
{
	g_battery = fn;
	g_in.battery = fn;
}

/* The engine for the profile in force: the host build's can change with
 * --device before the first poll */
static inengine *engine(void)
{
	if (g_in.p != plat_profile()) {
		g_in.take = g_menu_take;
		g_in.battery = g_battery;
		ie_init(&g_in, plat_profile());
		g_in.menu_as = g_menu_as;
	}
	return &g_in;
}

static void sink_set(void *ctx, in_button b, bool down) { plat_set_btn(ctx, b, down); }

/* MENU held is down with no press: the press comes as it is let go */
static void sink_hold(void *ctx, in_button b, bool down)
{
	in_state *st = ctx;

	if (down && !st->down[b]) {
		st->down_since[b] = SDL_GetTicks();
		st->last_repeat[b] = 0;
		st->repeat_every[b] = 0;
	}
	st->down[b] = down;
}

/* `b` pressed this frame, after the ones already pressed in it */
static void press(in_state *st, in_button b)
{
	if (!st->pressed[b] && st->presses >= 0 && st->presses < IN_COUNT) st->order[st->presses++] = b;
	st->pressed[b] = true;
}
static void sink_press(void *ctx, in_button b) { press(ctx, b); }
static void sink_hand(void *ctx, in_button b, bool down) { ((in_state *)ctx)->held[b] = down; }

static ie_sink sink_of(in_state *st)
{
	return (ie_sink){ st, sink_set, sink_hold, sink_press, sink_hand };
}

void plat_key(in_state *st, in_button b, bool down)
{
	const ie_sink s = sink_of(st);

	if (g_watch) {
		const int code = dev_code_of(&plat_profile()->input, b);

		if (code >= 0) g_watch(1, code, down);
	}
	ie_button(engine(), &s, b, down);
}

bool plat_in_key(in_state *st, int code, int value)
{
	const ie_sink s = sink_of(st);

	if (g_watch) g_watch(1, code, value);
	return ie_key(engine(), &s, code, value);
}

void plat_in_capture(bool on, void (*watch)(int type, int code, int value))
{
	g_capture = on;
	g_watch = on ? watch : NULL;
	ie_capture(engine(), on);
}

bool plat_in_wants_axis(int code) { return ie_wants_axis(plat_profile(), code); }
void plat_in_axis(int code, int value, int min, int max, int flat) { ie_axis(engine(), code, value, min, max, flat); }
void plat_in_abs(int code, int value)
{
	if (g_watch) g_watch(3, code, value);
	ie_abs(engine(), code, value);
}
void plat_sticks_raw(bool on) { ie_sticks_raw(engine(), on); }
bool plat_stick_at(int stick, int *x, int *y) { return ie_stick_at(engine(), stick, x, y); }
bool plat_sticks_pushed(void) { return ie_sticks_pushed(engine()); }
bool plat_stick_tuning_here(void) { return stickcal_here(); }

void plat_in_sync(in_state *st)
{
	const ie_sink s = sink_of(st);

	ie_sync(engine(), &s);
}

void plat_in_begin(in_state *st)
{
	const ie_sink s = sink_of(st);

	ie_poll_begin(engine(), &s);
	ie_tick(engine(), &s, SDL_GetTicks());
}

void plat_menu_as(in_button as)
{
	/* Nothing is held through the change that its let-go would press: no
	 * in_state to say it to, so a throwaway one */
	in_state none;
	const ie_sink s = sink_of(&none);

	memset(&none, 0, sizeof none);
	g_menu_as = as;
	ie_menu_as(engine(), &s, as);
}

void plat_menu_forget(void)
{
	ie_forget(engine());
}

static bool g_menu_again;

void plat_menu_again(void) { g_menu_again = true; }

static void menu_pill(void);
static void home_pill(void);

void plat_menu_after(in_state *st)
{
	in_button b;

	/* SELECT's hold as MENU, and then MENU+START's way Home, on the pill,
	 * as this poll left them */
	menu_pill();
	home_pill();
	/* POWER clicked with music playing: the lock, on any screen */
	if (plat_power_clicked() && g_power_click) g_power_click(st);
	b = ie_due(engine());
	if (b == IN_NONE && !g_menu_again) return;
	g_menu_again = false;
	if (g_menu_run) g_menu_run(st, b);
}

/* ---- a frame read back (plat_grab_next) ------------------------------------ */

static void (*g_grab)(SDL_Surface *frame);

void plat_grab_next(void (*done)(SDL_Surface *frame)) { g_grab = done; }

/* The frame in `frame` over the video `u`, as the panel shows the two (the
 * Pixel 2's show_screen, the Smart Pro's show_scaled): the ground, the
 * picture in its place, then the frame over them. Drawn over a clear
 * texture, the frame's colors are premultiplied by its alpha (SDL's blend
 * writes them so), so it goes over with ONE, as on the panel. Into a
 * texture of the frame's size, made for this one read and left as the
 * render target; NULL when it cannot be made, and the frame is read as it
 * is. Over a video the frame is clear where the picture shows through, and
 * a shot read from it alone had a hole there: MP4's player came out blank
 * (2026-12-05, 1.1.1-rc.11). */
static SDL_Texture *grab_under(SDL_Renderer *r, SDL_Texture *frame, int w, int h, const plat_under *u)
{
	const SDL_BlendMode premul = SDL_ComposeCustomBlendMode(
		SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
		SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
	SDL_Texture *t = SDL_CreateTexture(r, PLAT_TARGET_FORMAT, SDL_TEXTUREACCESS_TARGET, w, h);
	SDL_BlendMode was;
	bool ok;

	if (!t || SDL_GetTextureBlendMode(frame, &was) != 0 || SDL_SetRenderTarget(r, t) != 0) {
		fprintf(stderr, "grab: no room for the video under the frame (%s); the frame alone\n",
		        SDL_GetError());
		if (t) SDL_DestroyTexture(t);
		SDL_SetRenderTarget(r, frame);
		return NULL;
	}
	SDL_SetRenderDrawColor(r, u->bg.r, u->bg.g, u->bg.b, 255);
	SDL_RenderClear(r);
	if (u->tex) SDL_RenderCopy(r, u->tex, u->src.w > 0 ? &u->src : NULL, &u->dst);
	ok = SDL_SetTextureBlendMode(frame, premul) == 0 && SDL_RenderCopy(r, frame, NULL, NULL) == 0;
	SDL_SetTextureBlendMode(frame, was);
	if (!ok) {
		fprintf(stderr, "grab: the frame over the video: %s; the frame alone\n", SDL_GetError());
		SDL_SetRenderTarget(r, frame);
		SDL_DestroyTexture(t);
		return NULL;
	}
	return t;
}

void plat_grab_frame(SDL_Renderer *r, const plat_under *under)
{
	void (*done)(SDL_Surface *) = g_grab;
	SDL_Texture *t, *whole = NULL;
	SDL_Surface *s;
	Uint8 cr, cg, cb, ca;
	int w = 0, h = 0;

	if (!done) return;
	g_grab = NULL;
	/* The target the frame was drawn in: the Pixel 2's screen texture, the
	 * Brick's window (or its curve's texture) */
	if ((t = SDL_GetRenderTarget(r))) SDL_QueryTexture(t, NULL, NULL, &w, &h);
	else SDL_GetRendererOutputSize(r, &w, &h);
	if (w <= 0 || h <= 0 || !(s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888))) {
		done(NULL);
		return;
	}
	SDL_GetRenderDrawColor(r, &cr, &cg, &cb, &ca);
	if (under && t) whole = grab_under(r, t, w, h, under);
	if (SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) != 0) {
		fprintf(stderr, "grab: %s\n", SDL_GetError());
		SDL_FreeSurface(s);
		s = NULL;
	}
	if (whole) {
		SDL_SetRenderTarget(r, t);
		SDL_DestroyTexture(whole);
	}
	SDL_SetRenderDrawColor(r, cr, cg, cb, ca);
	done(s);
}

void plat_set_btn(in_state *st, in_button b, bool down)
{
	if (b == IN_NONE) return;
	if (b == IN_POWER) {
		if (down && !st->down[b]) {
			/* Said, and kept across a freeze (klog.h): a POWER that did
			 * nothing shows whether the launcher ever had it */
			fprintf(stderr, "power: POWER pressed\n");
			st->power_tap = true;
			st->down_since[b] = SDL_GetTicks();
			st->last_repeat[b] = 0;
			st->repeat_every[b] = 0;
		}
		st->down[b] = down;
		if (plat_power_event(down)) press(st, b);
		return;
	}
	if (down && !st->down[b]) {
		press(st, b);
		st->down_since[b] = SDL_GetTicks();
		st->last_repeat[b] = 0;
		st->repeat_every[b] = 0;
	}
	st->down[b] = down;
}

/* Set from main's SIGTERM handler. Surfaced here rather than checked at each
 * call site because `quit_requested` is already polled by every loop in the
 * program, so one assignment reaches all of them - including modal loops that
 * were written later and would otherwise have to remember. The keyboard was
 * exactly that case: it checked quit_requested and not main's want_quit, so
 * SIGTERM was ignored while it was open, and a restart from the shell did
 * nothing until the process was killed with -9. */
static volatile sig_atomic_t g_terminating;

void plat_terminate(void) { g_terminating = 1; }
bool plat_terminating(void) { return g_terminating != 0; }

/* A press, or a repeat due on the clock src/keyrepeat.h gives: a list's Up
 * and Down sooner the longer they are held, unless `even` */
static bool repeat_on(in_state *st, in_button b, bool even)
{
	unsigned last, every = 0;

	if (st->pressed[b]) return true;
	if (!st->down[b]) return false;
	last = st->last_repeat[b];
	if (!repeat_take(SDL_GetTicks(), st->down_since[b], &last, &every,
	                 !even && (b == IN_UP || b == IN_DOWN)))
		return false;
	st->last_repeat[b] = last;
	st->repeat_every[b] = every;
	return true;
}

bool in_repeat(in_state *st, in_button b) { return repeat_on(st, b, false); }
bool in_repeat_even(in_state *st, in_button b) { return repeat_on(st, b, true); }

int in_repeat_axis(in_state *st, in_button neg, in_button pos)
{
	bool n = in_repeat(st, neg), p = in_repeat(st, pos);

	return p ? 1 : n ? -1 : 0;
}

int in_repeat_axis_even(in_state *st, in_button neg, in_button pos)
{
	bool n = in_repeat_even(st, neg), p = in_repeat_even(st, pos);

	return p ? 1 : n ? -1 : 0;
}

unsigned in_held_every(const in_state *st)
{
	unsigned every = 0;

	if (st->down[IN_UP] && st->repeat_every[IN_UP]) every = st->repeat_every[IN_UP];
	if (st->down[IN_DOWN] && st->repeat_every[IN_DOWN] && (!every || st->repeat_every[IN_DOWN] < every))
		every = st->repeat_every[IN_DOWN];
	return every;
}

unsigned in_glide_ms(const in_state *st, unsigned ms)
{
	return repeat_glide(ms, in_held_every(st));
}

/* Whether the last game ended because the player hit power rather than because
 * they quit. The launcher owns the shutdown sequence, so it has to be able to
 * tell the two apart when control comes back. */
static bool run_power_pressed;

bool plat_run_power_pressed(void) { return run_power_pressed; }
void plat_note_power_pressed(void) { run_power_pressed = true; }
void plat_set_power_pressed(bool on) { run_power_pressed = on; }

extern char **environ;

/* The environment a child starts with: this process's, with `envkv` laid over
 * it - each "KEY=VALUE" replacing any KEY already there. Built BEFORE the fork
 * and handed to execve, so between fork and exec the child calls nothing but
 * chdir, setsid, execve, write and _exit.
 *
 * Both forks below used to putenv each pair in the child, and one reported a
 * failed exec with fprintf. Neither is async-signal-safe, which is all POSIX
 * promises a child of a threaded process may call before it execs - and this
 * process has threads, the art resizer among them writing to stderr. Whether
 * glibc's own fork makes those two safe anyway was never checked; building the
 * environment first removes the question.
 *
 * The strings are borrowed, not copied: environ's and the caller's both outlive
 * the exec that uses them. Only the array is allocated, and the parent frees it
 * once the fork is done. */
static char **child_environ(const char *const envkv[])
{
	size_t have = 0, add = 0, i, k, n = 0;
	char **out;

	while (environ && environ[have]) have++;
	while (envkv && envkv[add]) add++;
	if (!(out = malloc((have + add + 1) * sizeof *out))) return NULL;
	for (i = 0; i < have; i++) {
		const char *eq = strchr(environ[i], '=');
		size_t klen = eq ? (size_t)(eq - environ[i]) : strlen(environ[i]);
		bool replaced = false;

		for (k = 0; k < add && !replaced; k++)
			replaced = !strncmp(envkv[k], environ[i], klen) && envkv[k][klen] == '=';
		if (!replaced) out[n++] = environ[i];
	}
	for (k = 0; k < add; k++)
		if (strchr(envkv[k], '=')) out[n++] = (char *)envkv[k];
	out[n] = NULL;
	return out;
}

/* The launcher's slice of a game run the slow way (plat_run_on_tick), and
 * a stop asked of it (plat_run_stop) */
static void (*run_tick)(void);
static volatile bool run_stop;

void plat_run_on_tick(void (*fn)(void)) { run_tick = fn; }
void plat_run_stop(void) { run_stop = true; }

int plat_run(char *const argv[], const char *const envkv[], const char *workdir)
{
	pid_t pid;
	char **env = child_environ(envkv);
	size_t alen = strlen(argv[0]);

	if (!env) return -1;
	run_power_pressed = false;
	run_stop = false;
	pid = fork();
	if (pid < 0) { free(env); return -1; }
	if (pid == 0) {
		ssize_t w;

		if (workdir) {
			if (chdir(workdir) != 0) { /* still try to run */ }
		}
		execve(argv[0], argv, env);
		/* write, not fprintf - see child_environ. */
		w = write(2, "execve ", 7);
		w = write(2, argv[0], alen);
		w = write(2, ": failed\n", 9);
		(void)w;
		_exit(127);
	}
	free(env);
	int status = 0;
#ifdef __linux__
	/* Escape hatch: a core that dead-ends (a bad ROM, a missing BIOS) leaves
	 * the child showing an error screen that eats no input. Watch the power
	 * button while waiting and end the child on a press. */
	device_power_pressed();          /* drain stale events */
	int ms_since_term = -1;
	for (;;) {
		pid_t r = waitpid(pid, &status, WNOHANG);
		wdog_feed();                     /* the loop is this one now (wdog.h) */
		if (r == pid) break;
		if (r < 0) return -1;
		usleep(100 * 1000);
		if (run_tick) run_tick();
		if (device_power_pressed() && ms_since_term < 0) {
			run_power_pressed = true;
			kill(pid, SIGTERM);
			ms_since_term = 0;
		}
		/* A click with music playing locks nothing here: the program has
		 * the screen and nothing stops it for a lock. Taken, so it is not
		 * a lock on the screen after it (a hold still turns it off) */
		(void)plat_power_clicked();
		/* A quit asked from the launcher's own channel (px2-open): ended as
		 * a power press ends it, TERM and its state written, but not taken
		 * for one */
		if (run_stop && ms_since_term < 0) {
			kill(pid, SIGTERM);
			ms_since_term = 0;
		}
		if (ms_since_term >= 0) {
			ms_since_term += 100;
			if (ms_since_term > 3000) {
				kill(pid, SIGKILL);
				ms_since_term = -1;
			}
		}
	}
#else
	if (waitpid(pid, &status, 0) < 0) return -1;
#endif
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* Start a child that outlives this process, and leaves no zombie: double-
 * forked, so the middle child is reaped here and the program is inherited by
 * init (src/spawn.h, spawn_detached). */
long plat_spawn_detached_pid(char *const argv[], const char *const envkv[],
                             const char *workdir)
{
	char **env = child_environ(envkv);
	long pid;

	if (!env) return -1;
	pid = spawn_detached(argv, env, workdir);
	free(env);
	return pid;
}

bool plat_spawn_detached(char *const argv[], const char *const envkv[],
                         const char *workdir)
{
	return plat_spawn_detached_pid(argv, envkv, workdir) > 0;
}

const char *plat_flag(const char *path)
{
	static char buf[4][512];
	static unsigned n;
	const char *dir = getenv("ZYPEROS_FLAG_DIR"), *base = strrchr(path, '/');
	char *b;

	if (!dir || !*dir) return path;
	b = buf[n++ % 4];
	snprintf(b, sizeof buf[0], "%s/%s", dir, base ? base + 1 : path);
	return b;
}

void plat_request_poweroff(void)
{
	FILE *f = fopen(plat_flag(ZYPEROS_POWEROFF_FLAG), "w");
	if (f) fclose(f);
	fprintf(stderr, "power: a power-off asked of launch.sh\n");
}

void plat_request_reboot(void)
{
	FILE *f = fopen(plat_flag(ZYPEROS_REBOOT_FLAG), "w");
	if (f) fclose(f);
	fprintf(stderr, "power: a restart asked of launch.sh\n");
}

/* The settings indicator: the pill src/osdbar.c draws, at the top center on
 * any volume or brightness change - the setting's mark and one segment per
 * step, in the design tokens' colors for volume and for brightness. Diatom
 * shows the same pixels over a game and portkeys over a port, so the
 * feedback is one thing everywhere; this file only places it, fades it, and
 * redraws it when the level moves or the theme changes. It draws in the
 * theme that is on, theme_index(), which src/theme.c also writes to
 * THEME_FILE (src/themefile.h) for Diatom and portkeys, which draw the bar
 * where this process does not, so the three agree.
 *
 * It was a 6 px line across the top, with no mark: the color and the button
 * just pressed were meant to agree. MENU held turns the volume keys to
 * brightness, though, and a warm line in place of what was a cyan one is a
 * hard thing to notice at arm's length; a sun is not. */

static int    osd_kind = 0; /* 0 none, 1 brightness, 2 volume */
static int    osd_val = 0, osd_max = 1;
static Uint32 osd_shown_at = 0, osd_changed_at = 0;
/* When the hold on the pill was done (plat_osd_hold_done), 0 for not yet:
 * MENU's check, the unlock's open padlock and Home's solid house come in
 * from then; and the hold kind that tapped (osdbar_hold_tap) */
static Uint32 osd_done_at = 0;
static int    osd_tapped = 0;
static bool   osd_dirty = true;
static int    osd_theme = -1; /* what osd_tex was painted in; -1 nothing yet */

void plat_osd_show(int kind, int val, int max)
{
	Uint32 now = SDL_GetTicks();
	float a, rise;

	/* Coming in only when it was not already there: a press while it holds
	 * or fades keeps it where it is. */
	if (!osd_kind || !osdbar_envelope(now - osd_shown_at, now - osd_changed_at, &a, &rise))
		osd_shown_at = now;
	if (kind != osd_kind || max != osd_max || val != osd_val) osd_dirty = true;
	/* Another bar, or a hold not done (a new one under way): not done */
	if (kind != osd_kind || val < max) osd_done_at = 0;
	osd_kind = kind;
	osd_max = max > 0 ? max : 1;
	osd_val = val < 0 ? 0 : (val > osd_max ? osd_max : val);
	osd_changed_at = now;
	/* Every hold pill is done, with the motor's tap, the moment it is shown
	 * full: here, the one place each hold's bar comes through, so no hold
	 * misses it. POWER's too, over the launcher's screens and over a game
	 * (whose hold the launcher judges, Diatom drawing it): it is full here
	 * before the power-off starts (plat_power_due), so the tap is felt
	 * whole while the game saves and the screens say goodbye. */
	if (osdbar_hold_tap(osd_kind, osd_val, osd_max, &osd_tapped)) plat_osd_hold_done();
}

/* Out at once, as if it had held its time already: POWER let go before its
 * hold was done */
void plat_osd_fade(void)
{
	Uint32 now = SDL_GetTicks();
	float a, rise;

	if (!osd_kind || !osdbar_envelope(now - osd_shown_at, now - osd_changed_at, &a, &rise))
		return;
	if (now - osd_changed_at < OSDBAR_HOLD_MS) osd_changed_at = now - OSDBAR_HOLD_MS;
}

void plat_osd_hold_done(void)
{
	const int pct = rumble_level_pct(rumble_menu());
	bool felt;

	if (osd_done_at) return;
	osd_done_at = SDL_GetTicks() ? SDL_GetTicks() : 1;
	/* The motor's tap, as the boost's opening is felt (src/levels.c), at
	 * MENU > Sound > Rumble's level; nothing with no motor, nor with Rumble
	 * off */
	felt = pct > 0 && plat_rumble_buzz((float)pct / 100.0f, DS_MS_ARM_TAP);
	fprintf(stderr, "osd: the hold done (%s), its mark in accent-ink, %s\n",
	        osd_kind == OSDBAR_MENU ? "MENU" : osd_kind == OSDBAR_UNLOCK ? "unlock"
	        : osd_kind == OSDBAR_HOME ? "Home" : osd_kind == OSDBAR_POWER ? "POWER" : "?",
	        felt ? "the motor's tap" : pct > 0 ? "no motor" : "Rumble off");
}

bool plat_osd_is_done(void)
{
	int kind, level;

	plat_osd_now(&kind, &level);
	return kind && osd_done_at;
}

/* The hold's done look, 0..1, on the pill's own way in */
static float osd_done(Uint32 now)
{
	if (!osd_done_at) return 0;
	return now - osd_done_at >= DS_MS_QUICK ? 1.0f : ds_out((float)(now - osd_done_at) / DS_MS_QUICK);
}

void plat_osd_now(int *kind, int *level)
{
	Uint32 now = SDL_GetTicks();
	float a, rise;
	const bool up = osd_kind && osdbar_envelope(now - osd_shown_at, now - osd_changed_at, &a, &rise);

	*kind = up ? osd_kind : 0;
	*level = up ? osd_val : 0;
}

/* ---- SELECT held as MENU: the settings pill over its hold -------------------
 *
 * Where SELECT held is the MENU Button (src/menubutton.h), its hold shows as
 * the pill's MENU kind (src/osdbar.h): filling over MB_HOLD_MS while SELECT
 * is held alone, full while it is MENU and nothing has taken it, MENU's key
 * as running text writes it on the left. Let go early, a button pressed
 * under it first (its chord, the hotkeys and the unlock), a chord of MENU's
 * under the hold (the screenshot, the lock, the backlight), or let go as
 * MENU, it goes at once, as POWER's does let go early: the menu opening is
 * what follows. One rule for the launcher's screens (here, at every poll's
 * end), a game (Diatom) and a port (portkeys). Not under the lock, where
 * MENU opens nothing and the unlock has its own pill (plat_menu_pill). */
static bool g_menu_pill;           /* the pill shows SELECT's hold */
static bool g_menu_pill_off;       /* the lock's screen: no MENU */

static int menu_pill_held(void)
{
	return g_menu_pill_off ? -1 : ie_select_hold(engine(), SDL_GetTicks());
}

static void menu_pill(void)
{
	const int held = menu_pill_held();

	if (held >= 0) {
		/* Said once a hold, as POWER's is */
		if (!g_menu_pill) fprintf(stderr, "menu: SELECT held as MENU, its pill up\n");
		/* Full: MENU, the check and the tap (plat_osd_show) */
		plat_osd_show(OSDBAR_MENU, osdbar_hold_lit((uint32_t)held, MB_HOLD_MS), OSDBAR_HOLD_STEPS);
		g_menu_pill = true;
	} else if (g_menu_pill) {
		g_menu_pill = false;
		fprintf(stderr, "menu: SELECT's pill down\n");
		/* Not a volume or brightness bar that came over it meanwhile */
		if (osd_kind == OSDBAR_MENU) plat_osd_fade();
	}
}

/* The ms to the pill's next segment while SELECT's hold fills it, -1 none */
static int menu_pill_next(void)
{
	const int held = menu_pill_held();

	return held < 0 ? -1 : osdbar_hold_next_ms((uint32_t)held, MB_HOLD_MS);
}

void plat_menu_pill(bool on)
{
	g_menu_pill_off = !on;
	menu_pill();
	home_pill();
}

/* ---- MENU+START, the way Home: the settings pill over its hold --------------
 *
 * tools/zyhome.c goes Home when MENU and START are held HOME_HOLD_MS
 * (src/homehold.h), and has no screen; so the one that owns it draws the
 * hold, as for SELECT's: the pill's Home kind (src/osdbar.h), the house's
 * outline on the left, filling over the hold from the moment both are held,
 * in either order, MENU the MENU Button as the engine reads it. Full, the
 * house goes solid with the motor's tap (plat_osd_show) as zyhome ends
 * what runs; let go early, it goes in fade.out at once and nothing happens
 * (MENU opens nothing either: the engine's home_edge). Not under the lock
 * (plat_menu_pill), where SELECT and START are the unlock's, with its own
 * pill. Over a game Diatom draws it, over a port portkeys. */
static bool g_home_pill;           /* the pill shows MENU+START's hold */

static int home_pill_held(void)
{
	return g_menu_pill_off ? -1 : ie_home_hold(engine(), SDL_GetTicks());
}

static void home_pill(void)
{
	const int held = home_pill_held();

	if (held >= 0) {
		if (!g_home_pill) fprintf(stderr, "home: MENU+START held, its pill up\n");
		/* Full: Home, the solid house and the tap (plat_osd_show) */
		plat_osd_show(OSDBAR_HOME, osdbar_hold_lit((uint32_t)held, HOME_HOLD_MS), OSDBAR_HOLD_STEPS);
		g_home_pill = true;
	} else if (g_home_pill) {
		g_home_pill = false;
		fprintf(stderr, "home: MENU+START's pill down\n");
		if (osd_kind == OSDBAR_HOME) plat_osd_fade();
	}
}

/* The ms to the pill's next segment while MENU+START's hold fills it */
static int home_pill_next(void)
{
	const int held = home_pill_held();

	return held < 0 ? -1 : osdbar_hold_next_ms((uint32_t)held, HOME_HOLD_MS);
}

/* The next tick the bar looks different: the coming frame while it slides or
 * fades, the start of the fade while it holds, and POWER's next segment
 * while a hold fills it. */
Uint32 plat_osd_until(void)
{
	Uint32 now = SDL_GetTicks();
	float a, rise;

	if (!osd_kind || !osdbar_envelope(now - osd_shown_at, now - osd_changed_at, &a, &rise))
		return UINT32_MAX;
	/* The boost charging, opening or folding, and the mark following the
	 * level: every frame until it stops (src/levels.c) */
	if ((osd_kind == OSDBAR_VOLUME || osd_kind == OSDBAR_BRIGHT) && levels_moving()) return now;
	/* A hold's check or padlock coming in: every frame of it */
	if (osd_done_at && now - osd_done_at < DS_MS_QUICK) return now;
	if (g_power_pill) {
		Uint32 next = now + osdbar_next_change(now - osd_shown_at, now - osd_changed_at);
		Uint32 step = now + plat_power_wait(OSDBAR_HOLD_MS);

		return step < next ? step : next;
	}
	if ((g_menu_pill && osd_kind == OSDBAR_MENU) || (g_home_pill && osd_kind == OSDBAR_HOME)) {
		Uint32 next = now + osdbar_next_change(now - osd_shown_at, now - osd_changed_at);
		const int seg = osd_kind == OSDBAR_HOME ? home_pill_next() : menu_pill_next();

		return seg >= 0 && now + (Uint32)seg < next ? now + (Uint32)seg : next;
	}
	return now + osdbar_next_change(now - osd_shown_at, now - osd_changed_at);
}

/* The bar's texture and the renderer it belongs to. A renderer is known by
 * its pointer, so one made after the last was destroyed can have the same
 * one: plat_osd_forget is how the device's plat_video_quit says it is gone,
 * before SDL frees the texture with it, or the next frame would update a
 * texture that is no longer there. */
static SDL_Texture *osd_tex;
static SDL_Renderer *osd_tex_for;

void plat_osd_forget(void)
{
	if (osd_tex) SDL_DestroyTexture(osd_tex);
	osd_tex = NULL;
	osd_tex_for = NULL;
}

/* What the launcher draws over every screen, under the bar (plat_set_overlay) */
static void (*g_overlay)(SDL_Renderer *r);
static bool osd_drawn;          /* plat_draw_osd ran since the last present */

void plat_set_overlay(void (*fn)(SDL_Renderer *r)) { g_overlay = fn; }

/* Each device's plat_present first: a frame that did not come through
 * plat_draw_osd (a cleared screen, a loading screen, a power screen) gets
 * the overlay here, last, so it is over everything on every frame */
void plat_overlay_present(SDL_Renderer *r)
{
	if (g_overlay && !osd_drawn) g_overlay(r);
	osd_drawn = false;
}

void plat_draw_osd(SDL_Renderer *r)
{
	if (g_overlay) g_overlay(r);
	osd_drawn = true;
	static uint32_t px[OSDBAR_W * OSDBAR_H];
	static osdbar_look drawn;
	Uint32 now = SDL_GetTicks();
	osdbar_look look;
	float a, rise;

	if (!osd_kind) return;
	if (!osdbar_envelope(now - osd_shown_at, now - osd_changed_at, &a, &rise)) {
		osd_kind = 0;
		levels_bar_gone();
		return;
	}
	if (osd_tex_for != r) {
		if (osd_tex) SDL_DestroyTexture(osd_tex);
		osd_tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC,
		                            OSDBAR_W, OSDBAR_H);
		osd_tex_for = NULL;
		if (!osd_tex) return;
		SDL_SetTextureBlendMode(osd_tex, SDL_BLENDMODE_BLEND);
		osd_tex_for = r;
		osd_dirty = true;
	}
	/* A theme that changed while the bar was up - Auto at night under a
	 * volume press, or the Appearance row itself - repaints it. osdbar_render
	 * would paint the new theme anyway, its own canvas being keyed on it; but
	 * the texture is only uploaded when something is dirty, and without this
	 * the bar would hold the old theme until the level next moved. */
	if (theme_index() != osd_theme) osd_dirty = true;
	/* The level's bar as the boost has it now (src/levels.c), moving while
	 * it charges or opens; POWER's as it was */
	if (osd_kind == OSDBAR_MENU) {
		/* MENU's three lines, the same on every handheld */
		osdbar_look_menu(&look, osd_val, osd_max);
	} else if (!levels_look(osd_kind, &look)) osdbar_look_plain(&look, osd_kind, osd_val, osd_max);
	look.done = osd_done(now);
	/* The side switch down: the volume's bar says Muted, not steps moving
	 * that play nothing (#482) */
	look.muted = osd_kind == OSDBAR_VOLUME && plat_muted();
	/* and its word, measured first, so the pill hugs the mark and it */
	static char word[64];
	TTF_Font *wf = ui_font(UI_F_MENU);
	if (look.muted) {
		ui_fit_text(wf, T(S_LEVELS_MUTED), word, sizeof word, OSDBAR_WORD_MAX);
		look.word_w = (float)ui_text_width(wf, word);
	}
	if (memcmp(&look, &drawn, sizeof look)) osd_dirty = true;
	if (osd_dirty) {
		osd_theme = theme_index();
		osdbar_render_look(px, OSDBAR_W, OSDBAR_H, OSDBAR_W, 1.0f, osd_theme, &look, 1.0f, false);
		SDL_UpdateTexture(osd_tex, NULL, px, OSDBAR_W * 4);
		drawn = look;
		osd_dirty = false;
	}
	SDL_SetTextureAlphaMod(osd_tex, (Uint8)(a * 255 + 0.5f));
	/* In the canvas's middle, as Diatom and portkeys put it on theirs */
	SDL_RenderCopyF(r, osd_tex, NULL,
	                &(SDL_FRect){ OSDBAR_X_ON(ZYPEROS_SCREEN_W), OSDBAR_Y - rise, OSDBAR_W, OSDBAR_H });
	/* Muted, the word after the mark, in **menu** **text**, at the bar's
	 * opacity, in the same frame as the pill it was measured for */
	if (look.muted) {
		const int x0 = OSDBAR_X_ON(ZYPEROS_SCREEN_W) + (int)(osdbar_word_x(&look) + 0.5f);
		const int mid = (int)(OSDBAR_Y - rise + 0.5f) + OSDBAR_WORD_CY;

		ui_text(r, wf, word, x0, ui_cap_y(wf, mid), -1,
		        ui_fade(ui_col(theme_at(osd_theme)->text, 255), a));
	}
}

/* ---- Date & Time ---------------------------------------------------------- */

bool plat_clock_set(time_t t)
{
	struct timeval tv = { .tv_sec = t, .tv_usec = 0 };

	if (settimeofday(&tv, NULL) != 0) {
		fprintf(stderr, "clock: settimeofday: %s\n", strerror(errno));
		return false;
	}
#ifdef __linux__
	/* The hardware clock keeps UTC, as the kernel reads it back at boot
	 * (CONFIG_RTC_HCTOSYS). Without this the time set here would last until
	 * the next power-off - on the Pixel 2, back to whatever the clock held
	 * before, 2018 on one never set. */
	{
		struct tm tm;
		struct rtc_time rt;
		int fd = open("/dev/rtc0", O_WRONLY | O_CLOEXEC);

		if (fd < 0) {
			fprintf(stderr, "clock: no hardware clock: %s\n", strerror(errno));
			return true;
		}
		gmtime_r(&t, &tm);
		memset(&rt, 0, sizeof rt);
		rt.tm_year = tm.tm_year; rt.tm_mon = tm.tm_mon; rt.tm_mday = tm.tm_mday;
		rt.tm_hour = tm.tm_hour; rt.tm_min = tm.tm_min; rt.tm_sec = tm.tm_sec;
		if (ioctl(fd, RTC_SET_TIME, &rt) != 0)
			fprintf(stderr, "clock: hardware clock: %s\n", strerror(errno));
		close(fd);
	}
#endif
	return true;
}

void plat_clock_zone(const char *id)
{
	if (!id || !id[0]) return;
	setenv("TZ", id, 1);
	tzset();
}

/* ---- this handheld's place on its cable's network (cableid.h) ------------ */
/* Made once, on whichever thread asks first (the cable's network thread can,
 * beside the main one), and the same for the rest of the start. The device's
 * id is its profile's, as plastron's gadget scripts name it to
 * tools/cableid.c; its card folder keeps a made value where the device tree
 * has no serial. Desk mode has neither: a fixed serial for the worn device,
 * so the shots and the checks see one handheld's own name and address. */
static cable_id       g_cable_id;
static pthread_once_t g_cable_once = PTHREAD_ONCE_INIT;

static void cable_id_make(void)
{
	char serial[64] = "";
#ifdef ZYPEROS_DESK
	const char *e = getenv("ZYPEROS_DESK_SERIAL");

	snprintf(serial, sizeof serial, "%s", e && *e ? e : CABLEID_TEST_SERIAL);
#else
	char keep[320], conf[600];
	const char *keeps[2];

	snprintf(keep, sizeof keep, "%s/" CABLEID_KEEP_NAME, P_USERDATA);
	keeps[0] = keep;
	keeps[1] = CABLEID_RUN_KEEP;
	if (!cableid_serial(CABLEID_DT_SERIAL, keeps, 2, serial, sizeof serial))
		fprintf(stderr, "cable: no serial and no random value for this handheld's cable address\n");
#endif
	if (!cableid_make(plat_profile()->id, serial, &g_cable_id)) {
		fprintf(stderr, "cable: no cable address for %s\n", plat_profile()->id);
		return;
	}
	fprintf(stderr, "cable: %s.local, %s (the computer %s), usb0 %s\n", g_cable_id.name,
	        g_cable_id.addr, g_cable_id.peer, g_cable_id.dev_mac);
#ifndef ZYPEROS_DESK
	/* udhcpd's file for the cable, which the gadget script writes at boot
	 * (tools/cableid.c): written here where it is not, so the launcher's own
	 * bring-up of the cable gives the computer this address on a system
	 * from before the script did */
	if (access(CABLEID_UDHCPD_CONF, F_OK) != 0 &&
	    cableid_udhcpd_conf(&g_cable_id, CABLEID_UDHCPD_LEASES, conf, sizeof conf) &&
	    cableid_write(CABLEID_UDHCPD_CONF, conf))
		fprintf(stderr, "cable: %s written, the system had none\n", CABLEID_UDHCPD_CONF);
#endif
}

const cable_id *plat_cable_id(void)
{
	pthread_once(&g_cable_once, cable_id_make);
	return &g_cable_id;
}
