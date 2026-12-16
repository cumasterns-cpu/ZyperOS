/* The tutorial's steps (src/tour.c), held to DESIGN.md 11.10 and to the lab
 * I pressed through: what every launcher button is to it and which glyph
 * part the hand lights, every step in order and what each waits for, the
 * deaf start of a step for every key, START, the wrong presses and what
 * Zyper says to each, every button's name, POWER only in its own step, the
 * volume keys, the reward's hold, the loops' clocks, Zyper's moves (the
 * rig's, the corner's rise and the hello's pop), the little shelf's colors
 * against config/systems.cfg, and `tour.done` saved only for a tour that is
 * seen. No SDL. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/config.h"
#include "../src/design.h"
#include "../src/i18n.h"
#include "../src/tour.h"

/* A device's chords and drawing, as the tutorial is told them: true is the
 * Pixel 2 (MENU+VOL, MENU on release, its handheld), false the Brick */
#define DEV(fn) ((fn) ? &device_profile_pixel2.chords : &device_profile_brick.chords), \
                ((fn) ? &td_model_pixel2 : NULL)

static int fails;

static void ck(int cond, const char *what)
{
	if (!cond) { printf("  FAIL %s\n", what); fails++; }
}

static bool near(float a, float b) { return a - b < 0.002f && b - a < 0.002f; }

#define T0 100000u
/* Move Around posed where its demonstration has the little shelf at rest on
 * its middle card (the loop's start, half a second after its delay) */
#define MOVE_REST 3400

/* The right key for each lesson. */
static const tour_key RIGHT[TOUR_STEPS] = {
	[TOUR_WELCOME] = TK_A, [TOUR_MOVE] = TK_RIGHT, [TOUR_A] = TK_A, [TOUR_B] = TK_B,
	[TOUR_Y] = TK_Y, [TOUR_X] = TK_X, [TOUR_MENU] = TK_MENU, [TOUR_SELECT] = TK_SELECT,
	/* MENU first, then X (walk presses MENU); the lock's chord, taken by
	 * the tutorial; the unlock is a hold (walk holds it) */
	[TOUR_QUIT] = TK_X, [TOUR_LOCK] = TK_LOCK, [TOUR_UNLOCK] = TK_KEYS,
	[TOUR_VOL] = TK_VOL, [TOUR_BRIGHT] = TK_BRIGHT, [TOUR_POWER] = TK_POWER,
	[TOUR_THEME] = TK_A, [TOUR_HOME] = TK_A, [TOUR_SOUNDS] = TK_A, [TOUR_MUSIC] = TK_A,
	[TOUR_FINISH] = TK_A,
};

/* The step after `s` in a walk: the sticks step only with `sticks`, Get
 * Online only with `net`, the menu music's only with `music` */
static bool g_walk_net;

static tour_step walk_next(tour_step s, bool sticks, bool music)
{
	s = (tour_step)(s + 1);
	if (s == TOUR_STICKS && !sticks) s = TOUR_ONLINE;
	if (s == TOUR_ONLINE && !g_walk_net) s = TOUR_THEME;
	if (s == TOUR_MUSIC && !music) s = TOUR_FINISH;
	return s;
}

/* The whole tour, pressed through: the welcome's A, two moves, a press per
 * lesson, the sticks' measure kept where the handheld has the step
 * (`sticks`), a look and an A per choice, the finish's A; each rewarded
 * and the next on by itself. With menu music on the card (`music`), four
 * choices, else three. */
static void walk(bool fn, bool music, bool sticks)
{
	tour t;
	uint32_t now = T0;
	int s, rewards = 0;
	const tour_step last = music ? TOUR_MUSIC : TOUR_SOUNDS;

	printf("the whole tour, %s, %s, %s:\n", fn ? "MENU+VOL brightness" : "F1/F2 brightness",
	       music ? "menu music" : "no menu music", sticks ? "the sticks step" : "no sticks");
	/* From the welcome: the language step before it has a check of its own */
	tour_pose(&t, TOUR_WELCOME, now, 0, -1, DEV(fn));
	tour_set_music(&t, music);
	tour_set_sticks(&t, sticks);
	tour_set_net(&t, g_walk_net ? TOUR_NET_JOIN : TOUR_NET_NONE);
	ck(t.step == TOUR_WELCOME && !t.over, "it starts on the welcome");
	now += 300;
	ck(tour_press(&t, TK_A, now) == DS_SOUND_ACCEPT, "A on the welcome is accept");
	ck(t.step == TOUR_MOVE, "and the move step comes on");
	for (s = TOUR_MOVE; s <= (int)last; s = walk_next((tour_step)s, sticks, music)) {
		int snd;

		ck(t.step == (tour_step)s, "the steps come in 11.10's order");
		if (tour_choice_of(t.step) >= 0) {
			const int c = tour_choice_of(t.step);

			now += 300;
			ck(tour_press(&t, TK_RIGHT, now) == DS_SOUND_MOVE && t.pick[c] == 1 && !t.done,
			   "a choice's RIGHT looks at the next and is a move");
			ck(t.kept[c] == 0, "and keeps nothing yet");
		}
		now += 300;
		if (s == TOUR_MOVE) {
			ck(tour_press(&t, TK_RIGHT, now) == DS_SOUND_MOVE, "a first move is a move");
			ck(!t.done, "and one move does not end the step");
			now += 200;
		}
		ck(tour_takes_power(&t) == (s == TOUR_POWER), "POWER is the tour's in its step only");
		if (s == TOUR_QUIT) {
			ck(tour_press(&t, TK_MENU, now) == DS_SOUND_ACCEPT && !t.done,
			   "Leave a Game: MENU opens the menu, and the step waits for X");
			now += 200;
		}
		if (s == TOUR_UNLOCK) {
			ck(tour_hold(&t, true, true, now) == TOUR_QUIET && !t.done,
			   "Unlock the Screen: SELECT and START held start its bar");
			snd = tour_hold(&t, true, true, now + 2000);
			now += 2000;
		} else if (s == TOUR_ONLINE) {
			/* The join's keys are the caller's; the join is its reward */
			ck(tour_press(&t, TK_A, now) == TOUR_QUIET && tour_press(&t, TK_B, now) == TOUR_QUIET && !t.done &&
			   !t.wrong, "Get Online: A and B are the caller's, no wrong press");
			snd = tour_net_done(&t, now + 100);
			now += 100;
		} else if (s == TOUR_STICKS) {
			/* The measure kept: the caller says so */
			ck(tour_press(&t, TK_A, now) == DS_SOUND_DENY && !t.done, "the sticks step: A is a wrong press");
			snd = tour_sticks_done(&t, now + 100);
			now += 100;
		} else {
			snd = tour_press(&t, RIGHT[s], now);
		}
		ck(snd == DS_SOUND_REWARD, "the right press is rewarded");
		ck(t.done, "and ends the step");
		if (snd == DS_SOUND_REWARD) rewards++;
		ck(!tour_takes_power(&t), "and POWER is not the tour's once it is pressed");
		ck(tour_press(&t, TK_B, now + 100) == TOUR_QUIET && !t.wrong,
		   "a press during the reward is nothing, not a wrong press");
		tour_tick(&t, now + DS_MS_TOUR_REWARD - 1);
		ck(t.step == (tour_step)s, "the reward holds tour-reward");
		if (tour_choice_of((tour_step)s) >= 0)
			ck(t.kept[tour_choice_of((tour_step)s)] == 1, "A keeps the choice looked at");
		now += DS_MS_TOUR_REWARD;
		tour_tick(&t, now);
		ck(t.step == walk_next((tour_step)s, sticks, music), "and then the next step comes on by itself");
		ck(t.had_reward && t.last_step == (tour_step)s, "with the last reward still going");
	}
	ck(rewards == TOUR_LESSONS + sticks + g_walk_net + TOUR_CHOICES - !music,
	   "a reward a lesson, the sticks, Get Online and a choice");
	ck(t.step == TOUR_FINISH, "the finish follows the last choice");
	ck(tour_press(&t, TK_A, now + 599) == TOUR_QUIET && !t.over,
	   "the finish is deaf for 600 ms, so the A of the last reward does not end it");
	ck(tour_press(&t, TK_A, now + 600) == DS_SOUND_ACCEPT, "then A is accept");
	ck(t.over && !t.skipped, "and the tour is over, finished");
	ck(tour_press(&t, TK_A, now + 900) == TOUR_QUIET, "a tour that is over takes no press");
}

/* The choices: where they start, how LEFT and RIGHT go round, what A keeps,
 * the wrong press's answer, the strip, and START. */
static void choices(void)
{
	tour t;
	const int at[TOUR_CHOICES] = { 1, 0, 2, 7 };
	int c;

	printf("the choices:\n");
	ck(tour_choice_count(TOUR_THEME) == 2 && tour_choice_count(TOUR_HOME) == 3 &&
	   tour_choice_count(TOUR_SOUNDS) == 4 && tour_choice_count(TOUR_MUSIC) == 2 &&
	   tour_choice_count(TOUR_POWER) == 0, "Theme 2, Home Screen 3, Sounds 4, Menu Music 2");
	ck(!strcmp(tour_choice_name(TOUR_HOME, 2), "Grid"), "Home Screen's third is Grid");
	ck(!strcmp(tour_choice_name(TOUR_THEME, 1), "Dark") &&
	   !strcmp(tour_choice_name(TOUR_HOME, 1), "Gallery") &&
	   !strcmp(tour_choice_name(TOUR_SOUNDS, 3), "Off") &&
	   !strcmp(tour_choice_name(TOUR_MUSIC, 0), "On") &&
	   !strcmp(tour_choice_name(TOUR_SOUNDS, 4), ""), "named as MENU's rows name them");
	ck(tour_choice_of(TOUR_POWER) < 0 && tour_choice_of(TOUR_FINISH) < 0 &&
	   tour_choice_of(TOUR_THEME) == 0 && tour_choice_of(TOUR_MUSIC) == 3,
	   "the four after the power step are the choices");

	tour_pose(&t, TOUR_THEME, T0, 2000, -1, DEV(false));
	tour_choices_from(&t, at);
	ck(t.pick[0] == 1 && t.kept[0] == 1, "a choice starts on the setting as it is");
	ck(t.kept[3] == 0, "and one out of range is the first");
	tour_pose(&t, TOUR_SOUNDS, T0, 2000, -1, DEV(false));
	tour_choices_from(&t, at);
	t.pick[2] = t.kept[2];
	t.pos = 2;
	t.pos_from = 2.0f;
	ck(tour_press(&t, TK_RIGHT, T0) == DS_SOUND_MOVE && t.pick[2] == 3, "RIGHT is the next");
	ck(near(tour_focus_pos(&t, T0), 2.0f) && near(tour_focus_pos(&t, T0 + DS_MS_MOVE), 3.0f),
	   "the focus slides to it in move");
	ck(tour_press(&t, TK_RIGHT, T0 + 50) == DS_SOUND_EDGE && t.pick[2] == 0,
	   "and past the last it comes round to the first, on edge");
	ck(tour_press(&t, TK_LEFT, T0 + 100) == DS_SOUND_EDGE && t.pick[2] == 3,
	   "LEFT past the first comes round to the last");
	ck(t.kept[2] == 2 && !t.done, "looking keeps nothing");
	ck(tour_press(&t, TK_B, T0 + 150) == DS_SOUND_DENY && t.wrong &&
	   !strcmp(t.hint, "That's B. Try LEFT, RIGHT or A."), "any other button is a wrong press");
	ck(tour_press(&t, TK_UP, T0 + 200) == DS_SOUND_DENY, "UP too");
	ck(tour_press(&t, TK_A, T0 + 250) == DS_SOUND_REWARD && t.done && t.kept[2] == 3,
	   "A keeps the one looked at, rewarded");
	ck(tour_seen(&t), "a tour in its choices is seen");

	tour_pose(&t, TOUR_HOME, T0, 2000, -1, DEV(false));
	tour_choices_from(&t, at);
	tour_press(&t, TK_RIGHT, T0);
	ck(tour_press(&t, TK_START, T0 + 10) == DS_SOUND_BACK && t.over && t.skipped &&
	   t.pick[1] == 1 && t.kept[1] == 0,
	   "START skips with the one looked at not kept, for the caller to put back");

	tour_start(&t, T0, DEV(false));
	ck(tour_segments(&t) == TOUR_LESSONS + TOUR_CHOICES - 1 && tour_segment(&t) == -1,
	   "no menu music: 16 segments, and the welcome has none");
	tour_set_music(&t, true);
	ck(tour_segments(&t) == TOUR_LESSONS + TOUR_CHOICES && TOUR_LESSONS + TOUR_CHOICES == 17,
	   "with it, 17");
	for (c = TOUR_MOVE; c <= TOUR_MUSIC; c++) {
		if (c == TOUR_STICKS || c == TOUR_ONLINE) continue;
		tour_pose(&t, (tour_step)c, T0, 2000, -1, DEV(false));
		tour_set_music(&t, true);
		ck(tour_segment(&t) == c - TOUR_MOVE - (c > TOUR_STICKS) - (c > TOUR_ONLINE),
		   "a step's segment is its place after the welcome");
		tour_set_sticks(&t, true);
		ck(tour_segment(&t) == c - TOUR_MOVE - (c > TOUR_ONLINE), "...counting the sticks step where it comes");
		tour_set_net(&t, TOUR_NET_JOIN);
		ck(tour_segment(&t) == c - TOUR_MOVE, "...and Get Online where it comes");
	}
	tour_set_net(&t, TOUR_NET_NONE);
	tour_set_sticks(&t, true);
	ck(tour_segments(&t) == 18, "with the sticks step, 18");
	tour_pose(&t, TOUR_SOUNDS, T0, 2000, 0, DEV(false));
	tour_set_music(&t, true);
	tour_tick(&t, T0 + DS_MS_TOUR_REWARD);
	ck(t.step == TOUR_MUSIC, "with menu music the Menu Music step follows Sounds");
	tour_pose(&t, TOUR_SOUNDS, T0, 2000, 0, DEV(false));
	tour_tick(&t, T0 + DS_MS_TOUR_REWARD);
	ck(t.step == TOUR_FINISH, "without, the finish does");
	tour_pose(&t, TOUR_THEME, T0, 2000, -1, DEV(false));
	tour_pose_pick(&t, 1, T0, 40);
	ck(t.pick[0] == 1 && tour_focus_pos(&t, T0) > 0.0f && tour_focus_pos(&t, T0) < 1.0f,
	   "a shot can put the focus on any choice, mid-slide");
}

/* The first step, the language (DESIGN.md 11.30): the cursor on the
 * language that was on, moved by nothing but UP and DOWN (2026-12-09: it
 * went round a language a second until a press, and a press could land on
 * the language that had just come); UP and DOWN round the eight, A keeps one
 * and the welcome comes with Zyper already there; START keeps the one under
 * the cursor */
static void language(void)
{
	tour t;
	tour_zyper_at z;

	printf("the language step:\n");
	tour_start(&t, T0, DEV(false));
	/* Third from the last, whatever the number of languages */
	tour_lang_from(&t, TOUR_LANGS - 3);
	ck(t.step == TOUR_LANG && tour_segment(&t) == -1, "the tutorial starts on it, with no segment");
	tour_tick(&t, T0 + 999);
	ck(tour_lang_focus(&t) == TOUR_LANGS - 3, "it starts on the language that was on");
	tour_tick(&t, T0 + 60000);
	ck(tour_lang_focus(&t) == TOUR_LANGS - 3, "and a minute with no press leaves it there");
	ck(tour_press(&t, TK_VOL, T0 + 60100) == TOUR_QUIET && tour_lang_focus(&t) == TOUR_LANGS - 3,
	   "a volume key moves nothing");
	ck(tour_press(&t, TK_DOWN, T0 + 60200) == DS_SOUND_MOVE && tour_lang_focus(&t) == TOUR_LANGS - 2,
	   "DOWN moves to the next");
	ck(tour_press(&t, TK_DOWN, T0 + 60300) == DS_SOUND_MOVE &&
	   tour_press(&t, TK_DOWN, T0 + 60400) == DS_SOUND_EDGE && tour_lang_focus(&t) == 0,
	   "and past the last round to the first, heard as the edge");
	ck(tour_press(&t, TK_UP, T0 + 60500) == DS_SOUND_EDGE && tour_lang_focus(&t) == TOUR_LANGS - 1,
	   "UP back round");
	ck(tour_press(&t, TK_X, T0 + 60600) == TOUR_QUIET && !t.wrong && t.step == TOUR_LANG,
	   "another button is nothing, and no wrong press");
	ck(tour_press(&t, TK_A, T0 + 60700) == DS_SOUND_ACCEPT && t.step == TOUR_WELCOME &&
	   tour_lang_kept(&t) == TOUR_LANGS - 1, "A keeps it and the welcome comes");
	z = tour_zyper_now(&t, T0 + 60701);
	ck(z.hello && z.scale > 0.99f && t.say_at == T0 + 60700,
	   "with Zyper already there, and only its words coming in");

	tour_start(&t, T0, DEV(false));
	tour_lang_from(&t, 2);
	tour_tick(&t, T0 + 4500);
	ck(tour_press(&t, TK_START, T0 + 4500) == DS_SOUND_BACK && t.over && tour_lang_kept(&t) == 2,
	   "START with no move keeps the one that was on");
	tour_start(&t, T0, DEV(false));
	tour_lang_from(&t, 2);
	tour_press(&t, TK_DOWN, T0 + 300);
	tour_tick(&t, T0 + 4000);
	ck(tour_press(&t, TK_START, T0 + 4000) == DS_SOUND_BACK && tour_lang_kept(&t) == 3,
	   "START after a move keeps the one moved to");
	tour_start(&t, T0, DEV(false));
	tour_lang_from(&t, 99);
	ck(tour_lang_focus(&t) == 0, "a language out of range starts on the first");
}

static void deaf(void)
{
	tour t;
	tour_key k;

	printf("a step's first quarter second:\n");
	tour_pose(&t, TOUR_WELCOME, T0, 0, -1, DEV(false));
	for (k = 0; k < TK_KEYS; k++)
		ck(tour_press(&t, k, T0 + 249) == TOUR_QUIET, "every press is nothing until 250 ms");
	ck(t.step == TOUR_WELCOME && !t.wrong && !t.over, "and changes nothing");
	ck(tour_press(&t, TK_A, T0 + 250) == DS_SOUND_ACCEPT, "at 250 ms A counts");
	ck(tour_press(&t, TK_RIGHT, T0 + 250 + 249) == TOUR_QUIET && t.moves == 0,
	   "and the new step is deaf from its own start");
	ck(tour_press(&t, TK_RIGHT, T0 + 500) == DS_SOUND_MOVE && t.moves == 1, "then it hears");

	tour_pose(&t, TOUR_VOL, T0, 249, -1, DEV(false));
	ck(tour_press(&t, TK_VOL, T0) == TOUR_QUIET && !t.done,
	   "the volume step's own key is deaf with the rest");
	ck(tour_press(&t, TK_VOL, T0 + 1) == DS_SOUND_REWARD, "and heard at 250 ms");
	tour_pose(&t, TOUR_BRIGHT, T0, 249, -1, DEV(true));
	ck(tour_press(&t, TK_BRIGHT, T0) == TOUR_QUIET && !t.done, "so is the brightness step's");
	ck(tour_press(&t, TK_VOL, T0) == TOUR_QUIET && !t.wrong,
	   "and a volume key there is not wrong while it is deaf");
	ck(tour_press(&t, TK_BRIGHT, T0 + 1) == DS_SOUND_REWARD, "and the chord is heard at 250 ms");
}

static void start_skips(void)
{
	tour t;
	tour_step s;

	printf("START:\n");
	for (s = TOUR_WELCOME; s < TOUR_FINISH; s++) {
		tour_pose(&t, s, T0, 249, -1, DEV(false));
		ck(tour_press(&t, TK_START, T0) == TOUR_QUIET && !t.over, "is deaf with the rest");
		tour_pose(&t, s, T0, 2000, s == TOUR_WELCOME ? -1 : 300, DEV(false));
		/* but Unlock the Screen, whose hold START is half of */
		if (s == TOUR_UNLOCK) {
			ck(tour_press(&t, TK_START, T0) == TOUR_QUIET && !t.over,
			   "skips nothing in Unlock the Screen, its hold's half");
			continue;
		}
		ck(tour_press(&t, TK_START, T0) == DS_SOUND_BACK, "skips from any step, the reward too");
		ck(t.over && t.skipped, "and the tour is over, skipped");
		ck(t.end_at == T0, "at the press");
	}
	tour_pose(&t, TOUR_FINISH, T0, 2000, -1, DEV(false));
	tour_press(&t, TK_START, T0);
	ck(t.over && !t.skipped, "START on the finish finishes it");
}

static void wrong(void)
{
	tour t;

	printf("a wrong press:\n");
	tour_pose(&t, TOUR_WELCOME, T0, 2000, -1, DEV(false));
	ck(tour_press(&t, TK_B, T0) == DS_SOUND_DENY, "on the welcome is deny");
	ck(t.wrong && !strcmp(t.hint, "That's B. Try A."), "and says which to try");
	ck(t.step == TOUR_WELCOME, "and stays");

	tour_pose(&t, TOUR_Y, T0, 2000, -1, DEV(false));
	ck(tour_press(&t, TK_X, T0) == DS_SOUND_DENY, "in a lesson is deny");
	ck(!strcmp(t.hint, "That's X. Try Y."), "That's X. Try Y.");
	ck(!t.done && t.step == TOUR_Y, "and the step still waits");
	ck(tour_wrong_on(&t, T0 + DS_MS_HOLD_SHORT + DS_MS_FADE_OUT - 1) &&
	   !tour_wrong_on(&t, T0 + DS_MS_HOLD_SHORT + DS_MS_FADE_OUT),
	   "the answer holds hold-short and fades out");
	ck(tour_wrong_pulse(&t, T0 + DS_MS_TOUR_PULSE / 4) > 0.8f &&
	   tour_wrong_pulse(&t, T0 + DS_MS_TOUR_PULSE / 2) < 0.01f &&
	   tour_wrong_pulse(&t, T0 + DS_MS_TOUR_PULSE * 3 / 4) > 0.5f,
	   "the glyph pulses twice");
	ck(tour_wrong_pulse(&t, T0 + DS_MS_TOUR_PULSE) == 0.0f &&
	   tour_wrong_pulse(&t, T0 + DS_MS_TOUR_PULSE / 4) > 0.8f,
	   "the pulse is tour-pulse long");
	ck(tour_press(&t, TK_Y, T0 + 10) == DS_SOUND_REWARD && !t.wrong,
	   "the right press after it is rewarded and the answer goes");

	tour_pose(&t, TOUR_MOVE, T0, 2000, -1, DEV(false));
	tour_press(&t, TK_A, T0);
	ck(!strcmp(t.hint, "That's A. Try LEFT or RIGHT."), "the move step names LEFT and RIGHT");
	tour_pose(&t, TOUR_MOVE, T0, 2000, -1, DEV(false));
	tour_press(&t, TK_UP, T0);
	ck(!strcmp(t.hint, "That's Up. Try LEFT or RIGHT."), "and UP there is a direction it does not take");
	ck(!strcmp(tour_step_info(TOUR_MOVE)->line, "LEFT or RIGHT moves along the shelf."),
	   "its line asks for LEFT or RIGHT");
	tour_pose(&t, TOUR_A, T0, 2000, -1, DEV(false));
	tour_press(&t, TK_L1, T0);
	ck(!strcmp(t.hint, "That's L1. Try A."), "a shoulder is named");
	tour_pose(&t, TOUR_A, T0, 2000, -1, DEV(false));
	tour_press(&t, TK_UP, T0);
	ck(!strcmp(t.hint, "That's Up. Try A."), "a direction is named");
	tour_pose(&t, TOUR_VOL, T0, 2000, -1, DEV(false));
	tour_press(&t, TK_SELECT, T0);
	ck(!strcmp(t.hint, "That's SELECT. Try VOL+ or VOL-."), "the rocker is both keys");
	tour_pose(&t, TOUR_BRIGHT, T0, 2000, -1, DEV(true));
	tour_press(&t, TK_A, T0);
	ck(!strcmp(t.hint, "That's A. Try MENU+VOL."),
	   "the Pixel 2's chord is MENU+VOL, as MENU > Controls names it");
	tour_pose(&t, TOUR_FINISH, T0, 2000, -1, DEV(false));
	ck(tour_press(&t, TK_B, T0) == TOUR_QUIET && !t.wrong, "the finish has no wrong press");
}

static void levels(void)
{
	tour t;

	printf("the volume and brightness keys:\n");
	tour_pose(&t, TOUR_A, T0, 2000, -1, DEV(false));
	ck(tour_press(&t, TK_VOL, T0) == TOUR_QUIET && !t.wrong && !t.done,
	   "VOL in another step is not the tour's and not wrong");
	ck(tour_press(&t, TK_BRIGHT, T0) == TOUR_QUIET && !t.wrong, "nor is brightness");
	tour_pose(&t, TOUR_VOL, T0, 2000, -1, DEV(false));
	ck(tour_press(&t, TK_BRIGHT, T0) == TOUR_QUIET && !t.wrong && !t.done,
	   "brightness in the volume step is neither");
	ck(tour_press(&t, TK_VOL, T0) == DS_SOUND_REWARD, "VOL answers the volume step");

	tour_pose(&t, TOUR_BRIGHT, T0, 2000, -1, DEV(true));
	ck(tour_press(&t, TK_VOL, T0) == DS_SOUND_DENY, "VOL alone in the brightness step is wrong");
	ck(!strcmp(t.hint, "That's volume. Hold MENU too."), "and says to hold MENU too");
	ck(tour_press(&t, TK_MENU, T0 + 10) == DS_SOUND_DENY, "and so is MENU alone");
	ck(!strcmp(t.hint, "Hold MENU, then press VOL+."), "which says how the chord goes");
	ck(tour_press(&t, TK_BRIGHT, T0 + 20) == DS_SOUND_REWARD, "the chord answers it");

	tour_pose(&t, TOUR_BRIGHT, T0, 2000, -1, DEV(false));
	tour_press(&t, TK_VOL, T0);
	ck(!strcmp(t.hint, "That's volume. Try F1 or F2."), "on the Brick it names F1 and F2");
	tour_press(&t, TK_MENU, T0 + 10);
	ck(!strcmp(t.hint, "That's MENU. Try F1 or F2."), "and MENU is only MENU");
	ck(!strcmp(tour_step_info(TOUR_BRIGHT)->line, "Press F1 or F2.") &&
	   !strcmp(tour_step_info(TOUR_BRIGHT)->line_fn, "Hold MENU and press VOL+ or VOL-."),
	   "each device's line names its own keys");
}

static void power(void)
{
	tour t;
	tour_step s;

	printf("POWER:\n");
	for (s = TOUR_WELCOME; s <= TOUR_FINISH; s++) {
		tour_pose(&t, s, T0, 2000, -1, DEV(false));
		ck(tour_takes_power(&t) == (s == TOUR_POWER), "is the tour's only in its own step");
		if (s != TOUR_POWER)
			ck(tour_press(&t, TK_POWER, T0) == TOUR_QUIET && !t.done && !t.wrong,
			   "and elsewhere the tour does nothing with it");
	}
	tour_pose(&t, TOUR_POWER, T0, 100, -1, DEV(false));
	ck(tour_takes_power(&t), "kept from turning the handheld off while the step is deaf");
	ck(tour_press(&t, TK_POWER, T0) == TOUR_QUIET && !t.done, "but not answered then");
	ck(tour_press(&t, TK_POWER, T0 + 150) == DS_SOUND_REWARD, "and then it is");
	ck(!tour_takes_power(&t), "a second POWER in the reward turns the handheld off");
	t.over = true;
	ck(!tour_takes_power(&t), "and so does any POWER after the tour");
}

static void moves(void)
{
	tour t;

	printf("the move step:\n");
	tour_pose(&t, TOUR_MOVE, T0, MOVE_REST, -1, DEV(false));
	ck(tour_press(&t, TK_LEFT, T0) == DS_SOUND_MOVE && t.pos == -1, "the shelf follows a move");
	ck(near(tour_shelf_pos(&t, T0), 0.0f) && near(tour_shelf_pos(&t, T0 + DS_MS_MOVE), -1.0f),
	   "in move, from where it was");
	ck(tour_press(&t, TK_LEFT, T0 + 40) == DS_SOUND_REWARD && t.pos == -2,
	   "the second move ends it");
	ck(t.pos_from > -1.0f && t.pos_from < 0.0f, "starting from wherever the shelf had got to");
	tour_pose(&t, TOUR_MOVE, T0, MOVE_REST, -1, DEV(false));
	t.pos = 2;
	t.pos_from = 2.0f;
	t.jumped = true;
	ck(tour_press(&t, TK_RIGHT, T0) == DS_SOUND_EDGE && t.pos == 2,
	   "a move past the last card plays edge and goes nowhere");

	/* LEFT and RIGHT alone count, as the little shelf goes no other way
	 * (the R36S test of 1.1.1-test.3): UP, DOWN and the rest are wrong
	 * presses, and move nothing */
	{
		static const tour_key no[] = { TK_UP, TK_DOWN, TK_RS_LEFT, TK_RS_DOWN, TK_A, TK_L3 };
		size_t i;

		for (i = 0; i < sizeof no / sizeof no[0]; i++) {
			char what[96];

			tour_pose(&t, TOUR_MOVE, T0, MOVE_REST, -1, DEV(false));
			snprintf(what, sizeof what, "%s in the move step is a wrong press, and moves nothing",
			         tour_key_name(no[i]));
			ck(tour_press(&t, no[i], T0) == DS_SOUND_DENY && t.wrong && t.moves == 0 && t.pos == 0 &&
			   !t.done && strstr(t.hint, "Try LEFT or RIGHT."), what);
		}
		tour_pose(&t, TOUR_MOVE, T0, MOVE_REST, -1, DEV(false));
		tour_press(&t, TK_UP, T0);
		ck(tour_press(&t, TK_RIGHT, T0 + 20) == DS_SOUND_MOVE && !t.done && t.moves == 1,
		   "after one a RIGHT is the first move still");
	}

	/* L1/R1, which the step's note names, jump as on the home: 3 cards, as
	 * far as the little shelf has them, the edge's sound at its end; no
	 * wrong press, and no move of the two it wants */
	tour_pose(&t, TOUR_MOVE, T0, MOVE_REST, -1, DEV(false));
	ck(tour_press(&t, TK_R1, T0) == DS_SOUND_MOVE && t.pos == 2 && !t.wrong && t.moves == 0,
	   "R1 jumps to the little shelf's end, no wrong press and no move counted");
	ck(near(tour_shelf_pos(&t, T0 + DS_MS_MOVE), 2.0f), "and the shelf slides there in move");
	ck(tour_press(&t, TK_R1, T0 + 40) == DS_SOUND_EDGE && t.pos == 2 && !t.wrong,
	   "R1 from the end plays edge and goes nowhere");
	ck(tour_press(&t, TK_L1, T0 + 80) == DS_SOUND_MOVE && t.pos == -1 && t.moves == 0 && !t.done,
	   "L1 jumps back 3, and still no move");
	tour_pose(&t, TOUR_MOVE, T0, MOVE_REST, -1, DEV(false));
	t.pos = -2;
	t.pos_from = -2.0f;
	t.jumped = true;
	ck(tour_press(&t, TK_L1, T0) == DS_SOUND_EDGE && t.pos == -2, "L1 from the first card plays edge");
	tour_pose(&t, TOUR_MOVE, T0, MOVE_REST, -1, DEV(false));
	tour_press(&t, TK_L1, T0);
	tour_press(&t, TK_R1, T0 + 10);
	tour_press(&t, TK_L1, T0 + 20);
	ck(!t.done && t.moves == 0, "three jumps land nothing");
	ck(tour_press(&t, TK_RIGHT, T0 + 30) == DS_SOUND_MOVE && t.moves == 1 && !t.done &&
	   tour_press(&t, TK_LEFT, T0 + 40) == DS_SOUND_REWARD && t.done,
	   "LEFT and RIGHT, two moves, land it after them");
	ck(!strcmp(tour_step_info(TOUR_MOVE)->note, "L1/R1 jump 3 systems."),
	   "its note names L1/R1, as MENU > Controls writes the pair");
	/* The jump is drawn from the first press, as a move is: the stage
	 * draws tour_move_shelf_pos, which leaves the demonstration once the
	 * player jumps, from where its shelf was, with no snap (the R36S test
	 * of 1.1.1-r36s-test.5: L1/R1 before any move were never drawn) */
	{
		/* 2000 ms in, the demonstration has its shelf a card right */
		const uint32_t press_r = T0 + 2800 - 1500 + 650;   /* its RIGHT, pressed */
		float before;

		tour_pose(&t, TOUR_MOVE, T0, 2000, -1, DEV(false));
		ck(near(tour_move_shelf_pos(&t, T0), 1.0f), "the demonstration has its shelf a card right");
		ck(tour_part_press(&t, TP_RIGHT, press_r) > 0.5f, "and presses RIGHT in its loop");
		ck(tour_press(&t, TK_L1, T0) == DS_SOUND_MOVE && t.jumped && t.moves == 0 && t.pos == -2,
		   "L1 before any move jumps from that card to the first, no move counted");
		ck(near(tour_move_shelf_pos(&t, T0), 1.0f), "the drawn shelf starts from where it was");
		ck(near(tour_move_shelf_pos(&t, T0 + DS_MS_MOVE), -2.0f), "and slides to the first card in move");
		ck(near(tour_move_shelf_pos(&t, T0 + 5000), -2.0f), "and stays, the demonstration over");
		ck(tour_part_press(&t, TP_RIGHT, press_r) == 0.0f, "whose d-pad presses stop with it");

		/* Early in the step of the demonstration's slide right: no snap either way */
		tour_pose(&t, TOUR_MOVE, T0, 500 + 600 + DS_MS_MOVE / 8, -1, DEV(false));
		before = tour_move_shelf_pos(&t, T0);
		ck(before > 0.05f && before < 0.95f, "partway through the demonstration's step");
		ck(tour_press(&t, TK_R1, T0) == DS_SOUND_MOVE && t.pos == 2 && near(t.pos_from, before) &&
		   near(tour_move_shelf_pos(&t, T0), before),
		   "R1 there goes on from where the shelf is drawn, to the last card");
		tour_pose(&t, TOUR_MOVE, T0, 500 + 600 + DS_MS_MOVE / 8, -1, DEV(false));
		before = tour_move_shelf_pos(&t, T0);
		ck(tour_press(&t, TK_LEFT, T0) == DS_SOUND_MOVE && near(t.pos_from, before) &&
		   t.pos == (int)lroundf(before) - 1, "and so does a first LEFT, a card from the nearest");
	}
	tour_pose(&t, TOUR_A, T0, 2000, -1, DEV(false));
	ck(tour_press(&t, TK_R1, T0) == DS_SOUND_DENY && t.wrong,
	   "anywhere else L1/R1 are a wrong press, as before");
}

static void loops(void)
{
	tour t;
	tour_loop_at L;
	const tour_loop *la = tour_step_info(TOUR_A)->loop;
	const tour_loop *lm = tour_step_info(TOUR_MENU)->loop;

	printf("the loops:\n");
	tour_pose(&t, TOUR_A, T0, 0, -1, DEV(false));
	ck(tour_loop_time(&t, la->period, T0 + 499) == 0, "a loop starts half a second in");
	L = tour_loop_now(&t, T0 + 500 + la->act - 1);
	ck(L.a == 0.0f, "before its press acts, nothing");
	L = tour_loop_now(&t, T0 + 500 + la->act + la->dur);
	ck(near(L.a, 1.0f), "and the press has done its whole thing in its duration");
	ck(tour_part_press(&t, TP_A, T0 + 500 + la->press_at + DS_MS_PRESS) > 0.99f,
	   "the glyph is down in press");
	ck(tour_part_press(&t, TP_A, T0 + 500 + la->release_at + DS_MS_PRESS) < 0.01f,
	   "and up in press after the release");
	ck(tour_part_press(&t, TP_B, T0 + 500 + la->press_at + DS_MS_PRESS) == 0.0f,
	   "and only its own glyph");
	L = tour_loop_now(&t, T0 + 500 + la->hold + la->back_ms / 2);
	ck(near(L.a, 1.0f) && L.back > 0.4f && L.back < 0.6f, "a faded undo fades over the start");
	L = tour_loop_now(&t, T0 + 500 + la->period + la->act - 1);
	ck(L.a == 0.0f && L.back == 0.0f, "and round it goes");

	/* A press mid-loop goes on from where the loop was. */
	tour_pose(&t, TOUR_A, T0, 0, -1, DEV(false));
	tour_press(&t, TK_A, T0 + 500 + la->act + la->dur / 2);
	ck(t.a0 > 0.0f && t.a0 < 1.0f, "a press mid-loop keeps where the loop was");
	ck(near(tour_real_a(&t, t.done_at), t.a0), "and starts from there");
	ck(near(tour_real_a(&t, t.done_at + la->dur), 1.0f), "to the end in the loop's time");

	/* A shot of a press landed mid-loop shows it from there */
	tour_pose(&t, TOUR_A, T0, 500 + la->act + la->dur / 2 + 50, 50, DEV(false));
	ck(t.a0 > 0.0f && t.a0 < 1.0f, "a posed press keeps where the loop was");

	tour_pose(&t, TOUR_MENU, T0, 0, -1, DEV(false));
	L = tour_loop_now(&t, T0 + 500 + 700);
	ck(L.a > 0.0f, "on the Brick the menu opens at MENU's press");
	tour_pose(&t, TOUR_MENU, T0, 0, -1, DEV(true));
	L = tour_loop_now(&t, T0 + 500 + 700);
	ck(L.a == 0.0f, "on the Pixel 2 at its release, as MENU comes there");
	ck(tour_loop_now(&t, T0 + 500 + lm->release_at + lm->dur).a > 0.99f, "and is open then");

	tour_pose(&t, TOUR_BRIGHT, T0, 0, -1, DEV(true));
	ck(tour_part_press(&t, TP_MENU, T0 + 500 + 800) > 0.99f &&
	   tour_part_press(&t, TP_VOLUP, T0 + 500 + 700) > 0.99f,
	   "the chord holds MENU over the volume key's presses");
	tour_pose(&t, TOUR_BRIGHT, T0, 0, -1, DEV(false));
	ck(tour_part_press(&t, TP_F2, T0 + 500 + 700) > 0.99f &&
	   tour_part_press(&t, TP_MENU, T0 + 500 + 800) == 0.0f, "the Brick presses F2");
}

static void hand(void)
{
	tour t;

	printf("the player's hand:\n");
	tour_pose(&t, TOUR_VOL, T0, 2000, 0, DEV(false));
	ck(tour_part_press(&t, TP_VOLDN, T0) == 0.0f, "nothing pressed is nothing");
	tour_hand(&t, TP_VOLDN, true, T0);
	ck(tour_part_press(&t, TP_VOLDN, T0 + DS_MS_PRESS) > 0.99f, "a held key is down in press");
	ck(tour_part_press(&t, TP_VOLDN, T0 + 1000) > 0.99f, "and stays down while held");
	tour_hand(&t, TP_VOLDN, false, T0 + 1000);
	ck(tour_part_press(&t, TP_VOLDN, T0 + 1000 + DS_MS_PRESS) < 0.01f, "and up in press");
	tour_hand(&t, TP_VOLDN, true, T0 + 2000);
	tour_hand(&t, TP_VOLDN, false, T0 + 2020);
	ck(tour_part_press(&t, TP_VOLDN, T0 + 2020) < 0.99f &&
	   tour_part_press(&t, TP_VOLDN, T0 + 2020) > 0.3f,
	   "a tap goes up from as far as it got");
}

/* What each launcher button is to the tutorial. */
static void keys(void)
{
	static const struct { in_button b; tour_key k; } want[] = {
		{ IN_LEFT, TK_LEFT }, { IN_RIGHT, TK_RIGHT }, { IN_UP, TK_UP }, { IN_DOWN, TK_DOWN },
		{ IN_ACCEPT, TK_A }, { IN_BACK, TK_B }, { IN_X, TK_X }, { IN_Y, TK_Y },
		{ IN_L1, TK_L1 }, { IN_R1, TK_R1 },
		{ IN_START, TK_START }, { IN_SELECT, TK_SELECT }, { IN_MENU, TK_MENU },
		{ IN_VOLUP, TK_VOL }, { IN_VOLDN, TK_VOL },
		{ IN_BRIGHTUP, TK_BRIGHT }, { IN_BRIGHTDN, TK_BRIGHT }, { IN_POWER, TK_POWER },
		{ IN_L2, TK_L2 }, { IN_R2, TK_R2 },
		{ IN_L3, TK_L3 }, { IN_R3, TK_R3 },
		{ IN_RS_LEFT, TK_RS_LEFT }, { IN_RS_RIGHT, TK_RS_RIGHT }, { IN_RS_UP, TK_RS_UP },
		{ IN_RS_DOWN, TK_RS_DOWN }, { IN_HOME, TK_HOME },
	};
	static const char *const names[TK_KEYS] = {
		"Up", "Down", "Left", "Right", "A", "B", "X", "Y", "L1", "R1", "L2", "R2",
		"START", "SELECT", "MENU", "volume", "brightness", "POWER", "L3", "R3",
		"Left on the right stick", "Right on the right stick", "Up on the right stick",
		"Down on the right stick", "lock", "screenshot", "HOME" };
	size_t i;
	int k;

	printf("the launcher's buttons:\n");
	ck(sizeof want / sizeof want[0] == IN_COUNT, "every button is in the table below");
	for (i = 0; i < sizeof want / sizeof want[0]; i++) {
		char what[64];

		snprintf(what, sizeof what, "button %d is %s", (int)want[i].b,
		         tour_key_name(want[i].k));
		ck(tour_key_of(want[i].b) == want[i].k, what);
	}
	ck(tour_key_of(IN_NONE) == TK_KEYS && tour_key_of(IN_COUNT) == TK_KEYS,
	   "no button is no key");
	for (k = 0; k < TK_KEYS; k++) {
		char what[64];

		snprintf(what, sizeof what, "key %d is named %s", k, names[k]);
		ck(!strcmp(tour_key_name((tour_key)k), names[k]), what);
	}
}

/* Every button of a frame reaches the tour, each to its own step. */
static void buttons(void)
{
	static const struct { tour_step s; in_button b; int snd; } want[] = {
		{ TOUR_MOVE, IN_UP, DS_SOUND_DENY }, { TOUR_MOVE, IN_DOWN, DS_SOUND_DENY },
		{ TOUR_MOVE, IN_LEFT, DS_SOUND_MOVE }, { TOUR_MOVE, IN_RIGHT, DS_SOUND_MOVE },
		{ TOUR_A, IN_ACCEPT, DS_SOUND_REWARD }, { TOUR_B, IN_BACK, DS_SOUND_REWARD },
		{ TOUR_X, IN_X, DS_SOUND_REWARD }, { TOUR_Y, IN_Y, DS_SOUND_REWARD },
		{ TOUR_MENU, IN_MENU, DS_SOUND_REWARD }, { TOUR_SELECT, IN_SELECT, DS_SOUND_REWARD },
		{ TOUR_VOL, IN_VOLUP, DS_SOUND_REWARD }, { TOUR_VOL, IN_VOLDN, DS_SOUND_REWARD },
		{ TOUR_BRIGHT, IN_BRIGHTUP, DS_SOUND_REWARD },
		{ TOUR_BRIGHT, IN_BRIGHTDN, DS_SOUND_REWARD },
		{ TOUR_MOVE, IN_L1, DS_SOUND_MOVE }, { TOUR_MOVE, IN_R1, DS_SOUND_MOVE },
		{ TOUR_MOVE, IN_RS_LEFT, DS_SOUND_DENY }, { TOUR_MOVE, IN_RS_RIGHT, DS_SOUND_DENY },
		{ TOUR_A, IN_L1, DS_SOUND_DENY }, { TOUR_A, IN_R1, DS_SOUND_DENY },
		{ TOUR_A, IN_START, DS_SOUND_BACK },
	};
	bool pressed[IN_COUNT];
	int snd[IN_COUNT], n;
	size_t i;
	tour t;

	printf("a frame's buttons:\n");
	for (i = 0; i < sizeof want / sizeof want[0]; i++) {
		char what[80];

		tour_pose(&t, want[i].s, T0, 2000, -1, DEV(false));
		memset(pressed, 0, sizeof pressed);
		pressed[want[i].b] = true;
		n = tour_buttons(&t, pressed, NULL, 0, T0, snd);
		snprintf(what, sizeof what, "%s pressed reaches the %s step",
		         tour_key_name(tour_key_of(want[i].b)), tour_step_info(want[i].s)->title);
		ck(n == 1 && snd[0] == want[i].snd, what);
	}
	tour_pose(&t, TOUR_POWER, T0, 2000, -1, DEV(false));
	memset(pressed, 0, sizeof pressed);
	pressed[IN_POWER] = true;
	ck(tour_buttons(&t, pressed, NULL, 0, T0, snd) == 0 && !t.done,
	   "POWER is the caller's, not the frame's: tour_takes_power says");
	/* HOME (the Brick Pro's) goes Home through zyhome: nothing in every
	 * step, never a wrong press */
	for (i = TOUR_FIRST_LESSON; i < TOUR_FIRST_LESSON + TOUR_LESSONS; i++) {
		char what[80];

		tour_pose(&t, (tour_step)i, T0, 2000, -1, DEV(false));
		memset(pressed, 0, sizeof pressed);
		pressed[IN_HOME] = true;
		n = tour_buttons(&t, pressed, NULL, 0, T0, snd);
		snprintf(what, sizeof what, "HOME in %s is nothing, no wrong press", tour_step_info((tour_step)i)->title);
		ck((n == 0 || (n == 1 && snd[0] == TOUR_QUIET)) && !t.wrong && !t.done && !t.over, what);
	}
	tour_pose(&t, TOUR_A, T0, 2000, -1, DEV(false));
	memset(pressed, 0, sizeof pressed);
	pressed[IN_START] = true;
	pressed[IN_SELECT] = true;
	ck(tour_buttons(&t, pressed, NULL, 0, T0, snd) == 1 && t.over,
	   "a press after START in the same frame reaches no tour that is over");
	/* L2 and R2 are wrong presses in every lesson that asks for another
	 * button, each answered as any misclick is: deny, Zyper's failure, the
	 * button named, the one to try. The lessons are all of them but the
	 * welcome's and the choices'. */
	{
		static const tour_step lessons[] = { TOUR_MOVE, TOUR_A, TOUR_B, TOUR_X, TOUR_Y,
		                                     TOUR_MENU, TOUR_SELECT, TOUR_VOL, TOUR_BRIGHT };
		static const in_button shoulders[] = { IN_L2, IN_R2 };
		size_t s2, b2;

		for (s2 = 0; s2 < sizeof lessons / sizeof lessons[0]; s2++)
			for (b2 = 0; b2 < 2; b2++) {
				char what[96];

				tour_pose(&t, lessons[s2], T0, 2000, -1, DEV(false));
				memset(pressed, 0, sizeof pressed);
				pressed[shoulders[b2]] = true;
				n = tour_buttons(&t, pressed, NULL, 0, T0, snd);
				snprintf(what, sizeof what, "%s in the %s lesson is a misclick",
				         tour_key_name(tour_key_of(shoulders[b2])),
				         tour_step_info(lessons[s2])->title);
				ck(n == 1 && snd[0] == DS_SOUND_DENY && t.wrong && !t.done &&
				   strstr(t.hint, tour_key_name(tour_key_of(shoulders[b2]))), what);
			}
	}
	tour_pose(&t, TOUR_SELECT, T0, 2000, -1, DEV(false));
	memset(pressed, 0, sizeof pressed);
	pressed[IN_L2] = true;
	pressed[IN_R2] = true;
	ck(tour_buttons(&t, pressed, NULL, 0, T0, snd) == 2 && t.wrong && !t.done,
	   "even in Music, whose note names them: its line asks for SELECT, and a shoulder "
	   "taken there read as right (the Pixel 2 test of 1.1.1-test.3)");
	ck(!strcmp(tour_step_info(TOUR_SELECT)->note, "L2/R2 play the previous or next song."),
	   "Music's note says what L2/R2 do");
	/* Leave a Game's MENU, then X, both in one frame that came late: taken
	 * in the order they came, it lands; in the buttons' order X came first,
	 * a wrong press, and the lesson stayed (check-tour-chords on a slow CI
	 * runner, its MENU tap let go in the same frame as its X) */
	{
		static const in_button menu_x[] = { IN_MENU, IN_X }, x_menu[] = { IN_X, IN_MENU };

		tour_pose(&t, TOUR_QUIT, T0, 2000, -1, DEV(false));
		memset(pressed, 0, sizeof pressed);
		pressed[IN_MENU] = pressed[IN_X] = true;
		tour_buttons(&t, pressed, menu_x, 2, T0, snd);
		ck(t.done && !t.wrong, "Leave a Game: MENU and X in one frame, MENU first, land it");
		tour_pose(&t, TOUR_QUIT, T0, 2000, -1, DEV(false));
		memset(pressed, 0, sizeof pressed);
		pressed[IN_MENU] = pressed[IN_X] = true;
		ck(tour_buttons(&t, pressed, x_menu, 2, T0, snd) == 2 && snd[0] == DS_SOUND_DENY && !t.done,
		   "...and X first is X first, a wrong press, whichever button is lower");
	}
}

/* Every key in every lesson, on both handhelds: only the lesson's own lands
 * it (the Pixel 2 test of 1.1.1-test.3: a shoulder landed Music, whose line
 * asks for SELECT). START skips, but in Unlock the Screen, whose hold it is
 * half of; the levels' keys and POWER are the caller's but in their own
 * lessons; the lock's chord is nothing but in its lesson; every other key
 * is a wrong press, answered. */
static void every_key(void)
{
	int s, k, fn;
	tour t;

	printf("every key in every lesson:\n");
	for (fn = 0; fn < 2; fn++)
		for (s = TOUR_FIRST_LESSON; s < TOUR_FIRST_LESSON + TOUR_LESSONS; s++)
			for (k = 0; k < TK_KEYS; k++) {
				const tour_step st = (tour_step)s;
				const tour_key key = (tour_key)k;
				bool lands = false, quiet = false;
				int want, snd;
				char what[160];

				switch (st) {
				case TOUR_MOVE:
					/* a first move is a move: the step wants two */
					break;
				case TOUR_QUIT:   break;       /* MENU opens, below */
				case TOUR_LOCK:   lands = key == TK_LOCK; break;
				/* MENU, or MENU pressed for the screenshot its note names */
				case TOUR_MENU:   lands = key == TK_MENU || key == TK_SHOT; break;
				case TOUR_UNLOCK: quiet = key == TK_SELECT || key == TK_START; break;
				default:          lands = key == RIGHT[st]; break;
				}
				if (key == TK_START && st != TOUR_UNLOCK) quiet = true;
				if ((key == TK_VOL && st != TOUR_VOL && st != TOUR_BRIGHT) ||
				    (key == TK_BRIGHT && st != TOUR_BRIGHT) ||
				    (key == TK_POWER && st != TOUR_POWER) || (key == TK_LOCK && st != TOUR_LOCK) ||
				    (key == TK_SHOT && st != TOUR_MENU) || key == TK_HOME)
					quiet = true;
				want = lands ? DS_SOUND_REWARD
				     : key == TK_START && st != TOUR_UNLOCK ? DS_SOUND_BACK
				     : quiet ? TOUR_QUIET
				     : st == TOUR_MOVE && (key == TK_LEFT || key == TK_RIGHT || key == TK_L1 ||
				                           key == TK_R1)
				       ? -2   /* a move or the edge's sound */
				     : st == TOUR_QUIT && key == TK_MENU ? DS_SOUND_ACCEPT
				     : DS_SOUND_DENY;
				tour_pose(&t, st, T0, 2000, -1, DEV(fn));
				snd = tour_press(&t, key, T0);
				snprintf(what, sizeof what, "%s: %s in %s is %s", fn ? "Pixel 2" : "Brick",
				         tour_key_name(key), tour_step_info(st)->title,
				         want == DS_SOUND_REWARD ? "its press" : want == DS_SOUND_DENY ? "a wrong press"
				         : want == DS_SOUND_BACK ? "the skip" : want == DS_SOUND_ACCEPT ? "MENU, waiting for X"
				         : want == -2 ? "a move" : "nothing");
				ck(want == -2 ? (snd == DS_SOUND_MOVE || snd == DS_SOUND_EDGE) && !t.done && !t.wrong &&
				                t.moves == (key == TK_L1 || key == TK_R1 ? 0 : 1)
				              : snd == want && t.done == lands && t.wrong == (want == DS_SOUND_DENY),
				   what);
			}
}

/* Which glyph part the player's own hand lights: what the hand holds
 * (in_state's `held`, src/inengine.h), the same on every device: MENU held
 * is MENU, a volume key held is its half of the rocker whatever it does
 * (brightness under MENU on the Pixel 2), F1 and F2 the Brick's own keys.
 * tools/inmodel-check.c drives each device's own codes into it. */
static void hands(void)
{
	bool d[IN_COUNT];
	tour t;

	printf("the hand:\n");
	tour_pose(&t, TOUR_VOL, T0, 2000, 0, DEV(true));
	memset(d, 0, sizeof d);
	d[IN_X] = true;
	tour_hands(&t, d, T0);
	ck(tour_part_press(&t, TP_X, T0 + DS_MS_PRESS) > 0.99f &&
	   tour_part_press(&t, TP_Y, T0 + DS_MS_PRESS) == 0.0f, "X lights X and not Y");
	memset(d, 0, sizeof d);
	d[IN_MENU] = true;
	tour_hands(&t, d, T0 + 200);
	ck(tour_part_press(&t, TP_MENU, T0 + 200 + DS_MS_PRESS) > 0.99f,
	   "MENU held lights MENU, before it is let go");
	d[IN_VOLUP] = true;
	tour_hands(&t, d, T0 + 600);
	ck(tour_part_press(&t, TP_MENU, T0 + 600 + DS_MS_PRESS) > 0.99f &&
	   tour_part_press(&t, TP_VOLUP, T0 + 600 + DS_MS_PRESS) > 0.99f &&
	   tour_part_press(&t, TP_F2, T0 + 600 + DS_MS_PRESS) == 0.0f,
	   "the Pixel 2's brightness up is MENU and VOL+ held, not F2");

	tour_pose(&t, TOUR_VOL, T0, 2000, 0, DEV(false));
	memset(d, 0, sizeof d);
	d[IN_BRIGHTUP] = true;
	d[IN_BRIGHTDN] = true;
	tour_hands(&t, d, T0);
	ck(tour_part_press(&t, TP_F2, T0 + DS_MS_PRESS) > 0.99f &&
	   tour_part_press(&t, TP_F1, T0 + DS_MS_PRESS) > 0.99f &&
	   tour_part_press(&t, TP_MENU, T0 + DS_MS_PRESS) == 0.0f &&
	   tour_part_press(&t, TP_VOLUP, T0 + DS_MS_PRESS) == 0.0f,
	   "the Brick's brightness keys are F1 and F2 alone");
	memset(d, 0, sizeof d);
	d[IN_VOLDN] = true;
	d[IN_POWER] = true;
	tour_hands(&t, d, T0 + 200);
	ck(tour_part_press(&t, TP_VOLDN, T0 + 200 + DS_MS_PRESS) > 0.99f &&
	   tour_part_press(&t, TP_POWER, T0 + 200 + DS_MS_PRESS) > 0.99f,
	   "VOL- and POWER light their own");

	/* The shoulders have no glyph; the handheld shows them pressed */
	tour_pose(&t, TOUR_SELECT, T0, 2000, -1, DEV(true));
	memset(d, 0, sizeof d);
	d[IN_L1] = true;
	d[IN_R2] = true;
	tour_hands(&t, d, T0);
	ck(tour_part_press(&t, TP_L1, T0 + DS_MS_PRESS) > 0.99f &&
	   tour_part_press(&t, TP_R2, T0 + DS_MS_PRESS) > 0.99f &&
	   tour_part_press(&t, TP_R1, T0 + DS_MS_PRESS) == 0.0f &&
	   tour_part_press(&t, TP_L2, T0 + DS_MS_PRESS) == 0.0f,
	   "L1 and R2 press their own shoulders, and no other");
}

/* Zyper: the rig's moves, the corner's rise, the hello. */
static void zyper(void)
{
	tour t;
	tour_zyper_at z;
	float before, after;

	printf("Zyper:\n");
	tour_pose(&t, TOUR_A, T0, 2000, -1, DEV(false));
	z = tour_zyper_now(&t, T0);
	ck(!z.corner && !z.hello, "a step waiting for its press has no Zyper");
	tour_pose(&t, TOUR_A, T0, 2000, 0, DEV(false));
	ck(tour_zyper_now(&t, T0).drop == 1.0f && tour_zyper_now(&t, T0 + 10).corner &&
	   tour_zyper_now(&t, T0 + 10).drop > 0.5f,
	   "the reward brings him from under the bottom edge");
	tour_tick(&t, T0 + DS_MS_MOVE);
	z = tour_zyper_now(&t, T0 + DS_MS_MOVE);
	ck(z.corner && near(z.drop, 0.0f), "up in move");
	tour_tick(&t, T0 + DS_MS_MOVE + DS_MS_ZYPER_HOP / 3);
	z = tour_zyper_now(&t, T0 + DS_MS_MOVE + DS_MS_ZYPER_HOP / 3);
	ck(z.pose.dy < -10.0f, "and hops, the rig's hop, once he is up");
	tour_tick(&t, T0 + DS_MS_TOUR_REWARD);
	z = tour_zyper_now(&t, T0 + DS_MS_TOUR_REWARD);
	ck(t.step == TOUR_B && z.corner && near(z.drop, 0.0f), "the next step comes on with him up");
	z = tour_zyper_now(&t, T0 + DS_MS_TOUR_REWARD + DS_MS_EXIT);
	ck(!z.corner, "and he is down in exit");

	/* A wrong press, then the right one while he is on his way up: the
	 * reward starts from where he is */
	tour_pose(&t, TOUR_Y, T0, 2000, -1, DEV(false));
	tour_press(&t, TK_X, T0);
	tour_tick(&t, T0 + DS_MS_ZYPER_TILT);
	z = tour_zyper_now(&t, T0 + DS_MS_ZYPER_TILT);
	ck(z.corner && z.pose.tilt > 15.0f && z.pose.tongue < 0.1f,
	   "a wrong press: up, his head cocked and his tongue in (the rig's failure)");
	before = tour_zyper_now(&t, T0 + DS_MS_MOVE / 2).drop;
	tour_pose(&t, TOUR_Y, T0, 2000, -1, DEV(false));
	tour_press(&t, TK_X, T0);
	tour_press(&t, TK_Y, T0 + DS_MS_MOVE / 2);
	after = tour_zyper_now(&t, T0 + DS_MS_MOVE / 2).drop;
	ck(before > 0.0f && near(before, after), "a reward replacing a wrong press does not snap him");
	tour_pose(&t, TOUR_Y, T0, 2000, -1, DEV(false));
	tour_press(&t, TK_X, T0);
	tour_tick(&t, T0 + DS_MS_HOLD_ZYPER_FAIL + DS_MS_ZYPER_TILT + 10);
	z = tour_zyper_now(&t, T0 + DS_MS_HOLD_ZYPER_FAIL + DS_MS_ZYPER_TILT + 10);
	ck(near(z.pose.tilt, 10.0f) && z.pose.tongue > 0.99f, "and he settles, as the rig does");
	tour_tick(&t, T0 + DS_MS_HOLD_SHORT + DS_MS_EXIT);
	ck(!tour_zyper_now(&t, T0 + DS_MS_HOLD_SHORT + DS_MS_EXIT).corner,
	   "and goes down when the answer has held hold-short");

	tour_pose(&t, TOUR_POWER, T0, 2000, -1, DEV(false));
	ck(!tour_zyper_now(&t, T0).corner, "the power step's Zyper is the stage's");
	tour_press(&t, TK_A, T0);
	ck(t.wrong && !tour_zyper_now(&t, T0 + DS_MS_MOVE).corner,
	   "and a wrong press there brings no second one");
	tour_press(&t, TK_POWER, T0 + DS_MS_MOVE);
	ck(near(tour_zyper_now(&t, T0 + DS_MS_MOVE).drop, 1.0f),
	   "and its reward after that wrong press still comes up from under the edge");
	tour_pose(&t, TOUR_POWER, T0, 2000, 300, DEV(false));
	ck(tour_zyper_now(&t, T0).corner, "until its press, when the corner's is the one");

	tour_pose(&t, TOUR_WELCOME, T0, 0, -1, DEV(false));
	ck(!tour_zyper_now(&t, T0 + DS_MS_QUICK).hello && !tour_zyper_now(&t, T0 + DS_MS_QUICK).corner,
	   "the hello waits a quick, with no corner Zyper at the welcome");
	z = tour_zyper_now(&t, T0 + DS_MS_QUICK + DS_MS_ZYPER_POP * 3 / 4);
	ck(z.scale > 1.0f, "and pops him in past his size");
	z = tour_zyper_now(&t, T0 + DS_MS_QUICK + DS_MS_ZYPER_POP);
	ck(z.scale == 1.0f && z.pose.tongue < 0.01f, "to exactly it, his tongue still in");
	z = tour_zyper_now(&t, T0 + DS_MS_QUICK + DS_MS_ZYPER_POP + DS_MS_ZYPER_EARS / 2);
	ck(z.pose.ears > 13.0f && z.pose.tongue > 0.99f, "then the tongue out and the ears up");
	/* The last choice's reward hands over to the finish: the corner Zyper
	 * goes down in exit, and only then does the big one pop in */
	tour_pose(&t, TOUR_SOUNDS, T0, 3000, 0, DEV(false));
	tour_tick(&t, T0 + DS_MS_TOUR_REWARD - 1);
	ck(t.step == TOUR_SOUNDS && tour_zyper_now(&t, T0 + DS_MS_TOUR_REWARD - 1).corner,
	   "the last choice's reward has him in the corner");
	tour_tick(&t, T0 + DS_MS_TOUR_REWARD);
	z = tour_zyper_now(&t, T0 + DS_MS_TOUR_REWARD + DS_MS_EXIT / 2);
	ck(t.step == TOUR_FINISH && z.corner && !z.hello && z.drop > 0.0f && z.drop < 1.0f,
	   "at the finish he leaves the corner in exit, alone");
	z = tour_zyper_now(&t, T0 + DS_MS_TOUR_REWARD + DS_MS_EXIT - 1);
	ck(z.corner && !z.hello, "to the last moment of it");
	z = tour_zyper_now(&t, T0 + DS_MS_TOUR_REWARD + DS_MS_EXIT + 1);
	ck(!z.corner && z.hello, "and then the hello pops in, one Zyper at a time");
	tour_pose(&t, TOUR_FINISH, T0, 0, -1, DEV(false));
	z = tour_zyper_now(&t, T0);
	ck(t.had_reward && z.corner && !z.hello && near(z.drop, 0.0f),
	   "a finish shot includes the last reward's corner Zyper at entry");
	z = tour_zyper_now(&t, T0 + DS_MS_EXIT / 2);
	ck(z.corner && !z.hello && z.drop > 0.0f && z.drop < 1.0f,
	   "a finish shot shows that Zyper leaving before the hello");
	tour_tick(&t, T0 + DS_MS_EXIT + DS_MS_ZYPER_POP + DS_MS_TOUR_REWARD + DS_MS_ZYPER_HOP / 3);
	ck(tour_zyper_now(&t, T0 + DS_MS_EXIT + DS_MS_ZYPER_POP + DS_MS_TOUR_REWARD +
	                      DS_MS_ZYPER_HOP / 3).pose.dy < -10.0f,
	   "the finish hops every tour-reward");
}

/* The little shelf's colors are the systems' own. */
static void little(void)
{
	static systems_cfg cfg;
	int i, k;

	printf("the little shelf:\n");
	if (!cfg_load_systems("config/systems.cfg", &cfg)) {
		ck(0, "config/systems.cfg reads");
		return;
	}
	for (i = 0; i < TOUR_LITTLE_N; i++) {
		char what[96];

		for (k = 0; k < cfg.count && strcmp(cfg.systems[k].name, TOUR_LITTLE[i].name); k++) ;
		snprintf(what, sizeof what, "%s is systems.cfg's %06X", TOUR_LITTLE[i].name,
		         k < cfg.count ? cfg.systems[k].accent : 0u);
		ck(k < cfg.count && cfg.systems[k].accent == TOUR_LITTLE[i].rgb, what);
	}
	ck(!strcmp(TOUR_LITTLE[TOUR_LITTLE_FOCUS].name, "SNES"), "the one that opens is the SNES");
}

static void copy(void)
{
	tour_step s;
	int i;

	printf("the words (DESIGN.md 12):\n");
	for (s = TOUR_WELCOME; s < TOUR_STEPS; s++) {
		const tour_info *st = tour_step_info(s);
		const char *lines[] = { st->line, st->line_fn, st->note, st->note_done };
		size_t k;

		ck(st->title && st->title[0], "every step has a title");
		/* "!" only in Zyper's bubble: the welcome's and the finish's titles
		 * are his words in it. */
		if (s != TOUR_WELCOME && s != TOUR_FINISH)
			ck(!strchr(st->title, '!'), "no step's title calls out");
		for (k = 0; k < sizeof lines / sizeof lines[0]; k++) {
			if (!lines[k]) continue;
			ck(lines[k][strlen(lines[k]) - 1] == '.', "a line ends with a full stop");
			ck(!strchr(lines[k], '!'), "and has no exclamation mark");
		}
	}
	ck(tour_step_info(TOUR_POWER)->note && tour_step_info(TOUR_POWER)->note_done,
	   "the power step says it stays on, and then what to do when it freezes");
	for (i = 0; i < TOUR_LESSONS; i++)
		ck(strchr(tour_cheer(i), '!') != NULL, "every cheer is his");
	ck(DS_MS_TOUR_REWARD == 1100, "a reward is 1.1 s (11.10)");
}

/* MENU's other two jobs, the lessons after Settings: Leave a Game (MENU,
 * then X) and Lock the Screen (MENU and its button, taken and opened by
 * the launcher) */
static void menu_jobs(void)
{
	tour t;

	printf("Leave a Game and Lock the Screen:\n");
	ck(TOUR_QUIT == TOUR_MENU + 1 && TOUR_LOCK == TOUR_QUIT + 1 && TOUR_UNLOCK == TOUR_LOCK + 1 &&
	   TOUR_SELECT == TOUR_UNLOCK + 1,
	   "they come after Settings, the unlock after the lock, before Music");
	ck(TOUR_LESSONS == 13, "thirteen lessons now");
	tour_pose(&t, TOUR_QUIT, T0, 2000, -1, DEV(true));
	ck(tour_step_info(TOUR_QUIT)->glyph == TG_KEYS && !strcmp(tour_step_info(TOUR_QUIT)->label, "MENU, X"),
	   "Leave a Game's glyph is MENU, a comma and X");
	ck(!strcmp(tour_step_info(TOUR_QUIT)->line, "In a game, press MENU, then X."), "and its line says so");
	ck(tour_press(&t, TK_X, T0) == DS_SOUND_DENY && !strcmp(t.hint, "That's X. Press MENU first."),
	   "X first: MENU comes first");
	ck(tour_press(&t, TK_A, T0 + 10) == DS_SOUND_DENY && !strcmp(t.hint, "That's A. Try MENU."),
	   "another button: try MENU");
	ck(tour_press(&t, TK_L2, T0 + 12) == DS_SOUND_DENY && !strcmp(t.hint, "That's L2. Try MENU.") &&
	   tour_press(&t, TK_R2, T0 + 14) == DS_SOUND_DENY && !strcmp(t.hint, "That's R2. Try MENU."),
	   "L2 and R2 too, as in every lesson that asks for another button");
	ck(tour_press(&t, TK_MENU, T0 + 20) == DS_SOUND_ACCEPT && t.moves == 1 && !t.done && !t.wrong,
	   "MENU opens the menu over the game, accept");
	ck(tour_press(&t, TK_A, T0 + 30) == DS_SOUND_DENY && !strcmp(t.hint, "That's A. Try X."),
	   "with it open, try X");
	ck(tour_press(&t, TK_B, T0 + 40) == DS_SOUND_BACK && t.moves == 0, "B closes it, back");
	ck(tour_press(&t, TK_MENU, T0 + 50) == DS_SOUND_ACCEPT && t.moves == 1, "MENU again");
	ck(tour_press(&t, TK_MENU, T0 + 60) == DS_SOUND_BACK && t.moves == 0, "and MENU closes it too");
	ck(!tour_key_checked(&t, 0) && !tour_key_checked(&t, 1), "the menu closed: neither glyph checked");
	tour_press(&t, TK_MENU, T0 + 70);
	ck(tour_quit_menu_in(&t), "MENU counted: its glyph has the check");
	ck(tour_key_checked(&t, 0) && !tour_key_checked(&t, 1), "MENU's glyph checked, X's not yet");
	ck(tour_press(&t, TK_X, T0 + 80) == DS_SOUND_REWARD && t.done, "MENU, then X: the reward");
	ck(tour_key_checked(&t, 0) && tour_key_checked(&t, 1),
	   "and X's glyph checked too, with MENU's (the R36S test of 1.1.1-test.3)");
	tour_tick(&t, T0 + 80 + DS_MS_TOUR_REWARD - 1);
	ck(t.step == TOUR_QUIT && tour_key_checked(&t, 0) && tour_key_checked(&t, 1),
	   "both kept through the reward");
	tour_tick(&t, T0 + 80 + DS_MS_TOUR_REWARD);
	ck(t.step == TOUR_LOCK && !tour_key_checked(&t, 0) && !tour_key_checked(&t, 1),
	   "and no glyph of the next lesson is checked");
	tour_pose(&t, TOUR_QUIT, T0, 4000, 300, DEV(true));
	ck(tour_key_checked(&t, 0) && tour_key_checked(&t, 1) && tour_quit_menu_in(&t),
	   "a still of its reward has both checks, as the press does");
	tour_pose(&t, TOUR_A, T0, 4000, 300, DEV(true));
	ck(!tour_key_checked(&t, 0) && !tour_key_checked(&t, 1), "no other lesson has a glyph's check");
	ck(tour_part_press(&t, TP_MENU, T0 + 2000) == 0.0f, "and the loop stops pressing once it is done");

	/* MENU, and no X for 3 s: the menu closes and the lesson starts over
	 * (the Pixel 2 test of 1.1.1-test.3) */
	tour_pose(&t, TOUR_QUIT, T0, 2000, -1, DEV(true));
	ck(!tour_quit_menu_in(&t), "no check before MENU");
	tour_press(&t, TK_MENU, T0);
	tour_tick(&t, T0 + TOUR_QUIT_WAIT_MS - 1);
	ck(t.moves == 1 && tour_quit_menu_in(&t), "the menu waits for X up to 3 s");
	tour_tick(&t, T0 + TOUR_QUIT_WAIT_MS);
	ck(TOUR_QUIT_WAIT_MS == 3000 && t.moves == 0 && !tour_quit_menu_in(&t) && !t.done,
	   "then it closes, its check gone, and the lesson starts over");
	ck(tour_press(&t, TK_X, T0 + TOUR_QUIT_WAIT_MS + 10) == DS_SOUND_DENY &&
	   !strcmp(t.hint, "That's X. Press MENU first."), "so X is MENU first again");
	ck(tour_press(&t, TK_MENU, T0 + TOUR_QUIT_WAIT_MS + 20) == DS_SOUND_ACCEPT &&
	   tour_press(&t, TK_X, T0 + TOUR_QUIT_WAIT_MS + 30) == DS_SOUND_REWARD,
	   "and MENU, then X, lands it");
	tour_pose(&t, TOUR_QUIT, T0, 2000, -1, DEV(true));
	tour_press(&t, TK_MENU, T0);
	tour_tick(&t, T0 + 2000);
	tour_press(&t, TK_X, T0 + 2900);
	tour_tick(&t, T0 + TOUR_QUIT_WAIT_MS + 100);
	ck(t.done && t.moves == 1, "an X in time is kept, the wait over");

	tour_pose(&t, TOUR_QUIT, T0, 500 + TOUR_QUIT_MENU_AT + 80, -1, DEV(true));
	ck(tour_part_press(&t, TP_MENU, T0) > 0.5f && tour_part_press(&t, TP_X, T0) == 0.0f,
	   "its loop presses MENU");
	tour_pose(&t, TOUR_QUIT, T0, 500 + TOUR_QUIT_X_AT + 80, -1, DEV(true));
	ck(tour_part_press(&t, TP_X, T0) > 0.5f && tour_part_press(&t, TP_MENU, T0) == 0.0f,
	   "and then X");

	tour_menu_keys(IN_L1, IN_L2, "MENU+L1", "MENU+L2");
	tour_lock_hold(2000);
	tour_pose(&t, TOUR_LOCK, T0, 2000, -1, DEV(true));
	ck(tour_step_info(TOUR_LOCK)->glyph == TG_KEYS && !strcmp(tour_step_info(TOUR_LOCK)->label, "MENU+L2"),
	   "Lock the Screen's glyph is MENU, a plus and L2");
	ck(!strcmp(tour_step_info(TOUR_LOCK)->line, "Hold MENU, then press L2 to lock."), "its line");
	ck(!strcmp(tour_step_info(TOUR_LOCK)->note, "On every screen, in a game too."),
	   "its note: on every screen, in a game too");
	ck(tour_press(&t, TK_MENU, T0) == DS_SOUND_DENY && !strcmp(t.hint, "Hold MENU, then press L2."),
	   "MENU alone: how the chord goes");
	ck(tour_press(&t, TK_L2, T0 + 10) == DS_SOUND_DENY && !strcmp(t.hint, "That's L2. Hold MENU too."),
	   "L2 alone: hold MENU too");
	ck(tour_press(&t, TK_A, T0 + 20) == DS_SOUND_DENY && !strcmp(t.hint, "That's A. Try MENU+L2."),
	   "another button: try MENU+L2");
	ck(tour_press(&t, TK_R2, T0 + 25) == DS_SOUND_DENY && !strcmp(t.hint, "That's R2. Try MENU+L2."),
	   "R2 too");
	ck(tour_press(&t, TK_START, T0 + 30) == DS_SOUND_BACK && t.over, "START still skips");
	tour_pose(&t, TOUR_LOCK, T0, 2000, -1, DEV(true));
	ck(tour_press(&t, TK_LOCK, T0) == DS_SOUND_REWARD && t.done,
	   "the chord, which the tutorial takes in place of the lock: the reward");
	tour_pose(&t, TOUR_MENU, T0, 2000, -1, DEV(true));
	ck(tour_press(&t, TK_LOCK, T0) == TOUR_QUIET && !t.wrong && !t.done,
	   "the chord in another step is nothing, not a wrong press");
	/* The screenshot's chord is MENU pressed too: Settings' press, whose
	 * note names it (the Brick test of 1.1.1-rc.3: the shot was taken and
	 * Settings went on waiting), and nothing anywhere else */
	ck(tour_press(&t, TK_SHOT, T0) == DS_SOUND_REWARD && t.done && !t.wrong,
	   "the screenshot's chord in Settings is MENU pressed: the reward");
	tour_pose(&t, TOUR_MENU, T0, 249, -1, DEV(true));
	ck(tour_press(&t, TK_SHOT, T0) == TOUR_QUIET && !t.done,
	   "and deaf in Settings' first quarter second, as MENU is");
	tour_pose(&t, TOUR_LOCK, T0, 2000, -1, DEV(true));
	ck(tour_press(&t, TK_SHOT, T0) == TOUR_QUIET && !t.wrong && !t.done,
	   "the screenshot's chord in Lock the Screen is nothing, not a wrong press");
	tour_pose(&t, TOUR_QUIT, T0, 2000, -1, DEV(true));
	ck(tour_press(&t, TK_SHOT, T0) == TOUR_QUIET && !t.wrong && !t.moves,
	   "nor MENU for Leave a Game");
	tour_pose(&t, TOUR_LOCK, T0, 500 + TOUR_LOCK_KEY_AT + 80, -1, DEV(true));
	ck(tour_part_press(&t, TP_MENU, T0) > 0.5f && tour_part_press(&t, TP_L2, T0) > 0.5f,
	   "its loop holds MENU over L2");
	ck(tour_part_press(&t, TP_SELECT, T0) == 0.0f && tour_part_press(&t, TP_START, T0) == 0.0f,
	   "and holds no SELECT and START: the unlock is a lesson of its own");

	/* Unlock the Screen: SELECT and START held Hold to Unlock's time open
	 * the stand-in lock (the Pixel 2 test of 1.1.1-test.3) */
	tour_pose(&t, TOUR_UNLOCK, T0, 2000, -1, DEV(true));
	ck(tour_step_info(TOUR_UNLOCK)->glyph == TG_KEYS &&
	   !strcmp(tour_step_info(TOUR_UNLOCK)->label, "SELECT+START"),
	   "Unlock the Screen's glyph is SELECT, a plus and START");
	ck(!strcmp(tour_step_info(TOUR_UNLOCK)->line, "Hold SELECT and START 2 s to unlock."),
	   "its line: Hold to Unlock's seconds");
	ck(tour_press(&t, TK_START, T0) == TOUR_QUIET && !t.over && tour_press(&t, TK_SELECT, T0) == TOUR_QUIET,
	   "START is half of its hold and skips nothing there, and SELECT is no wrong press");
	ck(tour_press(&t, TK_A, T0 + 5) == DS_SOUND_DENY && !strcmp(t.hint, "That's A. Try SELECT+START."),
	   "another button: try SELECT+START");
	ck(tour_hold(&t, true, false, T0 + 10) == TOUR_QUIET && tour_unlock_fill(&t, T0 + 500) == 0.0f,
	   "SELECT alone fills nothing");
	ck(tour_hold(&t, true, true, T0 + 20) == TOUR_QUIET && near(tour_unlock_fill(&t, T0 + 1020), 0.5f),
	   "both held: the bar fills in Hold to Unlock's time");
	ck(tour_part_press(&t, TP_SELECT, T0 + 1020) == 0.0f || t.hand[TP_SELECT].held,
	   "the loop leaves the keys to the player's hold");
	ck(tour_hold(&t, true, true, T0 + 1500) == TOUR_QUIET && tour_hold(&t, false, true, T0 + 1600) == TOUR_QUIET &&
	   tour_unlock_fill(&t, T0 + 1600) == 0.0f && !t.done,
	   "let go too soon: the bar empties and it stays locked");
	tour_hold(&t, true, true, T0 + 1700);
	ck(tour_hold(&t, true, true, T0 + 3699) == TOUR_QUIET && !t.done &&
	   tour_hold(&t, true, true, T0 + 3700) == DS_SOUND_REWARD && t.done,
	   "held the whole 2 s: open, the reward");
	ck(tour_unlock_fill(&t, T0 + 3800) == 1.0f && tour_press(&t, TK_START, T0 + 3800) == TOUR_QUIET && !t.over,
	   "the bar full, and START still skips nothing in its reward");
	tour_pose(&t, TOUR_UNLOCK, T0, 100, -1, DEV(true));
	ck(tour_hold(&t, true, true, T0) == TOUR_QUIET && !t.unlock_from,
	   "deaf for its first 250 ms, as every step");
	tour_pose(&t, TOUR_SELECT, T0, 2000, -1, DEV(true));
	ck(tour_hold(&t, true, true, T0) == TOUR_QUIET && tour_hold(&t, true, true, T0 + 5000) == TOUR_QUIET &&
	   !t.done, "SELECT and START held in another step open nothing");
	tour_pose(&t, TOUR_UNLOCK, T0, 500 + TOUR_UNLOCK_HOLD_AT + 300, -1, DEV(true));
	ck(tour_part_press(&t, TP_SELECT, T0) > 0.5f && tour_part_press(&t, TP_START, T0) > 0.5f,
	   "its loop holds SELECT and START");
	tour_lock_hold(500);
	ck(!strcmp(tour_step_info(TOUR_UNLOCK)->line, "Hold SELECT and START 0.5 s to unlock."),
	   "half a second, as Hold to Unlock has it");
	i18n_set(LANG_DE);
	ck(strstr(tour_step_info(TOUR_UNLOCK)->line, "0,5") != NULL, "with a decimal comma in German");
	i18n_set(LANG_EN);
	tour_pose(&t, TOUR_UNLOCK, T0, 2000, -1, DEV(true));
	tour_hold(&t, true, true, T0);
	ck(tour_hold(&t, true, true, T0 + 500) == DS_SOUND_REWARD, "and opens in half a second");
	tour_lock_hold(2000);

	/* the button Hotkeys gives the lock, and its hold */
	tour_menu_keys(IN_L1, IN_R2, "MENU+L1", "MENU+R2");
	tour_lock_hold(3000);
	ck(!strcmp(tour_step_info(TOUR_LOCK)->label, "MENU+R2") &&
	   !strcmp(tour_step_info(TOUR_LOCK)->line, "Hold MENU, then press R2 to lock.") &&
	   !strcmp(tour_step_info(TOUR_UNLOCK)->line, "Hold SELECT and START 3 s to unlock."),
	   "the lock's button and hold as Hotkeys has them");
	ck(!strcmp(tour_step_info(TOUR_MENU)->note, "MENU+L1 takes a screenshot, in a game too."),
	   "Settings' note says the screenshot, the lock being a lesson of its own");
	tour_menu_word("FN");
	ck(!strcmp(tour_step_info(TOUR_LOCK)->line, "Hold FN, then press R2 to lock.") &&
	   !strcmp(tour_step_info(TOUR_QUIT)->line, "In a game, press FN, then X.") &&
	   !strcmp(tour_step_info(TOUR_MENU)->note, "FN+L1 takes a screenshot, in a game too."),
	   "with the R36S's FN for MENU");
	tour_menu_word("MENU");
	tour_menu_keys(IN_L1, IN_L2, "MENU+L1", "MENU+L2");
	tour_lock_hold(2000);
}

static void saved(void)
{
	char dir[] = "/tmp/zyperos-tour-check-XXXXXX", dev[64];
	db *d;
	tour t;

	printf("tour.done:\n");
	if (!mkdtemp(dir)) {
		ck(0, "a scratch directory for the database");
		return;
	}
	snprintf(dev, sizeof dev, "%s/zyperos.db", dir);
	d = db_open(dev, DB_DEVICE);
	ck(d != NULL, "a device database opens");
	if (!d) return;
	ck(tour_wanted(d), "a new handheld wants the tutorial");
	ck(db_has(d, TOUR_DONE_KEY) && db_get_int(d, TOUR_DONE_KEY, 1) == 0,
	   "seeded 0, so --set can change it");
	tour_pose(&t, TOUR_X, T0, 2000, -1, DEV(false));
	tour_save(d, &t);
	ck(tour_wanted(d), "a tour cut off by POWER is not remembered, and runs again");
	tour_pose(&t, TOUR_POWER, T0, 2000, -1, DEV(false));
	tour_save(d, &t);
	ck(tour_wanted(d) && !tour_seen(&t), "nor one cut off in the power step before its press");
	tour_pose(&t, TOUR_POWER, T0, 2000, 300, DEV(false));
	ck(tour_seen(&t), "one past the power step's press is seen");
	tour_save(d, &t);
	ck(!tour_wanted(d), "and remembered, so its second POWER leaves it seen");
	db_set_int(d, TOUR_DONE_KEY, 0);
	tour_pose(&t, TOUR_X, T0, 2000, -1, DEV(false));
	tour_press(&t, TK_START, T0);
	tour_save(d, &t);
	ck(!tour_wanted(d), "a skipped one is");
	db_close(d);
	d = db_open(dev, DB_DEVICE);
	ck(d && !tour_wanted(d), "and stays remembered across a start");
	if (d) {
		db_set_int(d, TOUR_DONE_KEY, 0);
		ck(tour_wanted(d), "--set tour.done=0 shows it again");
		tour_pose(&t, TOUR_FINISH, T0, 2000, -1, DEV(false));
		tour_press(&t, TK_A, T0);
		tour_save(d, &t);
		ck(!tour_wanted(d), "a finished one is remembered");
		db_close(d);
	}
	ck(!tour_wanted(NULL), "with no database, it does not run at every start");
	{
		char p[96];

		unlink(dev);
		snprintf(p, sizeof p, "%s-wal", dev);
		unlink(p);
		snprintf(p, sizeof p, "%s-shm", dev);
		unlink(p);
		rmdir(dir);
	}
}

/* The sticks step (DESIGN.md 11.10, 11.74): after Power where the handheld
 * has it, else Theme; its words the measure's, where it is; every button a
 * wrong press with the sticks' answer; the measure's end its reward, once;
 * START skips it */
static void sticks(void)
{
	tour t;

	printf("the sticks step:\n");
	tour_pose(&t, TOUR_POWER, T0, 2000, 0, DEV(false));
	tour_tick(&t, T0 + DS_MS_TOUR_REWARD);
	ck(t.step == TOUR_THEME, "no sticks: Theme follows Power");
	tour_pose(&t, TOUR_POWER, T0, 2000, 0, DEV(false));
	tour_set_sticks(&t, true);
	tour_tick(&t, T0 + DS_MS_TOUR_REWARD);
	ck(t.step == TOUR_STICKS, "with them, the sticks step follows Power");
	tour_sticks_at(&t, 0, 0);
	ck(!strcmp(tour_step_info(TOUR_STICKS)->title, "Calibrate the Sticks") &&
	   !strcmp(tour_step_info(TOUR_STICKS)->line, "Let go of both sticks.") &&
	   !strcmp(tour_step_info(TOUR_STICKS)->note, "Hold still a moment."), "the rest's words");
	ck(tour_press(&t, TK_A, T0 + DS_MS_TOUR_REWARD + 400) == DS_SOUND_DENY &&
	   !strcmp(t.hint, "That's A. Let go of the sticks."), "a button while it rests: let go of them");
	tour_sticks_at(&t, 1, 1);
	ck(!strcmp(tour_step_info(TOUR_STICKS)->line, "Spin the right stick all the way round.") &&
	   !strcmp(tour_step_info(TOUR_STICKS)->label, "R3"), "the right stick's words and glyph");
	ck(tour_press(&t, TK_B, T0 + DS_MS_TOUR_REWARD + 800) == DS_SOUND_DENY &&
	   !strcmp(t.hint, "That's B. Use the sticks."), "a button while one spins: use the sticks");
	ck(tour_press(&t, TK_RIGHT, T0 + DS_MS_TOUR_REWARD + 900) == DS_SOUND_DENY && !t.done,
	   "the d-pad too");
	/* Y skips the stick being measured: no wrong press, from a stick's spin
	 * on; at the rest it is one as any button is */
	ck(tour_press(&t, TK_Y, T0 + DS_MS_TOUR_REWARD + 950) == TOUR_QUIET && !t.done && !t.over,
	   "Y while a stick spins: no wrong press, the caller skips the stick");
	tour_sticks_at(&t, 0, 0);
	ck(tour_press(&t, TK_Y, T0 + DS_MS_TOUR_REWARD + 970) == DS_SOUND_DENY,
	   "Y while it rests: a wrong press");
	tour_sticks_at(&t, 2, 1);
	ck(!strcmp(tour_step_info(TOUR_STICKS)->note, "Saving in a moment."), "the right stick's hold");
	ck(tour_sticks_done(&t, T0 + DS_MS_TOUR_REWARD + 1000) == DS_SOUND_REWARD && t.done, "kept: rewarded");
	ck(tour_sticks_done(&t, T0 + DS_MS_TOUR_REWARD + 1100) == TOUR_QUIET, "once");
	tour_tick(&t, T0 + 2 * DS_MS_TOUR_REWARD + 1000);
	ck(t.step == TOUR_THEME, "and Theme comes on");
	/* Both sticks skipped: nothing kept, no reward; the next step comes on */
	tour_pose(&t, TOUR_POWER, T0, 2000, 0, DEV(false));
	tour_set_sticks(&t, true);
	tour_tick(&t, T0 + DS_MS_TOUR_REWARD);
	tour_sticks_at(&t, 1, 1);
	ck(tour_sticks_skipped(&t, T0 + DS_MS_TOUR_REWARD + 500) == DS_SOUND_BACK && t.step == TOUR_THEME && !t.done,
	   "both skipped: Theme comes on at once, with no reward");
	ck(tour_sticks_skipped(&t, T0 + DS_MS_TOUR_REWARD + 600) == TOUR_QUIET, "and only in its step");
	tour_pose(&t, TOUR_STICKS, T0, 2000, -1, DEV(false));
	ck(tour_press(&t, TK_START, T0) == DS_SOUND_BACK && t.over && t.skipped, "START skips it");
	tour_pose(&t, TOUR_THEME, T0, 2000, -1, DEV(false));
	ck(tour_sticks_done(&t, T0) == TOUR_QUIET && !t.done, "the measure's end lands no other step");
}

/* Get Online (my picks in the first start lab, 2026-12-16): after the
 * buttons and the sticks step, before the choices; only where the caller
 * says there is a way; B is Later, the join its reward; the adapter step's
 * words, and its adapter going in */
static void online(void)
{
	tour t;
	tour_plug_at p, q;
	int ms;

	printf("Get Online:\n");
	tour_pose(&t, TOUR_POWER, T0, 2000, 0, DEV(false));
	tour_set_music(&t, true);
	tour_set_net(&t, TOUR_NET_JOIN);
	ck(tour_segments(&t) == 18 && tour_segment(&t) == TOUR_POWER - TOUR_MOVE,
	   "with a way to a network, 18 segments");
	tour_tick(&t, T0 + DS_MS_TOUR_REWARD);
	ck(t.step == TOUR_ONLINE && tour_segment(&t) == TOUR_LESSONS, "and Get Online follows Power");
	ck(!strcmp(tour_step_info(TOUR_ONLINE)->title, "Join Wi-Fi") &&
	   !strcmp(tour_step_info(TOUR_ONLINE)->line, "For covers, achievements, updates and Player 2.") &&
	   !strcmp(tour_step_info(TOUR_ONLINE)->note, "Change it later in MENU > Wi-Fi."), "the join's words");
	ck(tour_press(&t, TK_X, T0 + DS_MS_TOUR_REWARD + 400) == TOUR_QUIET && !t.wrong,
	   "a key the step does not use is no wrong press: the list is the caller's");
	tour_net_at(&t, TOUR_NET_JOINED, T0 + DS_MS_TOUR_REWARD + 500);
	ck(!strcmp(tour_step_info(TOUR_ONLINE)->line, "Covers, achievements, updates and Player 2 now work."),
	   "joined: what it gives now works");
	ck(tour_net_done(&t, T0 + DS_MS_TOUR_REWARD + 600) == DS_SOUND_REWARD && t.done, "joined: rewarded");
	ck(tour_net_done(&t, T0 + DS_MS_TOUR_REWARD + 700) == TOUR_QUIET, "once");
	tour_tick(&t, T0 + 2 * DS_MS_TOUR_REWARD + 600);
	ck(t.step == TOUR_THEME, "and Theme comes on");
	/* Later */
	tour_pose(&t, TOUR_POWER, T0, 2000, 0, DEV(false));
	tour_set_music(&t, true);
	tour_set_net(&t, TOUR_NET_JOIN);
	tour_tick(&t, T0 + DS_MS_TOUR_REWARD);
	ck(tour_net_later(&t, T0 + DS_MS_TOUR_REWARD + 500) == DS_SOUND_BACK && t.step == TOUR_THEME && !t.done,
	   "B, Later: Theme comes on at once, with no reward");
	ck(tour_net_later(&t, T0 + DS_MS_TOUR_REWARD + 600) == TOUR_QUIET, "and only in its step");
	/* No way: no step */
	tour_pose(&t, TOUR_POWER, T0, 2000, 0, DEV(false));
	tour_set_music(&t, true);
	tour_tick(&t, T0 + DS_MS_TOUR_REWARD);
	ck(t.step == TOUR_THEME && tour_segments(&t) == 17, "no way to a network: no step, 17 segments");
	/* The sticks step, then Get Online */
	tour_pose(&t, TOUR_STICKS, T0, 2000, 0, DEV(false));
	tour_set_music(&t, true);
	tour_set_sticks(&t, true);
	tour_set_net(&t, TOUR_NET_ADAPTER);
	tour_tick(&t, T0 + DS_MS_TOUR_REWARD);
	ck(t.step == TOUR_ONLINE && tour_segments(&t) == 19, "after the sticks step, 19 segments in all");
	/* The adapter step */
	tour_net_port(&t, false);
	ck(!strcmp(tour_step_info(TOUR_ONLINE)->title, "Add Wi-Fi") &&
	   !strcmp(tour_step_info(TOUR_ONLINE)->line, "Plug a USB Wi-Fi adapter into the USB-C port.") &&
	   !strcmp(tour_step_info(TOUR_ONLINE)->note, "No adapter? A phone's USB tethering works too."),
	   "the adapter step's words, the Pixel 2's port");
	tour_net_port(&t, true);
	ck(!strcmp(tour_step_info(TOUR_ONLINE)->line, "Plug a USB Wi-Fi adapter into the OTG port."),
	   "the R36S family's");
	/* Its loop: the adapter comes up and goes in, never past home */
	for (ms = 0; ms < TOUR_PLUG_LOOP_MS; ms += 10) {
		p = tour_plug_now(&t, t.step_at + 500 + (uint32_t)ms);
		q = tour_plug_now(&t, t.step_at + 500 + (uint32_t)ms + 10);
		ck(p.dy >= 0.0f && p.dy <= 40.0f, "the adapter between 40 mm under the port and in it");
		if (p.dy > 0.0f && q.clicked == p.clicked) ck(q.dy <= p.dy, "and only ever going up, no overshoot");
	}
	p = tour_plug_now(&t, t.step_at + 500 + 2000);
	ck(p.dy == 0.0f && p.clicked && p.arcs[2] > 0.99f, "in by 2 s, clicked, its arcs on");
	p = tour_plug_now(&t, t.step_at + 500 + TOUR_PLUG_LOOP_MS + 100);
	ck(p.dy > 30.0f, "and round again while no adapter is in");
	tour_net_at(&t, TOUR_PLUG_IN, T0 + 9000);
	ck(!strcmp(tour_step_info(TOUR_ONLINE)->line, "Adapter found. Turning Wi-Fi on...") &&
	   !tour_step_info(TOUR_ONLINE)->note, "one plugged in: found, the tethering note gone");
	p = tour_plug_now(&t, T0 + 9000 + TOUR_PLUG_LOOP_MS + 500);
	ck(p.dy == 0.0f && p.op == 1.0f, "and it stays in");
	tour_set_net(&t, TOUR_NET_JOIN);
	ck(t.net_stage == 0 && !strcmp(tour_step_info(TOUR_ONLINE)->title, "Join Wi-Fi"),
	   "then the join, from its start");
	tour_pose(&t, TOUR_ONLINE, T0, 2000, -1, DEV(false));
	ck(tour_press(&t, TK_START, T0) == DS_SOUND_BACK && t.over && t.skipped, "START skips it");
}

int main(void)
{
	language();
	walk(false, false, false);
	walk(true, true, false);
	walk(false, true, true);
	g_walk_net = true;
	walk(true, true, true);
	walk(false, false, false);
	g_walk_net = false;
	sticks();
	online();
	choices();
	deaf();
	start_skips();
	wrong();
	levels();
	power();
	moves();
	loops();
	hand();
	keys();
	buttons();
	every_key();
	hands();
	zyper();
	little();
	copy();
	menu_jobs();
	saved();
	if (fails) { printf("\n%d tour check(s) FAILED\n", fails); return 1; }
	printf("ok: the tutorial's steps\n");
	return 0;
}
