/* SPDX-License-Identifier: GPL-3.0-only */
/* make check-resumesave: a game's resume when its battery save is not the
 * one its auto state was made with (src/resumesave.h). States made up as
 * Diatom writes them (diatom/src/statefile.h: the header, the core's bytes,
 * the save mark last, built here from Diatom's own constants), each beside a
 * save, and the decision:
 *
 *   - the file is the one Diatom reads, named by Diatom's own function;
 *   - the save the state was made with resumes, and so does one whose time
 *     a card or Sync cut down (exFAT keeps 10 ms, FAT an even second,
 *     Syncthing's folders call 2 s the same file);
 *   - a save of another size, a time more than 2 s off, gone, or there where
 *     the mark says none was (a save put in after the game ran once with
 *     none) starts the game from that save;
 *   - a game Diatom kept no save name for, a state from before the mark, a
 *     file too short to hold one, and no state at all resume as before.
 *
 * Plain C, scratch files under build-native/resumesave. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#include "../diatom/include/diatom_save.h"
#include "../diatom/src/statefile.h"
#include "../src/resumesave.h"

static int failures;
#define CHECK(c, what) do { if (c) printf("  ok   %s\n", what); \
	else { printf("  FAIL %s\n", what); failures++; } } while (0)

static const char *D = "build-native/resumesave";
static char ST[256], SRM[256];

/* A file of `n` bytes of `fill`, its mtime `t` seconds (and `ns` over) */
static void put(const char *path, size_t n, int fill, time_t t, long us)
{
	FILE *f = fopen(path, "wb");
	struct timeval tv[2];
	size_t i;

	if (!f) { perror(path); exit(2); }
	for (i = 0; i < n; i++) fputc(fill, f);
	fclose(f);
	tv[0].tv_sec = tv[1].tv_sec = t;
	tv[0].tv_usec = tv[1].tv_usec = us;
	utimes(path, tv);
}

/* A state as Diatom writes it: a version 2 header, a little payload, then
 * the save mark (mark false: a state from before it) */
static void state(bool mark, uint32_t flags, uint64_t size, int64_t mtime, size_t payload)
{
	uint8_t h[SF_HEADER], m[SF_SAVEMARK];
	FILE *f = fopen(ST, "wb");
	size_t i;

	if (!f) { perror(ST); exit(2); }
	memset(h, 0, sizeof h);
	memcpy(h, "DIATOMST", 8);
	h[8] = 2;
	h[12] = (uint8_t)payload;
	memcpy(h + 16, "Gambatte", 8);
	h[116] = (uint8_t)payload;
	fwrite(h, 1, sizeof h, f);
	for (i = 0; i < payload; i++) fputc((int)(i * 7), f);
	if (mark) {
		memcpy(m, SF_SAVEMARK_MAGIC, 4);
		for (i = 0; i < 4; i++) m[4 + i] = (uint8_t)(flags >> (8 * i));
		for (i = 0; i < 8; i++) {
			m[8 + i] = (uint8_t)(size >> (8 * i));
			m[16 + i] = (uint8_t)((uint64_t)mtime >> (8 * i));
		}
		fwrite(m, 1, sizeof m, f);
	}
	fclose(f);
}

int main(void)
{
	const uint32_t THERE = SF_SAVEMARK_KNOWN | SF_SAVEMARK_THERE;
	const time_t T = 1797030000;

	mkdir("build-native", 0755);
	mkdir(D, 0755);
	snprintf(ST, sizeof ST, "%s/Pokemon Gold.gbc.auto.state", D);
	snprintf(SRM, sizeof SRM, "%s/Pokemon Gold.srm", D);
	unlink(SRM);

	/* The file the launcher checks is the one Diatom reads: both name it
	 * with Diatom's own function, in the folder the game is handed */
	printf("a game's save, named as Diatom names it:\n");
	{
		char p[512];

		CHECK(diatom_save_file(p, sizeof p, "/c/Saves/Game Boy Color",
		                       "/c/Roms/Game Boy Color/Pokemon Gold.gbc", ".srm") &&
		      !strcmp(p, "/c/Saves/Game Boy Color/Pokemon Gold.srm"), "a cartridge: its name, .srm");
		CHECK(diatom_save_file(p, sizeof p, "/c/Saves", "/c/Roms/SNES/Mega Man X2 (v1.1).sfc.zip", ".srm") &&
		      !strcmp(p, "/c/Saves/Mega Man X2 (v1.1).sfc.srm"), "a zip: its last extension off");
		CHECK(diatom_save_file(p, sizeof p, "/c/Saves", "/c/Roms/GBA/Hacks/Moss Knight DX.gba", ".rtc") &&
		      !strcmp(p, "/c/Saves/Moss Knight DX.rtc"), "a game in a folder of its Roms folder: the name alone");
		CHECK(!diatom_save_file(p, 16, "/c/Saves", "/c/Roms/GB/Long Name.gb", ".srm"),
		      "a name that does not fit: refused, never cut");
	}

	printf("a game's resume, by the battery save it was made with:\n");
	state(true, THERE, 32768, T, 64);
	put(SRM, 32768, 0x11, T, 0);
	CHECK(!rsv_save_changed(ST, SRM), "the save the state was made with: resumes");
	put(SRM, 32768, 0x11, T, 730000);
	CHECK(!rsv_save_changed(ST, SRM), "a copy that kept its time to the second (Sync's): resumes");
	put(SRM, 32768, 0x11, T - 1, 0);
	CHECK(!rsv_save_changed(ST, SRM), "through a FAT folder, its time cut to an even second: resumes");
	put(SRM, 32768, 0x11, T + 2, 0);
	CHECK(!rsv_save_changed(ST, SRM), "2 s off, Syncthing's own window for the same file: resumes");
	put(SRM, 32768, 0x22, T + 3, 0);
	CHECK(rsv_save_changed(ST, SRM), "3 s off, the same size: another save, from it");
	put(SRM, 32816, 0x22, T, 0);
	CHECK(rsv_save_changed(ST, SRM), "a save of another size put in: starts from that save");
	put(SRM, 32768, 0x22, T + 3600, 0);
	CHECK(rsv_save_changed(ST, SRM), "a save of the same size and another time: starts from that save");
	put(SRM, 32768, 0x22, T - 86400, 0);
	CHECK(rsv_save_changed(ST, SRM), "one older than the state (a copy that kept another's time): from that save");
	unlink(SRM);
	CHECK(rsv_save_changed(ST, SRM), "the save gone: starts without the state's old one");

	state(true, SF_SAVEMARK_KNOWN, 0, 0, 64);
	CHECK(!rsv_save_changed(ST, SRM), "no save then and none now: resumes");
	put(SRM, 32768, 0x33, T, 0);
	CHECK(rsv_save_changed(ST, SRM), "no save then, one put in since: starts from it");

	state(true, 0, 0, 0, 64);
	CHECK(!rsv_save_changed(ST, SRM), "a game Diatom kept no save name for: resumes as before");
	state(false, 0, 0, 0, 64);
	CHECK(!rsv_save_changed(ST, SRM), "a state from before the mark: resumes as before");
	state(false, 0, 0, 0, 0);
	CHECK(!rsv_save_changed(ST, SRM), "a file too short to hold a mark: resumes as before");
	unlink(ST);
	CHECK(!rsv_save_changed(ST, SRM), "no state: nothing to resume, nothing said");

	if (failures) {
		printf("\n%d resumesave check(s) failed\n", failures);
		return 1;
	}
	printf("\nok: a resume only with the battery save it was made with\n");
	return 0;
}
