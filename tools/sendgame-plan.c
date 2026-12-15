/* SPDX-License-Identifier: GPL-3.0-only */
/* A game's files as Share Games would send them (src/sendplan.h), printed
 * for tools/sendgame-check.py, which sends them to the real File Transfer
 * server (build-native/portal-serve) over another scratch card.
 *
 *     build-native/sendgame-plan CARD FOLDER TAG FILE NAME [KINDS] [CORE] [EXTS]
 *
 * CARD as a handheld's card: Roms/, Saves/, .userdata/shared/.zyperos.
 * FOLDER is the game's Roms folder, TAG its system's tag, FILE its launch
 * path ("x.gba", "Set/disc 1.cue"), NAME its name (the stem its art goes
 * by). KINDS is a comma list of game, art, saves, states ("game,art" if
 * left out). A line a file:
 *
 *     kind TAB root TAB path under the root TAB size TAB time in ms
 *
 * then "total TAB bytes". A refused game prints "refused TAB why TAB path"
 * and exits 2. No SDL, nothing written. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/sendplan.h"

static const char *const KIND[SP_KINDS] = { "game", "art", "saves", "states" };
static const char *const WHY[] = { "ok", "bios", "outside", "too-many", "runtime", "port-unknown" };

int main(int argc, char **argv)
{
	char roms[GD_PATH], saves[GD_PATH], states[GD_PATH], list[256];
	unsigned kinds = 0;
	gd_card card;
	gd_game g;
	sp_list l;

	if (argc < 6) {
		fprintf(stderr, "usage: %s CARD FOLDER TAG FILE NAME [KINDS] [CORE] [EXTS]\n", argv[0]);
		return 1;
	}
	snprintf(roms, sizeof roms, "%s/Roms", argv[1]);
	snprintf(saves, sizeof saves, "%s/Saves", argv[1]);
	snprintf(states, sizeof states, "%s/.userdata/shared/.zyperos", argv[1]);
	memset(&card, 0, sizeof card);
	card.roms = roms;
	card.saves = saves;
	card.states = states;
	memset(&g, 0, sizeof g);
	g.folder = argv[2];
	g.tag = argv[3];
	g.file = argv[4];
	g.name = argv[5];
	g.core = argc > 7 ? argv[7] : "";
	g.exts = argc > 8 ? argv[8] : "";
	snprintf(list, sizeof list, "%s", argc > 6 ? argv[6] : "game,art");
	for (char *w = strtok(list, ","); w; w = strtok(NULL, ","))
		for (int k = 0; k < SP_KINDS; k++)
			if (!strcmp(w, KIND[k])) kinds |= SP_WITH(k);
	if (!sp_list_make(&card, &g, kinds, &l)) {
		printf("refused\t%s\t%s\n", (unsigned)l.why < sizeof WHY / sizeof WHY[0] ? WHY[l.why] : "?", l.bad);
		return 2;
	}
	for (int i = 0; i < l.n; i++)
		printf("%s\t%s\t%s\t%llu\t%lld\n", KIND[l.f[i].kind], l.f[i].root, l.f[i].rel, l.f[i].size, l.f[i].mod_ms);
	printf("total\t%llu\n", l.bytes);
	sp_free(&l);
	return 0;
}
