/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef ZYPEROS_SENDPLAN_H
#define ZYPEROS_SENDPLAN_H

/* A game's files for sending it to another handheld (Share Games): what goes,
 * and where each one lands there, as a path under one of File Transfer's
 * roots (src/xfer.h: roms, saves, states), so the other handheld takes them
 * through its own File Transfer server (src/hare.c) with every rule it keeps
 * for an upload - no link followed, the card's room, a .part renamed only
 * when whole, and a file whose connection broke kept to go on from.
 *
 * THE RULE IS DELETE GAME'S. A game's files are its plan (src/gamedel.h):
 * every path built from the game's own key, none found by a pattern. Here
 * that plan is read the other way: the paths that are there go, by kind -
 *
 *   SP_GAME   the game itself: its file, or its folder walked whole (a disc
 *             set, a PSP game or a ScummVM game in a folder of its own), a
 *             sheet's tracks, the files its format keeps beside it
 *   SP_ART    its cover and its video snap in .media, finished ones only
 *   SP_SAVE   its saves in Saves/ (flat, its system's folder, a core's own)
 *   SP_STATE  its states, Auto and the six slots, with their pictures
 *
 * and what stays: a fetch's leftovers (.part, .snap, .sgdb, .tmp, .pick,
 * .swap), the cover Cover and Video put aside (.before, this card's own
 * undo), Undo Load's state, the achievement set's cache and an unpacked DS
 * copy (both made again on the other handheld), and the player's cheats.
 *
 * Built with no "others": a track two sheets share, or a save two games of
 * one stem write, goes too, since the other card needs it as much as this
 * one does. The plan's own checks stand: a path that would leave the game's
 * folders refuses the whole plan.
 *
 * No SDL, nothing written: tools/sendgame-check.py holds it with a scratch
 * card, build-native/sendgame-plan and the real File Transfer server. */

#include <stdbool.h>

#include "gamedel.h"

typedef enum { SP_GAME, SP_ART, SP_SAVE, SP_STATE, SP_KINDS } sp_kind;

/* Which kinds a send takes: SP_WITH(SP_SAVE) | ... */
#define SP_WITH(k) (1u << (k))
#define SP_GAME_AND_ART (SP_WITH(SP_GAME) | SP_WITH(SP_ART))

typedef struct {
	sp_kind kind;
	const char *root;          /* File Transfer's root: "roms", "saves", "states" */
	char rel[GD_PATH];         /* under it, as the other's page path: "Game Boy Advance/x.gba" */
	char abs[GD_PATH];         /* on this card */
	unsigned long long size;
	long long mod_ms;          /* its time, as an upload names its file (size and mod) */
} sp_file;

typedef struct {
	sp_file *f;                /* malloc'd; sp_free */
	int n, cap;
	unsigned long long bytes;  /* every file's size */
	unsigned long long kind_bytes[SP_KINDS];
	gd_why why;                /* GD_OK, or why the game's plan was refused */
	char bad[GD_PATH];         /* a path refused, for the log */
} sp_list;

/* The files of game `g` on `card` that a send of `kinds` takes. False, with
 * `why` (and nothing listed), when Delete Game's plan refuses the game, a
 * path is too long, or memory runs out. `card->keep_saves` is ignored: the
 * kinds say what goes. */
bool sp_list_make(const gd_card *card, const gd_game *g, unsigned kinds, sp_list *out);
void sp_free(sp_list *l);

/* What a path of the plan is, from where it is under the card's roots; -1
 * for one that stays. `name` is the game's (its art's name). */
int sp_kind_of(const gd_card *card, const gd_game *g, const char *abs);

#endif
