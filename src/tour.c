/* SPDX-License-Identifier: GPL-3.0-only */
/* The tutorial's steps: what each waits for, what a press plays and when the
 * next comes on, and where every clock the drawing reads is. No SDL;
 * src/tourdraw.c draws it. See src/tour.h.
 *
 * Ported from the tutorial lab's model (tour.js), which was ported from the
 * first of this file: the same numbers, so what I pressed through there
 * is what the handheld does. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "clamp.h"
#include "design.h"
#include "i18n.h"
#include "tour.h"
#include "powerhold.h"
#include "menukeys.h"   /* mk_secs: Hold to Unlock's seconds as written */

/* ---- the clocks ----------------------------------------------------------- */

/* Presses this early in a step are the last step's thumb still on its way
 * off the button, not an answer to this one. */
#define DEAF_MS        250
/* The finish waits a beat longer, so the A that ends the power step's reward
 * does not skip the party. */
#define FINISH_DEAF_MS 600
/* The move step wants two moves: one can be an accident. */
#define MOVES_WANTED   2
/* A demonstration loop starts this long after its step comes on, so the step
 * is read before its button presses itself. */
#define LOOP_DELAY_MS  500
/* The welcome and the finish: their A presses itself every LOOP_A_MS, from
 * LOOP_A_AT into the screen, as a step's glyph does. */
#define LOOP_A_AT      (120 + 1600)
#define LOOP_A_MS      2800
/* The move step's loop: the shelf steps right and back. */
#define MOVE_LOOP_MS   2800
/* The volume and brightness steps' loop: a stand-in bar comes in and steps
 * up twice. */
#define LEVEL_LOOP_MS  3000
/* Leave a Game's and Lock the Screen's loops: tour.h's TOUR_QUIT_* and
 * TOUR_LOCK_*, which src/tourdraw.c's stages follow */
#define QUIT_LOOP_MS   TOUR_QUIT_LOOP_MS
#define LOCK_LOOP_MS   TOUR_LOCK_LOOP_MS
#define UNLOCK_LOOP_MS TOUR_UNLOCK_LOOP_MS

/* ---- the steps ------------------------------------------------------------ */

static const tour_loop LOOP_A = {
	TP_A, 600, 760, 600, DS_MS_LAUNCH, TC_IN, 2500, false, 260, TC_FADE, 3400 };
static const tour_loop LOOP_B = {
	TP_B, 700, 860, 700, DS_MS_MOVE, TC_OUT, 2400, false, 260, TC_FADE, 3200 };
static const tour_loop LOOP_Y = {
	TP_Y, 600, 760, 600, DS_MS_QUICK, TC_OUT, 2200, false, DS_MS_FADE_OUT, TC_FADE, 3000 };
static const tour_loop LOOP_X = {
	TP_X, 600, 760, 600, DS_MS_TURN, TC_TURN, 2600, true, DS_MS_TURN, TC_TURN, 3600 };
/* The menu opens at MENU's release: on the Pixel 2 that is when MENU comes
 * (src/device/pixel2.c, key_event); on the Brick it opens at the press, which
 * tour_loop_now says. */
static const tour_loop LOOP_MENU = {
	TP_MENU, 600, 760, 760, DS_MS_MOVE, TC_OUT, 2400, true, DS_MS_EXIT, TC_IN, 3200 };
static const tour_loop LOOP_SELECT = {
	TP_SELECT, 600, 760, 600, DS_MS_MOVE, TC_OUT, 2400, true, DS_MS_FADE_OUT, TC_FADE, 3200 };
/* anim_poweroff small, its 900 ms after 150 of the shelf going. */
static const tour_loop LOOP_POWER = {
	TP_POWER, 600, 760, 600, 1100, TC_FADE, 2900, false, 300, TC_FADE, 3600 };

/* A step's words, by their IDs (NO_TEXT for none), which tour_step_info
 * says in the language that is on; its glyph's letter or word and the
 * buttons a wrong press's answer names are as printed, in every language. */
#define NO_TEXT S_COUNT

typedef struct {
	str_id      title, line, line_fn, note, note_done;
	tour_glyph  glyph;
	const char *label;
	str_id      want;          /* "Try %s.": words, or NO_TEXT and */
	const char *want_key;      /* a button by its printed name */
	const char *want_fn;
	const tour_loop *loop;
} step_def;

/* The sticks step's measure, where it is (tour_sticks_at): its words */
static int g_sticks_stage, g_sticks_stick;
/* Get Online's way, where it is and the adapter's port (tour_set_net,
 * tour_net_at, tour_net_port): its words */
static tour_net g_net;
static int g_net_stage;
static bool g_net_otg;

/* MENU's chords, for the MENU lesson and the lock's (tour_menu_keys), and
 * how long SELECT and START open the lock (tour_lock_hold) */
static in_button g_mk_key[2] = { IN_L1, IN_L2 };
static char g_mk_said[2][16] = { "MENU+L1", "MENU+L2" };
static unsigned g_lock_hold_ms = 2000;

static const step_def STEPS[TOUR_STEPS] = {
	/* The language: his hello in the language under the cursor, the A on
	 * the focused row (src/tourdraw.c) */
	[TOUR_LANG]    = { S_TOUR_LANG_HELLO, NO_TEXT,
	                   NO_TEXT, NO_TEXT, NO_TEXT, TG_FACE, "A", NO_TEXT, "A", NULL, NULL },
	/* The welcome's and the finish's lines are two, "\n" between */
	[TOUR_WELCOME] = { S_TOUR_WELCOME_TITLE, S_TOUR_WELCOME_LINES,
	                   NO_TEXT, NO_TEXT, NO_TEXT, TG_FACE, "A", NO_TEXT, "A", NULL, NULL },
	/* The shoulders as a note on the two lessons they belong with, each
	 * pair lit on the handheld (my follow-up to #90): L1/R1 jump on the
	 * home, L2/R2 change the song - MP4's while it plays, the menu music's
	 * otherwise. Move Around's L1/R1 jump its little shelf as the note
	 * says, with no wrong press and no move counted: its line asks for
	 * LEFT or RIGHT. Music takes SELECT alone. */
	[TOUR_MOVE]    = { S_TOUR_MOVE_TITLE, S_TOUR_MOVE_LINE,
	                   NO_TEXT, S_TOUR_MOVE_NOTE, NO_TEXT, TG_DPAD, NULL, S_TOUR_TRY_LEFT_RIGHT, NULL,
	                   NULL, NULL },
	[TOUR_A]       = { S_TOUR_A_TITLE, S_TOUR_A_LINE,
	                   NO_TEXT, NO_TEXT, NO_TEXT, TG_FACE, "A", NO_TEXT, "A", NULL, &LOOP_A },
	[TOUR_B]       = { S_TOUR_B_TITLE, S_TOUR_B_LINE,
	                   NO_TEXT, NO_TEXT, NO_TEXT, TG_FACE, "B", NO_TEXT, "B", NULL, &LOOP_B },
	[TOUR_X]       = { S_TOUR_X_TITLE, S_TOUR_X_LINE,
	                   NO_TEXT, NO_TEXT, NO_TEXT, TG_FACE, "X", NO_TEXT, "X", NULL, &LOOP_X },
	/* After the details, since Favorite is a row of theirs: Y on the shelf
	 * starts a game without its resume point (2026-11-08). The heart that
	 * pops is the one a favorite gets. */
	[TOUR_Y]       = { S_TOUR_Y_TITLE, S_TOUR_Y_LINE,
	                   NO_TEXT, NO_TEXT, NO_TEXT, TG_FACE, "Y", NO_TEXT, "Y", NULL, &LOOP_Y },
	/* MENU's chords on every screen as its note (2026-11-22: in the
	 * tutorial too), as the shoulders ride on Move Around and Music; the
	 * handheld lights MENU alone, so it stays turned to MENU */
	[TOUR_MENU]    = { S_TOUR_MENU_TITLE, S_TOUR_MENU_LINE,
	                   NO_TEXT, S_TOUR_MENU_NOTE, NO_TEXT, TG_PILL, "MENU", NO_TEXT, "MENU", NULL,
	                   &LOOP_MENU },
	/* MENU's two other jobs, after it (the Pixel 2 test of 1.1.1-test.2):
	 * leaving a game, MENU and then X, as the in-game menu's Quit does from
	 * anywhere on it; and the lock, MENU held with its button on every
	 * screen, which the tutorial takes in place of the launcher's lock and
	 * shows on its stage, and the next lesson opens with SELECT and START
	 * held (the test of 1.1.1-test.3: the real lock blocked the tutorial).
	 * Loops of their own. */
	[TOUR_QUIT]    = { S_TOUR_QUIT_TITLE, S_TOUR_QUIT_LINE,
	                   NO_TEXT, S_TOUR_QUIT_NOTE, NO_TEXT, TG_KEYS, "MENU, X", NO_TEXT, "MENU", NULL,
	                   NULL },
	[TOUR_LOCK]    = { S_TOUR_LOCK_TITLE, S_TOUR_LOCK_LINE,
	                   NO_TEXT, S_TOUR_LOCK_NOTE, NO_TEXT, TG_KEYS, "MENU+L2", NO_TEXT, "MENU+L2", NULL,
	                   NULL },
	[TOUR_UNLOCK]  = { S_TOUR_UNLOCK_TITLE, S_TOUR_UNLOCK_LINE,
	                   NO_TEXT, NO_TEXT, NO_TEXT, TG_KEYS, "SELECT+START", NO_TEXT, "SELECT+START", NULL,
	                   NULL },
	[TOUR_SELECT]  = { S_TOUR_SELECT_TITLE, S_TOUR_SELECT_LINE,
	                   NO_TEXT, S_TOUR_SELECT_NOTE, NO_TEXT, TG_PILL,
	                   "SELECT", NO_TEXT, "SELECT", NULL, &LOOP_SELECT },
	[TOUR_VOL]     = { S_TOUR_VOL_TITLE, S_TOUR_VOL_LINE,
	                   NO_TEXT, NO_TEXT, NO_TEXT, TG_ROCKER, NULL, S_TOUR_TRY_VOL, NULL, NULL,
	                   NULL },
	/* The Pixel 2's chord is MENU+VOL, as MENU > Controls names it and as
	 * its glyph is drawn, the MENU pill and the rocker */
	[TOUR_BRIGHT]  = { S_TOUR_BRIGHT_TITLE, S_TOUR_BRIGHT_LINE,
	                   S_TOUR_BRIGHT_LINE_FN, NO_TEXT, NO_TEXT, TG_CHORD, NULL,
	                   S_TOUR_TRY_F1_F2, NULL, "MENU+VOL", NULL },
	[TOUR_POWER]   = { S_TOUR_POWER_TITLE, S_TOUR_POWER_LINE, NO_TEXT,
	                   S_TOUR_POWER_NOTE, S_TOUR_POWER_NOTE_DONE,
	                   TG_POWER, NULL, NO_TEXT, "POWER", NULL, &LOOP_POWER },
	/* The sticks' calibration: its words are the measure's, where it is
	 * (tour_sticks_at), the calibration screen's own; no loop, the stage
	 * is the measure itself */
	[TOUR_STICKS]  = { S_TOUR_STICKS_TITLE, S_STICKS_REST, NO_TEXT,
	                   S_STICKS_REST_NOTE, S_TOUR_STICKS_DONE,
	                   TG_STICK, "L3", NO_TEXT, NULL, NULL, NULL },
	/* Get Online: its words are the way's and where it is (tour_net_at);
	 * no glyph and no loop, the stage is the caller's list or the adapter */
	[TOUR_ONLINE]  = { S_TOUR_NET_JOIN_TITLE, S_TOUR_NET_JOIN_LINE, NO_TEXT,
	                   S_TOUR_NET_JOIN_NOTE, NO_TEXT, TG_FACE, NULL, NO_TEXT, NULL, NULL, NULL },
	/* The choices: no glyph, the choices themselves side by side, and the
	 * row MENU keeps them in named in the note. */
	[TOUR_THEME]   = { S_TOUR_THEME_TITLE, S_TOUR_CHOICE_LOOK, NO_TEXT,
	                   S_TOUR_THEME_NOTE, NO_TEXT, TG_FACE, NULL,
	                   S_TOUR_TRY_CHOICE, NULL, NULL, NULL },
	[TOUR_HOME]    = { S_TOUR_HOME_TITLE, S_TOUR_CHOICE_LOOK, NO_TEXT,
	                   S_TOUR_HOME_NOTE, NO_TEXT, TG_FACE, NULL,
	                   S_TOUR_TRY_CHOICE, NULL, NULL, NULL },
	[TOUR_SOUNDS]  = { S_TOUR_SOUNDS_TITLE, S_TOUR_CHOICE_LISTEN, NO_TEXT,
	                   S_TOUR_SOUNDS_NOTE, NO_TEXT, TG_FACE, NULL,
	                   S_TOUR_TRY_CHOICE, NULL, NULL, NULL },
	[TOUR_MUSIC]   = { S_TOUR_MUSIC_TITLE, S_TOUR_CHOICE_LISTEN, NO_TEXT,
	                   S_TOUR_MUSIC_NOTE, NO_TEXT, TG_FACE, NULL,
	                   S_TOUR_TRY_CHOICE, NULL, NULL, NULL },
	[TOUR_FINISH]  = { S_TOUR_FINISH_TITLE, S_TOUR_FINISH_LINES,
	                   NO_TEXT, NO_TEXT, NO_TEXT, TG_FACE, "A", NO_TEXT, "A", NULL, NULL },
};

static const char *said(str_id id)
{
	return id == NO_TEXT ? NULL : T(id);
}

/* The MENU key's word as the handheld prints it (dev_menu_word: FN on the
 * R36S), in the words that name the key: MENU's lesson, the brightness
 * chord's, Zyper's answers in it. The command line's names (tour_key_name)
 * stay MENU. */
static const char *g_menu_word = "MENU";

void tour_menu_word(const char *w)
{
	g_menu_word = w && *w ? w : "MENU";
}

/* MENU opened by holding its button (the MENU Button's Hold SELECT,
 * src/menubutton.h): the lines that say "press" it say "hold" */
static bool g_menu_held;

void tour_menu_held(bool held)
{
	g_menu_held = held;
}

/* The line that says how MENU is opened, held where it is held */
static str_id menu_line(str_id id)
{
	if (!g_menu_held) return id;
	if (id == S_TOUR_MENU_LINE) return S_TOUR_MENU_LINE_HOLD;
	if (id == S_TOUR_QUIT_LINE) return S_TOUR_QUIT_LINE_HOLD;
	return id;
}

/* `id`'s words with the MENU key's word for its %s, into `buf` */
static const char *with_menu(char *buf, size_t n, str_id id)
{
	if (id == NO_TEXT) return NULL;
	snprintf(buf, n, T(id), g_menu_word);
	return buf;
}

static const char *key_said(tour_key k);
static const char *lock_key_name(void);

const tour_info *tour_step_info(tour_step s)
{
	/* A step's own, so two steps' can be held at once (the reward going
	 * and the step coming); said again at every call, a few loads, so a
	 * change of language is the next frame's */
	static tour_info info[TOUR_STEPS];
	/* The words that name the MENU key, said with its word */
	static char line[TOUR_STEPS][192], line_fn[TOUR_STEPS][192], want_fn[TOUR_STEPS][24];
	static char lock_label[24], lock_want[24], unlock_line[192];
	const step_def *d;
	const char *wk, *wf;

	if (s < 0 || s >= TOUR_STEPS) s = TOUR_WELCOME;
	d = &STEPS[s];
	wk = d->want_key && !strcmp(d->want_key, "MENU") ? g_menu_word : d->want_key;
	if (s == TOUR_LOCK) {
		/* The lock's button as MENU > System > Hotkeys has it: the glyph
		 * by its name ("MENU+L2"), the words with the key's own word */
		snprintf(lock_label, sizeof lock_label, "MENU+%s", lock_key_name());
		snprintf(lock_want, sizeof lock_want, "%s+%s", g_menu_word, lock_key_name());
		wk = lock_want;
	}
	wf = d->want_fn;
	if (wf && !strncmp(wf, "MENU+", 5)) {
		snprintf(want_fn[s], sizeof want_fn[s], "%s%s", g_menu_word, wf + 4);
		wf = want_fn[s];
	}
	info[s] = (tour_info){ said(d->title),
	                       /* POWER held, when MENU > Power Button is Hold
	                        * (src/powerhold.h): the step lands on the hold */
	                       s == TOUR_POWER && powerhold_mode() ? T(S_TOUR_POWER_LINE_HOLD)
	                       : s == TOUR_MENU || s == TOUR_QUIT ? with_menu(line[s], sizeof line[s], menu_line(d->line))
	                                        : said(d->line),
	                       with_menu(line_fn[s], sizeof line_fn[s], d->line_fn), said(d->note),
	                       said(d->note_done), d->glyph, d->label,
	                       d->want == NO_TEXT ? wk : T(d->want), wf, d->loop };
	if (s == TOUR_STICKS) {
		static const str_id line[3][2] = { { S_STICKS_REST, S_STICKS_REST },
		                                   { S_STICKS_SPIN_LEFT, S_STICKS_SPIN_RIGHT },
		                                   { S_STICKS_HOLD, S_STICKS_HOLD } };
		const int stage = g_sticks_stage < 0 || g_sticks_stage > 2 ? 0 : g_sticks_stage;
		const int stick = g_sticks_stick ? 1 : 0;

		info[s].line = T(line[stage][stick]);
		info[s].note = T(stage == 0 ? S_STICKS_REST_NOTE : stage == 1 ? S_STICKS_SPIN_NOTE
		                 : stick ? S_STICKS_HOLD_SAVE : S_STICKS_HOLD_NEXT);
		info[s].label = stick ? "R3" : "L3";
	}
	if (s == TOUR_ONLINE && g_net == TOUR_NET_ADAPTER) {
		/* The adapter step: where it goes, the phone's tethering as the
		 * other way in its note; once one is in, that it was found */
		info[s].title = T(S_TOUR_NET_ADAPTER_TITLE);
		info[s].line = T(g_net_stage == TOUR_PLUG_IN ? S_TOUR_NET_ADAPTER_FOUND
		                 : g_net_otg ? S_TOUR_NET_ADAPTER_LINE_OTG : S_TOUR_NET_ADAPTER_LINE_USBC);
		info[s].note = g_net_stage == TOUR_PLUG_IN ? NULL : T(S_TOUR_NET_ADAPTER_NOTE);
	} else if (s == TOUR_ONLINE && g_net_stage == TOUR_NET_JOINED) {
		info[s].line = T(S_TOUR_NET_JOIN_LINE_DONE);
	}
	if (s == TOUR_MENU) {
		static char note[200], shot[24];

		snprintf(shot, sizeof shot, "%s+%s", g_menu_word, key_said(tour_key_of(g_mk_key[0])));
		snprintf(note, sizeof note, T(S_TOUR_MENU_NOTE), shot);
		info[s].note = note;
	}
	if (s == TOUR_LOCK) {
		snprintf(line[s], sizeof line[s], T(d->line), g_menu_word, lock_key_name());
		info[s].line = line[s];
		info[s].label = lock_label;
	}
	if (s == TOUR_UNLOCK) {
		/* Hold to Unlock's seconds, "0.5" or "0,5" as the language writes */
		char secs[12];

		mk_secs(g_lock_hold_ms, i18n_decimal_comma(), secs, sizeof secs);
		snprintf(unlock_line, sizeof unlock_line, T(d->line), secs);
		info[s].line = unlock_line;
	}
	return &info[s];
}

void tour_menu_keys(in_button shot, in_button lock, const char *shot_said, const char *lock_said)
{
	g_mk_key[0] = shot;
	g_mk_key[1] = lock;
	snprintf(g_mk_said[0], sizeof g_mk_said[0], "%s", shot_said);
	snprintf(g_mk_said[1], sizeof g_mk_said[1], "%s", lock_said);
}

in_button tour_menu_key(int i)
{
	return i == 0 || i == 1 ? g_mk_key[i] : IN_NONE;
}

void tour_lock_hold(unsigned ms)
{
	g_lock_hold_ms = ms ? ms : 2000;
}

/* Each choice's names, MENU's row values in the order its setting steps
 * through them. */
static const struct { int n; str_id name[TOUR_CHOICE_MAX]; } CHOICES[TOUR_CHOICES] = {
	{ 2, { S_TOUR_CHOICE_LIGHT, S_TOUR_CHOICE_DARK } },
	{ 3, { S_TOUR_CHOICE_SPOTLIGHT, S_TOUR_CHOICE_GALLERY, S_TOUR_CHOICE_GRID } },
	{ 4, { S_TOUR_CHOICE_WOOD, S_TOUR_CHOICE_GLASS, S_TOUR_CHOICE_BUBBLE, S_TOUR_CHOICE_OFF } },
	{ 2, { S_TOUR_CHOICE_ON, S_TOUR_CHOICE_OFF } },
};

int tour_choice_of(tour_step s)
{
	return s >= TOUR_FIRST_CHOICE && s < TOUR_FIRST_CHOICE + TOUR_CHOICES
	       ? (int)(s - TOUR_FIRST_CHOICE) : -1;
}

int tour_choice_count(tour_step s)
{
	const int c = tour_choice_of(s);

	return c < 0 ? 0 : CHOICES[c].n;
}

const char *tour_choice_name(tour_step s, int i)
{
	const int c = tour_choice_of(s);

	return c < 0 || i < 0 || i >= CHOICES[c].n ? "" : T(CHOICES[c].name[i]);
}

/* Section 12 allows "!" in Zyper's bubble, and only there. */
static const str_id CHEERS[] = {
	S_TOUR_CHEER_NICE, S_TOUR_CHEER_GOT_IT, S_TOUR_CHEER_WOOF, S_TOUR_CHEER_PERFECT,
	S_TOUR_CHEER_GOOD_ONE,
};
#define CHEERS_N (int)(sizeof CHEERS / sizeof CHEERS[0])

const char *tour_cheer(int i)
{
	return T(CHEERS[(i % CHEERS_N + CHEERS_N) % CHEERS_N]);
}

/* The button's own name, for "That's X.": as printed, in every language;
 * the d-pad's four and the levels' keys have none printed, and are words
 * (KEY_WORDS) */
static const char *const KEY_NAME[TK_KEYS] = {
	[TK_A] = "A", [TK_B] = "B", [TK_X] = "X", [TK_Y] = "Y",
	[TK_L1] = "L1", [TK_R1] = "R1", [TK_L2] = "L2", [TK_R2] = "R2",
	[TK_START] = "START", [TK_SELECT] = "SELECT", [TK_MENU] = "MENU",
	[TK_POWER] = "POWER", [TK_L3] = "L3", [TK_R3] = "R3",
	/* no button, and never a wrong press: the lock taken and opened */
	[TK_LOCK] = "lock",
	/* nor the screenshot taken */
	[TK_SHOT] = "screenshot",
	/* nor HOME, which goes Home */
	[TK_HOME] = "HOME",
};
static const str_id KEY_WORDS[TK_KEYS] = {
	[TK_UP] = S_TOUR_KEY_UP, [TK_DOWN] = S_TOUR_KEY_DOWN,
	[TK_LEFT] = S_TOUR_KEY_LEFT, [TK_RIGHT] = S_TOUR_KEY_RIGHT,
	[TK_VOL] = S_TOUR_KEY_VOLUME, [TK_BRIGHT] = S_TOUR_KEY_BRIGHTNESS,
	[TK_RS_LEFT] = S_TOUR_KEY_RIGHT_STICK_LEFT, [TK_RS_RIGHT] = S_TOUR_KEY_RIGHT_STICK_RIGHT,
	[TK_RS_UP] = S_TOUR_KEY_RIGHT_STICK_UP, [TK_RS_DOWN] = S_TOUR_KEY_RIGHT_STICK_DOWN,
};

/* In English whatever is on, for the command line (--tour-wrong) */
const char *tour_key_name(tour_key k)
{
	if (k < 0 || k >= TK_KEYS) return "";
	return KEY_NAME[k] ? KEY_NAME[k] : T_en(KEY_WORDS[k]);
}

/* As the answer says it, in the language that is on */
static const char *key_said(tour_key k)
{
	if (k == TK_MENU) return g_menu_word;
	return KEY_NAME[k] ? KEY_NAME[k] : T(KEY_WORDS[k]);
}

/* The lock's button with MENU, as printed: L2 until Hotkeys says another */
static const char *lock_key_name(void)
{
	const tour_key k = tour_key_of(g_mk_key[1]);

	return k >= 0 && k < TK_KEYS && KEY_NAME[k] ? KEY_NAME[k] : "L2";
}

/* ---- the launcher's buttons ------------------------------------------------ */

/* L2 and R2 are keys of the tutorial's like L1 and R1: no step asks for
 * them, so a press of one is a wrong press in every step, Music's too. Music's
 * note names them and the handheld shows them pressed (tour_hands). The
 * Pixel 2's device layer reads L2+R2 together itself, for the battery level,
 * and then sends neither. */
tour_key tour_key_of(in_button b)
{
	/* Every button, no default: one left out does not compile clean
	 * (-Wswitch), and tools/inmodel-check.c holds each to its answer */
	switch (b) {
	case IN_LEFT:     return TK_LEFT;
	case IN_RIGHT:    return TK_RIGHT;
	case IN_UP:       return TK_UP;
	case IN_DOWN:     return TK_DOWN;
	case IN_ACCEPT:   return TK_A;
	case IN_BACK:     return TK_B;
	case IN_X:        return TK_X;
	case IN_Y:        return TK_Y;
	case IN_L1:       return TK_L1;
	case IN_R1:       return TK_R1;
	case IN_START:    return TK_START;
	case IN_SELECT:   return TK_SELECT;
	case IN_MENU:     return TK_MENU;
	case IN_VOLUP:
	case IN_VOLDN:    return TK_VOL;
	case IN_BRIGHTUP:
	case IN_BRIGHTDN: return TK_BRIGHT;
	case IN_POWER:    return TK_POWER;
	case IN_L2:       return TK_L2;
	case IN_R2:       return TK_R2;
	case IN_L3:       return TK_L3;
	case IN_R3:       return TK_R3;
	case IN_RS_LEFT:  return TK_RS_LEFT;
	case IN_RS_RIGHT: return TK_RS_RIGHT;
	case IN_RS_UP:    return TK_RS_UP;
	case IN_RS_DOWN:  return TK_RS_DOWN;
	case IN_HOME:     return TK_HOME;
	case IN_COUNT:
	case IN_NONE:     break;
	}
	return TK_KEYS;
}

const tour_little TOUR_LITTLE[TOUR_LITTLE_N] = {
	{ "Game Boy", 0x7E9B47 }, { "NES", 0xC4443A }, { "SNES", 0x816EBA },
	{ "Game Boy Color", 0xE0B23A }, { "Neo Geo Pocket Color", 0x00AA4F },
};

/* ---- the clocks the drawing reads ----------------------------------------- */

static float curve(tour_curve c, float k)
{
	k = clamp01(k);
	switch (c) {
	case TC_OUT:  return ds_out(k);
	case TC_IN:   return ds_in(k);
	case TC_TURN: return ds_turn(k);
	default:      return k;
	}
}

/* Signed ms from `at` to `now`, so a time still to come is below 0. */
static int since(uint32_t now, uint32_t at) { return (int)(int32_t)(now - at); }

float tour_ease(tour_curve c, uint32_t now, uint32_t at, int ms)
{
	int t = since(now, at);

	if (t < 0) return 0.0f;
	if (ms <= 0) return 1.0f;
	return curve(c, (float)t / (float)ms);
}

int tour_loop_time(const tour *t, int period, uint32_t now)
{
	int ms = since(now, t->step_at) - LOOP_DELAY_MS;

	return ms < 0 || period <= 0 ? 0 : ms % period;
}

/* A part pressed `t0` ms into a loop and let go at `t1`, in **press**. */
static float press_window(int tl, int t0, int t1)
{
	if (tl < t0) return 0.0f;
	if (tl < t1) return curve(TC_OUT, (float)(tl - t0) / DS_MS_PRESS);
	return 1.0f - curve(TC_OUT, (float)(tl - t1) / DS_MS_PRESS);
}

/* When the loop's press acts: the menu at MENU's release where MENU comes on
 * release, at the press on the Brick. */
static int loop_act(const tour *t, const tour_loop *L)
{
	return L->part == TP_MENU && !t->menu_release ? L->press_at : L->act;
}

tour_loop_at tour_loop_now(const tour *t, uint32_t now)
{
	const tour_loop *L = STEPS[t->step].loop;
	tour_loop_at out = { 0.0f, 0.0f };
	int tl, act;

	if (!L) return out;
	tl = tour_loop_time(t, L->period, now);
	act = loop_act(t, L);
	if (tl >= act) out.a = curve(L->curve, (float)(tl - act) / (float)L->dur);
	if (tl >= L->hold) {
		float k = clamp01((float)(tl - L->hold) / (float)L->back_ms);

		if (L->reverse) out.a = 1.0f - curve(L->back_curve, k);
		else out.back = k;
		if (k >= 1.0f) out.a = out.back = 0.0f;
	}
	return out;
}

float tour_real_a(const tour *t, uint32_t now)
{
	const tour_loop *L = STEPS[t->step].loop;

	if (!L) return 1.0f;
	return t->a0 + (1.0f - t->a0) * tour_ease(L->curve, now, t->done_at, L->dur);
}

float tour_shelf_pos(const tour *t, uint32_t now)
{
	return t->pos_from + ((float)t->pos - t->pos_from)
	       * tour_ease(TC_OUT, now, t->moved_at, DS_MS_MOVE);
}

/* Move Around's demonstration: a step right and back as the d-pad's arms
 * press (demo_press), in **move** */
static float move_demo_pos(const tour *t, uint32_t now)
{
	const int tl = tour_loop_time(t, MOVE_LOOP_MS, now);

	if (tl < 1700)
		return tl < 600 ? 0.0f : tour_ease(TC_OUT, (uint32_t)tl, 600, DS_MS_MOVE);
	return 1.0f - tour_ease(TC_OUT, (uint32_t)tl, 1700, DS_MS_MOVE);
}

/* Whether Move Around still shows its demonstration: no move or jump of
 * the player's yet, and not landed */
static bool move_demo_on(const tour *t)
{
	return t->step == TOUR_MOVE && !t->done && t->moves == 0 && !t->jumped;
}

float tour_move_shelf_pos(const tour *t, uint32_t now)
{
	return move_demo_on(t) ? move_demo_pos(t, now) : tour_shelf_pos(t, now);
}

/* The player's first press in Move Around takes the shelf from the
 * demonstration where it is drawn, its card the nearest one: where the
 * press starts from, which it returns */
static float take_shelf(tour *t, uint32_t now)
{
	const float at = tour_move_shelf_pos(t, now);

	if (move_demo_on(t)) t->pos = (int)lroundf(at);
	return at;
}

float tour_focus_pos(const tour *t, uint32_t now)
{
	return tour_shelf_pos(t, now);
}

tour_part tour_part_of(in_button b)
{
	/* Every button, no default, as tour_key_of: the glyph a press lights */
	switch (b) {
	case IN_LEFT:     return TP_LEFT;
	case IN_RIGHT:    return TP_RIGHT;
	case IN_UP:       return TP_UP;
	case IN_DOWN:     return TP_DOWN;
	case IN_ACCEPT:   return TP_A;
	case IN_BACK:     return TP_B;
	case IN_X:        return TP_X;
	case IN_Y:        return TP_Y;
	case IN_L1:       return TP_L1;
	case IN_R1:       return TP_R1;
	case IN_L2:       return TP_L2;
	case IN_R2:       return TP_R2;
	case IN_START:    return TP_START;
	case IN_SELECT:   return TP_SELECT;
	case IN_MENU:     return TP_MENU;
	case IN_VOLUP:    return TP_VOLUP;
	case IN_VOLDN:    return TP_VOLDN;
	case IN_BRIGHTUP: return TP_F2;
	case IN_BRIGHTDN: return TP_F1;
	case IN_POWER:    return TP_POWER;
	case IN_L3:
	case IN_R3:
	case IN_RS_LEFT:
	case IN_RS_RIGHT:
	case IN_RS_UP:
	case IN_RS_DOWN:
	case IN_HOME:
	case IN_COUNT:
	case IN_NONE:     break;
	}
	return TP_PARTS;
}

/* The demonstration's half of a part's press: the step's loop pressing its
 * own button, while the step waits for the player's. */
static float demo_press(const tour *t, tour_part p, uint32_t now)
{
	const step_def *st = &STEPS[t->step];
	int tl;

	if (t->step == TOUR_LANG) return 0.0f;
	if (t->step == TOUR_WELCOME || t->step == TOUR_FINISH) {
		int ms = since(now, t->step_at) - LOOP_A_AT;

		return p == TP_A ? press_window(ms < 0 ? 0 : ms % LOOP_A_MS, 900, 1060) : 0.0f;
	}
	if (t->done || ((t->step == TOUR_MOVE || t->step == TOUR_QUIT) && t->moves > 0)) return 0.0f;
	/* ...and Move Around's after a jump of the player's too */
	if (t->step == TOUR_MOVE && t->jumped) return 0.0f;
	if (t->step == TOUR_QUIT) {
		/* MENU, and X once the menu is open (tourdraw's quit_demo) */
		tl = tour_loop_time(t, QUIT_LOOP_MS, now);
		return p == TP_MENU ? press_window(tl, TOUR_QUIT_MENU_AT, TOUR_QUIT_MENU_AT + 160)
		     : p == TP_X    ? press_window(tl, TOUR_QUIT_X_AT, TOUR_QUIT_X_AT + 160) : 0.0f;
	}
	if (t->step == TOUR_LOCK) {
		/* MENU held over its button's press (tourdraw's lock_stage) */
		tl = tour_loop_time(t, LOCK_LOOP_MS, now);
		if (p == TP_MENU) return press_window(tl, TOUR_LOCK_MENU_AT, TOUR_LOCK_KEY_AT + 500);
		if (p == tour_part_of(g_mk_key[1]))
			return press_window(tl, TOUR_LOCK_KEY_AT, TOUR_LOCK_KEY_AT + 160);
		return 0.0f;
	}
	if (t->step == TOUR_UNLOCK) {
		/* SELECT and START held while the lock's bar fills (tourdraw's
		 * unlock_stage), while the player's own hold is not filling it */
		if (t->unlock_from) return 0.0f;
		tl = tour_loop_time(t, UNLOCK_LOOP_MS, now);
		if (p == TP_SELECT || p == TP_START)
			return press_window(tl, TOUR_UNLOCK_HOLD_AT, TOUR_UNLOCK_OPEN_AT);
		return 0.0f;
	}
	if (st->loop) {
		tl = tour_loop_time(t, st->loop->period, now);
		return p == st->loop->part
		       ? press_window(tl, st->loop->press_at, st->loop->release_at) : 0.0f;
	}
	if (t->step == TOUR_MOVE) {
		tl = tour_loop_time(t, MOVE_LOOP_MS, now);
		return p == TP_RIGHT ? press_window(tl, 600, 780)
		     : p == TP_LEFT  ? press_window(tl, 1700, 1880) : 0.0f;
	}
	if (t->step == TOUR_VOL || t->step == TOUR_BRIGHT) {
		float up;

		tl = tour_loop_time(t, LEVEL_LOOP_MS, now);
		up = press_window(tl, 600, 720);
		if (press_window(tl, 1000, 1120) > up) up = press_window(tl, 1000, 1120);
		if (t->step == TOUR_VOL) return p == TP_VOLUP ? up : 0.0f;
		if (t->bright == DEV_BRIGHT_KEYS) return p == TP_F2 ? up : 0.0f;
		/* MENU held over both steps of the volume key, as the chord is */
		return p == TP_VOLUP ? up : p == TP_MENU ? press_window(tl, 450, 1300) : 0.0f;
	}
	return 0.0f;
}

void tour_hand(tour *t, tour_part p, bool down, uint32_t now)
{
	if (p < 0 || p >= TP_PARTS) return;
	if (down && !t->hand[p].held) {
		t->hand[p].ever = t->hand[p].held = true;
		t->hand[p].down_at = now;
	} else if (!down && t->hand[p].held) {
		t->hand[p].held = false;
		t->hand[p].up_at = now;
	}
}

void tour_hands(tour *t, const bool held[IN_COUNT], uint32_t now)
{
	bool on[TP_PARTS] = { false };
	int b, p;

	for (b = 0; b < IN_COUNT; b++) {
		const tour_part part = tour_part_of((in_button)b);

		if (part != TP_PARTS && held[b]) on[part] = true;
	}
	for (p = 0; p < TP_PARTS; p++) tour_hand(t, (tour_part)p, on[p], now);
}

/* The hand's half: in in **press** from when it went down, out in **press**
 * from when it came up, from as far as it had got. */
static float hand_press(const tour *t, tour_part p, uint32_t now)
{
	float reached;

	if (!t->hand[p].ever) return 0.0f;
	reached = tour_ease(TC_OUT, t->hand[p].held ? now : t->hand[p].up_at,
	                    t->hand[p].down_at, DS_MS_PRESS);
	if (t->hand[p].held) return reached;
	return reached * (1.0f - tour_ease(TC_OUT, now, t->hand[p].up_at, DS_MS_PRESS));
}

float tour_part_press(const tour *t, tour_part p, uint32_t now)
{
	float d, h;

	if (p < 0 || p >= TP_PARTS) return 0.0f;
	d = demo_press(t, p, now);
	h = hand_press(t, p, now);
	return d > h ? d : h;
}

bool tour_wrong_on(const tour *t, uint32_t now)
{
	return t->wrong && since(now, t->wrong_at) < DS_MS_HOLD_SHORT + DS_MS_FADE_OUT;
}

/* Twice in tour-pulse, half of it each, dying away to half by its end. */
float tour_wrong_pulse(const tour *t, uint32_t now)
{
	int ms;
	float s;

	if (!t->wrong) return 0.0f;
	ms = since(now, t->wrong_at);
	if (ms < 0 || ms >= DS_MS_TOUR_PULSE) return 0.0f;
	s = sinf(2.0f * (float)M_PI * (float)ms / DS_MS_TOUR_PULSE);
	return (s < 0.0f ? -s : s) * (1.0f - (float)ms / (2.0f * DS_MS_TOUR_PULSE));
}

/* ---- Zyper -------------------------------------------------------------------- */

/* His blinks' dice: any number, the same in every tour, so a shot blinks the
 * same way twice. */
#define ZYPER_SEED 0x7a17u
/* The hello's ears: each tip swings out this far and back in zyper-ears */
#define EAR_SWING  14.0f

static float rise_at(const tour_rise *r, uint32_t now)
{
	return r->from + (r->to - r->from) * tour_ease(r->curve, now, r->t0, r->ms);
}

/* The corner Zyper up (0) in **move** (out), or down (1) in **exit** (in), from
 * wherever he is at `at`. */
static void rise_to(tour *t, float to, uint32_t at)
{
	if (t->rise.to == to) return;
	t->rise = (tour_rise){ rise_at(&t->rise, at), to, at,
	                       to < 0.5f ? DS_MS_MOVE : DS_MS_EXIT, to < 0.5f ? TC_OUT : TC_IN };
}

/* His hello, the welcome's and the finish's: he pops in a **quick** after the
 * screen (at the finish once the corner's has gone, an **exit**), on the
 * welcome with his tongue in until he has, then out in
 * zyper-tongue; at the finish it is out, and he hops every tour-reward from
 * the moment he is in. */
static void hello(tour *t, bool finish, uint32_t now)
{
	/* At the finish the last reward's corner Zyper goes first, in exit
	 * (enter sends him), so one hands over to the other */
	t->hello_at = now + (finish ? DS_MS_EXIT : DS_MS_QUICK);
	t->say_at = t->hello_at;
	zr_press(&t->zy, now);
	if (finish) {
		t->next_hop = t->hello_at + DS_MS_ZYPER_POP;
	} else {
		t->zy.part[ZR_TONGUE] = (zr_tween){ 0.0f, 1.0f, t->hello_at + DS_MS_ZYPER_POP,
		                                    DS_MS_ZYPER_TONGUE, false };
	}
}

/* What happens to him on the clock: the reward's hop and pant once he is up,
 * the corner going down when a wrong press's answer has held, the finish's
 * hops, and the rig's own bookings and blinks; each at the moment it was due,
 * as the rig's are, so a still is the same at any frame rate. */
static void zyper_tick(tour *t, uint32_t now)
{
	if (t->done && !t->cheered && since(now, t->done_at + DS_MS_MOVE) >= 0) {
		zr_works(&t->zy, t->done_at + DS_MS_MOVE);
		t->cheered = true;
	}
	if (t->wrong && !t->done && t->rise.to == 0.0f &&
	    since(now, t->wrong_at + DS_MS_HOLD_SHORT) >= 0)
		rise_to(t, 1.0f, t->wrong_at + DS_MS_HOLD_SHORT);
	if (t->step == TOUR_FINISH)
		while (since(now, t->next_hop) >= 0) {
			zr_works(&t->zy, t->next_hop);
			t->next_hop += DS_MS_TOUR_REWARD;
		}
	zr_tick(&t->zy, now);
}

tour_zyper_at tour_zyper_now(const tour *t, uint32_t now)
{
	tour_zyper_at z;

	z.pose = zr_pose_at(&t->zy, now);
	z.scale = 1.0f;
	z.drop = rise_at(&t->rise, now);
	/* In the power step the stage's Zyper is the one until its press: the
	 * corner only lets the last step's go down. At the welcome there is no
	 * corner yet, and at the finish only the last reward's, going */
	z.corner = t->step != TOUR_WELCOME && t->step != TOUR_LANG && z.drop < 1.0f &&
	           !(t->step == TOUR_POWER && !t->done && t->rise.to < 0.5f);
	z.hello = false;
	if (t->step == TOUR_LANG || t->step == TOUR_WELCOME || t->step == TOUR_FINISH) {
		const int ms = since(now, t->hello_at);

		z.hello = ms > 0;
		if (z.hello) z.corner = false;
		z.scale = ms <= 0 ? 0.0f : zr_overshoot((float)ms / DS_MS_ZYPER_POP);
		z.pose.ears = EAR_SWING * sinf((float)M_PI *
		              clamp01((float)(ms - DS_MS_ZYPER_POP) / DS_MS_ZYPER_EARS));
	}
	return z;
}

/* ---- the steps' model ----------------------------------------------------- */

static void enter(tour *t, tour_step s, uint32_t now)
{
	if (t->done) {
		t->had_reward = true;
		t->last_step = t->step;
		t->last_at = t->done_at;
	} else {
		t->had_reward = false;
	}
	/* The window he was up for is over, from wherever he is */
	rise_to(t, 1.0f, now);
	t->cheered = false;
	/* The welcome after the language step: Zyper is there already, and only
	 * the welcome's words come in */
	if (s == TOUR_WELCOME && t->from_lang) t->say_at = now;
	else if (s == TOUR_LANG || s == TOUR_WELCOME || s == TOUR_FINISH) hello(t, s == TOUR_FINISH, now);
	t->from_lang = false;
	t->step = s;
	t->prev_at = t->step_at;
	t->step_at = now;
	t->done = false;
	t->done_at = 0;
	t->a0 = 0.0f;
	t->moves = 0;
	t->jumped = false;
	t->pos = 0;
	t->pos_from = 0.0f;
	t->moved_at = now;
	t->wrong = false;
	t->unlock_from = 0;
	/* A choice starts on the setting as it is */
	if (tour_choice_of(s) >= 0) {
		const int c = tour_choice_of(s);

		t->pick[c] = t->kept[c];
		t->pos = t->pick[c];
		t->pos_from = (float)t->pos;
	}
}

/* The step after `s`: the sticks' only on a handheld whose sticks can be
 * calibrated, the menu music's only on a card that has some */
static tour_step next_step(const tour *t, tour_step s)
{
	s = (tour_step)(s + 1);
	if (s == TOUR_STICKS && !t->sticks) s = TOUR_ONLINE;
	if (s == TOUR_ONLINE && t->net == TOUR_NET_NONE) s = TOUR_THEME;
	if (s == TOUR_MUSIC && !t->music) s = TOUR_FINISH;
	return s;
}

void tour_choices_from(tour *t, const int at[TOUR_CHOICES])
{
	int c;

	for (c = 0; c < TOUR_CHOICES; c++) {
		t->kept[c] = t->pick[c] = at[c] >= 0 && at[c] < CHOICES[c].n ? at[c] : 0;
		if (tour_choice_of(t->step) == c) {
			t->pos = t->pick[c];
			t->pos_from = (float)t->pos;
		}
	}
}

void tour_set_music(tour *t, bool has)
{
	t->music = has;
}

void tour_set_sticks(tour *t, bool has)
{
	t->sticks = has;
}

void tour_sticks_at(tour *t, int stage, int stick)
{
	t->sticks_stage = g_sticks_stage = stage;
	t->sticks_stick = g_sticks_stick = stick ? 1 : 0;
}

static int landed(tour *t, uint32_t now);

void tour_set_net(tour *t, tour_net n)
{
	if (n != t->net) t->net_stage = 0;
	t->net = g_net = n;
	g_net_stage = t->net_stage;
}

void tour_net_port(tour *t, bool otg)
{
	t->net_otg = g_net_otg = otg;
}

void tour_net_at(tour *t, int stage, uint32_t now)
{
	if (stage != t->net_stage) t->net_at = now;
	t->net_stage = g_net_stage = stage;
}

int tour_net_done(tour *t, uint32_t now)
{
	if (t->over || t->step != TOUR_ONLINE || t->done) return TOUR_QUIET;
	return landed(t, now);
}

int tour_net_later(tour *t, uint32_t now)
{
	if (t->over || t->step != TOUR_ONLINE || t->done) return TOUR_QUIET;
	enter(t, next_step(t, t->step), now);
	return DS_SOUND_BACK;
}

/* The adapter's run, ms from its start, on DESIGN.md 8.2's tokens: it comes
 * up from 40 mm under the port to 1.5 mm in plug-in, waits a beat, goes in
 * the last 1.5 mm in plug-push and clicks; the handheld nudges 0.6 mm in
 * press and back in quick; the adapter's light blinks every 250 ms and the
 * three arcs come in quick, 120 apart. The lime ring round the port pulses
 * until the adapter is at it, then goes in fade-out. Waiting for one, the
 * run is a loop, faded out over its last fade-out and begun again. */
#define PLUG_COME_AT   400
#define PLUG_WAIT_MS   150
#define PLUG_FROM_MM   40.0f
#define PLUG_NEAR_MM   1.5f
#define PLUG_NUDGE_MM  0.6f
#define PLUG_BLINK_MS  250
#define PLUG_ARC_GAP   120
#define PLUG_PUSH_AT   (PLUG_COME_AT + DS_MS_PLUG_IN + PLUG_WAIT_MS)
#define PLUG_CLICK_AT  (PLUG_PUSH_AT + DS_MS_PLUG_PUSH)
#define PLUG_ARCS_AT   (PLUG_CLICK_AT + DS_MS_PRESS + DS_MS_QUICK - 80)
#define PLUG_END_AT    (TOUR_PLUG_LOOP_MS - 400)

static float seg(int tl, int at, int ms)
{
	const float k = ms > 0 ? (float)(tl - at) / (float)ms : 1.0f;

	return k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k;
}

tour_plug_at tour_plug_now(const tour *t, uint32_t now)
{
	tour_plug_at p = { 0 };
	const bool in = t->net_stage == TOUR_PLUG_IN;
	int tl = in ? since(now, t->net_at) : since(now, t->step_at) - LOOP_DELAY_MS;
	int i;

	if (!in) tl = tl < 0 ? 0 : tl % TOUR_PLUG_LOOP_MS;
	if (tl < PLUG_PUSH_AT)
		p.dy = PLUG_NEAR_MM + (PLUG_FROM_MM - PLUG_NEAR_MM) * (1.0f - curve(TC_OUT, seg(tl, PLUG_COME_AT, DS_MS_PLUG_IN)));
	else
		p.dy = PLUG_NEAR_MM * (1.0f - curve(TC_IN, seg(tl, PLUG_PUSH_AT, DS_MS_PLUG_PUSH)));
	p.clicked = tl >= PLUG_CLICK_AT;
	if (p.clicked)
		p.nudge = PLUG_NUDGE_MM * curve(TC_OUT, seg(tl, PLUG_CLICK_AT, DS_MS_PRESS))
		        * (1.0f - curve(TC_OUT, seg(tl, PLUG_CLICK_AT + DS_MS_PRESS, DS_MS_QUICK)));
	p.light = tl >= PLUG_ARCS_AT && (tl - PLUG_ARCS_AT) / PLUG_BLINK_MS % 2 == 0;
	for (i = 0; i < 3; i++) p.arcs[i] = curve(TC_OUT, seg(tl, PLUG_ARCS_AT + i * PLUG_ARC_GAP, DS_MS_QUICK));
	p.ring = tl < PLUG_PUSH_AT ? 0.55f + 0.45f * sinf((float)tl / 140.0f)
	       : 1.0f - seg(tl, PLUG_PUSH_AT, DS_MS_FADE_OUT);
	p.op = in ? 1.0f : 1.0f - seg(tl, PLUG_END_AT, DS_MS_FADE_OUT);
	return p;
}

int tour_segments(const tour *t)
{
	return TOUR_LESSONS + (t->sticks ? 1 : 0) + (t->net ? 1 : 0) + TOUR_CHOICES - (t->music ? 0 : 1);
}

int tour_segment(const tour *t)
{
	if (t->step == TOUR_LANG || t->step == TOUR_WELCOME) return -1;
	if (t->step == TOUR_FINISH) return tour_segments(t);
	if (t->step == TOUR_STICKS) return TOUR_LESSONS;
	if (t->step == TOUR_ONLINE) return TOUR_LESSONS + (t->sticks ? 1 : 0);
	if (tour_choice_of(t->step) >= 0)
		return TOUR_LESSONS + (t->sticks ? 1 : 0) + (t->net ? 1 : 0) + tour_choice_of(t->step);
	return t->step - TOUR_FIRST_LESSON;
}

void tour_start(tour *t, uint32_t now, const dev_chords *c, const td_model *model)
{
	memset(t, 0, sizeof *t);
	g_net = TOUR_NET_NONE;
	g_net_stage = 0;
	g_net_otg = false;
	t->bright = c->bright;
	t->menu_release = c->menu_on_release;
	t->model = model;
	zr_init(&t->zy, now, ZYPER_SEED);
	t->rise = (tour_rise){ 1.0f, 1.0f, now, 0, TC_OUT };
	enter(t, TOUR_LANG, now);
}

/* ---- the language ------------------------------------------------------------ */

void tour_lang_from(tour *t, int lang)
{
	if (lang < 0 || lang >= TOUR_LANGS) lang = 0;
	t->lang_pick = t->lang_kept = lang;
}

int tour_lang_focus(const tour *t)
{
	return t->lang_pick;
}

int tour_lang_kept(const tour *t)
{
	return t->lang_kept;
}

/* The presses each lesson waits for, as a mask of tour_keys, and nothing
 * else: a step whose line asks for SELECT takes SELECT alone (the Pixel 2
 * test of 1.1.1-test.3: Music took L2 and R2 too, and a shoulder pressed
 * there read as a right answer). Move Around takes LEFT and RIGHT alone,
 * the d-pad's or the left stick's, as its little shelf goes no other way
 * (the R36S test of 1.1.1-test.3: UP, DOWN, L1 and R1 counted as moves);
 * its L1/R1 jump the shelf in tour_press, and count as none. Leave
 * a Game, Lock the Screen and Unlock the Screen are answered in tour_press
 * and tour_hold; the choices there too. tools/tour-check.c presses every
 * key in every step, tools/inmodel-check.c every code and stick of every
 * handheld. */
#define K(k) (1u << (k))
static const unsigned ANSWERS[TOUR_STEPS] = {
	[TOUR_MOVE]   = K(TK_LEFT) | K(TK_RIGHT),
	[TOUR_A]      = K(TK_A),
	[TOUR_B]      = K(TK_B),
	[TOUR_X]      = K(TK_X),
	[TOUR_Y]      = K(TK_Y),
	[TOUR_MENU]   = K(TK_MENU),
	[TOUR_SELECT] = K(TK_SELECT),
	[TOUR_VOL]    = K(TK_VOL),
	[TOUR_BRIGHT] = K(TK_BRIGHT),
	[TOUR_POWER]  = K(TK_POWER),
};
#undef K

/* Whether a press is the one the step waits for. */
static bool answers(const tour *t, tour_key k)
{
	return k >= 0 && k < TK_KEYS && (ANSWERS[t->step] >> k & 1u);
}

/* The press landed: the reward, with Zyper up from the bottom edge, from
 * wherever he is, and his cocked head let go of if he had one. */
static int landed(tour *t, uint32_t now)
{
	t->a0 = STEPS[t->step].loop ? tour_loop_now(t, now).a : 0.0f;
	t->done = true;
	t->done_at = now;
	t->wrong = false;
	t->cheered = false;
	zr_press(&t->zy, now);
	rise_to(t, 0.0f, now);
	return DS_SOUND_REWARD;
}

/* Zyper's answer to a wrong press: which button that was, and which to try.
 * In the brightness step, a volume key alone says to hold MENU too, and MENU
 * alone how the chord goes. */
static int missed(tour *t, tour_key k, uint32_t now)
{
	const tour_info *st = tour_step_info(t->step);
	const bool chord = t->bright == DEV_BRIGHT_MENU_VOL;
	const char *want = chord && st->want_fn ? st->want_fn : st->want;

	/* On the Brick a volume key there is "That's volume. Try F1 or F2.",
	 * the answer every other wrong press gets */
	/* The right stick is moved, not pressed (pt-BR's "Moveu %s.", my
	 * words): its own answer, with S_TOUR_WRONG's place. It reaches no
	 * other: WRONG_FIRST is X's, HOLD_KEY the lock's button's, which a MENU
	 * chord takes from the face keys, the shoulders and START (src/hotkeys.c
	 * KEY_IN), and the rest name no key */
	const str_id wrong = k >= TK_RS_LEFT && k <= TK_RS_DOWN ? S_TOUR_WRONG_STICK : S_TOUR_WRONG;

	/* The sticks step's: no button is the answer, the sticks are (or, while
	 * the measure waits for them to rest, letting go of them is) */
	if (t->step == TOUR_STICKS)
		snprintf(t->hint, sizeof t->hint, T(t->sticks_stage == 0 ? S_TOUR_WRONG_STICKS_REST : S_TOUR_WRONG_STICKS),
		         key_said(k));
	else if (t->step == TOUR_QUIT && t->moves == 0 && k == TK_X)
		snprintf(t->hint, sizeof t->hint, T(S_TOUR_WRONG_FIRST), key_said(k), g_menu_word);
	else if (t->step == TOUR_QUIT)
		snprintf(t->hint, sizeof t->hint, T(wrong), key_said(k), t->moves ? "X" : g_menu_word);
	else if (t->step == TOUR_LOCK && k == TK_MENU)
		snprintf(t->hint, sizeof t->hint, T(S_TOUR_WRONG_CHORD_KEY), g_menu_word, lock_key_name());
	else if (t->step == TOUR_LOCK && k == tour_key_of(g_mk_key[1]))
		snprintf(t->hint, sizeof t->hint, T(S_TOUR_WRONG_HOLD_KEY), key_said(k), g_menu_word);
	else if (t->step == TOUR_BRIGHT && k == TK_VOL && chord)
		snprintf(t->hint, sizeof t->hint, T(S_TOUR_WRONG_HOLD_MENU), g_menu_word);
	else if (t->step == TOUR_BRIGHT && k == TK_MENU && chord)
		snprintf(t->hint, sizeof t->hint, T(S_TOUR_WRONG_CHORD), g_menu_word);
	else
		snprintf(t->hint, sizeof t->hint, T(wrong), key_said(k), want);
	t->wrong = true;
	t->wrong_at = now;
	/* His answer to a failure, the menu's (section 10): the tongue in and
	 * the head cocked, held, then settled. Up from the bottom edge for it
	 * in a step, but in the power step, whose Zyper is the stage's: there
	 * the bubble says it alone. */
	zr_press(&t->zy, now);
	zr_fails(&t->zy, now);
	if (t->step != TOUR_WELCOME && t->step != TOUR_POWER) rise_to(t, 0.0f, now);
	return DS_SOUND_DENY;
}

int tour_press(tour *t, tour_key k, uint32_t now)
{
	int in_step = since(now, t->step_at);

	if (k < 0 || k >= TK_KEYS || t->over) return TOUR_QUIET;

	/* The levels' keys keep working in every step, as on every screen; the
	 * caller has turned the level already. */
	if (k == TK_VOL || k == TK_BRIGHT) {
		if (t->done || in_step < DEAF_MS) return TOUR_QUIET;
		if (answers(t, k)) return landed(t, now);
		if (t->step == TOUR_BRIGHT && k == TK_VOL) return missed(t, k, now);
		return TOUR_QUIET;
	}
	/* HOME goes Home through zyhome, outside the launcher, which the
	 * tutorial ends with: no step's, never a wrong press */
	if (k == TK_HOME) return TOUR_QUIET;
	/* The lock, taken and opened again by the launcher as on any screen:
	 * its step's press, and nothing in any other (it locked all the same) */
	if (k == TK_LOCK) {
		if (t->step != TOUR_LOCK || t->done) return TOUR_QUIET;
		return landed(t, now);
	}
	/* The screenshot, taken by the launcher as on any screen: MENU was
	 * pressed for it, which is what Settings asks for, and its note names
	 * the chord, so it lands Settings as MENU alone does; nothing in any
	 * other step, never a wrong press */
	if (k == TK_SHOT) {
		if (t->step != TOUR_MENU || t->done || in_step < DEAF_MS) return TOUR_QUIET;
		return landed(t, now);
	}
	/* Unlock the Screen: SELECT and START are its hold (tour_hold), so
	 * neither is wrong there, and START skips nothing while it waits or
	 * cheers - pressed a moment before SELECT, it would end the tutorial.
	 * The skip's hint is not drawn in this step. */
	if (t->step == TOUR_UNLOCK && (k == TK_SELECT || k == TK_START)) return TOUR_QUIET;
	/* Anywhere but its own step POWER is the caller's, and turns the
	 * handheld off: tour_takes_power. */
	if (k == TK_POWER) {
		if (!tour_takes_power(t) || in_step < DEAF_MS) return TOUR_QUIET;
		return landed(t, now);
	}
	if (k == TK_START) {
		if (in_step < DEAF_MS) return TOUR_QUIET;
		/* Skipped from the language step: the one under the cursor, the
		 * one that was on unless the player moved it */
		if (t->step == TOUR_LANG) t->lang_kept = t->lang_pick;
		t->skipped = t->step != TOUR_FINISH;
		t->over = true;
		t->end_at = now;
		return DS_SOUND_BACK;
	}
	if (t->step == TOUR_LANG) {
		if (in_step < DEAF_MS) return TOUR_QUIET;
		if (k == TK_UP || k == TK_DOWN || k == TK_LEFT || k == TK_RIGHT) {
			const int to = t->lang_pick + (k == TK_UP || k == TK_LEFT ? -1 : 1);

			t->pos_from = (float)t->lang_pick;
			t->lang_pick = (to + TOUR_LANGS) % TOUR_LANGS;
			t->moved_at = now;
			return t->lang_pick != to ? DS_SOUND_EDGE : DS_SOUND_MOVE;
		}
		if (k != TK_A) return TOUR_QUIET;
		t->lang_kept = t->lang_pick;
		t->from_lang = true;
		enter(t, TOUR_WELCOME, now);
		return DS_SOUND_ACCEPT;
	}
	if (t->step == TOUR_WELCOME) {
		if (in_step < DEAF_MS) return TOUR_QUIET;
		if (k != TK_A) return missed(t, k, now);
		enter(t, TOUR_MOVE, now);
		return DS_SOUND_ACCEPT;
	}
	if (t->step == TOUR_FINISH) {
		if (k != TK_A || in_step < FINISH_DEAF_MS) return TOUR_QUIET;
		t->over = true;
		t->end_at = now;
		return DS_SOUND_ACCEPT;
	}
	/* Get Online: its keys are the caller's list and keyboard, B its Later
	 * (tour_net_later), the join its reward (tour_net_done); no press is
	 * a wrong one there */
	if (t->step == TOUR_ONLINE) return TOUR_QUIET;
	if (t->done || in_step < DEAF_MS) return TOUR_QUIET;
	/* A choice: LEFT and RIGHT look, round its choices, and A keeps the one
	 * looked at; the caller applies and saves them. Anything else is a
	 * wrong press. */
	if (tour_choice_of(t->step) >= 0) {
		const int c = tour_choice_of(t->step), n = CHOICES[c].n;

		if (k == TK_LEFT || k == TK_RIGHT) {
			const int to = t->pick[c] + (k == TK_LEFT ? -1 : 1);
			const int at = (to + n) % n;

			t->pos_from = tour_focus_pos(t, now);
			t->pick[c] = t->pos = at;
			t->moved_at = now;
			return at != to ? DS_SOUND_EDGE : DS_SOUND_MOVE;
		}
		if (k != TK_A) return missed(t, k, now);
		t->kept[c] = t->pick[c];
		return landed(t, now);
	}
	/* Leave a Game: MENU opens the menu over the game, X then quits it;
	 * MENU or B with it open closes it, as over a game. X first is MENU
	 * first, in his answer. */
	if (t->step == TOUR_QUIT) {
		if (!t->moves) {
			if (k != TK_MENU) return missed(t, k, now);
			t->moves = 1;
			t->moved_at = now;
			t->wrong = false;
			return DS_SOUND_ACCEPT;
		}
		if (k == TK_X) return landed(t, now);
		if (k == TK_MENU || k == TK_B) {
			t->moves = 0;
			t->moved_at = now;
			return DS_SOUND_BACK;
		}
		return missed(t, k, now);
	}
	/* The sticks step: every press is a wrong one; the measure lands it
	 * (tour_sticks_done). Y is the exception once a stick's spin has begun:
	 * it skips that stick (the caller's, tour_sticks_skipped) and is no
	 * wrong press */
	if (t->step == TOUR_STICKS) return k == TK_Y && t->sticks_stage != 0 ? TOUR_QUIET : missed(t, k, now);
	/* Lock the Screen: every press that reaches the step is a wrong one,
	 * the chord itself coming as TK_LOCK (above); Unlock the Screen's is
	 * a hold (tour_hold), and any press is a wrong one there too */
	if (t->step == TOUR_LOCK || t->step == TOUR_UNLOCK) return missed(t, k, now);
	/* Move Around's L1/R1, which its note names: they jump the little shelf
	 * 3 cards as on the home (HOME_JUMP), as far as it has cards, the edge's
	 * sound at its end, and are no wrong press; but no move, which LEFT and
	 * RIGHT alone are (my call on the R36S test of 1.1.1-test.3) */
	if (t->step == TOUR_MOVE && (k == TK_L1 || k == TK_R1)) {
		const float from = take_shelf(t, now);
		int to = t->pos + (k == TK_L1 ? -3 : 3);
		bool edge;

		if (to < -2) to = -2;
		if (to > 2) to = 2;
		edge = to == t->pos;
		t->pos_from = from;
		t->pos = to;
		t->moved_at = now;
		/* The stage follows it from now on, as it does a move (the R36S
		 * test of 1.1.1-r36s-test.5: a jump before any move was never
		 * drawn, as the demonstration went on over it) */
		t->jumped = true;
		return edge ? DS_SOUND_EDGE : DS_SOUND_MOVE;
	}
	if (!answers(t, k)) return missed(t, k, now);
	if (t->step == TOUR_MOVE) {
		const float from = take_shelf(t, now);
		int to = t->pos + (k == TK_LEFT ? -1 : 1);
		bool edge;

		/* The little shelf follows, from wherever it is, as far as it has
		 * cards: it has five, and goes nowhere past its end. */
		if (to < -2) to = -2;
		if (to > 2) to = 2;
		edge = to == t->pos;
		t->pos_from = from;
		t->pos = to;
		t->moved_at = now;
		if (++t->moves < MOVES_WANTED) return edge ? DS_SOUND_EDGE : DS_SOUND_MOVE;
	}
	return landed(t, now);
}

int tour_buttons(tour *t, const bool pressed[IN_COUNT], const in_button *order, int n_order, uint32_t now,
                 int sounds[IN_COUNT])
{
	bool done[IN_COUNT] = { false };
	int i, n = 0;

	/* The presses in the order they came, then any pressed with no place
	 * in it, in the buttons' order */
	for (i = 0; i < n_order + IN_COUNT && !t->over; i++) {
		const int b = i < n_order ? (int)order[i] : i - n_order;
		int snd;

		if (b < 0 || b >= IN_COUNT || b == IN_POWER || !pressed[b] || done[b]) continue;
		done[b] = true;
		snd = tour_press(t, tour_key_of((in_button)b), now);
		if (snd != TOUR_QUIET) sounds[n++] = snd;
	}
	return n;
}

void tour_tick(tour *t, uint32_t now)
{
	if (t->over) return;
	zyper_tick(t, now);
	/* Leave a Game's menu, open with no X for TOUR_QUIT_WAIT_MS: it closes,
	 * as B would, and the lesson starts over at MENU */
	if (t->step == TOUR_QUIT && t->moves && !t->done && since(now, t->moved_at) >= TOUR_QUIT_WAIT_MS) {
		t->moves = 0;
		t->moved_at = now;
	}
	if (t->done && since(now, t->done_at) >= DS_MS_TOUR_REWARD && t->step < TOUR_FINISH)
		enter(t, next_step(t, t->step), now);
}

int tour_hold(tour *t, bool select, bool start, uint32_t now)
{
	if (t->over || t->step != TOUR_UNLOCK || t->done || since(now, t->step_at) < DEAF_MS) {
		t->unlock_from = 0;
		return TOUR_QUIET;
	}
	if (!select || !start) {
		t->unlock_from = 0;
		return TOUR_QUIET;
	}
	if (!t->unlock_from) t->unlock_from = now ? now : 1;
	if (since(now, t->unlock_from) < (int)g_lock_hold_ms) return TOUR_QUIET;
	t->unlock_from = 0;
	return landed(t, now);
}

float tour_unlock_fill(const tour *t, uint32_t now)
{
	float k;

	if (t->step != TOUR_UNLOCK) return 0.0f;
	if (t->done) return 1.0f;
	if (!t->unlock_from) return 0.0f;
	k = (float)since(now, t->unlock_from) / (float)g_lock_hold_ms;
	return k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k;
}

bool tour_quit_menu_in(const tour *t)
{
	return t->step == TOUR_QUIT && t->moves > 0;
}

bool tour_key_checked(const tour *t, int i)
{
	if (t->step != TOUR_QUIT) return false;
	return i == 0 ? tour_quit_menu_in(t) : i == 1 && t->done;
}

int tour_sticks_done(tour *t, uint32_t now)
{
	if (t->over || t->step != TOUR_STICKS || t->done) return TOUR_QUIET;
	return landed(t, now);
}

int tour_sticks_skipped(tour *t, uint32_t now)
{
	if (t->over || t->step != TOUR_STICKS || t->done) return TOUR_QUIET;
	enter(t, next_step(t, t->step), now);
	return DS_SOUND_BACK;
}

bool tour_takes_power(const tour *t)
{
	return !t->over && t->step == TOUR_POWER && !t->done;
}

/* ---- stills ----------------------------------------------------------------- */

void tour_pose(tour *t, tour_step step, uint32_t now, int ms, int done_ms,
               const dev_chords *c, const td_model *model)
{
	const uint32_t at = now - (uint32_t)ms;

	if (step == TOUR_FINISH) {
		/* The finish inherits the last choice's corner Zyper. Replay that
		 * reward through the model so its exit is present in a shot too;
		 * entering the finish directly would start with an empty corner. */
		const uint32_t reward_at = at - DS_MS_TOUR_REWARD;

		tour_start(t, reward_at, c, model);
		enter(t, t->music ? TOUR_MUSIC : TOUR_SOUNDS, reward_at);
		landed(t, reward_at);
		tour_tick(t, at);
	} else {
		tour_start(t, at, c, model);
		enter(t, step, at);
	}
	if (done_ms >= 0) {
		/* Landed where the loop was then, as a press does */
		landed(t, now - (uint32_t)done_ms);
		if (step == TOUR_MOVE) {
			t->moves = MOVES_WANTED;
			t->pos = 1;
			t->pos_from = 1.0f;
		}
		/* Leave a Game lands on X, MENU counted before it, as long before
		 * as the loop has them */
		if (step == TOUR_QUIT) {
			t->moves = 1;
			t->moved_at = t->done_at - (TOUR_QUIT_X_AT - TOUR_QUIT_MENU_AT);
		}
	}
	zyper_tick(t, now);
}

void tour_pose_wrong(tour *t, tour_key k, uint32_t now, int ms)
{
	missed(t, k, now - (uint32_t)ms);
	zyper_tick(t, now);
}

void tour_pose_held(tour *t, uint32_t now, int ms)
{
	if (t->step == TOUR_QUIT) {
		t->moves = 1;
		t->moved_at = now - (uint32_t)ms;
	} else if (t->step == TOUR_UNLOCK) {
		t->unlock_from = now - (uint32_t)ms;
	}
}

void tour_pose_pick(tour *t, int pick, uint32_t now, int ms)
{
	const int c = tour_choice_of(t->step);

	/* The language step: the cursor moved there, by the player */
	if (t->step == TOUR_LANG && pick >= 0 && pick < TOUR_LANGS) {
		t->pos_from = (float)t->lang_pick;
		t->lang_pick = pick;
		t->moved_at = now - (uint32_t)ms;
		return;
	}

	if (c < 0 || pick < 0 || pick >= CHOICES[c].n) return;
	t->pos_from = (float)t->pick[c];
	t->pick[c] = t->pos = pick;
	t->moved_at = now - (uint32_t)ms;
}

/* ---- the setting -------------------------------------------------------------- */

bool tour_wanted(db *dev)
{
	return dev && !db_get_int(dev, TOUR_DONE_KEY, 0);
}

bool tour_seen(const tour *t)
{
	return t->over || t->step > TOUR_POWER || (t->step == TOUR_POWER && t->done);
}

void tour_save(db *dev, const tour *t)
{
	if (dev && tour_seen(t) && !db_set_int(dev, TOUR_DONE_KEY, 1))
		fprintf(stderr, "tour: could not remember that it was seen\n");
}
