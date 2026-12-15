/* SPDX-License-Identifier: GPL-3.0-only */
/* A game's files for Share Games. See sendplan.h for the rules. */
#include "sendplan.h"
#include "card2io.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* As deep as a game's own folder is walked: Delete Game's TREE_DEPTH */
#define SP_DEPTH 16

static const char *const ROOT_OF[SP_KINDS] = { "roms", "roms", "saves", "states" };

/* `path` under `dir`: what follows "dir/", or NULL */
static const char *under(const char *path, const char *dir)
{
	size_t n = strlen(dir);

	return !strncmp(path, dir, n) && path[n] == '/' && path[n + 1] ? path + n + 1 : NULL;
}

/* A hidden part on the way: a dot name anywhere in `rel` */
static bool hidden(const char *rel)
{
	return rel[0] == '.' || strstr(rel, "/.") != NULL;
}

int sp_kind_of(const gd_card *card, const gd_game *g, const char *abs)
{
	char romdir[GD_PATH], art[GD_PATH];
	const char *r;

	if (snprintf(romdir, sizeof romdir, "%s/%s", card->roms, g->folder) >= (int)sizeof romdir) return -1;
	if ((r = under(abs, romdir))) {
		/* The finished cover and video alone: by the game's name, as the
		 * shelf asks for them (src/esmedia.h) */
		if (!strncmp(r, ".media/", 7)) {
			const char *ext;

			snprintf(art, sizeof art, "%s.", g->name);
			if (strncmp(r + 7, art, strlen(art))) return -1;
			ext = r + 7 + strlen(art);
			return !strcmp(ext, "png") || !strcmp(ext, "mp4") ? SP_ART : -1;
		}
		/* .cheevos, .dsperate and every other dot folder are this card's
		 * caches; a game never lives in one (the shelf lists no dot name) */
		return hidden(r) ? -1 : SP_GAME;
	}
	if ((r = under(abs, card->saves))) return hidden(r) ? -1 : SP_SAVE;
	if ((r = under(abs, card->states))) {
		/* Undo Load's state is the last load's undo on this handheld */
		return hidden(r) || strstr(r, ".undo.") ? -1 : SP_STATE;
	}
	return -1;   /* the player's cheats, and anything else: they stay */
}

static bool grow(sp_list *l)
{
	sp_file *f;
	int cap;

	if (l->n < l->cap) return true;
	cap = l->cap ? l->cap * 2 : 64;
	if (!(f = realloc(l->f, (size_t)cap * sizeof *f))) return false;
	l->f = f;
	l->cap = cap;
	return true;
}

/* One plain file, if it is one: a link, a FIFO or a folder is never sent */
static bool add_file(sp_list *l, const gd_card *card, sp_kind k, const char *abs)
{
	const char *base = k == SP_SAVE ? card->saves : k == SP_STATE ? card->states : card->roms;
	struct stat st;
	sp_file *f;

	if (card2io_lstat(abs, &st) != 0 || !S_ISREG(st.st_mode)) return true;
	if (!grow(l)) return false;
	f = &l->f[l->n];
	memset(f, 0, sizeof *f);
	f->kind = k;
	f->root = ROOT_OF[k];
	if (snprintf(f->abs, sizeof f->abs, "%s", abs) >= (int)sizeof f->abs ||
	    snprintf(f->rel, sizeof f->rel, "%s", under(abs, base)) >= (int)sizeof f->rel)
		return false;
	f->size = (unsigned long long)st.st_size;
#ifdef __APPLE__
	f->mod_ms = (long long)st.st_mtimespec.tv_sec * 1000 + st.st_mtimespec.tv_nsec / 1000000;
#else
	f->mod_ms = (long long)st.st_mtim.tv_sec * 1000 + st.st_mtim.tv_nsec / 1000000;
#endif
	l->n++;
	l->bytes += f->size;
	l->kind_bytes[k] += f->size;
	return true;
}

/* The game's own folder, whole: its plain files, by name in the order the
 * folder lists them, no link followed and no dot name (a computer's
 * .DS_Store) */
static bool add_tree(sp_list *l, const gd_card *card, sp_kind k, const char *dir, int depth)
{
	char path[GD_PATH];
	struct dirent *e;
	struct stat st;
	DIR *dh;
	bool ok = true;

	if (depth > SP_DEPTH) return false;
	if (card2io_lstat(dir, &st) != 0 || !S_ISDIR(st.st_mode)) return true;
	if (!(dh = card2io_opendir(dir))) return false;
	while (ok && (e = readdir(dh))) {
		if (e->d_name[0] == '.') continue;
		if (snprintf(path, sizeof path, "%s/%s", dir, e->d_name) >= (int)sizeof path) { ok = false; break; }
		if (card2io_lstat(path, &st) != 0) continue;
		if (S_ISDIR(st.st_mode)) ok = add_tree(l, card, k, path, depth + 1);
		else if (S_ISREG(st.st_mode)) ok = add_file(l, card, k, path);
	}
	closedir(dh);
	return ok;
}

bool sp_list_make(const gd_card *card, const gd_game *g, unsigned kinds, sp_list *out)
{
	static gd_plan plan;
	gd_card all;

	memset(out, 0, sizeof *out);
	if (!card || !g) { out->why = GD_OUTSIDE; return false; }
	/* Every path the game has, saves and states too: the kinds pick */
	all = *card;
	all.keep_saves = false;
	if (!gd_plan_make(&all, g, NULL, 0, &plan)) {
		out->why = plan.why;
		snprintf(out->bad, sizeof out->bad, "%s", plan.bad);
		return false;
	}
	for (int i = 0; i < plan.n; i++) {
		int k;
		bool ok;

		if (plan.kind[i] == GD_EMPTY_DIR) continue;
		if ((k = sp_kind_of(card, g, plan.path[i])) < 0 || !(kinds & SP_WITH(k))) continue;
		ok = plan.kind[i] == GD_TREE ? add_tree(out, card, (sp_kind)k, plan.path[i], 0)
		                             : add_file(out, card, (sp_kind)k, plan.path[i]);
		if (!ok) {
			snprintf(out->bad, sizeof out->bad, "%s", plan.path[i]);
			sp_free(out);
			out->why = GD_TOO_MANY;
			return false;
		}
	}
	return true;
}

void sp_free(sp_list *l)
{
	gd_why why = l->why;
	char bad[GD_PATH];

	snprintf(bad, sizeof bad, "%s", l->bad);
	free(l->f);
	memset(l, 0, sizeof *l);
	l->why = why;
	snprintf(l->bad, sizeof l->bad, "%s", bad);
}
