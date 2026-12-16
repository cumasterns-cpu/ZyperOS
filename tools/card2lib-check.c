/* SPDX-License-Identifier: GPL-3.0-only */
/* check-card2-library: a second card's games in the library as one with the
 * system card's (src/card2lib.h, DESIGN.md "A second card"), without a
 * screen. Two stand-in cards on the host: the system card's Roms/ and a
 * second card, as a ROCKNIX card has it (roms/<ES name>), as a card with
 * ZyperOS's own names has it (Roms/<system>), and as an ArkOS second card
 * has it (system folders at its top).
 *
 *   - Where its games are: roms/ or Roms/ in any case, else its top
 *     (card2_games_root), and each system's folder there by the shelves'
 *     rule (src/folderpick.h): ZyperOS's folder while it has games, else the
 *     EmulationStation folder with the most; MP4's left on the system
 *     card; its ports on the Ports shelf, PortMaster's own script left out
 *     (PortMaster is the system card's); a system with games on the second
 *     card alone listed; an R36H's card with ROMS/ in capitals and
 *     ZyperOS's own names (Game Boy Advance, J2ME, Neo Geo, PSP, Ports).
 *   - The same game on both cards (the same system, the same launch path
 *     under each card's folder, in any case): kept apart, with the size of
 *     the second card's copy, for Storage (card2_listing_both_each), and
 *     never joined; a copy the system card got after the read left out at
 *     the join too; the system card's copy deleted, the second card's joins
 *     in its place (card2_unhide).
 *   - The join: one list in the shelf's order, each second card game
 *     `card` 1, titled by its own folder's rows in the card's library and
 *     never by the system card's folder of the same file.
 *   - Its keys: a game's root and folder by its card (card2_game_root,
 *     card2_game_folder), so its states are in .zyperos/<the folder it is
 *     in>/ as today's rule says; the saved library and its digest the system
 *     card's alone; EmulationStation's media index a folder's under its own
 *     games root, never the other card's folder of the same name.
 *   - The rules as the card moves (card2_decide): asked once for each card,
 *     by its serial; Add joins; out, its games grey (card2_grey); back, the
 *     same games; a start without it lists none; a card put in later says
 *     "back"; another card's games take the last one's place; Use for Games
 *     off drops them, on joins them; the repair Storage asks for: grey with
 *     nothing said, read again once it is mounted, never "back"; a card put
 *     in while the launcher runs (the slot seen empty) told once to go in
 *     with the handheld off next time, a card in at the start never.
 *   - Its links and FIFOs (src/card2io.h): an ext4 card from another system
 *     with a system folder and a game that are links to a made-up system
 *     card, a .media folder that is one, and FIFOs under a game's and a
 *     sheet's names. The listing lists none of them; Delete Game and a cover
 *     written through them are refused, with the system card as it was; a
 *     start of each is refused (card2_game_plain); a sheet that is a FIFO is
 *     never waited on.
 *   - A damaged card's folders (an exFAT's "cluster marked as free", which
 *     the kernel refuses with EIO; tools/card2io-eio.c stands in for it):
 *     a system's folder that gives EIO is named among those that cannot be
 *     read (card2_listing.unread), never an empty one and never the end of
 *     the read, the rest of the card read; a folder of no system is never
 *     named; the games root that gives EIO is named as "". */
#include "../src/artsrc.h"
#include "../src/card2.h"
#include "../src/card2io.h"
#include "../src/card2lib.h"
#include "../src/config.h"
#include "../src/db.h"
#include "../src/esmedia.h"
#include "../src/folderpick.h"
#include "../src/gamedel.h"
#include "../src/library.h"
#include "../src/mediafetch.h"
#include "../src/savedlib.h"
#include "../src/sheet.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int fails;
static char tmp[256];

#define CHECK(cond, what) do { if (!(cond)) { printf("FAIL %s (line %d)\n", what, __LINE__); fails++; } } while (0)

static void mkdirs(const char *rel)
{
	char p[1024], *s;

	snprintf(p, sizeof p, "%s/%s", tmp, rel);
	for (s = p + strlen(tmp) + 1; *s; s++)
		if (*s == '/') { *s = 0; mkdir(p, 0755); *s = '/'; }
	mkdir(p, 0755);
}

static void put(const char *rel, int bytes)
{
	char p[1024], dir[1024], *slash;
	FILE *f;

	snprintf(dir, sizeof dir, "%s", rel);
	if ((slash = strrchr(dir, '/'))) { *slash = 0; mkdirs(dir); }
	snprintf(p, sizeof p, "%s/%s", tmp, rel);
	if (!(f = fopen(p, "wb"))) return;
	for (int i = 0; i < bytes; i++) fputc(0, f);
	fclose(f);
}

static const char *at(const char *rel)
{
	static char p[4][1024];
	static int k;

	k = (k + 1) % 4;
	snprintf(p[k], sizeof p[k], "%s/%s", tmp, rel);
	return p[k];
}

static bool listed(const game_list *l, const char *file)
{
	return lib_find_entry(l, NULL, 0, file) >= 0;
}

typedef struct { int n; char tag[16], folder[64], file[128]; unsigned long long bytes; } both_seen;

static void both_fn(const card2_both *b, void *ctx)
{
	both_seen *s = ctx;

	if (!s->n++) {
		snprintf(s->tag, sizeof s->tag, "%s", b->tag);
		snprintf(s->folder, sizeof s->folder, "%s", b->folder);
		snprintf(s->file, sizeof s->file, "%s", b->file);
		s->bytes = b->bytes;
	}
}

/* systems.cfg as the launcher has it, each system's folder the one its
 * shelf reads on the system card (the system card reads ZyperOS's own) */
static systems_cfg *systems(void)
{
	systems_cfg *s = calloc(1, sizeof *s);

	if (!s || !cfg_load_systems("config/systems.cfg", s)) {
		printf("FAIL config/systems.cfg\n");
		exit(1);
	}
	return s;
}

static card2_state st_of(card2_word w, const char *serial)
{
	card2_state st;

	memset(&st, 0, sizeof st);
	st.state = w;
	snprintf(st.serial, sizeof st.serial, "%s", serial ? serial : "");
	return st;
}

static void where(systems_cfg *s)
{
	char root[512], shown[64];
	card2_listing l;
	card2_shelf *gba, *gbc, *prt;
	both_seen both = { 0 };

	printf("where a second card's games are, and each system's folder there:\n");
	/* ROCKNIX's card: roms/<ES name>, and a game on both cards */
	put("sys/Roms/Game Boy Advance/Anguna (World).gba", 4);
	put("sys/Roms/Game Boy Advance/Goodboy Galaxy (World).gba", 4);
	put("rocknix/roms/gba/Goodboy Galaxy (World).gba", 10);
	put("rocknix/roms/gba/Lumen Drift (USA).gba", 4);
	put("rocknix/roms/gba/Moss Garden (World).gba", 4);
	put("rocknix/roms/gba/.media/Lumen Drift (USA).png", 4);
	put("rocknix/roms/gbc/Tidepool (USA).gbc", 4);
	put("rocknix/roms/ports/Stardew.sh", 4);
	put("rocknix/roms/ports/stardew/Stardew.dll", 4);
	put("rocknix/roms/ports/PortMaster.sh", 4);
	put("rocknix/roms/ports/PortMaster/control.txt", 4);
	CHECK(card2_games_root(at("rocknix"), root, sizeof root) && !strcmp(root, at("rocknix/roms")),
	      "roms/ is the games root");
	card2_root_shown(root, at("rocknix"), shown, sizeof shown);
	CHECK(!strcmp(shown, "roms"), "and is written roms in the question");
	CHECK(card2_listing_read(s, at("sys/Roms"), root, &l), "the second card read");
	gba = card2_listing_find(&l, "GBA");
	gbc = card2_listing_find(&l, "GBC");
	CHECK(gba && !strcmp(gba->folder, "gba") && !strcmp(gba->sys_folder, "Game Boy Advance"),
	      "GBA reads roms/gba, an EmulationStation name, beside the system card's folder");
	CHECK(gba && gba->list.count == 2 && listed(&gba->list, "Lumen Drift (USA).gba") &&
	      listed(&gba->list, "Moss Garden (World).gba"), "its two games of its own, no picture");
	CHECK(gba && gba->list.items[0].card == 1 && gba->list.items[1].card == 1, "each on card 1");
	CHECK(gba && gba->both.count == 1 && !strcmp(gba->both.items[0].file, "Goodboy Galaxy (World).gba"),
	      "the game the system card has too kept apart");
	CHECK(gbc && gbc->list.count == 1, "a system with games on the second card alone is listed");
	prt = card2_listing_find(&l, "PRT");
	CHECK(prt && !strcmp(prt->folder, "ports") && prt->list.count == 1 && listed(&prt->list, "Stardew.sh") &&
	      prt->list.items[0].card == 1, "its port on the Ports shelf, from roms/ports");
	CHECK(prt && !listed(&prt->list, "PortMaster.sh") && !prt->both.count,
	      "PortMaster's own script left out: PortMaster is the system card's");
	CHECK(l.games == 4 && l.both == 1 && card2_listing_both_count(&l) == 1, "4 games to join, 1 on both");
	card2_listing_both_each(&l, both_fn, &both);
	CHECK(both.n == 1 && !strcmp(both.tag, "GBA") && !strcmp(both.folder, "gba") && both.bytes == 10,
	      "Games on Both Cards: the second card's copy, its folder and its size");
	card2_listing_free(&l);

	/* ZyperOS's own names under Roms/, and an EmulationStation folder
	 * beside: ZyperOS's folder while it has games */
	put("zyperos/Roms/Game Boy Advance/Brass Lantern (Europe).gba", 4);
	put("zyperos/Roms/gba/Ferrous Knight (USA).gba", 4);
	put("zyperos/Roms/gba/Orbit Courier (USA).gba", 4);
	CHECK(card2_games_root(at("zyperos"), root, sizeof root) && !strcmp(root, at("zyperos/Roms")),
	      "Roms/ is the games root too");
	card2_listing_read(s, at("sys/Roms"), root, &l);
	gba = card2_listing_find(&l, "GBA");
	CHECK(gba && !strcmp(gba->folder, "Game Boy Advance") && gba->list.count == 1,
	      "ZyperOS's folder while it has a game, the ES one beside it not read");
	card2_listing_free(&l);

	/* ArkOS's second card: its system folders at its top, and two ES
	 * names: the one with the most games */
	put("arkos/gba/Neon Harbor (Japan).gba", 4);
	put("arkos/gbah/Sky Tide (World).gba", 4);
	put("arkos/gbah/Varooom 3D (World).gba", 4);
	CHECK(card2_games_root(at("arkos"), root, sizeof root) && !strcmp(root, at("arkos")),
	      "no roms/: the card's top");
	card2_root_shown(root, at("arkos"), shown, sizeof shown);
	CHECK(!shown[0], "written as nothing in the question");
	card2_listing_read(s, at("sys/Roms"), root, &l);
	gba = card2_listing_find(&l, "GBA");
	CHECK(gba && !strcmp(gba->folder, "gbah") && gba->list.count == 2,
	      "of two EmulationStation folders, the one with the most games");
	card2_listing_free(&l);

	/* An R36H's card: ROMS/ in capitals, ZyperOS's own names, its ports'
	 * scripts beside their folders and PortMaster's, as another system
	 * left them */
	put("r36h/ROMS/Game Boy Advance/Comet Run (USA).gba", 4);
	put("r36h/ROMS/J2ME/Snake Classic.jar", 4);
	put("r36h/ROMS/Neo Geo/blazstar.zip", 4);
	put("r36h/ROMS/PSP/Tide Racer (USA).iso", 4);
	put("r36h/ROMS/Ports/Odd Keys.sh", 4);
	put("r36h/ROMS/Ports/oddkeys/oddkeys.gptk", 4);
	put("r36h/ROMS/Ports/oddkeys/port.json", 4);
	put("r36h/ROMS/Ports/PortMaster.sh", 4);
	put("r36h/ROMS/Ports/PortMaster/control.txt", 4);
	CHECK(card2_games_root(at("r36h"), root, sizeof root) && !strcmp(root, at("r36h/ROMS")),
	      "ROMS/ in capitals is the games root");
	card2_listing_read(s, at("sys/Roms"), root, &l);
	{
		static const char *const TAGS[][3] = {
			{ "GBA", "Game Boy Advance", "Comet Run (USA).gba" }, { "J2ME", "J2ME", "Snake Classic.jar" },
			{ "NEOGEO", "Neo Geo", "blazstar.zip" }, { "PSP", "PSP", "Tide Racer (USA).iso" },
			{ "PRT", "Ports", "Odd Keys.sh" },
		};

		for (size_t k = 0; k < sizeof TAGS / sizeof TAGS[0]; k++) {
			card2_shelf *sh = card2_listing_find(&l, TAGS[k][0]);
			char what[160];

			snprintf(what, sizeof what, "%s reads ROMS/%s: %s", TAGS[k][0], TAGS[k][1], TAGS[k][2]);
			CHECK(sh && !strcmp(sh->folder, TAGS[k][1]) && sh->list.count == 1 && listed(&sh->list, TAGS[k][2]),
			      what);
		}
	}
	prt = card2_listing_find(&l, "PRT");
	CHECK(prt && !listed(&prt->list, "PortMaster.sh") && !listed(&prt->list, "oddkeys"),
	      "its Ports shelf: the port alone, not PortMaster's script and no folder");
	CHECK(l.games == 5, "5 games to join");
	card2_listing_free(&l);
}

static void join(systems_cfg *s)
{
	char root[512];
	card2_listing l;
	card2_shelf *gba;
	game_list sys = { 0 };
	game_meta m;
	bool order = true;

	printf("the join, its titles and its keys:\n");
	card2_games_root(at("rocknix"), root, sizeof root);
	card2_listing_read(s, at("sys/Roms"), root, &l);
	gba = card2_listing_find(&l, "GBA");
	/* A title of the second card's game under its own folder; one of the
	 * same file under the system card's folder, which is not its */
	memset(&m, 0, sizeof m);
	snprintf(m.title, sizeof m.title, "Lumen Drift Deluxe");
	db_game_set(db_lib(), "gba", "Lumen Drift (USA).gba", &m);
	snprintf(m.title, sizeof m.title, "Not This One");
	db_game_set(db_lib(), "Game Boy Advance", "Moss Garden (World).gba", &m);
	lib_scan(at("sys/Roms"), "Game Boy Advance", "gba,agb,zip", &sys);
	CHECK(card2_join(gba, &sys) == 2 && sys.count == 4, "two games joined the system card's two");
	for (int k = 1; k < sys.count; k++) order &= lib_name_cmp(&sys.items[k - 1], &sys.items[k]) <= 0;
	CHECK(order, "one list in the shelf's order");
	{
		int k = lib_find_entry(&sys, NULL, 0, "Lumen Drift (USA).gba");
		int j = lib_find_entry(&sys, NULL, 0, "Moss Garden (World).gba");
		int a = lib_find_entry(&sys, NULL, 0, "Anguna (World).gba");

		CHECK(k >= 0 && sys.items[k].card == 1 && !strcmp(sys.items[k].title, "Lumen Drift Deluxe"),
		      "titled by its own folder's row");
		CHECK(j >= 0 && strcmp(sys.items[j].title, "Not This One"),
		      "never by the system card's folder of the same file");
		CHECK(a >= 0 && sys.items[a].card == 0, "the system card's game on card 0");
		int b = lib_find_entry(&sys, NULL, 0, "Goodboy Galaxy (World).gba");

		CHECK(b >= 0 && sys.items[b].card == 0,
		      "the second card's copy of a game on both never joins: the one on the shelf is the system card's");
	}
	/* Its keys */
	card2_lib_hold(&l);
	CHECK(!strcmp(card2_game_root("/sys/Roms", 1), root) && !strcmp(card2_game_root("/sys/Roms", 0), "/sys/Roms"),
	      "a game's root by its card");
	CHECK(!strcmp(card2_game_folder("GBA", "Game Boy Advance", 1), "gba") &&
	      !strcmp(card2_game_folder("GBA", "Game Boy Advance", 0), "Game Boy Advance"),
	      "its folder by its card: its states in .zyperos/gba/, the folder it is in");
	{
		uint64_t before;
		game_list ours = { 0 };
		saved_lib back;
		savedlib_row row = { "Game Boy Advance", "gba,agb,zip", &sys };

		lib_scan_listing(at("sys/Roms"), "Game Boy Advance", "gba,agb,zip", &ours);
		before = lib_listing_digest(&ours);
		CHECK(lib_listing_digest(&sys) == before, "the shelf's digest is the system card's listing's");
		CHECK(savedlib_write(at("saved"), "t", &row, 1) && savedlib_load(at("saved"), "t", &back) &&
		      back.count == 1 && back.shelves[0].list.count == 2, "the saved library holds the system card's games alone");
		savedlib_free(&back);
		lib_free(&ours);
	}
	/* The system card's copy of the game on both deleted: the second
	 * card's joins in its place */
	CHECK(card2_unhide(&l, "GBA", "goodboy galaxy (world).gba") && gba->both.count == 0 &&
	      gba->list.count == 3 && listed(&gba->list, "Goodboy Galaxy (World).gba") && l.games == 5,
	      "the system card's copy deleted: the second card's joins in its place");
	CHECK(!card2_unhide(&l, "GBA", "Anguna (World).gba"), "a game only the system card has: nothing to join");
	/* The same launch path in other capitals is the same game (an exFAT
	 * system card takes any case): the join leaves it out */
	{
		game_list one = { 0 }, more = { 0 };
		card2_shelf c = *gba;
		game_entry e = gba->list.items[0];

		snprintf(e.file, sizeof e.file, "ANGUNA (WORLD).gba");
		snprintf(e.name, sizeof e.name, "ANGUNA (WORLD)");
		more.items = &e;
		more.count = 1;
		c.list = more;
		lib_scan(at("sys/Roms"), "Game Boy Advance", "gba,agb,zip", &one);
		CHECK(card2_join(&c, &one) == 0 && one.count == 2, "the same path in other capitals: the system card's alone");
		lib_free(&one);
	}
	/* A copy the system card got after the second card was read */
	put("sys/Roms/Game Boy Advance/Moss Garden (World).gba", 4);
	lib_free(&sys);
	lib_scan(at("sys/Roms"), "Game Boy Advance", "gba,agb,zip", &sys);
	CHECK(card2_join(gba, &sys) == 1 && sys.count == 4, "a copy the system card got since: its own, once");
	lib_free(&sys);
	card2_lib_hold(NULL);
	card2_listing_free(&l);

	/* EmulationStation's index of two folders of one name on two cards */
	put("sys/Roms/gba/images/Anguna (World)-image.png", 4);
	put("rocknix/roms/gba/images/Lumen Drift (USA)-image.png", 4);
	es_build(at("sys/Roms"), "gba");
	CHECK(es_ready(at("sys/Roms"), "gba") && !es_ready(root, "gba"), "an index is a folder's under its root");
	es_build(root, "gba");
	CHECK(es_has_cover(root, "gba", "Lumen Drift (USA).gba", "Lumen Drift (USA)") &&
	      !es_has_cover(at("sys/Roms"), "gba", "Lumen Drift (USA).gba", "Lumen Drift (USA)") &&
	      !es_has_cover(root, "gba", "Anguna (World).gba", "Anguna (World)"),
	      "a cover is its own card's, never the other card's folder of the same name");
}

static void rules(void)
{
	card2_lib lib;
	card2_state in = st_of(CARD2_MOUNTED, "1A2B-3C4D"), out = st_of(CARD2_ABSENT, NULL);
	card2_state other = st_of(CARD2_MOUNTED, "9F9F-0000"), checking = st_of(CARD2_CHECKING, NULL);
	game_entry g2 = { .card = 1 }, g1 = { .card = 0 };
	db *dev = db_dev();

	printf("the rules as the card moves:\n");
	memset(&lib, 0, sizeof lib);
	CHECK(card2_use(dev, in.serial) == CARD2_USE_UNASKED, "a card not seen is unasked");
	CHECK(card2_decide(&lib, &checking, CARD2_USE_UNASKED) == CARD2_DO_NOTHING && !lib.away,
	      "checked at the start: nothing yet, and the slot was not empty");
	CHECK(card2_decide(&lib, &in, card2_use(dev, in.serial)) == CARD2_DO_ASK, "in: the question");
	CHECK(!card2_put_in_take(&lib), "in at the start: never \"put it in with the handheld off\"");
	/* Add Its Games: its answer kept, its games held */
	card2_use_set(dev, in.serial, true);
	snprintf(lib.serial, sizeof lib.serial, "%s", in.serial);
	CHECK(card2_use(dev, in.serial) == CARD2_USE_ON, "Add: its Use for Games on");
	CHECK(card2_decide(&lib, &in, CARD2_USE_ON) == CARD2_DO_NOTHING, "asked once for the card");
	CHECK(!card2_grey(&lib, &g2), "in: its games not grey");
	CHECK(card2_decide(&lib, &out, CARD2_USE_ON) == CARD2_DO_GREY, "out: its games grey");
	lib.out = true;
	CHECK(card2_grey(&lib, &g2) && !card2_grey(&lib, &g1), "grey: the second card's games, not the system card's");
	CHECK(card2_decide(&lib, &out, CARD2_USE_ON) == CARD2_DO_NOTHING, "said once");
	CHECK(card2_decide(&lib, &in, CARD2_USE_ON) == CARD2_DO_BACK, "back: \"Second card back\"");
	CHECK(card2_put_in_take(&lib) && !card2_put_in_take(&lib),
	      "put in while it ran: \"put it in with the handheld off\", said once");
	lib.out = false;
	/* The repair Storage asks for: in its slot all the while */
	{
		card2_state fixing = st_of(CARD2_REPAIRING, in.serial);

		lib.away = false;
		CHECK(card2_decide(&lib, &fixing, CARD2_USE_ON) == CARD2_DO_REPAIR && !lib.away,
		      "repairing: its games grey, nothing said, the slot not empty");
		lib.out = true;
		CHECK(card2_grey(&lib, &g2), "grey while it is repaired");
		CHECK(card2_decide(&lib, &fixing, CARD2_USE_ON) == CARD2_DO_NOTHING, "said once");
		CHECK(card2_decide(&lib, &in, CARD2_USE_ON) == CARD2_DO_MENDED && !lib.repairing &&
		      !card2_put_in_take(&lib),
		      "mounted after it: read again, nothing said (no \"Second card back\", not put in)");
		lib.out = false;
		CHECK(card2_decide(&lib, &fixing, CARD2_USE_ON) == CARD2_DO_REPAIR, "a second repair");
		lib.out = true;
		CHECK(card2_decide(&lib, &out, CARD2_USE_ON) == CARD2_DO_NOTHING && !lib.repairing,
		      "pulled while it is repaired: out, and a card put in after it is back");
		CHECK(card2_decide(&lib, &in, CARD2_USE_ON) == CARD2_DO_BACK, "back: \"Second card back\"");
		lib.out = false;
	}
	/* Another card while one's games are listed */
	CHECK(card2_decide(&lib, &other, card2_use(dev, other.serial)) == CARD2_DO_DROP,
	      "another card: the last one's games leave first");
	memset(lib.serial, 0, sizeof lib.serial);
	CHECK(card2_decide(&lib, &other, card2_use(dev, other.serial)) == CARD2_DO_ASK, "then it is asked about");
	card2_use_set(dev, other.serial, false);
	CHECK(card2_decide(&lib, &other, card2_use(dev, other.serial)) == CARD2_DO_NOTHING,
	      "Not Now: not asked again, nothing joins");
	CHECK(card2_use(dev, in.serial) == CARD2_USE_ON, "each card's answer its own");
	/* Use for Games turned over in Storage */
	CHECK(card2_decide_use(&lib, &other, CARD2_USE_ON) == CARD2_DO_JOIN, "Use for Games on: its games join");
	snprintf(lib.serial, sizeof lib.serial, "%s", other.serial);
	CHECK(card2_decide_use(&lib, &other, CARD2_USE_OFF) == CARD2_DO_DROP, "off: they leave");
	CHECK(card2_decide_use(&lib, &out, CARD2_USE_OFF) == CARD2_DO_NOTHING, "nothing while it is out");
	/* A start: the last one's games are not held */
	memset(&lib, 0, sizeof lib);
	CHECK(card2_decide(&lib, &out, CARD2_USE_ON) == CARD2_DO_NOTHING && lib.away,
	      "a start without the card: none of its games, nothing grey");
	CHECK(!card2_grey(&lib, &g2), "and no game is grey");
	CHECK(card2_decide(&lib, &in, card2_use(dev, in.serial)) == CARD2_DO_BACK,
	      "put in later, used before: \"Second card back\"");
	memset(&lib, 0, sizeof lib);
	CHECK(card2_decide(&lib, &in, card2_use(dev, in.serial)) == CARD2_DO_READY,
	      "in at the start, used: \"Second card ready\"");
}

static bool there(const char *rel)
{
	struct stat st;

	return lstat(at(rel), &st) == 0;
}

/* Delete Game of a second card's game, as the details page makes it: false
 * when the plan is refused, else the plan run */
static bool delete_game(const char *folder, const char *tag, const char *core, const char *exts,
                        const char *file, const char *name, gd_why *why)
{
	char roms[512], saves[512], states[512];
	gd_plan *plan = malloc(sizeof *plan);
	gd_card card;
	gd_game g;
	gd_done done;
	bool ok;

	snprintf(roms, sizeof roms, "%s", at("ext4/roms"));
	snprintf(saves, sizeof saves, "%s", at("hold/Saves"));
	snprintf(states, sizeof states, "%s", at("hold/shared/.zyperos"));
	card = (gd_card){ roms, saves, states, NULL, false };
	g = (gd_game){ folder, tag, core, exts, file, name, 0 };
	if (!plan) return false;
	ok = gd_plan_make(&card, &g, NULL, 0, plan);
	*why = plan->why;
	if (ok) gd_plan_run(plan, &done);
	free(plan);
	return ok;
}

/* A sheet read in a child, given two seconds: false when it waited (on a
 * FIFO, for a writer that never comes) */
static bool sheet_reads(const char *dir, const char *rel)
{
	pid_t pid = fork();
	int status;

	if (pid == 0) {
		sheet_names *n = malloc(sizeof *n);

		alarm(2);
		if (n) {
			n->n = 0;
			n->outside = false;
			sheet_read(dir, rel, n, 0);
		}
		_exit(0);
	}
	if (pid < 0 || waitpid(pid, &status, 0) != pid) return false;
	return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void put_text(const char *rel, const char *text)
{
	FILE *f = fopen(at(rel), "w");

	if (f) {
		fputs(text, f);
		fclose(f);
	}
}

/* Delete Game's plan of a port on the ext4 card made in a child, given two
 * seconds: false when it waited (on a FIFO under a port's port.json) or
 * was refused */
static bool port_plan_made(const char *file, const char *name)
{
	pid_t pid = fork();
	int status;

	if (pid == 0) {
		gd_plan *plan = malloc(sizeof *plan);
		gd_card card = { at("ext4/roms"), at("hold/Saves"), at("hold/shared/.zyperos"), NULL, false };
		gd_game g = { "Ports", "PRT", "port", "sh", file, name, 0 };

		alarm(2);
		_exit(plan && gd_plan_make(&card, &g, NULL, 0, plan) ? 0 : 3);
	}
	if (pid < 0 || waitpid(pid, &status, 0) != pid) return false;
	return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

/* An ext4 card from another system, its links pointing at a made-up system
 * card ("hold") */
static void links(systems_cfg *s)
{
	char root[512];
	card2_listing l;
	card2_shelf *gb, *ps;
	art_source as = { AS_SS, AK_BOX, "", "" };
	gd_why why = GD_OK;

	printf("a second card's links and FIFOs:\n");
	put("hold/Roms/Game Boy Advance/Keep (World).gba", 8);
	put("hold/Roms/Game Boy/Real (World).gb", 8);
	put("hold/Roms/Game Boy Color/.media/Other (World).png", 8);
	mkdirs("hold/Saves");
	mkdirs("hold/shared/.zyperos");
	mkdirs("ext4/roms");
	put("ext4/roms/Game Boy/Mine (World).gb", 8);
	put("ext4/roms/Game Boy Color/Cover (World).gbc", 8);
	put("ext4/roms/PlayStation/Good (World).bin", 8);
	put_text("ext4/roms/PlayStation/Good (World).cue", "FILE \"Good (World).bin\" BINARY\n");
	put_text("ext4/roms/PlayStation/Disc (World).cue", "FILE \"Disc (World).bin\" BINARY\n");
	put("pick.png", 8);
	put("ext4/roms/Ports/stuck/stuck.dll", 8);
	put_text("ext4/roms/Ports/Stuck Port.sh", "GAMEDIR=\"/$directory/ports/stuck\"\n");
	CHECK(symlink(at("hold/Roms/Game Boy Advance"), at("ext4/roms/Game Boy Advance")) == 0 &&
	      symlink(at("hold/Roms/Game Boy/Real (World).gb"), at("ext4/roms/Game Boy/Link (World).gb")) == 0 &&
	      symlink(at("hold/Roms/Game Boy Color/.media"), at("ext4/roms/Game Boy Color/.media")) == 0 &&
	      mkfifo(at("ext4/roms/Game Boy/Fifo (World).gb"), 0644) == 0 &&
	      mkfifo(at("ext4/roms/PlayStation/Disc (World).bin"), 0644) == 0 &&
	      mkfifo(at("ext4/roms/PlayStation/Stuck (World).cue"), 0644) == 0 &&
	      mkfifo(at("ext4/roms/Ports/stuck/port.json"), 0644) == 0,
	      "the made-up card's links and FIFOs");
	card2io_mount(at("ext4"));

	/* The listing */
	CHECK(card2_games_root(at("ext4"), root, sizeof root) && !strcmp(root, at("ext4/roms")),
	      "its games root, roms/");
	CHECK(card2_listing_read(s, at("hold/Roms"), root, &l), "the card read");
	CHECK(!card2_listing_find(&l, "GBA"), "a system folder that is a link to the system card: not listed");
	gb = card2_listing_find(&l, "GB");
	CHECK(gb && listed(&gb->list, "Mine (World).gb"), "a plain game beside the links: listed");
	CHECK(gb && !listed(&gb->list, "Link (World).gb"), "a game that is a link: not listed");
	CHECK(gb && !listed(&gb->list, "Fifo (World).gb"), "a FIFO under a game's name: not listed");
	ps = card2_listing_find(&l, "PS1");
	CHECK(ps && listed(&ps->list, "Good (World).cue") && !listed(&ps->list, "Stuck (World).cue"),
	      "a sheet that is a FIFO: not listed");
	card2_listing_free(&l);

	/* Delete Game through them: refused, the system card as it was */
	CHECK(!delete_game("Game Boy Advance", "GBA", "mgba", "gba,agb,zip", "Keep (World).gba",
	                   "Keep (World)", &why) && why == GD_OUTSIDE,
	      "Delete Game in a system folder that is a link: refused");
	CHECK(there("hold/Roms/Game Boy Advance/Keep (World).gba"), "and the system card's game is there");
	CHECK(!delete_game("Game Boy", "GB", "mgba", "gb,dmg,zip", "Link (World).gb", "Link (World)", &why) &&
	      why == GD_OUTSIDE, "Delete Game of a game that is a link: refused");
	CHECK(there("ext4/roms/Game Boy/Link (World).gb") && there("hold/Roms/Game Boy/Real (World).gb"),
	      "the link and what it points at both there");
	CHECK(!delete_game("Game Boy", "GB", "mgba", "gb,dmg,zip", "Fifo (World).gb", "Fifo (World)", &why) &&
	      why == GD_OUTSIDE, "Delete Game of a FIFO under a game's name: refused");
	CHECK(there("ext4/roms/Game Boy/Fifo (World).gb"), "the FIFO there");
	CHECK(delete_game("Game Boy", "GB", "mgba", "gb,dmg,zip", "Mine (World).gb", "Mine (World)", &why) &&
	      !there("ext4/roms/Game Boy/Mine (World).gb"), "Delete Game of a plain game there: gone");

	/* A cover written through a .media that is a link: refused */
	CHECK(!mf_file_use(at("ext4/roms"), "Game Boy Color", "Cover (World)", at("pick.png"), &as, root,
	                   sizeof root), "a cover written through a .media that is a link: refused");
	CHECK(!there("hold/Roms/Game Boy Color/.media/Cover (World).png") &&
	      !there("hold/Roms/Game Boy Color/.media/Cover (World).png.pick") &&
	      !there("hold/Roms/Game Boy Color/.media/.before") &&
	      there("hold/Roms/Game Boy Color/.media/Other (World).png"),
	      "nothing written on the system card");

	/* A start, and a sheet read */
	CHECK(card2_game_plain(at("ext4/roms/Game Boy"), "Fifo (World).gb") == false,
	      "a start of a FIFO under a game's name: refused");
	CHECK(card2_game_plain(at("ext4/roms/Game Boy"), "Link (World).gb") == false,
	      "a start of a game that is a link: refused");
	CHECK(card2_game_plain(at("ext4/roms/PlayStation"), "Disc (World).cue") == false,
	      "a start of a sheet that names a FIFO: refused");
	CHECK(card2_game_plain(at("ext4/roms/PlayStation"), "Good (World).cue"),
	      "a start of a plain sheet with its plain track: on");
	CHECK(sheet_reads(at("ext4/roms/PlayStation"), "Stuck (World).cue"),
	      "a sheet that is a FIFO is never waited on");
	CHECK(port_plan_made("Stuck Port.sh", "Stuck Port"),
	      "Delete Game of a port whose port.json is a FIFO: never waited on, its folder by its GAMEDIR");
	card2io_mount(NULL);
}

/* tools/card2io-eio.c: the folders under the mount that give EIO */
extern const char *const *card2io_eio;

static bool unread_has(const card2_listing *l, const char *name)
{
	for (int i = 0; i < l->unread_n; i++)
		if (!strcmp(l->unread[i], name)) return true;
	return false;
}

/* A damaged exFAT card, as my stock card is */
static void damaged(systems_cfg *s)
{
	static const char *const SOME[] = { "roms/gba", "roms/megadrive", "roms/themes", NULL };
	static const char *const ROOT[] = { "roms", NULL };
	char root[512];
	card2_listing l;
	card2_shelf *gbc;

	printf("a damaged card's folders that cannot be read:\n");
	put("dmg/roms/gba/Lost (World).gba", 8);
	put("dmg/roms/megadrive/Lost (World).md", 8);
	put("dmg/roms/gbc/Kept (World).gbc", 8);
	put("dmg/roms/themes/theme.xml", 8);
	card2io_mount(at("dmg"));
	CHECK(card2_games_root(at("dmg"), root, sizeof root), "its games root");
	card2io_eio = SOME;
	CHECK(card2_listing_read(s, at("hold/Roms"), root, &l), "read, two of its folders giving EIO");
	CHECK(l.unread_n == 2 && unread_has(&l, "gba") && unread_has(&l, "megadrive"),
	      "the two systems' folders that give EIO named as cannot be read");
	CHECK(!unread_has(&l, "themes"), "a folder of no system never named");
	CHECK(!card2_listing_find(&l, "GBA") && !card2_listing_find(&l, "MD"), "no games from them");
	gbc = card2_listing_find(&l, "GBC");
	CHECK(gbc && listed(&gbc->list, "Kept (World).gbc"), "and the rest of the card read: the GBC game");
	card2_listing_free(&l);
	card2io_eio = NULL;
	CHECK(card2_listing_read(s, at("hold/Roms"), root, &l) && l.unread_n == 0 &&
	      card2_listing_find(&l, "GBA") && card2_listing_find(&l, "MD"),
	      "mended (a repair): read again, none named, their games there");
	card2_listing_free(&l);
	card2io_eio = ROOT;
	CHECK(card2_listing_read(s, at("hold/Roms"), root, &l) && l.unread_n == 1 && !l.unread[0][0] &&
	      l.count == 0, "the games root that gives EIO: named as \"\", no games");
	card2_listing_free(&l);
	card2io_eio = NULL;
	card2io_mount(NULL);
}

int main(void)
{
	char dev[512], lib[512];
	systems_cfg *s;

	snprintf(tmp, sizeof tmp, "/tmp/card2lib-check-XXXXXX");
	if (!mkdtemp(tmp)) { printf("FAIL a scratch folder\n"); return 1; }
	snprintf(dev, sizeof dev, "%s/dev.db", tmp);
	snprintf(lib, sizeof lib, "%s/lib.db", tmp);
	if (!db_init(dev, lib, NULL)) { printf("FAIL the databases\n"); return 1; }
	s = systems();
	where(s);
	join(s);
	rules();
	links(s);
	damaged(s);
	free(s);
	db_shutdown();
	{
		char cmd[400];

		snprintf(cmd, sizeof cmd, "rm -rf '%s'", tmp);
		if (system(cmd) != 0) printf("note: %s left\n", tmp);
	}
	if (fails) return 1;
	printf("ok card2-library: the second card's games found as its tree has them, joined as one, "
	       "kept by their own card, the rules as it comes and goes, no link or FIFO on it "
	       "listed, written through, deleted through, started or waited on, and a damaged "
	       "card's folders that cannot be read named\n");
	return 0;
}
