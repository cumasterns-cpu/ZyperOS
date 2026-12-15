/* SPDX-License-Identifier: GPL-3.0-only */
#include "storage_screen.h"
#include "menu_panel.h"

#include "aout_route.h"
#include "app.h"
#include "bgm.h"
#include "card2.h"
#include "card2lib.h"
#include "card2_shelf.h"
#include "ds/pop.h"
#include "gamedel_screen.h"
#include "home.h"
#include "i18n.h"
#include "menumotion.h"
#include "panel.h"
#include "shelfbuild.h"
#include "shots.h"
#include "snaps.h"
#include "sort.h"
#include "stats.h"
#include "storage.h"
#include "storage_page.h"
#include "sys_menu.h"
#include "taskhold.h"
#include "ui.h"
#include "uisound.h"
#include "zyperdraw.h"
#include "zypermark.h"
#include "levels.h"
#include "wdog.h"

#include <SDL_image.h>
#ifdef ZYPEROS_DESK
#include "device/desk.h"
#endif
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

/* ---------- MENU > Storage (DESIGN.md 11.32) --------------------------------
 *
 * How the card is used, as iPhone Storage shows a phone: one stacked bar by
 * part with the free room, a recommendation or two, then everything sorted
 * by size, and a page per system with its largest games. The numbers are
 * src/storage.h's, measured on a thread at the lowest priority while this
 * page is open and cached on the card, so the page opens at once with the
 * last numbers and moves to the new ones as the walk reports; it is drawn
 * by src/storage_page.c. A on a game is Delete Game's own question
 * (game_delete, DESIGN.md 11.31). My picks in the Storage lab
 * (2026-11-07). */

enum {
	SR_ART, SR_STATES, SR_DSCOPIES, SR_SYSTEM, SR_VIDEOS, SR_MUSIC, SR_BOOKS, SR_BIOS, SR_ZYPEROS,
	SR_OTHER, SR_SNAPS, SR_GAME, SR_ORPHAN, SR_REST, SR_MEDIA, SR_BGM,
	/* The second card's own rows (DESIGN.md 11.32) */
	SR_C2_USE, SR_C2_EJECT, SR_C2_BOTH, SR_C2_UNREAD, SR_C2_REPAIR
};

/* The tabs of a handheld with a second card slot: the system card's and the
 * second card's (DESIGN.md 11.32) */
enum { STORE_SYSTEM, STORE_SECOND };

typedef struct {
	char key[24];
	SDL_Texture *tex;
} store_icon;

typedef struct {
	app *a;
	systems_cfg cfg;              /* every system ZyperOS knows, shown or not */
	bool cfg_ok;
	st_card c;
	unsigned gen;
	bool fixture;                 /* a shot's stand-in card */
	int fix_count[ST_MAX_SYS];    /* ...and its systems' games */
	int page;                     /* -1 the card, else a system: its place in c.sys */
	int main_sel;                 /* the card's cursor while a system's page is up */
	sp_row *rows;
	int nrows, cap;
	sp_page pg;
	sp_motion m;
	int cap_for;                  /* the row whose caption is written */
	st_game_in *games;            /* the walk's request */
	int ngames;
	st_systems sys;
	st_orphan orph[ST_ORPHANS];   /* the Ports shelf's folders no script names */
	int norph;
	int media;                    /* a media folder's page (st_media_kind), else -1 */
	st_media *med;                /* its items */
	int nmed;
	st_sort sort;                 /* the list's order, read as its rows are made */
	st_paths paths;
	store_icon icons[ST_MAX_SYS + 8];
	int nicons;
	char used[SP_VALUE];
	/* A handheld with a second card slot whose system reads it
	 * (card2_offered: cardslot in the system's has line): a tab for each
	 * card, always, the second card's whatever is in its slot; `card`
	 * is the tab on. The second card's state is cardslot's, followed
	 * (card2_follow); its walk is its own (st2_*). */
	bool two;
	ds_tabs tabs;
	int card;
	card2_state cs;
	unsigned cs_gen;
	st2_paths paths2;
	char serial[sizeof ((card2_state *)0)->serial];
	/* Eject asked of cardslot, its answer not in yet: the state's seq it
	 * was asked at */
	bool ejecting;
	unsigned long eject_seq;
	/* Repair asked of cardslot: its answer not in yet (repair_seq the
	 * state's seq it was asked at), then, the card mounted again
	 * (repair_back), the page's walk of it not ended yet (st2_walks at
	 * that moment) */
	bool repairing, repair_back;
	unsigned long repair_seq;
	unsigned repair_walks;
	/* A shot's: Use for Games as the stand-in card has it */
	int fix_use;
	bool stale;                   /* the rows are another tab's: made again */
} store_view;

/* MENU's row: the room left, asked of the card at most every 2 s, as About
 * asks it; in a shot once, as a shot is one moment (shot_time's clock): a
 * page read twice 2 s apart read another room left, the computer's other
 * work writing to the same disk (check-hover-sweep on a loaded runner) */
static char     g_store_val[48];
static unsigned g_store_val_at;
/* ...and the language its words are in: a value made before the language
 * changed (a shot's --lang, applied after MENU first asked for it; MENU >
 * Language) is made again in the one that is on */
static int      g_store_val_lang = -1;

/* Cannot Be Read's caption: the folders' names, as many as fit on its two
 * lines with "and 3 more" after them when not all do; a name the store
 * could not keep is counted in the more */
static void store_unread_caption(const st_card *c, char *out, size_t n)
{
	char names[SP_CAPTION], try[SP_CAPTION];
	int kept = c->unread_n < ST2_UNREAD ? c->unread_n : ST2_UNREAD, k, shown = 0;

	names[0] = out[0] = '\0';
	for (k = 0; k < kept; k++) {
		char more[SP_CAPTION];
		int rest = c->unread_n - (k + 1);

		snprintf(more, sizeof more, "%s%s%s", names, names[0] ? ", " : "", c->unread[k]);
		if (rest > 0) snprintf(try, sizeof try, T(S_STORAGE_CARD2_UNREAD_MORE), more, rest);
		else snprintf(try, sizeof try, "%s", more);
		/* Two lines at most, as the page's captions are (storage_page.c) */
		if (sp_caption_lines(try) > 2) break;
		snprintf(names, sizeof names, "%s", more);
		shown = k + 1;
	}
	if (shown == c->unread_n) snprintf(out, n, "%s", names);
	else if (shown) snprintf(out, n, T(S_STORAGE_CARD2_UNREAD_MORE), names, c->unread_n - shown);
}

/* Two sizes as one value, "36.2 + 76.8 GB free": the first without its unit
 * when the two have the same one (the words after its number) */
static void store_two_free(const char *a, const char *b, char *out, size_t n)
{
	const char *ua = strrchr(a, ' '), *ub = strrchr(b, ' ');
	char first[24];

	if (ua && ub && !strcmp(ua, ub)) snprintf(first, sizeof first, "%.*s", (int)(ua - a), a);
	else snprintf(first, sizeof first, "%s", a);
	snprintf(out, n, T(S_STORAGE_FREE_TWO), first, b);
}

/* Whether the second card is offered here (card2_offered), asked once: the
 * system file it reads does not change while the launcher runs, and MENU
 * asks for its Storage value at every frame it draws */
static bool store_offered(void)
{
	static int offered = -1;

	if (offered < 0) offered = card2_offered();
	return offered == 1;
}

const char *storage_menu_value(void)
{
	struct statvfs vf;
	unsigned now = plat_now_ms();

	if (g_store_val_at && g_store_val_lang == (int)i18n_lang() &&
	    (shot_st.shot || now - g_store_val_at < 2000))
		return g_store_val;
	g_store_val_at = now | 1;
	g_store_val_lang = (int)i18n_lang();
	if (statvfs(P_CARD, &vf) == 0) {
		char sz[24];
		struct statvfs v2;

		sys_menu_bytes((unsigned long long)vf.f_bavail * vf.f_frsize, sz, sizeof sz);
		/* A second card in its slot, mounted: its room left after the
		 * system card's (DESIGN.md 11.32); a handheld with one slot, or
		 * a system with nothing that reads the second, follows nothing */
		if (store_offered() && (card2_follow(), card2_now()->state == CARD2_MOUNTED) &&
		    statvfs(card2_mount_path(), &v2) == 0) {
			char sz2[24];

			sys_menu_bytes((unsigned long long)v2.f_bavail * v2.f_frsize, sz2, sizeof sz2);
			store_two_free(sz, sz2, g_store_val, sizeof g_store_val);
		} else {
			snprintf(g_store_val, sizeof g_store_val, T(S_STORAGE_FREE), sz);
		}
	} else {
		g_store_val[0] = '\0';
	}
	return g_store_val[0] ? g_store_val : NULL;
}

static const system_cfg *store_cfg(store_view *v, const char *folder)
{
	int i;

	for (i = 0; v->cfg_ok && i < v->cfg.count; i++)
		if (!strcmp(v->cfg.systems[i].folder, folder)) return &v->cfg.systems[i];
	return NULL;
}

/* The shelf holding a folder's games, -1 for none (an empty system is off
 * the home) */
static int store_shelf(app *a, const char *folder)
{
	int i;

	for (i = 0; i < a->sys.count; i++)
		if (!a->view[i].owner && !is_mp4(&a->sys.systems[i]) &&
		    !strcmp(a->sys.systems[i].folder, folder))
			return i;
	return -1;
}

static int store_count(store_view *v, int idx)
{
	int s;

	if (v->card == STORE_SECOND) return v->c.sys[idx].count;
	if (v->fixture) return v->fix_count[idx];
	s = store_shelf(v->a, v->c.sys[idx].folder);
	return s < 0 ? 0 : sys_games(&v->a->view[s])->count;
}

/* A design's still (res/system-icons, src/systemart_data.h), loaded once
 * while the page is up; nearest-neighbour, as the home draws them */
static SDL_Texture *store_tex(store_view *v, const char *key)
{
	char path[CFG_STR * 2];
	int i;

	if (!key || !key[0]) return NULL;
	for (i = 0; i < v->nicons; i++)
		if (!strcmp(v->icons[i].key, key)) return v->icons[i].tex;
	if (v->nicons >= (int)(sizeof v->icons / sizeof v->icons[0])) return NULL;
	snprintf(path, sizeof path, "%s/system-icons/%s-still.png", P_ROOT, key);
	snprintf(v->icons[v->nicons].key, sizeof v->icons[v->nicons].key, "%s", key);
	if ((v->icons[v->nicons].tex = IMG_LoadTexture(v->a->r, path))) {
		SDL_SetTextureScaleMode(v->icons[v->nicons].tex, SDL_ScaleModeNearest);
		SDL_SetTextureBlendMode(v->icons[v->nicons].tex, SDL_BLENDMODE_BLEND);
	}
	return v->icons[v->nicons++].tex;
}

static void store_free_icons(store_view *v)
{
	int i;

	for (i = 0; i < v->nicons; i++)
		if (v->icons[i].tex) SDL_DestroyTexture(v->icons[i].tex);
	v->nicons = 0;
}

/* Whether a card's folder is a filesystem of its own (the handheld's), not a
 * folder on a disk shared with everything else (a host's) */
static bool store_own_fs(const char *card)
{
	char parent[CFG_STR * 2], *slash;
	struct stat a, b;

	snprintf(parent, sizeof parent, "%s", card);
	if (!(slash = strrchr(parent, '/'))) return false;
	if (slash == parent) slash[1] = '\0';
	else *slash = '\0';
	return stat(card, &a) == 0 && stat(parent, &b) == 0 && a.st_dev != b.st_dev;
}

/* What the walk is told: every system's folder, and every game on the
 * card's own shelves with when it was last played */
static void store_request(store_view *v)
{
	app *a = v->a;
	long now = (long)time(NULL);
	int i, k, n = 0;

	free(v->games);
	v->games = NULL;
	v->ngames = 0;
	for (i = 0; i < a->sys.count; i++)
		if (!a->view[i].owner && !is_mp4(&a->sys.systems[i]) && a->sys.systems[i].folder[0])
			n += sys_games(&a->view[i])->count;
	if (n > 0 && !(v->games = malloc((size_t)n * sizeof *v->games))) n = 0;
	stats_summarize(STATS_ALL, false, now);
	for (i = 0; i < a->sys.count && v->games; i++) {
		const system_cfg *s = &a->sys.systems[i];
		bool hooked = lib_shelf_hooked(s->exts);

		if (a->view[i].owner || is_mp4(s) || !s->folder[0]) continue;
		const game_list *gl = sys_games(&a->view[i]);

		for (k = 0; k < gl->count && v->ngames < n; k++) {
			const game_entry *g = &gl->items[k];
			long secs = 0, last = 0;

			stats_lookup(s->tag, g->file, &secs, &last);
			v->games[v->ngames++] = (st_game_in){ s->folder, s->tag, s->core, s->exts,
			                                      g->file, g->name, hooked, last, g->dir };
		}
	}
	v->sys.n = 0;
	for (i = 0; v->cfg_ok && i < v->cfg.count && v->sys.n < ST_MAX_SYS; i++)
		if (v->cfg.systems[i].folder[0] && !is_mp4(&v->cfg.systems[i]))
			v->sys.folders[v->sys.n++] = v->cfg.systems[i].folder;
	v->sys.ports = NULL;
	for (i = 0; v->cfg_ok && i < v->cfg.count; i++)
		if (!strcmp(v->cfg.systems[i].core, "port") && v->cfg.systems[i].folder[0])
			v->sys.ports = v->cfg.systems[i].folder;
	v->paths = (st_paths){ P_CARD, P_ROMS, P_SHARED, P_ROOT, store_own_fs(P_CARD) };
}

/* Whether the second card's tab has a card to measure: mounted (and under
 * "Ejecting..." still, until cardslot answers) */
static bool store_c2_in(const store_view *v)
{
	return v->cs.state == CARD2_MOUNTED;
}

/* Eject or Repair asked, the page under its message until cardslot (and,
 * for Repair, the card's walk after it) answers */
static bool store_waiting(const store_view *v)
{
	return v->ejecting || v->repairing;
}

/* Repair is offered where the card is damaged: folders cannot be read, or
 * its check found errors (the check after a repair, else the one at its
 * read: cardslot's left, else its checked and status) */
static bool store_repair_offered(const store_view *v)
{
	if (v->c.unread_n > 0) return true;
	return v->cs.repaired >= 0 ? v->cs.left > 0 : v->cs.checked && v->cs.status > 0;
}

/* The walk of the card whose tab is on, and only that card's */
static void store_refresh(store_view *v)
{
	if (v->fixture) return;
	if (v->card == STORE_SECOND) {
		if (!store_c2_in(v) || v->ejecting || !v->cfg_ok) { st2_stop(); return; }
		snprintf(v->serial, sizeof v->serial, "%s", v->cs.serial);
		v->paths2 = (st2_paths){ card2_mount_path(), v->serial, P_SHARED, P_CARD, P_ROMS,
		                          store_own_fs(card2_mount_path()) };
		st2_refresh(&v->paths2, &v->cfg);
		return;
	}
	st_refresh(&v->paths, &v->sys, v->games, v->ngames, (long)time(NULL));
}

/* Use for Games of the card in the second slot: its answer, Off until one */
static bool store_c2_used(const store_view *v)
{
	if (v->fixture) return v->fix_use != 0;
	return card2_use(db_dev(), v->cs.serial) == CARD2_USE_ON;
}

static void store_bytes(unsigned long long b, char *out, size_t n)
{
	sys_menu_bytes(b, out, n);
}

static unsigned long long store_sys_bytes(const st_sys *s)
{
	return s->games + s->covers + s->snaps + s->states + s->saves;
}

static unsigned long long store_zyperos(const st_card *c)
{
	return c->zyperos + c->emulators + c->partitions;
}

static unsigned long long store_other(const st_card *c)
{
	return c->cat[STC_OTHER] > c->bios ? c->cat[STC_OTHER] - c->bios : 0;
}

/* A row's own bytes, for the card's order */
static unsigned long long store_row_bytes(store_view *v, int kind, int index)
{
	const st_card *c = &v->c;

	switch (kind) {
	case SR_ART:     return c->unused_art;
	case SR_STATES:  return c->old_states;
	case SR_DSCOPIES: return c->ds_copies;
	case SR_SYSTEM:  return store_sys_bytes(&c->sys[index]);
	case SR_VIDEOS:  return c->videos;
	case SR_MUSIC:   return c->music + c->bgm;
	case SR_BOOKS:   return c->books;
	case SR_BIOS:    return c->bios;
	case SR_ZYPEROS: return store_zyperos(c);
	case SR_OTHER:   return store_other(c);
	default:         return 0;
	}
}

/* The stand-in sizes a shot gives the demonstration card's games */
static unsigned long long store_fixture_game(const char *title)
{
	static const struct { const char *word; unsigned long long mb; } SZ[] = {
		{ "Metal Gear", 1240 }, { "Castlevania", 690 }, { "Tekken", 560 },
		{ "Crash", 470 }, { "Tony Hawk", 390 }, { "Spyro", 330 },
	};
	size_t i;

	for (i = 0; i < sizeof SZ / sizeof SZ[0]; i++)
		if (strstr(title, SZ[i].word)) return SZ[i].mb * 1000000ull;
	return 120000000ull;
}

static bool store_game_size(store_view *v, const char *folder, const game_entry *g, st_game_size *out)
{
	if (v->fixture) {
		memset(out, 0, sizeof *out);
		out->bytes = store_fixture_game(g->title);
		out->games = out->bytes;
		/* States on the largest game alone */
		if (strstr(g->title, "Metal Gear")) {
			out->games = out->bytes * 9 / 10;
			out->states = out->bytes - out->games;
		}
		return true;
	}
	return st_game(folder, g->file, out);
}

/* Each list's order, X's (src/storage.h's st_sort), kept as Sort By keeps
 * a shelf's (src/sort.h): the card's, each system's by its tag, each media
 * folder's. A shot's are --storage-sort's, and a shot writes none. */
int g_store_sort_shot = -1;

static void store_sort_key(const store_view *v, char *out, size_t n)
{
	if (v->media >= 0) {
		snprintf(out, n, "storage.sort.media.%s", st_media_root((st_media_kind)v->media));
	} else if (v->page >= 0) {
		const system_cfg *s = store_cfg((store_view *)v, v->c.sys[v->page].folder);

		snprintf(out, n, "storage.sort.%s", s && s->tag[0] ? s->tag : v->c.sys[v->page].folder);
	} else if (v->card == STORE_SECOND) {
		snprintf(out, n, "%s", "storage.sort.second");
	} else {
		snprintf(out, n, "%s", "storage.sort");
	}
}

/* A media folder has no Last Played: MP4 keeps no record of what was played */
static bool store_has_last(const store_view *v)
{
	/* nor the second card: its systems' games are no shelf's when it is
	 * not used for games, and the system card's tell nothing of its */
	return v->media < 0 && v->card == STORE_SYSTEM;
}

static st_sort store_sort_mode(const store_view *v)
{
	char key[CFG_STR + 24];
	int m;

	if (v->fixture) {
		m = g_store_sort_shot;
	} else {
		store_sort_key(v, key, sizeof key);
		m = db_get_int(db_dev(), key, ST_SORT_SIZE);
	}
	if (m < 0 || m >= ST_SORTS || (m == ST_SORT_LAST && !store_has_last(v))) m = ST_SORT_SIZE;
	return (st_sort)m;
}

static void store_sort_step(store_view *v)
{
	char key[CFG_STR + 24];

	v->sort = st_sort_next(v->sort, store_has_last(v));
	if (v->fixture) return;
	store_sort_key(v, key, sizeof key);
	db_set_int(db_dev(), key, (int)v->sort);
}

static const char *store_sort_label(st_sort mode)
{
	return mode == ST_SORT_AZ ? T(S_SYSMENU_ORDER_AZ) : mode == ST_SORT_LAST ? T(S_SORT_LAST_PLAYED)
	                                                                          : T(S_STORAGE_SORT_SIZE);
}

/* A system's games' last time played: its newest */
static long store_sys_last(const store_view *v, const char *folder)
{
	long last = 0;
	int i;

	for (i = 0; i < v->ngames; i++)
		if (!strcmp(v->games[i].folder, folder) && v->games[i].last_played > last)
			last = v->games[i].last_played;
	return last;
}

/* The stand-in times a shot gives systems and games, by a word of their
 * names: days ago, so Last Played has an order to show; 0 never played */
static long store_fixture_last(const char *name)
{
	static const struct { const char *word; int days; } AGO[] = {
		{ "Castlevania", 1 }, { "Crash", 6 }, { "Tekken", 30 },
		{ "PlayStation", 1 }, { "Nintendo DS", 3 }, { "Game Boy Advance", 12 }, { "SNES", 40 },
		{ "Super Nintendo", 40 },
	};
	size_t i;

	for (i = 0; name && i < sizeof AGO / sizeof AGO[0]; i++)
		if (strstr(name, AGO[i].word)) return (long)time(NULL) - AGO[i].days * 86400L;
	return 0;
}

/* What the stand-in card's media folders hold, for a shot: albums, films
 * and books sized as the card's Music, Videos and Audiobooks are, to the
 * covers and loose files beside them */
static int store_fixture_media(int kind, st_media **out)
{
	static const struct { int kind; const char *name, *parent; unsigned mb; int count; bool folder; } M[] = {
		{ STM_MUSIC, "Neon Harbor", "The Lowlights", 812, 40, true },
		{ STM_MUSIC, "Paper Satellites", "Mira Vale", 744, 36, true },
		{ STM_MUSIC, "Slow Static", "The Lowlights", 690, 32, true },
		{ STM_MUSIC, "Coastline Radio", "Juno Park", 655, 38, true },
		{ STM_MUSIC, "Afterglow Sessions", "Mira Vale", 610, 30, true },
		{ STM_MUSIC, "Quiet Machines", "Oslo Drive", 540, 34, true },
		{ STM_MUSIC, "Small Hours", "Juno Park", 480, 26, true },
		{ STM_MUSIC, "Singles", "", 371, 50, true },
		{ STM_MUSIC, "Live at the Pier", "Oslo Drive", 220, 32, true },
		{ STM_VIDEOS, "Sintel", "", 4200, 1, false },
		{ STM_VIDEOS, "Nature Walks", "", 3900, 2, true },
		{ STM_VIDEOS, "Tears of Steel", "", 3800, 1, false },
		{ STM_VIDEOS, "Big Buck Bunny", "", 3600, 1, false },
		{ STM_VIDEOS, "Elephants Dream", "", 2900, 1, false },
		{ STM_BOOKS, "Pride and Prejudice", "Jane Austen", 520, 61, true },
		{ STM_BOOKS, "The Time Machine", "H. G. Wells", 380, 12, true },
	};
	st_media *v;
	int i, n = 0;

	*out = NULL;
	if (!(v = calloc(sizeof M / sizeof M[0], sizeof *v))) return 0;
	for (i = 0; i < (int)(sizeof M / sizeof M[0]); i++) {
		st_media *m = &v[n];

		if (M[i].kind != kind) continue;
		snprintf(m->name, sizeof m->name, "%s", M[i].name);
		snprintf(m->parent, sizeof m->parent, "%s", M[i].parent);
		if (!M[i].folder) snprintf(m->rel, sizeof m->rel, "%s.mp4", M[i].name);
		else if (M[i].parent[0]) snprintf(m->rel, sizeof m->rel, "%s/%s", M[i].parent, M[i].name);
		else snprintf(m->rel, sizeof m->rel, "%s", M[i].name);
		m->bytes = M[i].mb * 1000000ull;
		m->count = M[i].count;
		m->folder = M[i].folder;
		n++;
	}
	*out = v;
	return n;
}

/* A media page's whole: its folder, and Music's the menu's own tracks too
 * (Menu Music), as the card's Music row counts them */
static unsigned long long store_media_bytes(const st_card *c, int kind)
{
	return kind == STM_MUSIC ? c->music + c->bgm : kind == STM_VIDEOS ? c->videos : c->books;
}

static sp_row *store_add(store_view *v)
{
	if (v->nrows == v->cap) {
		int cap = v->cap ? v->cap * 2 : 32;
		sp_row *n = realloc(v->rows, (size_t)cap * sizeof *n);

		if (!n) return NULL;
		v->rows = n;
		v->cap = cap;
	}
	memset(&v->rows[v->nrows], 0, sizeof v->rows[v->nrows]);
	return &v->rows[v->nrows++];
}

/* The card's folders that are no system's, by the design they wear
 * (res/system-art/original): Music's vinyl album and the others' own art,
 * as on the File Transfer page */
#define STORE_ART_MUSIC  "MUSIC"
#define STORE_ART_VIDEOS "VIDEOS"
#define STORE_ART_BOOKS  "BOOKS"
#define STORE_ART_BIOS   "BIOS"

static void store_row_look(store_view *v, sp_row *r)
{
	const st_card *c = &v->c;

	switch (r->kind) {
	case SR_ART:     r->name = T(S_STORAGE_UNUSED_ART); r->icon = SP_ICON_SPARK; break;
	case SR_STATES:  r->name = T(S_STORAGE_OLD_STATES); r->icon = SP_ICON_SPARK; break;
	case SR_DSCOPIES: r->name = T(S_STORAGE_DS_COPIES); r->icon = SP_ICON_SPARK; break;
	case SR_SYSTEM: {
		/* The second card's systems by the system card's folder for them */
		const char *key = v->card == STORE_SECOND ? c->sys[r->index].system : c->sys[r->index].folder;
		const system_cfg *s = store_cfg(v, key);

		r->name = s ? s->name : c->sys[r->index].folder;
		r->icon = SP_ICON_TEX;
		r->tex = s ? store_tex(v, home_art_key(s->tag)) : NULL;
		break;
	}
	case SR_VIDEOS:  r->name = T(S_STORAGE_VIDEOS); r->icon = SP_ICON_TEX; r->tex = store_tex(v, STORE_ART_VIDEOS); break;
	case SR_MUSIC:   r->name = T(S_STORAGE_MUSIC);  r->icon = SP_ICON_TEX; r->tex = store_tex(v, STORE_ART_MUSIC); break;
	case SR_BOOKS:   r->name = T(S_STORAGE_BOOKS);  r->icon = SP_ICON_TEX; r->tex = store_tex(v, STORE_ART_BOOKS); break;
	case SR_BIOS:    r->name = T(S_STORAGE_BIOS);   r->icon = SP_ICON_TEX; r->tex = store_tex(v, STORE_ART_BIOS); break;
	case SR_ZYPEROS: r->name = T(S_STORAGE_CAT_ZYPEROS); r->icon = SP_ICON_ZYPER; break;
	case SR_OTHER:   r->name = T(S_STORAGE_CAT_OTHER); r->icon = SP_ICON_TEX; r->tex = store_tex(v, "FOLDER"); break;
	case SR_SNAPS:   r->name = T(S_STORAGE_DELETE_SNAPS); r->icon = SP_ICON_NONE; break;
	case SR_C2_USE:  r->name = T(S_STORAGE_CARD2_USE); r->icon = SP_ICON_NONE; break;
	case SR_C2_EJECT:
		r->name = T(S_STORAGE_CARD2_EJECT);
		r->icon = SP_ICON_GLYPH;
		r->glyph = UI_GLYPH_EJECT;
		break;
	case SR_C2_BOTH: r->name = T(S_STORAGE_CARD2_BOTH); r->icon = SP_ICON_SPARK; break;
	case SR_C2_UNREAD: r->name = T(S_STORAGE_CARD2_UNREAD); r->icon = SP_ICON_NONE; break;
	case SR_C2_REPAIR: r->name = T(S_STORAGE_CARD2_REPAIR); r->icon = SP_ICON_NONE; break;
	default: break;
	}
}

/* The focused row's facts, written when the cursor comes to it */
static void store_caption(store_view *v, sp_row *r)
{
	const st_card *c = &v->c;
	char a[24], b[24], part[96];

	r->caption[0] = '\0';
	switch (r->kind) {
	case SR_ART:
		snprintf(r->caption, sizeof r->caption, "%s", T(S_STORAGE_UNUSED_CAPTION));
		break;
	case SR_STATES:
		snprintf(r->caption, sizeof r->caption, TN(S_STORAGE_OLD_CAPTION, c->old_state_games),
		         c->old_state_games);
		break;
	case SR_DSCOPIES:
		snprintf(r->caption, sizeof r->caption, "%s", T(S_STORAGE_DS_CAPTION));
		break;
	case SR_SYSTEM: {
		const st_sys *s = &c->sys[r->index];
		int n = store_count(v, r->index);

		snprintf(r->caption, sizeof r->caption, TN(S_SHELF_GAMES, n), n);
		/* The second card's: where it is on the card, "212 games ·
		 * roms/psx"; its saves are the system card's */
		if (v->card == STORE_SECOND) {
			snprintf(r->caption + strlen(r->caption), sizeof r->caption - strlen(r->caption), " \xc2\xb7 %s",
			         s->folder);
			break;
		}
		if (s->saves + s->states) {
			store_bytes(s->saves + s->states, a, sizeof a);
			snprintf(part, sizeof part, T(S_STORAGE_SAVES_PART), a);
			snprintf(r->caption + strlen(r->caption), sizeof r->caption - strlen(r->caption), " \xc2\xb7 %s", part);
		}
		if (s->covers + s->snaps) {
			store_bytes(s->covers + s->snaps, b, sizeof b);
			snprintf(part, sizeof part, T(S_STORAGE_ART_PART), b);
			snprintf(r->caption + strlen(r->caption), sizeof r->caption - strlen(r->caption), " \xc2\xb7 %s", part);
		}
		break;
	}
	case SR_VIDEOS: snprintf(r->caption, sizeof r->caption, TN(S_SHELF_VIDEOS, c->nvideos), c->nvideos); break;
	case SR_MUSIC:
		snprintf(r->caption, sizeof r->caption, TN(S_STORAGE_SONGS, c->nmusic + c->nbgm), c->nmusic + c->nbgm);
		break;
	case SR_BOOKS:  snprintf(r->caption, sizeof r->caption, TN(S_SHELF_BOOKS, c->nbooks), c->nbooks); break;
	case SR_BIOS:   snprintf(r->caption, sizeof r->caption, "%s", T(S_STORAGE_BIOS_CAPTION)); break;
	case SR_ZYPEROS: snprintf(r->caption, sizeof r->caption, "%s", T(S_STORAGE_ZYPEROS_CAPTION)); break;
	case SR_OTHER:
		snprintf(r->caption, sizeof r->caption, "%s",
		         T(v->card == STORE_SECOND ? S_STORAGE_CARD2_OTHER_CAPTION : S_STORAGE_OTHER_CAPTION));
		break;
	case SR_C2_USE:
		snprintf(r->caption, sizeof r->caption, "%s",
		         T(store_c2_used(v) ? S_STORAGE_CARD2_USE_ON : S_STORAGE_CARD2_USE_OFF));
		break;
	case SR_C2_EJECT:
		snprintf(r->caption, sizeof r->caption, T(S_STORAGE_CARD2_EJECT_CAPTION), plat_slot2_name());
		break;
	case SR_C2_BOTH:
		snprintf(r->caption, sizeof r->caption, TN(S_STORAGE_CARD2_BOTH_CAPTION, c->both_games), c->both_games);
		break;
	case SR_C2_UNREAD:
		store_unread_caption(c, r->caption, sizeof r->caption);
		break;
	case SR_C2_REPAIR:
		snprintf(r->caption, sizeof r->caption, "%s", T(S_STORAGE_CARD2_REPAIR_CAPTION));
		break;
	case SR_SNAPS: {
		const system_cfg *s = store_cfg(v, c->sys[v->page].folder);

		snprintf(r->caption, sizeof r->caption, T(S_STORAGE_SNAPS_CAPTION), s ? s->name : c->sys[v->page].folder);
		break;
	}
	case SR_ORPHAN:
		snprintf(r->caption, sizeof r->caption, "%s", T(S_STORAGE_ORPHAN_CAPTION));
		break;
	case SR_MEDIA: {
		const st_media *m = r->index < v->nmed ? &v->med[r->index] : NULL;
		char count[64];

		if (!m) break;
		/* A folder: its songs, films or files; a file: its own name */
		if (!m->folder) {
			snprintf(count, sizeof count, "%s", m->rel);
		} else if (v->media == STM_MUSIC) {
			snprintf(count, sizeof count, TN(S_STORAGE_SONGS, m->count), m->count);
		} else if (v->media == STM_VIDEOS) {
			snprintf(count, sizeof count, TN(S_SHELF_VIDEOS, m->count), m->count);
		} else {
			snprintf(count, sizeof count, TN(S_STORAGE_FILES, m->count), m->count);
		}
		if (m->parent[0]) snprintf(r->caption, sizeof r->caption, "%s \xc2\xb7 %s", m->parent, count);
		else snprintf(r->caption, sizeof r->caption, "%s", count);
		break;
	}
	case SR_BGM:
		/* The menu's own tracks, where they are and how many */
		snprintf(part, sizeof part, TN(S_STORAGE_SONGS, c->nbgm), c->nbgm);
		snprintf(r->caption, sizeof r->caption, "%s \xc2\xb7 %s", BGM_CARD_DIR, part);
		break;
	case SR_REST:
		snprintf(r->caption, sizeof r->caption, "%s",
		         T(v->media >= 0 ? S_STORAGE_MEDIA_REST_CAPTION : S_STORAGE_REST_CAPTION));
		break;
	case SR_GAME: {
		int sh = store_shelf(v->a, c->sys[v->page].folder);
		const game_entry *g = sh >= 0 && r->index < sys_games(&v->a->view[sh])->count
		                    ? &sys_games(&v->a->view[sh])->items[r->index] : NULL;
		const char *tag = sh >= 0 ? v->a->sys.systems[sh].tag : "";
		long secs = 0, last = 0;
		st_game_size sz;

		if (!g) break;
		/* A shot's games have its stand-in times, as its orders do */
		if (v->fixture && (last = store_fixture_last(g->title))) secs = 12L * 3600 + 30 * 60;
		if ((v->fixture ? secs > 0 : stats_lookup(tag, g->file, &secs, &last)) && secs > 0) {
			char t[32], ago[48], la[64];

			stats_format(secs, t, sizeof t);
			stats_ago(last, (long)time(NULL), ago, sizeof ago);
			snprintf(r->caption, sizeof r->caption, T(S_GAMES_PLAYED), t);
			snprintf(la, sizeof la, T(S_STORAGE_LAST_PLAYED), ago);
			snprintf(r->caption + strlen(r->caption), sizeof r->caption - strlen(r->caption), " \xc2\xb7 %s", la);
		} else {
			snprintf(r->caption, sizeof r->caption, "%s", T(S_STORAGE_NEVER_PLAYED));
		}
		if (store_game_size(v, c->sys[v->page].folder, g, &sz) && sz.saves + sz.states) {
			store_bytes(sz.saves + sz.states, a, sizeof a);
			snprintf(part, sizeof part, T(S_STORAGE_SAVES_PART), a);
			snprintf(r->caption + strlen(r->caption), sizeof r->caption - strlen(r->caption), " \xc2\xb7 %s", part);
		}
		break;
	}
	default: break;
	}
}

/* The rest of a list's whole, what none of its rows holds, as a last row
 * when it is a megabyte or more */
static void store_rest(store_view *v, unsigned long long whole, unsigned long long owned)
{
	sp_row *r;

	if (whole <= owned || whole - owned < 1000000ull || !(r = store_add(v))) return;
	r->kind = SR_REST;
	r->name = T(S_STORAGE_REST);
	store_bytes(whole - owned, r->value, sizeof r->value);
	r->icon = SP_ICON_NONE;
}

/* The page's rows from the numbers as they are, in the list's order (X's),
 * the cursor kept on the row it was on */
static void store_rows(store_view *v)
{
	const st_card *c = &v->c;
	int was_kind = -1, was_index = -1, i, n = 0;
	st_item *it;

	if (v->nrows > 0 && v->pg.sel >= 0 && v->pg.sel < v->nrows) {
		was_kind = v->rows[v->pg.sel].kind;
		was_index = v->rows[v->pg.sel].index;
	}
	v->nrows = 0;
	v->cap_for = -1;
	v->sort = store_sort_mode(v);
	if (v->media >= 0) {
		/* A media folder's page: its albums, films or books, Music's menu
		 * tracks, and what none of them holds, so the rows come to the
		 * folder's whole */
		unsigned long long owned = 0, whole = store_media_bytes(c, v->media);
		bool bgm = v->media == STM_MUSIC && c->bgm > 0;

		free(v->med);
		v->nmed = v->fixture ? store_fixture_media(v->media, &v->med)
		                     : st_media_items((st_media_kind)v->media, &v->med);
		if ((v->nmed > 0 || bgm) && (it = malloc((size_t)(v->nmed + 1) * sizeof *it))) {
			for (i = 0; i < v->nmed; i++) {
				it[n++] = (st_item){ SR_MEDIA, i, v->med[i].bytes, true, v->med[i].name, 0 };
				owned += v->med[i].bytes;
			}
			if (bgm) {
				it[n++] = (st_item){ SR_BGM, 0, c->bgm, true, T(S_SYSMENU_MENU_MUSIC), 0 };
				owned += c->bgm;
			}
			st_sort_items(it, n, v->sort);
			for (i = 0; i < n; i++) {
				sp_row *r = store_add(v);

				if (!r) break;
				r->kind = it[i].kind;
				r->index = it[i].index;
				r->name = it[i].title;
				store_bytes(it[i].bytes, r->value, sizeof r->value);
				r->icon = SP_ICON_NONE;
			}
			free(it);
		}
		store_rest(v, whole, owned);
	} else if (v->page < 0 && v->card == STORE_SECOND) {
		/* The second card's tab: what it is for and Eject first, Games on
		 * Both Cards as a recommendation is, a rule, then what is on it by
		 * the list's order. A card not in or not read yet has none: the
		 * tab says what is so (store_page). */
		static const int MORE[] = { SR_VIDEOS, SR_MUSIC, SR_BOOKS, SR_OTHER };
		sp_row *r;

		if (!store_c2_in(v) || !c->measured) { v->pg.sel = 0; return; }
		if ((r = store_add(v))) {
			bool used = store_c2_used(v);

			r->kind = SR_C2_USE;
			snprintf(r->value, sizeof r->value, "%s", T(used ? S_MENU_ON_TITLE : S_MENU_OFF_TITLE));
			r->ink = !used;
			store_row_look(v, r);
		}
		if ((r = store_add(v))) {
			r->kind = SR_C2_EJECT;
			store_row_look(v, r);
		}
		if (c->both >= ST_REC_MIN && (r = store_add(v))) {
			r->kind = SR_C2_BOTH;
			store_bytes(c->both, r->value, sizeof r->value);
			store_row_look(v, r);
		}
		if (v->nrows > 0) v->rows[v->nrows - 1].rule_after = true;
		if (!(it = malloc((size_t)(c->nsys + 4) * sizeof *it))) return;
		for (i = 0; i < c->nsys; i++)
			if (store_sys_bytes(&c->sys[i])) {
				sp_row look;

				memset(&look, 0, sizeof look);
				look.kind = SR_SYSTEM;
				look.index = i;
				store_row_look(v, &look);
				it[n++] = (st_item){ SR_SYSTEM, i, store_sys_bytes(&c->sys[i]), true, look.name, 0 };
			}
		for (i = 0; i < (int)(sizeof MORE / sizeof MORE[0]); i++) {
			unsigned long long b = store_row_bytes(v, MORE[i], 0);
			sp_row look;

			if (!b) continue;
			memset(&look, 0, sizeof look);
			look.kind = MORE[i];
			store_row_look(v, &look);
			it[n++] = (st_item){ MORE[i], 0, b, true, look.name, 0 };
		}
		st_sort_items(it, n, v->sort);
		for (i = 0; i < n; i++) {
			if (!(r = store_add(v))) break;
			r->kind = it[i].kind;
			r->index = it[i].index;
			store_bytes(it[i].bytes, r->value, sizeof r->value);
			store_row_look(v, r);
		}
		free(it);
		/* Its folders that cannot be read, under what it holds whatever
		 * the order, after a rule: how many, their names in its caption
		 * (DESIGN.md 11.32) */
		if (c->unread_n > 0 || store_repair_offered(v)) {
			if (v->nrows > 0) v->rows[v->nrows - 1].rule_after = true;
		}
		if (c->unread_n > 0 && (r = store_add(v))) {
			r->kind = SR_C2_UNREAD;
			snprintf(r->value, sizeof r->value, TN(S_STORAGE_CARD2_UNREAD_COUNT, c->unread_n), c->unread_n);
			store_row_look(v, r);
		}
		/* Repair, after it, where the card is damaged: never a card that
		 * is sound, never the system card */
		if (store_repair_offered(v) && (r = store_add(v))) {
			r->kind = SR_C2_REPAIR;
			store_row_look(v, r);
		}
	} else if (v->page < 0) {
		int nr = 0;
		st_item recs[3];

		if (!c->measured) { v->pg.sel = 0; return; }
		/* The recommendations stay first, whatever the order */
		if (c->unused_art >= ST_REC_MIN) recs[nr++] = (st_item){ SR_ART, 0, c->unused_art, true, NULL, 0 };
		if (c->old_states >= ST_REC_MIN) recs[nr++] = (st_item){ SR_STATES, 0, c->old_states, true, NULL, 0 };
		/* The DS copies DSperate unpacked (src/dscache.h): a cache, given
		 * back at once and made again as each game starts */
		if (c->ds_copies >= ST_REC_MIN) recs[nr++] = (st_item){ SR_DSCOPIES, 0, c->ds_copies, true, NULL, 0 };
		/* The largest first, the order above between equals */
		for (i = 1; i < nr; i++)
			for (int j2 = i; j2 > 0 && recs[j2].bytes > recs[j2 - 1].bytes; j2--) {
				st_item t = recs[j2];

				recs[j2] = recs[j2 - 1];
				recs[j2 - 1] = t;
			}
		for (i = 0; i < nr; i++) {
			sp_row *r = store_add(v);

			if (!r) break;
			r->kind = recs[i].kind;
			store_bytes(recs[i].bytes, r->value, sizeof r->value);
			r->rule_after = i == nr - 1;
			store_row_look(v, r);
		}
		if (!(it = malloc((size_t)(c->nsys + 8) * sizeof *it))) return;
		for (i = 0; i < c->nsys; i++)
			if (store_sys_bytes(&c->sys[i])) {
				const system_cfg *sc = store_cfg(v, c->sys[i].folder);
				const char *name = sc ? sc->name : c->sys[i].folder;

				it[n++] = (st_item){ SR_SYSTEM, i, store_sys_bytes(&c->sys[i]), true, name,
				                     v->fixture ? store_fixture_last(name) : store_sys_last(v, c->sys[i].folder) };
			}
		{
			static const int MORE[] = { SR_VIDEOS, SR_MUSIC, SR_BOOKS, SR_BIOS, SR_ZYPEROS, SR_OTHER };

			for (i = 0; i < (int)(sizeof MORE / sizeof MORE[0]); i++) {
				unsigned long long b = store_row_bytes(v, MORE[i], 0);
				sp_row look;

				if (!b) continue;
				memset(&look, 0, sizeof look);
				look.kind = MORE[i];
				store_row_look(v, &look);
				it[n++] = (st_item){ MORE[i], 0, b, true, look.name, 0 };
			}
		}
		st_sort_items(it, n, v->sort);
		for (i = 0; i < n; i++) {
			sp_row *r = store_add(v);

			if (!r) break;
			r->kind = it[i].kind;
			r->index = it[i].index;
			store_bytes(it[i].bytes, r->value, sizeof r->value);
			store_row_look(v, r);
		}
		free(it);
	} else {
		const st_sys *s = &c->sys[v->page];
		int sh = store_shelf(v->a, s->folder), cnt = sh >= 0 ? sys_games(&v->a->view[sh])->count : 0;

		if (s->snaps) {
			sp_row *r = store_add(v);

			if (r) {
				r->kind = SR_SNAPS;
				store_bytes(s->snaps, r->value, sizeof r->value);
				r->rule_after = cnt > 0;
				store_row_look(v, r);
			}
		}
		/* On the Ports shelf, its folders no script names too: a port whose
		 * script is gone, by its port.json's name, or a folder of nothing's */
		bool ports = v->sys.ports && !strcmp(s->folder, v->sys.ports);
		unsigned long long owned = 0, whole = store_sys_bytes(s);
		bool all_sized = true;

		v->norph = ports && !v->fixture ? st_orphans(v->orph, ST_ORPHANS) : 0;
		if ((cnt > 0 || v->norph > 0) && (it = malloc((size_t)(cnt + v->norph) * sizeof *it))) {
			for (i = 0; i < cnt; i++) {
				const game_entry *g = &sys_games(&v->a->view[sh])->items[i];
				st_game_size sz;
				bool ok = store_game_size(v, s->folder, g, &sz);
				long secs = 0, last = 0;

				/* Read only for the order that needs it: a lookup walks the
				 * play-time rows (src/sort.h) */
				if (v->sort == ST_SORT_LAST) {
					if (v->fixture) last = store_fixture_last(g->title);
					else stats_lookup(v->a->sys.systems[sh].tag, g->file, &secs, &last);
				}
				it[n++] = (st_item){ SR_GAME, i, ok ? sz.bytes : 0, ok, g->title, last };
				if (ok) owned += sz.bytes;
				else all_sized = false;
			}
			for (i = 0; i < v->norph; i++) {
				it[n++] = (st_item){ SR_ORPHAN, i, v->orph[i].bytes, true,
				                     v->orph[i].title[0] ? v->orph[i].title : v->orph[i].folder, 0 };
				owned += v->orph[i].bytes;
			}
			st_sort_items(it, n, v->sort);
			for (i = 0; i < n; i++) {
				sp_row *r = store_add(v);

				if (!r) break;
				r->kind = it[i].kind;
				r->index = it[i].index;
				r->name = it[i].kind == SR_GAME ? sys_games(&v->a->view[sh])->items[it[i].index].title : it[i].title;
				if (it[i].sized) store_bytes(it[i].bytes, r->value, sizeof r->value);
				r->icon = SP_ICON_NONE;
			}
			free(it);
		}
		/* What none of those owns - art of games gone, a loose file, a set
		 * two games share - so the rows come to the system's whole */
		if (all_sized) store_rest(v, whole, owned);
	}
	/* Back on the row it was on, or the nearest */
	if (v->pg.sel >= v->nrows) v->pg.sel = v->nrows ? v->nrows - 1 : 0;
	if (was_kind >= 0)
		for (i = 0; i < v->nrows; i++)
			if (v->rows[i].kind == was_kind && v->rows[i].index == was_index) { v->pg.sel = i; break; }
	if (v->pg.sel < 0) v->pg.sel = 0;
}

static void store_part(sp_page *p, unsigned long long bytes, SDL_Color c, const char *name,
                       const char *value, bool stripes)
{
	sp_part *pt;

	if (p->nparts >= SP_PARTS) return;
	pt = &p->part[p->nparts++];
	pt->bytes = bytes;
	pt->col = c;
	pt->stripes = stripes;
	pt->name = name;
	snprintf(pt->value, sizeof pt->value, "%s", value ? value : "");
}

/* A media page's name, its heading and its questions' */
static const char *store_media_name(int kind)
{
	return T(kind == STM_MUSIC ? S_STORAGE_MUSIC : kind == STM_VIDEOS ? S_STORAGE_VIDEOS : S_STORAGE_BOOKS);
}

/* The second card's tab: what is so when there is nothing to measure, else
 * its numbers as the system card's, its bar of games, art, media and Other */
static void store_page_second(store_view *v, sp_page *p)
{
	static const char *const KEYS[2] = { "B", "L1" };
	static const char *words[2];
	const ds_theme *th = theme();
	const st_card *c = &v->c;
	char sz[24];

	if (!store_c2_in(v)) {
		static char line[96];
		const char *slot = plat_slot2_name();

		switch (v->cs.state) {
		case CARD2_EJECTED:
			p->blank_mark = UI_GLYPH_CARD_OUT;
			p->blank = T(S_STORAGE_CARD2_EJECTED);
			p->blank_sub = T(S_STORAGE_CARD2_EJECTED_SUB);
			break;
		case CARD2_READING:
			p->blank_mark = UI_GLYPH_CARD;
			p->blank = T(S_STORAGE_CARD2_READING);
			p->blank_sub = T(S_STORAGE_CARD2_READING_SUB);
			break;
		case CARD2_CHECKING:
			p->blank_mark = UI_GLYPH_CARD;
			p->blank = T(S_STORAGE_CARD2_CHECKING);
			p->blank_sub = T(S_STORAGE_CARD2_CHECKING_SUB);
			break;
		case CARD2_UNREADABLE:
		case CARD2_FAILED:
			p->blank_mark = UI_GLYPH_CARD;
			p->blank = T(S_STORAGE_CARD2_UNREADABLE);
			p->blank_sub = T(S_STORAGE_CARD2_UNREADABLE_SUB);
			break;
		case CARD2_HELD:
			p->blank_mark = UI_GLYPH_CARD;
			p->blank = T(S_STORAGE_CARD2_HELD);
			p->blank_sub = T(S_STORAGE_CARD2_HELD_SUB);
			break;
		case CARD2_REPAIRING:
			/* under Repair's own message, or opened while it runs */
			p->blank_mark = UI_GLYPH_CARD;
			p->blank = T(S_STORAGE_CARD2_REPAIRING);
			break;
		default:
			snprintf(line, sizeof line, T(S_STORAGE_CARD2_NONE), slot);
			p->blank_mark = UI_GLYPH_CARD_OUT;
			p->blank = line;
			p->blank_sub = T(S_STORAGE_CARD2_NONE_SUB);
			break;
		}
		words[0] = T(S_UPDATE_BACK);
		words[1] = card2_card_name(0);
		p->foot_keys = KEYS;
		p->foot_words = words;
		p->nfoot = 2;
		p->nrows = 0;
		return;
	}
	if (c->total) {
		snprintf(sz, sizeof sz, "%llu", st_nominal(c->total) / 1000000000ull);
		snprintf(p->heading_right, sizeof p->heading_right, T(S_SYSMENU_SIZE_GB), sz);
	}
	if (!c->measured && !c->walking) {
		p->nrows = 0;
		p->used_fmt = NULL;
		return;
	}
	{
		unsigned long long used = c->total > c->free ? c->total - c->free : 0;

		p->used_fmt = T(S_STORAGE_USED);
		store_bytes(used, p->used, sizeof p->used);
		store_bytes(c->free, sz, sizeof sz);
		snprintf(p->right, sizeof p->right, T(S_STORAGE_FREE), sz);
		p->whole = c->total;
	}
	/* Its parts, those it has: no saves (the system card's), no ZyperOS */
	if (c->cat[STC_GAMES]) store_part(p, c->cat[STC_GAMES], ui_col(th->store_games, 255), T(S_STORAGE_CAT_GAMES), NULL, false);
	if (c->cat[STC_ART]) store_part(p, c->cat[STC_ART], ui_col(th->store_art, 255), T(S_STORAGE_CAT_ART), NULL, false);
	if (c->cat[STC_MEDIA]) store_part(p, c->cat[STC_MEDIA], ui_col(th->text_soft, 255), T(S_STORAGE_CAT_MEDIA), NULL, false);
	if (c->measured) {
		store_part(p, c->cat[STC_OTHER], ui_col(th->text_dim, 255), T(S_STORAGE_CAT_OTHER), NULL, false);
	} else {
		store_part(p, c->cat[STC_OTHER], ui_col(th->text_dim, 255), T(S_STORAGE_MEASURING_PART), NULL, true);
		p->measuring = true;
		p->measure_line = T(S_STORAGE_MEASURING);
		p->note = T(S_STORAGE_FIRST_NOTE);
	}
	if (p->nrows > 0 && !p->measuring) p->sort_label = store_sort_label(v->sort);
	if (p->nrows > 0 && v->cap_for != p->sel) {
		store_caption(v, &v->rows[p->sel]);
		v->cap_for = p->sel;
	}
}

/* The page's words and bar from the numbers */
static void store_page(store_view *v)
{
	const ds_theme *th = theme();
	const st_card *c = &v->c;
	sp_page *p = &v->pg;
	char sz[24];
	int sel = p->sel;
	sp_row *rows = v->rows;

	memset(p, 0, sizeof *p);
	p->sel = sel;
	p->rows = rows;
	p->nrows = v->nrows;
	/* A card's page on a handheld with two slots: the tab row in place of
	 * the heading (a system's or a media folder's page keeps its own) */
	if (v->two && v->page < 0 && v->media < 0) {
		p->tabs = &v->tabs;
		p->tabs_p = ds_tabs_p(&v->tabs, anim_now());
	}
	if (v->card == STORE_SECOND && v->page < 0 && v->media < 0) {
		store_page_second(v, p);
		return;
	}
	if (v->media >= 0) {
		static const char *const KEY[STM_KINDS] = { STORE_ART_MUSIC, STORE_ART_VIDEOS, STORE_ART_BOOKS };
		sp_row look;
		unsigned long long whole = store_media_bytes(c, v->media);
		char val[24];

		memset(&look, 0, sizeof look);
		look.kind = v->media == STM_MUSIC ? SR_MUSIC : v->media == STM_VIDEOS ? SR_VIDEOS : SR_BOOKS;
		store_row_look(v, &look);
		p->heading = look.name;
		p->head_tex = store_tex(v, KEY[v->media]);
		p->used_fmt = "%s";
		store_bytes(whole, p->used, sizeof p->used);
		look.caption[0] = '\0';
		store_caption(v, &look);
		snprintf(p->right, sizeof p->right, "%s", look.caption);
		/* Its share of the whole card */
		p->whole = c->total;
		store_bytes(whole, val, sizeof val);
		store_part(p, whole, ui_col(th->text_soft, 255), look.name, val, false);
		if (p->nrows > 0) p->sort_label = store_sort_label(v->sort);
		if (p->nrows > 0 && v->cap_for != p->sel) {
			store_caption(v, &v->rows[p->sel]);
			v->cap_for = p->sel;
		}
		return;
	}
	if (v->page < 0 && !c->measured && !c->walking) {
		/* The few frames before the walk's first word: the heading alone,
		 * never a flash of the first walk's page on a card with a cache */
		p->heading = T(S_STORAGE_TITLE);
		p->nrows = 0;
		p->used_fmt = NULL;
		return;
	}
	if (v->page < 0) {
		unsigned long long used = c->total > c->free ? c->total - c->free : 0;

		p->heading = T(S_STORAGE_TITLE);
		if (c->total) {
			snprintf(sz, sizeof sz, "%llu", st_nominal(c->total) / 1000000000ull);
			snprintf(p->heading_right, sizeof p->heading_right, T(S_SYSMENU_SIZE_GB), sz);
		}
		p->used_fmt = T(S_STORAGE_USED);
		store_bytes(used, p->used, sizeof p->used);
		store_bytes(c->free, sz, sizeof sz);
		snprintf(p->right, sizeof p->right, T(S_STORAGE_FREE), sz);
		p->whole = c->total;
		store_part(p, c->cat[STC_GAMES], ui_col(th->store_games, 255), T(S_STORAGE_CAT_GAMES), NULL, false);
		store_part(p, c->cat[STC_SAVES], ui_col(th->store_saves, 255), T(S_STORAGE_CAT_SAVES), NULL, false);
		store_part(p, c->cat[STC_ART], ui_col(th->store_art, 255), T(S_STORAGE_CAT_ART), NULL, false);
		store_part(p, c->cat[STC_MEDIA], ui_col(th->text_soft, 255), T(S_STORAGE_CAT_MEDIA), NULL, false);
		store_part(p, c->cat[STC_ZYPEROS], ui_col(th->accent_ink, 255), T(S_STORAGE_CAT_ZYPEROS), NULL, false);
		if (c->measured) {
			store_part(p, c->cat[STC_OTHER], ui_col(th->text_dim, 255), T(S_STORAGE_CAT_OTHER), NULL, false);
		} else {
			int k;

			/* The first walk: what it has not reached yet is striped, and a
			 * part with nothing yet is not in the legend */
			for (k = 0; k < p->nparts; k++) if (!p->part[k].bytes) p->part[k].name = NULL;
			store_part(p, c->cat[STC_OTHER], ui_col(th->text_dim, 255), T(S_STORAGE_MEASURING_PART), NULL, true);
			p->measuring = true;
			p->measure_line = T(S_STORAGE_MEASURING);
			if (c->at[0]) {
				const system_cfg *s = store_cfg(v, c->at);

				snprintf(p->measure_at, sizeof p->measure_at, T(S_STORAGE_PROGRESS),
				         s ? s->name : c->at, c->at_done, c->at_total);
			}
			p->note = T(S_STORAGE_FIRST_NOTE);
		}
	} else {
		const st_sys *s = &c->sys[v->page];
		const system_cfg *cf = store_cfg(v, s->folder);
		int n = store_count(v, v->page);
		char g[24], sv[24], ar[24];

		p->heading = cf ? cf->name : s->folder;
		p->head_tex = cf ? store_tex(v, home_art_key(cf->tag)) : NULL;
		p->used_fmt = "%s";
		store_bytes(store_sys_bytes(s), p->used, sizeof p->used);
		snprintf(p->right, sizeof p->right, TN(S_SHELF_GAMES, n), n);
		p->whole = store_sys_bytes(s);
		store_bytes(s->games, g, sizeof g);
		store_bytes(s->saves + s->states, sv, sizeof sv);
		store_bytes(s->covers + s->snaps, ar, sizeof ar);
		store_part(p, s->games, ui_col(th->store_games, 255), T(S_STORAGE_CAT_GAMES), g, false);
		store_part(p, s->saves + s->states, ui_col(th->store_saves, 255), T(S_STORAGE_CAT_SAVES), sv, false);
		store_part(p, s->covers + s->snaps, ui_col(th->store_art, 255), T(S_STORAGE_CAT_ART), ar, false);
	}
	if (p->nrows > 0 && !p->measuring) p->sort_label = store_sort_label(v->sort);
	if (p->nrows > 0 && v->cap_for != p->sel) {
		store_caption(v, &v->rows[p->sel]);
		v->cap_for = p->sel;
	}
}

/* Zyper for the page: his face on ZyperOS's row (tongue out), and over the
 * first walk with his head cocked and his shadow on Beard (tongue in) */
void store_zyper(SDL_Renderer *r, float cx, float cy, float h, float tilt, bool shadow)
{
	if (shadow) zyper_shadow_draw(r, cx, cy, h, tilt, 1.0f);
	draw_zyper(r, cx, cy, h, tilt, shadow ? 0.0f : 1.0f, 0.0f, 255);
}

static void store_draw(app *a, store_view *v)
{
	draw_background(a);
	store_page(v);
	v->pg.zyper = store_zyper;
	v->pg.every = in_held_every(&a->in);
	sp_draw(a->r, &v->pg, &v->m, anim_now());
	/* Eject asked, until cardslot answers in its state file: the page
	 * stands under "Ejecting...", as under a recommendation's "Deleting..." */
	if (v->ejecting) {
		menu_row row = { T(S_STORAGE_CARD2_EJECTING), NULL, false };

		ui_scrim(a->r, 0);
		menu_message(a, T(S_STORAGE_CARD2_EJECT), row, MENU_ZYPEROS);
	} else if (v->repairing) {
		/* ...and Repair's, until the card is read again after it */
		menu_row row = { T(S_STORAGE_CARD2_REPAIRING), NULL, false };

		ui_scrim(a->r, 0);
		menu_message(a, T(S_STORAGE_CARD2_REPAIR), row, MENU_ZYPEROS);
	}
	ds_pop_draw(a->r, plat_now_ms());
}

static void store_base(app *a, void *ctx)
{
	store_draw(a, ctx);
}


/* After a delete: the shelves may have changed, so the walk is told again */
static void store_after(store_view *v)
{
	store_request(v);
	store_refresh(v);
}

static void store_said(app *a, const char *heading, unsigned long long bytes, str_id fmt)
{
	char sz[24], said[96];

	sys_menu_bytes(bytes, sz, sizeof sz);
	snprintf(said, sizeof said, T(fmt), sz);
	result_message(a, heading, said);
}

/* Eject: everything of the launcher's that has the second card open lets go
 * of it (the library's read, this page's walk, the Web Portal:
 * card2_on_let_go), then cardslot is asked. Its answer comes in its state
 * file, which the page follows (card2_follow): "ejected", or "refused eject
 * busy" when a program still has a file open on it. */
static void store_eject(store_view *v)
{
	card2_let_go();
	if (!card2_request("eject")) {
		/* Nothing reads cardslot's FIFO: nothing is asked, nothing waits */
		fprintf(stderr, "storage: eject: cardslot did not take the request\n");
		uisound_play(DS_SOUND_DENY);
		store_refresh(v);
		return;
	}
	uisound_play(DS_SOUND_BACK);
	v->ejecting = true;
	v->eject_seq = v->cs.seq;
	fprintf(stderr, "storage: eject asked (state seq %lu)\n", v->eject_seq);
}

/* Repair: everything that has the card open lets go of it, as for Eject,
 * then cardslot is asked; it unmounts the card, repairs its filesystem
 * (fsck), checks what is left and mounts it again, and says so in its state
 * file: "repairing", then "mounted" with the repair's statuses, or "refused
 * repair busy" when a program still has a file open on it. A start never
 * repairs a card: only this, asked. */
static void store_repair(store_view *v)
{
	card2_let_go();
	if (!card2_request("repair")) {
		fprintf(stderr, "storage: repair: cardslot did not take the request\n");
		uisound_play(DS_SOUND_DENY);
		store_refresh(v);
		return;
	}
	v->repairing = true;
	v->repair_back = false;
	v->repair_seq = v->cs.seq;
	fprintf(stderr, "storage: repair asked (state seq %lu)\n", v->repair_seq);
}

/* The repair's answer, once the page has read the card again: every folder
 * read and nothing wrong left; or what is still damaged, with how many
 * folders still cannot be read */
static void store_repaired(store_view *v)
{
	char said[256];
	int n = v->c.unread_n;

	fprintf(stderr, "storage: repaired (status %d, left %d), %d folders cannot be read\n", v->cs.repaired,
	        v->cs.left, n);
	if (n > 0) snprintf(said, sizeof said, TN(S_STORAGE_CARD2_REPAIRED_UNREAD, n), n);
	else snprintf(said, sizeof said, "%s", T(v->cs.left == 0 ? S_STORAGE_CARD2_REPAIRED : S_STORAGE_CARD2_REPAIRED_SOME));
	result_message(v->a, T(S_STORAGE_CARD2_REPAIR), said);
}

/* A on the second card's tab */
static void store_act_second(store_view *v, sp_row *r)
{
	app *a = v->a;
	char q[640], sz[24];

	switch (r->kind) {
	case SR_C2_USE: {
		bool on = !store_c2_used(v);

		/* A switch: A turns it, heard as a move; the library joins or
		 * drops its games when it sees the answer move
		 * (card2_use_changes) */
		if (v->fixture) {
			v->fix_use = on;
		} else if (!card2_use_set(db_dev(), v->cs.serial, on)) {
			uisound_play(DS_SOUND_DENY);
			break;
		}
		uisound_play(DS_SOUND_MOVE);
		ds_pop_say(UI_GLYPH_CARD, T(on ? S_STORAGE_CARD2_JOINED : S_STORAGE_CARD2_LEFT), plat_now_ms());
		store_rows(v);
		break;
	}
	case SR_C2_EJECT:
		store_eject(v);
		break;
	case SR_C2_BOTH: {
		unsigned long long b;
		int games;

		uisound_play(DS_SOUND_ACCEPT);
		store_bytes(v->c.both, sz, sizeof sz);
		cq_text(CQ_STORE_BOTH, q, sizeof q, v->c.both_games, sz);
		if (!confirm_ask(a, CQ_STORE_BOTH, q)) break;
		st2_stop();
		wait_panel(a, T(S_STORAGE_CARD2_BOTH), T(S_GAMEMENU_DELETING));
		wdog_hold("Storage");            /* games' files deleted (wdog.h) */
		b = st2_delete_both(&v->paths2, &v->cfg, &games);
		wdog_release();
		fprintf(stderr, "storage: games on both cards: %d copies, %llu bytes\n", games, b);
		/* The library's listing of the card read again on the shelf's next
		 * pass: its copies are gone from it (the shelves showed the system
		 * card's, which stay) */
		if (games) card2_shelf_reread();
		store_said(a, T(S_STORAGE_CARD2_BOTH), b, S_GAMEMENU_DELETED);
		store_refresh(v);
		break;
	}
	case SR_C2_REPAIR:
		/* Asked as Delete Game is, Cancel first: a few damaged files may
		 * be cut */
		uisound_play(DS_SOUND_ACCEPT);
		cq_text(CQ_STORE_REPAIR, q, sizeof q);
		if (!confirm_ask(a, CQ_STORE_REPAIR, q)) break;
		store_repair(v);
		break;
	case SR_C2_UNREAD:
		/* Nothing here reads them: deny, and why */
		uisound_play(DS_SOUND_DENY);
		ds_pop_say(UI_GLYPH_CARD, T(S_STORAGE_CARD2_UNREAD_WHY), plat_now_ms());
		break;
	default:
		/* The second card's systems and folders are only read here: its
		 * games are Delete Game's, from their details */
		uisound_play(DS_SOUND_DENY);
		break;
	}
}

/* A on the focused row */
static void store_act(store_view *v)
{
	app *a = v->a;
	sp_row *r;
	char q[640], sz[24];

	if (v->nrows <= 0) { uisound_play(DS_SOUND_DENY); return; }
	r = &v->rows[v->pg.sel];
	if (v->card == STORE_SECOND && v->page < 0) {
		store_act_second(v, r);
		return;
	}
	switch (r->kind) {
	case SR_SYSTEM:
		uisound_play(DS_SOUND_ACCEPT);
		v->main_sel = v->pg.sel;
		v->page = r->index;
		v->pg.sel = 0;
		memset(&v->m, 0, sizeof v->m);
		v->nrows = 0;
		store_rows(v);
		break;
	case SR_ART: {
		unsigned long long b;
		int files;

		uisound_play(DS_SOUND_ACCEPT);
		store_bytes(v->c.unused_art, sz, sizeof sz);
		cq_text(CQ_STORE_UNUSED_ART, q, sizeof q, sz);
		if (!confirm_ask(a, CQ_STORE_UNUSED_ART, q)) break;
		st_stop();
		wait_panel(a, T(S_STORAGE_UNUSED_ART), T(S_GAMEMENU_DELETING));
		wdog_hold("Storage");            /* a whole folder deleted (wdog.h) */
		b = st_delete_unused_art(&v->paths, &v->sys, v->games, v->ngames, &files);
		wdog_release();
		fprintf(stderr, "storage: unused art: %d files, %llu bytes\n", files, b);
		store_said(a, T(S_STORAGE_UNUSED_ART), b, S_GAMEMENU_DELETED);
		store_after(v);
		break;
	}
	case SR_STATES: {
		unsigned long long b;
		int games;

		uisound_play(DS_SOUND_ACCEPT);
		store_bytes(v->c.old_states, sz, sizeof sz);
		cq_text(CQ_STORE_OLD_STATES, q, sizeof q, v->c.old_state_games, sz);
		if (!confirm_ask(a, CQ_STORE_OLD_STATES, q)) break;
		st_stop();
		wait_panel(a, T(S_STORAGE_OLD_STATES), T(S_GAMEMENU_DELETING));
		wdog_hold("Storage");            /* a whole folder deleted (wdog.h) */
		b = st_delete_old_states(&v->paths, &v->sys, v->games, v->ngames, (long)time(NULL), &games);
		wdog_release();
		fprintf(stderr, "storage: old states: %d games, %llu bytes\n", games, b);
		store_said(a, T(S_STORAGE_OLD_STATES), b, S_GAMEMENU_DELETED);
		store_after(v);
		break;
	}
	case SR_DSCOPIES: {
		unsigned long long b;
		int files;

		uisound_play(DS_SOUND_ACCEPT);
		store_bytes(v->c.ds_copies, sz, sizeof sz);
		cq_text(CQ_STORE_DS_COPIES, q, sizeof q, sz);
		if (!confirm_ask(a, CQ_STORE_DS_COPIES, q)) break;
		st_stop();
		wait_panel(a, T(S_STORAGE_DS_COPIES), T(S_GAMEMENU_DELETING));
		b = st_delete_ds_copies(&v->paths, &v->sys, &files);
		fprintf(stderr, "storage: unpacked DS games: %d copies, %llu bytes\n", files, b);
		store_said(a, T(S_STORAGE_DS_COPIES), b, S_GAMEMENU_DELETED);
		store_after(v);
		break;
	}
	case SR_SNAPS: {
		const char *folder = v->c.sys[v->page].folder;
		const system_cfg *sc = store_cfg(v, folder);
		unsigned long long b;

		uisound_play(DS_SOUND_ACCEPT);
		store_bytes(v->c.sys[v->page].snaps, sz, sizeof sz);
		/* This system's, not every one's: Downloads' own question for it */
		cq_text(CQ_STORE_SYS_SNAPS, q, sizeof q, sc ? sc->name : folder, sz);
		if (!confirm_ask(a, CQ_STORE_SYS_SNAPS, q)) break;
		st_stop();
		snap_off();
		wdog_hold("Storage");            /* a whole folder deleted (wdog.h) */
		b = snaps_delete(P_ROMS, folder);
		wdog_release();
		store_said(a, T(S_STORAGE_DELETE_SNAPS), b, S_SNAPS_GIVEN_BACK);
		store_after(v);
		break;
	}
	case SR_MUSIC:
	case SR_VIDEOS:
	case SR_BOOKS:
		/* Its page: what it holds, by size (2026-11-08: videos and
		 * songs can be looked through in Storage too) */
		uisound_play(DS_SOUND_ACCEPT);
		v->main_sel = v->pg.sel;
		v->media = r->kind == SR_MUSIC ? STM_MUSIC : r->kind == SR_VIDEOS ? STM_VIDEOS : STM_BOOKS;
		v->pg.sel = 0;
		memset(&v->m, 0, sizeof v->m);
		v->nrows = 0;
		store_rows(v);
		break;
	case SR_MEDIA: {
		const st_media *m = r->index < v->nmed ? &v->med[r->index] : NULL;
		char rel[2 * ST_FOLDER + 2], abs[CFG_STR * 4];
		int kind = v->media;
		const char *head = store_media_name(kind);
		unsigned long long b;

		/* As Delete Game asks, under the page's name: an album is no game */
		if (!m) { uisound_play(DS_SOUND_DENY); break; }
		uisound_play(DS_SOUND_ACCEPT);
		snprintf(rel, sizeof rel, "%s", m->rel);
		store_bytes(m->bytes, sz, sizeof sz);
		cq_text(m->folder ? CQ_STORE_MEDIA_FOLDER : CQ_STORE_MEDIA_FILE, q, sizeof q, m->name, sz);
		if (!confirm_ask(a, m->folder ? CQ_STORE_MEDIA_FOLDER : CQ_STORE_MEDIA_FILE, q)) break;
		st_stop();
		wait_panel(a, head, T(S_GAMEMENU_DELETING));
		/* MP4 lets go of it first, if it plays or holds it (File Transfer's
		 * rule), and its shelf is read again after */
		snprintf(abs, sizeof abs, "%s/%s/%s", P_CARD, st_media_root((st_media_kind)kind), rel);
		mp4_before_delete(abs);
		wdog_hold("Storage");            /* a whole folder deleted (wdog.h) */
		b = st_delete_media(&v->paths, (st_media_kind)kind, rel);
		wdog_release();
		fprintf(stderr, "storage: media %s: %llu bytes\n", rel, b);
		if (b) {
			rescan_all(a);
			store_said(a, head, b, S_GAMEMENU_DELETED);
		} else {
			result_message(a, head, T(S_GAMEMENU_DELETE_FAILED));
		}
		store_after(v);
		break;
	}
	case SR_ORPHAN: {
		const st_orphan *o = r->index < v->norph ? &v->orph[r->index] : NULL;
		char folder[ST_FOLDER];
		unsigned long long b;

		if (!o) { uisound_play(DS_SOUND_DENY); break; }
		uisound_play(DS_SOUND_ACCEPT);
		snprintf(folder, sizeof folder, "%s", o->folder);
		store_bytes(o->bytes, sz, sizeof sz);
		cq_text(CQ_STORE_ORPHAN_PORT, q, sizeof q, o->title[0] ? o->title : o->folder, sz);
		if (!confirm_ask(a, CQ_STORE_ORPHAN_PORT, q)) break;
		st_stop();
		wait_panel(a, T(S_GAMEMENU_DELETE), T(S_GAMEMENU_DELETING));
		wdog_hold("Storage");            /* a whole folder deleted (wdog.h) */
		b = st_delete_port_folder(&v->paths, &v->sys, v->games, v->ngames, folder);
		wdog_release();
		fprintf(stderr, "storage: port folder %s: %llu bytes\n", folder, b);
		if (b) store_said(a, T(S_GAMEMENU_DELETE), b, S_GAMEMENU_DELETED);
		else result_message(a, T(S_GAMEMENU_DELETE), T(S_GAMEMENU_DELETE_FAILED));
		store_after(v);
		break;
	}
	case SR_GAME: {
		int sh = store_shelf(a, v->c.sys[v->page].folder);
		char said[256];

		if (sh < 0 || r->index >= sys_games(&a->view[sh])->count) { uisound_play(DS_SOUND_DENY); break; }
		uisound_play(DS_SOUND_ACCEPT);
		/* Nothing may make a plan while the walk makes its own (gamedel.c's
		 * buffers are its own) */
		st_stop();
		game_delete(a, sh, &sys_games(&a->view[sh])->items[r->index], said, sizeof said);
		if (said[0] && a->running) result_message(a, T(S_GAMEMENU_DELETE), said);
		store_after(v);
		break;
	}
	default:
		/* A folder that is only read here: Videos, Music, BIOS... */
		uisound_play(DS_SOUND_DENY);
		break;
	}
}

#ifdef ZYPEROS_DESK
/* tools/desk's `state`, as a menu says its own: the tab on (or the page's
 * heading), the row under the cursor or, with none, what the tab says, and
 * "Ejecting..." while Eject waits for cardslot (tools/storage-walk-check.py) */
static void store_desk_note(const store_view *v)
{
	const char *screen = v->pg.tabs ? v->tabs.name(v->tabs.at) : v->pg.heading ? v->pg.heading : "";
	const char *focus = v->ejecting ? T(S_STORAGE_CARD2_EJECTING)
	                  : v->repairing ? T(S_STORAGE_CARD2_REPAIRING)
	                  : v->nrows > 0 && v->rows[v->pg.sel].name ? v->rows[v->pg.sel].name
	                  : v->pg.blank ? v->pg.blank : "";

	desk_note_focus(screen, store_waiting(v) ? -1 : v->pg.sel, focus);
}
#endif

/* The tabs' names: the cards' (res/strings/card2.txt) */
static const char *store_tab_name(int i)
{
	return card2_card_name(i);
}

static void store_open(store_view *v, app *a)
{
	char path[CFG_STR * 2];

	memset(v, 0, sizeof *v);
	v->a = a;
	v->page = -1;
	v->media = -1;
	v->cap_for = -1;
	snprintf(path, sizeof path, "%s/systems.cfg", P_ROOT);
	v->cfg_ok = cfg_load_systems(path, &v->cfg);
	if (v->cfg_ok) shelf_folders_apply(&v->cfg);
	/* A tab for each card where the handheld has a second slot and its
	 * system reads it, whatever is in it (2026-12-10: the second tab
	 * ALWAYS, "No card in TF2" when the slot is empty); one slot, or an
	 * older system under a newer ZyperOS folder, the page as it was */
	v->two = store_offered();
	v->tabs = (ds_tabs){ .count = 2, .name = store_tab_name, .ends = true };
	v->card = STORE_SYSTEM;
	if (v->two) {
		card2_follow();
		v->cs = *card2_now();
		v->cs_gen = card2_gen();
	}
}

/* cardslot's state moved (card2_follow): Eject's answer, or the card put
 * in, pulled out, read or checked. The tab follows it; the library's
 * reaction is its own, when the home comes back (card2_gen). */
static void store_card_moved(store_view *v)
{
	app *a = v->a;
	bool was_in = v->cs.state == CARD2_MOUNTED;
	char was_serial[sizeof v->cs.serial];

	snprintf(was_serial, sizeof was_serial, "%s", v->cs.serial);
	v->cs = *card2_now();
	v->cs_gen = card2_gen();
	fprintf(stderr, "storage: second card %s%s%s\n", v->cs.state == CARD2_MOUNTED ? "in" : "not in",
	        v->cs.refused[0] ? ", refused " : "", v->cs.refused);
	if (v->ejecting) {
		if (v->cs.state == CARD2_EJECTED) {
			v->ejecting = false;
			ds_pop_say(UI_GLYPH_CARD_OUT, T(S_STORAGE_CARD2_EJECTED), plat_now_ms());
		} else if (v->cs.state != CARD2_MOUNTED) {
			/* pulled out, or read again, before the answer */
			v->ejecting = false;
		} else if (v->cs.seq != v->eject_seq && !strncmp(v->cs.refused, "eject", 5)) {
			/* refused: said, and the page as it was, the cursor on Eject */
			v->ejecting = false;
			result_message(a, T(S_STORAGE_CARD2_EJECT), T(S_STORAGE_CARD2_BUSY));
			if (v->card == STORE_SECOND) store_refresh(v);
			return;
		}
	}
	if (v->repairing && !v->repair_back) {
		bool answered = v->cs.seq != v->repair_seq;

		/* cardslot at it: the page stays as it was under "Repairing...",
		 * its rows and the cursor on Repair */
		if (v->cs.state == CARD2_REPAIRING) return;

		if (v->cs.state == CARD2_MOUNTED && answered && !strncmp(v->cs.refused, "repair", 6)) {
			/* refused: said, and the page as it was, the cursor on Repair */
			v->repairing = false;
			result_message(a, T(S_STORAGE_CARD2_REPAIR),
			               T(strstr(v->cs.refused, "busy") ? S_STORAGE_CARD2_REPAIR_BUSY
			                                               : S_STORAGE_CARD2_REPAIR_REFUSED));
			if (v->card == STORE_SECOND) store_refresh(v);
			return;
		}
		if (v->cs.state == CARD2_MOUNTED && answered && v->cs.repaired >= 0) {
			/* mounted again after it: the page reads the card (below), and
			 * its answer comes when that walk ends */
			v->repair_back = true;
			v->repair_walks = st2_walks();
		} else if (v->cs.state != CARD2_MOUNTED && v->cs.state != CARD2_REPAIRING) {
			/* pulled out, or not mounted again: its tab says what is so */
			v->repairing = false;
		}
	}
	if (v->card != STORE_SECOND || v->page >= 0 || v->media >= 0) return;
	/* Its tab shows another card, or none: its rows again from the top.
	 * Not the same card through its repair: the cursor stays on Repair */
	if ((was_in != (v->cs.state == CARD2_MOUNTED) && !v->repairing) || strcmp(was_serial, v->cs.serial)) {
		v->pg.sel = 0;
		memset(&v->m, 0, sizeof v->m);
	}
	v->nrows = 0;
	v->stale = true;
	store_refresh(v);
}

/* L1 or R1 on a card's page: the other card's tab, with move's sound and
 * the list sliding in; at an end, edge. Only the tab on is walked. */
static void store_turn(store_view *v, int dir)
{
	if (!ds_tabs_turn(&v->tabs, dir, anim_now())) {
		uisound_play(DS_SOUND_EDGE);
		return;
	}
	uisound_play(DS_SOUND_MOVE);
	v->card = v->tabs.at;
	v->pg.sel = 0;
	memset(&v->m, 0, sizeof v->m);
	v->nrows = 0;
	v->stale = true;
	if (v->card == STORE_SECOND) st_stop();
	else st2_stop();
	store_refresh(v);
	/* The new card's numbers at once, so the turn's first frame shows no
	 * number of the card it left */
	if (v->card == STORE_SECOND) st2_snapshot(&v->c);
	else st_snapshot(&v->c);
	v->gen = v->c.gen;
	v->stale = false;
	store_rows(v);
}

static void store_close(store_view *v)
{
	store_free_icons(v);
	free(v->rows);
	free(v->games);
	free(v->med);
	v->rows = NULL;
	v->games = NULL;
	v->med = NULL;
}

/* The page as a base, as MP4's shelf is: the screen's, and --storage
 * delete-open's, which holds it to the panel that opens on it */
int store_base_open(void)
{
	return panel_base();
}

void storage_screen(app *a)
{
	store_view *v = calloc(1, sizeof *v);
	int base;

	if (!v) return;
	store_open(v, a);
	store_request(v);
	store_refresh(v);
	/* The second card's walk lets go of it before Eject or Flash Drive
	 * takes it (card2_let_go) */
	if (v->two) card2_on_let_go(st2_stop);
	/* The page is a base, as MP4's shelf is (panel_base): MENU's panel
	 * leaves over it, and a panel opened on it - Delete Game's question,
	 * a recommendation's, "Deleting...", a result - comes from nothing.
	 * Without it the question opened as a swap from the last panel drawn,
	 * which left over the page first: a panel there, gone, and back (seen
	 * on the Pixel 2, 2026-11-08). */
	base = store_base_open();
	g_base_page = store_base;
	g_base_ctx = v;
	while (!want_quit && a->running) {
		st_card c;
		unsigned walks;

		plat_input_poll(&a->in);
		mp4_poll();
		aout_apply(false);
		if (a->in.quit_requested) { a->running = false; break; }
		if (a->in.pressed[IN_POWER] || idle_due(a)) { st_stop(); power_off(a); break; }
		if (a->in.pressed[IN_SELECT]) mp4_open(a, NULL, NULL);
		levels_keys(&a->in, BOOST_HIDE);

		/* The second card's state, followed: Eject's answer, the card
		 * put in or pulled out */
		if (v->two) {
			card2_follow();
			if (card2_gen() != v->cs_gen) store_card_moved(v);
		}
		/* The walk's latest numbers, and the rows from them when they
		 * moved. After a repair, the walk of the card mounted again ended
		 * (read before its snapshot, which it published first): its answer */
		walks = v->repairing && v->repair_back ? st2_walks() : 0;
		if (v->card == STORE_SECOND) st2_snapshot(&c);
		else st_snapshot(&c);
		/* The walk of a card is a long task, and so is the second card's
		 * repair (cardslot's fsck, minutes on a big card) while cardslot is
		 * there to answer it: Auto Off waits for both (src/taskhold.h). A
		 * cardslot gone mid-repair never answers, and the page would wait
		 * for ever: it holds nothing then (card2_alive) */
		if (c.walking || (v->repairing && card2_alive())) task_note(TASK_STORAGE, plat_now_ms());
		if (c.gen != v->gen || v->nrows == 0 || v->stale) {
			v->c = c;
			v->gen = c.gen;
			v->stale = false;
			store_rows(v);
		}
		if (v->repairing && v->repair_back && walks != v->repair_walks) {
			v->repairing = false;
			v->c = c;
			v->gen = c.gen;
			store_rows(v);
			/* The walk of the card again held no rows, so the cursor
			 * went to the top: back on Repair where it is still offered */
			for (int i = 0; i < v->nrows; i++)
				if (v->rows[i].kind == SR_C2_REPAIR) { v->pg.sel = i; break; }
			store_repaired(v);
		}

		if (a->in.pressed[IN_MENU]) {
			menu_leaving(a);
			break;
		}
		if (store_waiting(v)) {
			/* Nothing but POWER and MENU until cardslot answers */
		} else if (v->two && (a->in.pressed[IN_L1] || a->in.pressed[IN_R1])) {
			/* The cards' tabs turn on a card's page; a system's or a media
			 * folder's page has none */
			if (v->page < 0 && v->media < 0) store_turn(v, a->in.pressed[IN_R1] ? 1 : -1);
			else uisound_play(DS_SOUND_DENY);
		} else if (a->in.pressed[IN_BACK]) {
			uisound_play(DS_SOUND_BACK);
			if (v->page < 0 && v->media < 0) break;
			/* From a system or a media folder back to the card, on its row */
			v->page = -1;
			v->media = -1;
			v->pg.sel = v->main_sel;
			memset(&v->m, 0, sizeof v->m);
			v->nrows = 0;
			store_rows(v);
			v->pg.sel = v->main_sel < v->nrows ? v->main_sel : 0;
		} else if (v->nrows > 0) {
			/* A row a step, as every list: held, sooner the longer
			 * it is held (in_repeat, DESIGN.md 11.3) */
			in_button b = in_repeat(&a->in, IN_UP) ? IN_UP : in_repeat(&a->in, IN_DOWN) ? IN_DOWN : IN_NONE;

			if (b != IN_NONE) v->pg.sel = list_step_heard(a, b, v->nrows, v->pg.sel);
			if (a->in.pressed[IN_ACCEPT]) store_act(v);
			/* X: the list's next order, the cursor kept on its row; a value
			 * stepping round, heard as move (DESIGN.md 9) */
			else if (a->in.pressed[IN_X]) {
				step_sound(a, IN_X, 0, 1);
				store_sort_step(v);
				store_rows(v);
			}
		} else if (a->in.pressed[IN_ACCEPT]) {
			uisound_play(DS_SOUND_DENY);
		}
		if (g_menu_closing) break;

		tick_tint(a);
		tick_theme(a);
		store_draw(a, v);
#ifdef ZYPEROS_DESK
		store_desk_note(v);
#endif
		/* A panel closed onto the page leaving it, with its scrim */
		panel_leave_draw(a, 0);
		plat_draw_osd(a->r);
		plat_present();
		ui_frame_rest(16);
	}
	/* What the walk finished is kept and cached; nothing walks once the
	 * page is gone, least of all under a game */
	st_stop();
	st2_stop();
	/* Back to MENU, whose panel comes in again as it opened; or with MENU
	 * pressed, every screen closing, nothing comes in */
	mm_close(base, anim_now(), 0, g_menu_closing);
	g_base_page = NULL;
	g_base_ctx = NULL;
	store_close(v);
	free(v);
}

/* --storage NAME [ROW]: the page on a stand-in card of 128 GB nearly full,
 * as the Storage lab drew it. NAME is main, system (the PlayStation shelf
 * of the card the shot runs on), art and states (a recommendation's
 * question), done (the card after Unused Art), delete (Delete Game's
 * question from the system's page), delete-open (that question opening,
 * with --shot-at, as the page opens it: shot_motion), first (the first
 * walk), music, videos or books (a media folder's page), media-delete (the
 * question for Music's first album) or videos-delete (for the first film). ROW is the focused row, by number
 * or by what it is (videos, music, books, bios, zyperos, other, rest, bgm).
 * --storage-sort size|az|last puts every list in that order. */
const char *shot_storage;
int shot_storage_sel = -1;
const char *shot_storage_row;

static void store_fixture(store_view *v, bool measured)
{
	static const struct {
		const char *folder;
		int count;
		unsigned long long games, covers, snaps, states, saves;   /* MB */
	} SYS[] = {
		{ "PlayStation", 116, 42600, 440, 1660, 1290, 12 },
		{ "Sega CD", 46, 15900, 18, 70, 180, 4 },
		{ "TurboGrafx-16", 61, 11200, 22, 60, 90, 3 },
		{ "Nintendo DS", 105, 8600, 36, 260, 520, 60 },
		{ "Ports", 12, 4100, 4, 0, 60, 0 },
		{ "Nintendo 64", 38, 1200, 15, 70, 260, 6 },
		{ "Game Boy Advance", 92, 800, 30, 60, 90, 9 },
		{ "Arcade", 140, 900, 50, 40, 20, 2 },
		{ "SNES", 60, 150, 20, 40, 20, 2 },
	};
	st_card *c = &v->c;
	int i, k;

	memset(c, 0, sizeof *c);
	c->total = 127900000000ull;
	c->free = 7400000000ull;
	c->partitions = 1100000000ull;
	c->zyperos = 1500000000ull;
	c->videos = 18400000000ull;
	c->nvideos = 6;
	c->music = 5160000000ull;
	c->nmusic = 308;
	c->bgm = 40000000ull;
	c->nbgm = 10;
	c->books = 900000000ull;
	c->nbooks = 2;
	c->bios = 300000000ull;
	for (i = 0; i < (int)(sizeof SYS / sizeof SYS[0]) && i < ST_MAX_SYS; i++) {
		st_sys *s = &c->sys[c->nsys];

		if (!store_cfg(v, SYS[i].folder)) continue;
		snprintf(s->folder, sizeof s->folder, "%s", SYS[i].folder);
		s->games = SYS[i].games * 1000000ull;
		s->covers = SYS[i].covers * 1000000ull;
		s->snaps = SYS[i].snaps * 1000000ull;
		s->states = SYS[i].states * 1000000ull;
		s->saves = SYS[i].saves * 1000000ull;
		c->saves += s->saves;
		c->states += s->states;
		v->fix_count[c->nsys] = SYS[i].count;
		c->nsys++;
	}
	c->sys[0].unused_art = 1200000000ull;
	c->sys[0].unused_covers = 212;
	c->sys[0].unused_snaps = 37;
	c->sys[3].old_states = 940000000ull;
	c->sys[3].old_state_games = 41;
	/* The Nintendo DS's unpacked zips, near the 2 GB they are kept to */
	c->sys[3].ds_copies = 1840000000ull;
	st_totals(c);
	c->measured = measured;
	if (!measured) {
		/* Partway through the first walk: the PlayStation's games */
		for (k = 1; k < c->nsys; k++) memset(&c->sys[k], 0, sizeof c->sys[k]);
		c->music = c->videos = c->books = c->bgm = c->bios = c->zyperos = c->partitions = 0;
		c->saves = c->states = 0;
		c->sys[0].states = c->sys[0].saves = 0;
		c->sys[0].games = 28300000000ull;
		st_totals(c);
		c->walking = true;
		snprintf(c->at, sizeof c->at, "%s", "PlayStation");
		c->at_done = 41;
		c->at_total = 116;
	}
}

/* The second card a shot stands in for, as the second card's lab draws it:
 * 256 GB, exFAT, from ROCKNIX (roms/<system>), 76.8 GB free, one game on
 * both cards. Partway through its first walk when not `measured`. */
static void store_fixture_second(store_view *v, bool measured)
{
	static const struct { const char *system, *folder; int count; unsigned mb; } SYS[] = {
		{ "PlayStation", "roms/psx", 212, 61000 }, { "PSP", "roms/psp", 64, 48700 },
		{ "Dreamcast", "roms/dreamcast", 38, 26500 }, { "Nintendo DS", "roms/nds", 180, 22400 },
		{ "Nintendo 64", "roms/n64", 96, 9800 }, { "SNES", "roms/snes", 420, 900 },
		{ "Game Boy Advance", "roms/gba", 9, 260 },
	};
	st_card *c = &v->c;
	unsigned long long used = 300000000ull;          /* Other: 300 MB */
	int i;

	memset(c, 0, sizeof *c);
	c->total = 255600000000ull;
	for (i = 0; i < (int)(sizeof SYS / sizeof SYS[0]) && c->nsys < ST_MAX_SYS; i++) {
		st_sys *s = &c->sys[c->nsys];
		unsigned long long b = SYS[i].mb * 1000000ull;

		if (!store_cfg(v, SYS[i].system)) continue;
		snprintf(s->folder, sizeof s->folder, "%s", SYS[i].folder);
		snprintf(s->system, sizeof s->system, "%s", SYS[i].system);
		s->count = SYS[i].count;
		s->covers = b * 3 / 100;
		s->games = b - s->covers;
		used += b;
		c->nsys++;
	}
	c->free = c->total - used;
	c->both = 32000000ull;
	c->both_games = 1;
	st_totals(c);
	c->measured = measured;
	if (!measured) {
		/* Partway through its first walk: the PlayStation's folder */
		for (i = 1; i < c->nsys; i++) c->sys[i].games = c->sys[i].covers = 0;
		st_totals(c);
		c->walking = true;
	}
}

/* A shot of the second card's tab (--storage card2...): cardslot's state as
 * the name says, on a handheld with a second slot. False for another name,
 * or on a handheld with one slot, whose page is the system card's alone. */
static bool store_shot_second(store_view *v, const char *name)
{
	static const struct { const char *name; card2_word state; } AS[] = {
		{ "card2-out", CARD2_ABSENT }, { "card2-ejected", CARD2_EJECTED },
		{ "card2-reading", CARD2_READING }, { "card2-checking", CARD2_CHECKING },
		{ "card2-unreadable", CARD2_UNREADABLE }, { "card2-held", CARD2_HELD },
		{ "card2-pop-ejected", CARD2_EJECTED },
	};
	size_t k;

	if (!v->two || strncmp(name, "card2", 5)) return false;
	memset(&v->cs, 0, sizeof v->cs);
	v->cs.repaired = v->cs.left = -1;       /* no repair since it was read, as card2_parse starts */
	v->cs.state = CARD2_MOUNTED;
	for (k = 0; k < sizeof AS / sizeof AS[0]; k++)
		if (!strcmp(name, AS[k].name)) v->cs.state = AS[k].state;
	snprintf(v->cs.serial, sizeof v->cs.serial, "%s", "1A2B-3C4D");
	snprintf(v->cs.kind, sizeof v->cs.kind, "%s", "exFAT");
	v->cs.size = 255600000000ull;
	v->card = STORE_SECOND;
	v->tabs.at = v->tabs.from = STORE_SECOND;
	v->fix_use = strcmp(name, "card2-off") != 0;
	store_fixture_second(v, strcmp(name, "card2-first") != 0);
	v->ejecting = !strcmp(name, "card2-ejecting");
	v->repairing = !strcmp(name, "card2-repairing");
	/* Its check at its read found errors: Repair offered with every folder
	 * read */
	if (!strcmp(name, "card2-checked")) {
		v->cs.checked = true;
		v->cs.status = 1;
	}
	/* Three games on both cards, for the plural's words */
	if (!strcmp(name, "card2-many") || !strcmp(name, "card2-both-many")) {
		v->c.both = 96000000ull;
		v->c.both_games = 3;
	}
	/* A damaged card, as the stock R36S card was (2026-12-10): seven of
	 * its folders cannot be read; or more than fit Cannot Be Read's caption */
	if (!strcmp(name, "card2-unread") || !strcmp(name, "card2-unread-many") || !strcmp(name, "card2-unread-one") ||
	    !strcmp(name, "card2-pop-unread") || !strcmp(name, "card2-repair") || !strcmp(name, "card2-repairing") ||
	    !strcmp(name, "card2-repaired-unread") || !strcmp(name, "card2-repaired-unread-one")) {
		static const char *const UNREAD[] = {
			"gb", "gbc", "genesis", "gx4000", "mastersystem", "nes", "pcengine", "amiga", "arcade",
			"atari2600", "atari7800", "atarilynx", "c64", "colecovision", "fbneo", "gamegear", "intellivision",
			"msx", "neogeo", "ngp", "ngpc", "odyssey2", "pokemini", "scummvm", "sega32x", "segacd",
			"sg1000", "supervision", "vectrex", "virtualboy", "wonderswan",
		};
		int all = (int)(sizeof UNREAD / sizeof UNREAD[0]);

		v->c.unread_n = !strcmp(name, "card2-unread-many")         ? all
		              : !strcmp(name, "card2-unread-one") ||
		                !strcmp(name, "card2-repaired-unread-one") ? 1
		              : !strcmp(name, "card2-repaired-unread")     ? 3 : 7;
		for (int i = 0; i < v->c.unread_n && i < ST2_UNREAD; i++)
			snprintf(v->c.unread[i], sizeof v->c.unread[i], "%s", UNREAD[i]);
	}
	return true;
}

/* --press l1|r1 on a card's page, for a shot: the tab turns as on the
 * handheld (store_turn), on the shot's clock, its rows the other stand-in
 * card's. The launcher says what it did, for tools/storage-pages-check.py. */
static void store_shot_turn(store_view *v, int dir)
{
	int was = v->card;

	store_turn(v, dir);
	fprintf(stderr, "storage: %s: %s\n", dir > 0 ? "R1" : "L1", v->card != was ? "turned" : "edge");
	if (v->card == was) return;
	if (v->card == STORE_SECOND) {
		int at = v->tabs.at, from = v->tabs.from, d = v->tabs.dir;
		unsigned t0 = v->tabs.t0;

		store_shot_second(v, "card2");
		v->tabs.at = at; v->tabs.from = from; v->tabs.dir = d; v->tabs.t0 = t0;
	} else {
		store_fixture(v, true);
	}
	store_rows(v);
}

void storage_shot(app *a)
{
	static store_view v;
	static bool made;
	const char *name = shot_storage;
	char q[640], sz[24];
	int i;

	if (!made) {
		made = true;
		store_open(&v, a);
		v.fixture = true;
		store_fixture(&v, strcmp(name, "first") != 0);
		/* The second card's tab, on a handheld with two slots */
		store_shot_second(&v, name);
		if (!strcmp(name, "done")) {
			v.c.sys[0].unused_art = 0;
			v.c.sys[0].covers -= 400000000ull;
			v.c.sys[0].snaps -= 800000000ull;
			v.c.free += 1200000000ull;
			st_totals(&v.c);
		}
		if (!strcmp(name, "music") || !strcmp(name, "media-delete")) v.media = STM_MUSIC;
		if (!strcmp(name, "videos") || !strcmp(name, "videos-delete")) v.media = STM_VIDEOS;
		if (!strcmp(name, "books")) v.media = STM_BOOKS;
		if (!strcmp(name, "system") || !strcmp(name, "delete") || !strcmp(name, "delete-open")) {
			for (i = 0; i < v.c.nsys; i++)
				if (!strcmp(v.c.sys[i].folder, "PlayStation")) v.page = i;
			/* The shelf the shot's card has, sized as a nearly full card's */
			if (v.page >= 0) {
				int sh = store_shelf(a, "PlayStation");
				st_sys *s = &v.c.sys[v.page];

				v.fix_count[v.page] = sh >= 0 ? sys_games(&a->view[sh])->count : 0;
				s->games = s->states = 0;
				for (i = 0; sh >= 0 && i < sys_games(&a->view[sh])->count; i++) {
					st_game_size gz;

					store_game_size(&v, "PlayStation", &sys_games(&a->view[sh])->items[i], &gz);
					s->games += gz.games;
					s->states += gz.states;
				}
				s->saves = 4000000ull;
				s->covers = 9000000ull;
				s->snaps = 140000000ull;
			}
		}
		store_rows(&v);
		/* The focus: the asked row, else the first system's (the card) or
		 * the third (a system's page); on the second card's tab its first,
		 * Use for Games, as the lab opens it */
		v.pg.sel = 0;
		for (i = 0; i < v.nrows && v.card == STORE_SYSTEM; i++)
			if (v.page < 0 && v.rows[i].kind == SR_SYSTEM) { v.pg.sel = i; break; }
		if (v.page >= 0) v.pg.sel = v.nrows > 2 ? 2 : 0;
		if (v.media >= 0) v.pg.sel = 0;
		if (!strcmp(name, "art") || !strcmp(name, "states") || !strcmp(name, "ds"))
			for (i = 0; i < v.nrows; i++)
				if (v.rows[i].kind == (!strcmp(name, "art") ? SR_ART : !strcmp(name, "ds") ? SR_DSCOPIES : SR_STATES))
					v.pg.sel = i;
		if (!strcmp(name, "done")) v.pg.sel = 0;
		/* The list as it is, for tools/storage-pages-check.py: every row,
		 * not the five the window shows */
		fprintf(stderr, "storage: order %s:", store_sort_label(v.sort));
		for (i = 0; i < v.nrows; i++) fprintf(stderr, "%s%s", i ? "|" : " ", v.rows[i].name ? v.rows[i].name : "");
		fprintf(stderr, "\n");
		if (shot_storage_sel >= 0 && shot_storage_sel < v.nrows) v.pg.sel = shot_storage_sel;
		if (shot_storage_row) {
			/* The second card's own (from "eject") on its tab alone */
			static const struct { const char *name; int kind; } ROWS[] = {
				{ "videos", SR_VIDEOS }, { "music", SR_MUSIC }, { "books", SR_BOOKS },
				{ "bios", SR_BIOS }, { "zyperos", SR_ZYPEROS }, { "other", SR_OTHER },
				{ "rest", SR_REST }, { "bgm", SR_BGM },
				{ "eject", SR_C2_EJECT }, { "both", SR_C2_BOTH }, { "system", SR_SYSTEM },
				{ "unread", SR_C2_UNREAD }, { "repair", SR_C2_REPAIR },
			};
			size_t k;

			for (k = 0; k < sizeof ROWS / sizeof ROWS[0]; k++)
				if (!strcmp(shot_storage_row, ROWS[k].name) && (k < 8 || v.card == STORE_SECOND))
					for (i = v.nrows - 1; i >= 0; i--)
						if (v.rows[i].kind == ROWS[k].kind) v.pg.sel = i;
		}
		/* L1 or R1 on the page, on the shot's clock (--press, --shot-at) */
		if (v.two && v.page < 0 && v.media < 0 && (shot_key == IN_L1 || shot_key == IN_R1)) {
			store_shot_turn(&v, shot_key == IN_R1 ? 1 : -1);
			shot_key = -1;
		}
		/* The pop-ups the second card's tab says, at rest: Use for Games
		 * turned, Eject done */
		if (v.card == STORE_SECOND && !strncmp(name, "card2-pop-", 10)) {
			unsigned t = plat_now_ms() - DS_MS_QUICK;

			if (!strcmp(name, "card2-pop-left")) {
				v.fix_use = 0;
				store_rows(&v);
			}
			if (!strcmp(name, "card2-pop-joined")) ds_pop_say(UI_GLYPH_CARD, T(S_STORAGE_CARD2_JOINED), t);
			else if (!strcmp(name, "card2-pop-unread")) ds_pop_say(UI_GLYPH_CARD, T(S_STORAGE_CARD2_UNREAD_WHY), t);
			else if (!strcmp(name, "card2-pop-left")) ds_pop_say(UI_GLYPH_CARD, T(S_STORAGE_CARD2_LEFT), t);
			else ds_pop_say(UI_GLYPH_CARD_OUT, T(S_STORAGE_CARD2_EJECTED), t);
		}
	}
	store_draw(a, &v);
	if (v.card == STORE_SECOND && (!strcmp(name, "card2-both") || !strcmp(name, "card2-both-many"))) {
		/* Games on Both Cards' question, over the second card's tab */
		store_bytes(v.c.both, sz, sizeof sz);
		cq_text(CQ_STORE_BOTH, q, sizeof q, v.c.both_games, sz);
		ui_scrim(a->r, 0);
		confirm_preview(a, CQ_STORE_BOTH, q);
	} else if (v.card == STORE_SECOND && !strcmp(name, "card2-repair")) {
		/* Repair's question, over the second card's tab */
		cq_text(CQ_STORE_REPAIR, q, sizeof q);
		ui_scrim(a->r, 0);
		confirm_preview(a, CQ_STORE_REPAIR, q);
	} else if (v.card == STORE_SECOND && (!strcmp(name, "card2-busy") || !strncmp(name, "card2-repaired", 14) ||
	                                      !strncmp(name, "card2-repair-", 13))) {
		/* As result_message draws it, when cardslot refused Eject or
		 * Repair, or Repair's answer: over the page, which is its base
		 * (store_base_open), on lines where it is wider than the panel */
		bool eject = !strcmp(name, "card2-busy");
		char said[256];

		if (!strncmp(name, "card2-repaired-unread", 21))
			snprintf(said, sizeof said, TN(S_STORAGE_CARD2_REPAIRED_UNREAD, v.c.unread_n), v.c.unread_n);
		else
			snprintf(said, sizeof said, "%s",
			         T(eject                                   ? S_STORAGE_CARD2_BUSY
			           : !strcmp(name, "card2-repair-busy")    ? S_STORAGE_CARD2_REPAIR_BUSY
			           : !strcmp(name, "card2-repair-refused") ? S_STORAGE_CARD2_REPAIR_REFUSED
			           : !strcmp(name, "card2-repaired-some")  ? S_STORAGE_CARD2_REPAIRED_SOME
			                                                   : S_STORAGE_CARD2_REPAIRED));
		g_base_page = store_base;
		g_base_ctx = &v;
		result_preview(a, T(eject ? S_STORAGE_CARD2_EJECT : S_STORAGE_CARD2_REPAIR), said);
		g_base_page = NULL;
		g_base_ctx = NULL;
	} else if (!strcmp(name, "art") || !strcmp(name, "states") || !strcmp(name, "ds")) {
		bool art = !strcmp(name, "art"), ds = !strcmp(name, "ds");

		store_bytes(art ? v.c.unused_art : ds ? v.c.ds_copies : v.c.old_states, sz, sizeof sz);
		if (art) cq_text(CQ_STORE_UNUSED_ART, q, sizeof q, sz);
		else if (ds) cq_text(CQ_STORE_DS_COPIES, q, sizeof q, sz);
		else cq_text(CQ_STORE_OLD_STATES, q, sizeof q, v.c.old_state_games, sz);
		ui_scrim(a->r, 0);
		confirm_preview(a, art ? CQ_STORE_UNUSED_ART : ds ? CQ_STORE_DS_COPIES : CQ_STORE_OLD_STATES, q);
	} else if ((!strcmp(name, "delete") || !strcmp(name, "delete-open")) &&
	           v.nrows > 0 && v.rows[v.pg.sel].kind == SR_GAME) {
		int sh = store_shelf(a, "PlayStation");
		if (sh >= 0) {
			float k = 1.0f;

			cq_text(CQ_GAME_DELETE, q, sizeof q, sys_games(&a->view[sh])->items[v.rows[v.pg.sel].index].title);
			/* delete-open: where the question is in its open (shot_motion);
			 * another menu than MENU's, drawn before it here, as on the
			 * handheld Storage's own list is drawn between them: a MENU tab
			 * with as many rows as the question must not hand it its
			 * window's give */
			if (shot_lv) {
				panel_frame(a, shot_lv, &k);
				g_menu_epoch++;
			}
			ui_scrim_k(a->r, 0, k);
			confirm_preview(a, CQ_GAME_DELETE, q);
		}
	} else if ((!strcmp(name, "media-delete") || !strcmp(name, "videos-delete")) &&
	           v.nrows > 0 && v.rows[v.pg.sel].kind == SR_MEDIA) {
		const st_media *m = &v.med[v.rows[v.pg.sel].index];

		store_bytes(m->bytes, sz, sizeof sz);
		cq_text(m->folder ? CQ_STORE_MEDIA_FOLDER : CQ_STORE_MEDIA_FILE, q, sizeof q, m->name, sz);
		ui_scrim(a->r, 0);
		confirm_preview(a, m->folder ? CQ_STORE_MEDIA_FOLDER : CQ_STORE_MEDIA_FILE, q);
	} else if (!strcmp(name, "done")) {
		char said[96];
		menu_row row;

		sys_menu_bytes(1200000000ull, sz, sizeof sz);
		snprintf(said, sizeof said, T(S_GAMEMENU_DELETED), sz);
		static const unsigned colors[1] = { VCOL_MESSAGE };

		row = (menu_row){ said, NULL, false };
		ui_scrim(a->r, 0);
		/* As result_message draws it (timed_message): measured to its line */
		menu_draw_ex(a, T(S_STORAGE_UNUSED_ART), &row, 1, -1, 0, MENU_ZYPEROS, colors, false, 0);
	}
}
