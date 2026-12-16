/* SPDX-License-Identifier: GPL-3.0-only */
/* See card2lib.h. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "card2lib.h"
#include "card2io.h"
#include "folderpick.h"
#include "portinfo.h"
#include "sheet.h"
#include "i18n.h"

#include <dirent.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>

/* MP4's shelf's tag (src/mp4keys.h, which this half does not link) */
#define CARD2_MP4_TAG "MP4"

static unsigned ms_now(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (unsigned)(t.tv_sec * 1000u + (unsigned)(t.tv_nsec / 1000000));
}

/* The bytes of a file, or of a folder and everything in it, its links not
 * followed: on the second card with no link on the way (src/card2io.h) */
static unsigned long long tree_bytes(const char *path, int depth)
{
	struct stat st;
	unsigned long long sum = 0;
	DIR *d;
	struct dirent *e;

	if (card2io_stat(path, &st) != 0) return 0;
	if (!S_ISDIR(st.st_mode)) return S_ISREG(st.st_mode) ? (unsigned long long)st.st_size : 0;
	if (depth > LIB_DEPTH || !(d = card2io_opendir(path))) return 0;
	while ((e = readdir(d))) {
		char sub[LIB_PATH * 2];

		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		snprintf(sub, sizeof sub, "%s/%s", path, e->d_name);
		sum += tree_bytes(sub, depth + 1);
	}
	closedir(d);
	return sum;
}

/* What a game's copy is on a card: its own folder, for a game that is a
 * folder (a disc set's, a hooked shelf's), else its file. `file` is the
 * launch path in the system's folder, `dir` the bytes of it that are only
 * folders it is kept in (game_entry.dir). */
static void copy_path(const char *root, const char *folder, const char *file, unsigned dir,
                      char *out, size_t n)
{
	const char *own = file + (dir < strlen(file) ? dir : 0), *slash;

	if (*own == '/') own++;
	slash = strchr(own, '/');
	if (slash)
		snprintf(out, n, "%s/%s/%.*s", root, folder, (int)(slash - file), file);
	else
		snprintf(out, n, "%s/%s/%s", root, folder, file);
}

/* Whether the system card has this game: the same launch path under its
 * folder for the system. A stat, so it needs no shelf; on the exFAT system
 * card in any case, as everything there is. */
static bool on_system_card(const char *sys_roms, const char *sys_folder, const char *file)
{
	char path[LIB_PATH * 3];
	struct stat st;

	snprintf(path, sizeof path, "%s/%s/%s", sys_roms, sys_folder, file);
	return stat(path, &st) == 0;
}

static bool list_push(game_list *l, int *cap, const game_entry *e)
{
	if (l->count == *cap) {
		int more = *cap ? *cap * 2 : 16;
		game_entry *bigger = realloc(l->items, (size_t)more * sizeof *bigger);

		if (!bigger) return false;
		l->items = bigger;
		*cap = more;
	}
	l->items[l->count++] = *e;
	return true;
}

bool card2_listing_read(const systems_cfg *s, const char *sys_roms, const char *root,
                        card2_listing *out)
{
	roms_dirs dirs = { 0 };
	roms_unread unread = { 0 };
	unsigned t0 = ms_now();
	struct stat st;

	memset(out, 0, sizeof *out);
	snprintf(out->root, sizeof out->root, "%s", root);
	if (!s || card2io_stat(root, &st) != 0 || !S_ISDIR(st.st_mode)) return false;
	roms_dirs_read(root, &dirs);
	if (lib_read_fault(dirs.err)) roms_unread_add(&unread, "");
	for (int i = 0; i < s->count; i++) {
		const system_cfg *sc = &s->systems[i];
		const char *home;
		card2_shelf sh, *grown;
		int keep = 0, cap_both = 0;

		if (!strcmp(sc->tag, CARD2_MP4_TAG) || !sc->home[0]) continue;
		memset(&sh, 0, sizeof sh);
		snprintf(sh.tag, sizeof sh.tag, "%s", sc->tag);
		snprintf(sh.sys_folder, sizeof sh.sys_folder, "%s", sc->folder);
		snprintf(sh.exts, sizeof sh.exts, "%s", sc->exts);
		sh.hooked = lib_shelf_hooked(sc->exts);
		/* ZyperOS's folder as this card spells it: an ext4 card keeps
		 * the case it was given */
		home = roms_dirs_find(&dirs, sc->home);
		lib_folder_choose(root, "card2", root, sc->tag, home ? home : sc->home,
		                  sc->es, sc->exts, &dirs, sh.folder, sizeof sh.folder, &sh.list, &unread);
		/* What was left out of its folder, and what the folder takes, as
		 * the system card's scan says it: a game on the card and not on
		 * the shelf has its reason in the log */
		if (sh.list.skipped > 0) {
			char names[LIB_SKIPS_SHOWN * (LIB_NAME + 4)] = "";
			int shown = sh.list.skipped < LIB_SKIPS_SHOWN ? sh.list.skipped : LIB_SKIPS_SHOWN;

			for (int k = 0; k < shown; k++) {
				size_t at = strlen(names);

				snprintf(names + at, sizeof names - at, "%s\"%s\"", k ? ", " : "", sh.list.skipped_eg[k]);
			}
			fprintf(stderr, "card2: %-16s left out %d in %s (it takes %s): %s%s\n", sc->tag,
			        sh.list.skipped, sh.folder, sc->exts[0] ? sc->exts : "anything", names,
			        sh.list.skipped > shown ? ", and more" : "");
		}
		if (sh.list.count <= 0) {
			lib_free(&sh.list);
			continue;
		}
		/* The games the system card has too, kept apart. On the Ports
		 * shelf, PortMaster's own script is no port: PortMaster and the
		 * runtimes every port runs on are the system card's
		 * (src/portinfo.h), and a copy another system left here is
		 * never started. */
		for (int k = 0; k < sh.list.count; k++) {
			game_entry *e = &sh.list.items[k];

			e->card = 1;
			if (!strcmp(sc->core, "port") && pi_runtime(e->file)) continue;
			if (on_system_card(sys_roms, sh.sys_folder, e->file)) {
				unsigned long long *b;
				char path[LIB_PATH * 3];

				if (!list_push(&sh.both, &cap_both, e)) continue;
				b = realloc(sh.both_bytes, (size_t)cap_both * sizeof *b);
				if (!b) { sh.both.count--; continue; }
				sh.both_bytes = b;
				copy_path(root, sh.folder, e->file, e->dir, path, sizeof path);
				sh.both_bytes[sh.both.count - 1] = tree_bytes(path, 0);
				continue;
			}
			if (keep != k) sh.list.items[keep] = *e;
			keep++;
		}
		sh.list.count = keep;
		/* PortMaster's script alone: no port there */
		if (!keep && !sh.both.count) {
			lib_free(&sh.list);
			lib_free(&sh.both);
			free(sh.both_bytes);
			continue;
		}
		grown = realloc(out->shelves, (size_t)(out->count + 1) * sizeof *grown);
		if (!grown) {
			lib_free(&sh.list);
			lib_free(&sh.both);
			free(sh.both_bytes);
			continue;
		}
		out->shelves = grown;
		out->shelves[out->count++] = sh;
		out->games += sh.list.count;
		out->both += sh.both.count;
	}
	roms_dirs_free(&dirs);
	out->unread = unread.name;
	out->unread_n = unread.n;
	for (int i = 0; i < out->unread_n; i++)
		fprintf(stderr, "card2: %s/%s cannot be read: no games from it\n", root, out->unread[i]);
	out->ms = ms_now() - t0;
	return true;
}

void card2_listing_free(card2_listing *l)
{
	if (!l) return;
	for (int i = 0; i < l->count; i++) {
		lib_free(&l->shelves[i].list);
		lib_free(&l->shelves[i].both);
		free(l->shelves[i].both_bytes);
	}
	free(l->shelves);
	free(l->unread);
	memset(l, 0, sizeof *l);
}

static uint64_t fnv(uint64_t h, const char *s)
{
	for (; *s; s++) h = (h ^ (unsigned char)*s) * 1099511628211ULL;
	return (h ^ 0xff) * 1099511628211ULL;
}

uint64_t card2_listing_digest(const card2_listing *l)
{
	uint64_t sum = 0;

	/* a folder that could not be read, or now can, is a change too */
	for (int i = 0; l && i < l->unread_n; i++) sum += fnv(14695981039346656037ULL ^ 1, l->unread[i]);

	for (int i = 0; l && i < l->count; i++) {
		const card2_shelf *sh = &l->shelves[i];
		uint64_t at = fnv(fnv(14695981039346656037ULL, sh->tag), sh->folder);

		sum += at;
		for (int c = 0; c < 2; c++) {
			const game_list *gl = c ? &sh->both : &sh->list;

			for (int k = 0; k < gl->count; k++)
				sum += fnv(fnv(at ^ (uint64_t)(gl->items[k].dir * 2u + (unsigned)c), gl->items[k].file),
				           gl->items[k].name);
		}
	}
	return sum;
}

card2_shelf *card2_listing_find(card2_listing *l, const char *tag)
{
	for (int i = 0; l && i < l->count; i++)
		if (!strcmp(l->shelves[i].tag, tag)) return &l->shelves[i];
	return NULL;
}

void card2_listing_both_each(const card2_listing *l, void (*fn)(const card2_both *b, void *ctx),
                             void *ctx)
{
	for (int i = 0; l && i < l->count; i++) {
		const card2_shelf *sh = &l->shelves[i];

		for (int k = 0; k < sh->both.count; k++) {
			const game_entry *e = &sh->both.items[k];
			card2_both b = { sh->tag, l->root, sh->folder, sh->sys_folder, e->file, e->name,
			                 e->dir, sh->hooked, sh->both_bytes[k] };

			fn(&b, ctx);
		}
	}
}

int card2_listing_both_count(const card2_listing *l)
{
	return l ? l->both : 0;
}

static const card2_listing *g_held;

void card2_lib_hold(const card2_listing *l) { g_held = l; }
const card2_listing *card2_lib_held(void) { return g_held; }

void card2_both_each(void (*fn)(const card2_both *b, void *ctx), void *ctx)
{
	card2_listing_both_each(g_held, fn, ctx);
}

const char *card2_game_root(const char *sys_roms, int card)
{
	if (!card) return sys_roms;
	return g_held ? g_held->root : card2_mount_path();
}

const char *card2_game_folder(const char *tag, const char *sys_folder, int card)
{
	if (card && g_held)
		for (int i = 0; i < g_held->count; i++)
			if (!strcmp(g_held->shelves[i].tag, tag)) return g_held->shelves[i].folder;
	return sys_folder;
}

static card2_state g_now;
static unsigned g_gen;
static bool g_read;

bool card2_follow(void)
{
	card2_state was = g_now;

	/* The first call reads the file, whatever the watch says */
	if (!card2_changed() && g_read) return false;
	g_read = true;
	card2_read(card2_state_path(), &g_now);
	if (was.state == g_now.state && was.seq == g_now.seq && !strcmp(was.serial, g_now.serial) &&
	    !strcmp(was.mount, g_now.mount))
		return false;
	g_gen++;
	return true;
}

const card2_state *card2_now(void) { return &g_now; }
unsigned card2_gen(void) { return g_gen; }

static bool is_mounted(const card2_state *st)
{
	return st && st->state == CARD2_MOUNTED && st->serial[0];
}

card2_do card2_decide(card2_lib *lib, const card2_state *st, int use)
{
	bool mended;

	if (!is_mounted(st)) {
		/* The slot empty: a card in it later went in while it ran */
		if (st && st->state == CARD2_ABSENT) lib->put_in = true;
		/* The asked repair: the card is in its slot, its games grey while
		 * cardslot has it, and nothing is said of it leaving */
		if (st && st->state == CARD2_REPAIRING) {
			lib->repairing = true;
			return lib->serial[0] && !lib->out ? CARD2_DO_REPAIR : CARD2_DO_NOTHING;
		}
		/* reading and checking are on their way in; NONE is no cardslot
		 * yet: neither leaves the slot empty */
		if (st && st->state != CARD2_READING && st->state != CARD2_CHECKING && st->state != CARD2_NONE) {
			lib->away = true;
			lib->repairing = false;
		}
		return lib->serial[0] && !lib->out ? CARD2_DO_GREY : CARD2_DO_NOTHING;
	}
	mended = lib->repairing;
	lib->repairing = false;
	if (lib->serial[0] && strcmp(lib->serial, st->serial)) return CARD2_DO_DROP;
	if (lib->serial[0]) return lib->out ? (mended ? CARD2_DO_MENDED : CARD2_DO_BACK) : CARD2_DO_NOTHING;
	if (use == CARD2_USE_UNASKED) return CARD2_DO_ASK;
	if (use == CARD2_USE_ON) return lib->away ? CARD2_DO_BACK : CARD2_DO_READY;
	return CARD2_DO_NOTHING;
}

bool card2_put_in_take(card2_lib *lib)
{
	bool was = lib->put_in;

	lib->put_in = false;
	return was;
}

card2_do card2_decide_use(const card2_lib *lib, const card2_state *st, int use)
{
	if (!is_mounted(st)) return CARD2_DO_NOTHING;
	if (use == CARD2_USE_ON) return lib->serial[0] ? CARD2_DO_NOTHING : CARD2_DO_JOIN;
	return lib->serial[0] ? CARD2_DO_DROP : CARD2_DO_NOTHING;
}

bool card2_grey(const card2_lib *lib, const game_entry *g)
{
	return lib && g && g->card && lib->serial[0] && lib->out;
}

/* The system card's files of a listing, sorted in any case, for a lookup
 * of each second card's game */
static int file_cmp(const void *x, const void *y)
{
	return strcasecmp(*(const char *const *)x, *(const char *const *)y);
}

bool card2_unhide(card2_listing *l, const char *tag, const char *file)
{
	card2_shelf *sh = card2_listing_find(l, tag);
	game_entry *bigger;
	int k;

	if (!sh || !file) return false;
	for (k = 0; k < sh->both.count && strcasecmp(sh->both.items[k].file, file); k++) ;
	if (k == sh->both.count) return false;
	if (!(bigger = realloc(sh->list.items, (size_t)(sh->list.count + 1) * sizeof *bigger))) return false;
	sh->list.items = bigger;
	sh->list.items[sh->list.count] = sh->both.items[k];
	sh->list.items[sh->list.count++].card = 1;
	memmove(&sh->both.items[k], &sh->both.items[k + 1], (size_t)(sh->both.count - k - 1) * sizeof *sh->both.items);
	memmove(&sh->both_bytes[k], &sh->both_bytes[k + 1], (size_t)(sh->both.count - k - 1) * sizeof *sh->both_bytes);
	sh->both.count--;
	l->games++;
	l->both--;
	return true;
}

int card2_join(const card2_shelf *sh, game_list *l)
{
	game_list more = { 0 };
	const char **ours = NULL;
	int n, keep = 0;

	if (!sh || sh->list.count <= 0) return 0;
	more.items = malloc((size_t)sh->list.count * sizeof *more.items);
	if (!more.items) return 0;
	memcpy(more.items, sh->list.items, (size_t)sh->list.count * sizeof *more.items);
	more.count = sh->list.count;
	more.scanned = true;
	if (l->count > 0 && (ours = malloc((size_t)l->count * sizeof *ours))) {
		for (int k = 0; k < l->count; k++) ours[k] = l->items[k].file;
		qsort(ours, (size_t)l->count, sizeof *ours, file_cmp);
	}
	for (int k = 0; k < more.count; k++) {
		const char *f = more.items[k].file;

		if (ours && bsearch(&f, ours, (size_t)l->count, sizeof *ours, file_cmp)) continue;
		more.items[keep] = more.items[k];
		more.items[keep++].card = 1;
	}
	free(ours);
	more.count = keep;
	lib_scan_finish(sh->folder, &more);
	n = more.count;
	if (!lib_list_join(l, &more)) return 0;
	return n;
}

void card2_root_shown(const char *root, const char *mount, char *out, size_t n)
{
	size_t m = strlen(mount);
	const char *rest = root;

	if (!strncmp(root, mount, m) && (root[m] == '/' || !root[m])) rest = root + m;
	while (*rest == '/') rest++;
	snprintf(out, n, "%s", rest);
}

const char *card2_card_name(int card)
{
	return T(card ? S_CARD2_SECOND_CARD : S_CARD2_SYSTEM_CARD);
}

bool card2_game_plain(const char *dir, const char *file)
{
	char path[LIB_PATH * 3];
	sheet_names *names;
	struct stat st;
	bool ok;
	int fd;

	if (snprintf(path, sizeof path, "%s/%s", dir, file) >= (int)sizeof path) return false;
	if ((fd = card2io_open(path, O_RDONLY, 0)) < 0) return false;
	close(fd);
	if (!sheet_is(file)) return true;
	if (!(names = malloc(sizeof *names))) return false;
	names->n = 0;
	names->outside = false;
	sheet_read(dir, file, names, 0);
	ok = !names->outside;
	for (int k = 0; ok && k < names->n; k++)
		ok = snprintf(path, sizeof path, "%s/%s", dir, names->name[k]) < (int)sizeof path &&
		     card2io_stat(path, &st) == 0 && S_ISREG(st.st_mode);
	free(names);
	return ok;
}
