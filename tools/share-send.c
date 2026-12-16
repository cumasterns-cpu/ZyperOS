/* SPDX-License-Identifier: GPL-3.0-only */
/* Share Games' sending end on the host (src/share.h), over a scratch card,
 * for tools/share-check.py.
 *
 *     build-native/share-send CARD NAME TO_ADDR GAME... [bios=REL:FOLDER...]
 *
 * A GAME is FOLDER:TAG:FILE:TITLE (its name, the stem its art goes by, is
 * its file's stem). It looks for the other one first (WHO to TO_ADDR too,
 * on ZYPEROS_SHARE_PORT) and prints "near NAME ADDR" when it answers, then
 * sends the games' files and their art (src/sendplan.h) and prints a line
 * at each change: "stage NAME", "row STATE DONE/BYTES TITLE"; "end STAGE"
 * when it is over. A line on stdin: "stop" (after this game), "cancel"
 * (now). No SDL. */
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/share.h"

static const char *const STAGE[] = { "idle", "looking", "offering", "asking", "moving", "held", "done",
                                     "stopped", "refused", "failed" };
static const char *const STATE[] = { "wait", "moving", "in", "skipped", "left" };

int main(int argc, char **argv)
{
	static sp_list lists[SHARE_GAMES];
	static char keys[SHARE_GAMES][4][512], babs[16][1024], brel[16][256], bfolder[16][64];
	share_game games[SHARE_GAMES];
	share_bios bios[16];
	share_near near[SHARE_NEAR];
	struct pollfd in = { .fd = 0, .events = POLLIN };
	char roms[1024], saves[1024], states[1024], said[8192] = "", now_said[8192];
	int ng = 0, nb = 0, nn = 0;
	gd_card card;

	if (argc < 5) {
		fprintf(stderr, "usage: %s CARD NAME TO_ADDR FOLDER:TAG:FILE:TITLE... [bios=REL:FOLDER]\n", argv[0]);
		return 2;
	}
	snprintf(roms, sizeof roms, "%s/Roms", argv[1]);
	snprintf(saves, sizeof saves, "%s/Saves", argv[1]);
	snprintf(states, sizeof states, "%s/.userdata/shared/.zyperos", argv[1]);
	memset(&card, 0, sizeof card);
	card.roms = roms;
	card.saves = saves;
	card.states = states;
	for (int i = 4; i < argc; i++) {
		if (!strncmp(argv[i], "bios=", 5) && nb < 16) {
			char *c = strchr(argv[i] + 5, ':');

			if (!c) continue;
			snprintf(brel[nb], sizeof brel[nb], "%.*s", (int)(c - argv[i] - 5), argv[i] + 5);
			snprintf(bfolder[nb], sizeof bfolder[nb], "%s", c + 1);
			snprintf(babs[nb], sizeof babs[nb], "%s/Bios/%s", argv[1], brel[nb]);
			bios[nb] = (share_bios){ brel[nb], babs[nb], bfolder[nb] };
			nb++;
			continue;
		}
		if (ng >= SHARE_GAMES) break;
		{
			char *p = argv[i];
			gd_game g;
			char stem[512];

			for (int k = 0; k < 4; k++) {
				char *c = k < 3 ? strchr(p, ':') : NULL;

				snprintf(keys[ng][k], sizeof keys[ng][k], "%.*s", c ? (int)(c - p) : (int)strlen(p), p);
				if (c) p = c + 1;
			}
			snprintf(stem, sizeof stem, "%s", strrchr(keys[ng][2], '/') ? strrchr(keys[ng][2], '/') + 1 : keys[ng][2]);
			if (strrchr(stem, '.')) *strrchr(stem, '.') = '\0';
			memset(&g, 0, sizeof g);
			g.folder = keys[ng][0];
			g.tag = keys[ng][1];
			g.file = keys[ng][2];
			g.name = stem;
			g.core = "";
			g.exts = "";
			if (!sp_list_make(&card, &g, SP_GAME_AND_ART, &lists[ng])) {
				printf("refused\t%s\n", keys[ng][2]);
				return 3;
			}
			games[ng] = (share_game){ keys[ng][3], keys[ng][0], keys[ng][1], keys[ng][2], &lists[ng] };
			ng++;
		}
	}
	share_look(true, argv[2], argv[3]);
	for (int t = 0; t < 100 && !nn; t++) {
		nn = share_near_list(near, SHARE_NEAR);
		usleep(50 * 1000);
	}
	share_look(false, NULL, NULL);
	if (!nn) { printf("end\tnobody\n"); return 1; }
	printf("near\t%s\t%s\n", near[0].name, near[0].addr);
	fflush(stdout);
	if (!share_send(argv[2], near[0].name, near[0].addr, games, ng, bios, nb)) { printf("end\tnot-sent\n"); return 1; }
	for (;;) {
		share_send_view v;
		int k = 0;

		share_send_now(&v);
		k += snprintf(now_said + k, sizeof now_said - (size_t)k, "stage\t%s\n", STAGE[v.stage]);
		for (int r = 0; r < v.nrows && k < (int)sizeof now_said - 200; r++)
			k += snprintf(now_said + k, sizeof now_said - (size_t)k, "row\t%s\t%llu/%llu\t%s\n", STATE[v.rows[r].state],
			              v.stage >= SS_DONE ? v.rows[r].done : 0, v.rows[r].bytes, v.rows[r].title);
		if (strcmp(now_said, said)) {
			snprintf(said, sizeof said, "%s", now_said);
			fputs(said, stdout);
			printf("--\n");
			fflush(stdout);
		}
		if (v.stage >= SS_DONE) {
			printf("end\t%s\n", STAGE[v.stage]);
			share_send_forget();
			return v.stage == SS_DONE ? 0 : 4;
		}
		if (poll(&in, 1, 20) > 0) {
			char b[64];
			ssize_t r = read(0, b, sizeof b - 1);

			if (r > 0) {
				b[r] = '\0';
				if (strstr(b, "cancel")) share_send_stop(true);
				else if (strstr(b, "stop")) share_send_stop(false);
			}
		}
	}
}
