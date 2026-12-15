/* SPDX-License-Identifier: GPL-3.0-only */
/* Where a game's battery save is: <folder>/<the ROM's file name without its
 * last extension><ext>, so "Saves/Game Boy Color/Pokemon Gold.srm" for
 * ".../Game Boy Color/Pokemon Gold.gbc", and its clock the same name with
 * ".rtc". Diatom names its files with it (src/save.c), and ZyperOS's
 * launcher, which compares a game's save with the one its auto state was
 * made with before it starts the game, finds the file with it too, so the
 * two never name different files. The folder is the one the launcher hands
 * Diatom for the game (RUN saves=, or --saves), or --save's.
 *
 * Plain C, header only, no libretro: the launcher includes it as it is. */
#ifndef DIATOM_SAVE_H
#define DIATOM_SAVE_H

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* Into `out` (`n` bytes); false when it does not fit */
static inline bool diatom_save_file(char *out, size_t n, const char *folder,
                                    const char *rom_path, const char *ext)
{
	const char *base = strrchr(rom_path, '/'), *dot;
	int w;

	base = base ? base + 1 : rom_path;
	dot  = strrchr(base, '.');
	w = snprintf(out, n, "%s/%.*s%s", folder ? folder : ".",
	             dot ? (int)(dot - base) : (int)strlen(base), base, ext);
	return w >= 0 && (size_t)w < n;
}

#endif
