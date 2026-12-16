/* SPDX-License-Identifier: GPL-3.0-only */
/* See hare.h for what this is and what the PIN is worth. */
#include <dirent.h>
#include <stdarg.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>

#include "atomic.h"
#include "captive.h"
#include "card2.h"
#include "card2lib.h"
#include "clients.h"
#include "esmedia.h"
#include "fileio.h"
#include "hare.h"
#include "i18n.h"
#include "monoclock.h"
#include "mp4lib.h"
#include "pathat.h"
#include "xfer.h"
#include "sheet.h"

#define PIN_LEN        4
/* A move's files: the entry, and a sheet's names and side files with it */
#define MOVE_MAX       (1 + SHEET_NAMES)
#define TOKEN_LEN     32           /* hex characters */
#define MAX_SESSIONS   4           /* a phone and a laptop, with room spare */
#define MAX_TRIES      5
#define LOCKOUT_MS 30000u

/* One page of listing: the whole folder in one reply, because there is no
 * paging in the client. A cap, not a size: the buffer grows as it fills, so a
 * small folder costs what it always did. Each game with a cover is about 250
 * bytes (its name, its path and its cover's path), and a player's SNES folder
 * of 1,772 games with their art came to some 450 KB, past the 256 KB this
 * was: the folder would not open (2026-11-13). 8 MB holds some 25,000 such
 * games. */
#define JSON_MAX (8 * 1024 * 1024)

static char     g_web[XFER_PATH_MAX];
static char     g_captive[32];   /* the hotspot's address: hare_set_captive */
static bool     g_cable;         /* served over the USB cable: hare_set_cable */
static char     g_ssh[64];                   /* hare_set_ssh: user@address, or "" */
static unsigned (*g_folder_color)(const char *folder);   /* hare_set_folder_color */
static const char *(*g_folder_icon)(const char *folder); /* hare_set_folder_icon */
static char     g_icons[XFER_PATH_MAX];      /* hare_set_icons: the pictures */
static bool     g_closing;        /* hare_close_after: nothing new starts */
static int      g_sends;          /* downloads on their way */
static unsigned g_last_req;       /* when a browser last asked anything */
static char     g_file[128];      /* the upload on its way, or the last */
static hare_update_fn g_update;
static bool   (*g_space)(const char *root, long long *free, long long *total);   /* hare_set_space */
static char     g_card2_slot[16];  /* hare_set_card2: the slot's printed name, "" for none */
static bool   (*g_card2_system)(const char *folder, const char **name, const char **icon,
                                unsigned *color);
static char     g_pin[PIN_LEN + 1];
static char     g_token[MAX_SESSIONS][TOKEN_LEN + 1];
static int      g_ntoken;
static int      g_tries;
static int      g_wrong;          /* every wrong PIN since hare_start */
static bool     g_signed;         /* a browser signed in since hare_start */
static unsigned g_locked_until;
static int      g_uploads;
static bool     g_shelf_changed;  /* something the shelf would show has moved */
static char     g_last[128];
static bool   (*g_pack_logs)(char *path, size_t pn, char *name, size_t nn);
static void   (*g_before_delete)(const char *abs);
static void   (*g_after_rename)(const char *from, const char *to, bool tidied);
static char  *(*g_art_wanted)(size_t *len, char *why, size_t wn);
static hare_art_fn g_art_match, g_art_crc, g_art_nointro;
static void   (*g_after_write)(const char *abs);
/* Share Games' receiving end (hare_set_share), while set */
static hare_share g_share;
static bool       g_share_on;
static char       g_share_token[TOKEN_LEN + 1];
static char  *(*g_albums_wanted)(size_t *len, char *why, size_t wn);
static char  *(*g_albums_pick)(int id, const char *json, size_t n,
                               size_t *len, char *why, size_t wn);
static hare_sgdb_fn g_sgdb;

/* A key as pasted, with room for white space around it: anything longer is
 * not one. */
#define SGDB_BODY_MAX 256

/* A MusicBrainz search reply, as the page passes it on: 25 releases is tens
 * of kilobytes. */
#ifndef PICK_TMP
#define PICK_TMP "/tmp/zyperos-albumpick"
#endif
#define PICK_MAX (2L * 1024 * 1024)

/* A collection's names, as the page sends them for /api/art/match. NES's box
 * art is 13,439 names, about 600 KB; this is room for a much bigger one. */
#ifndef ART_NAMES_TMP
#define ART_NAMES_TMP "/tmp/zyperos-artnames"
#endif
#define ART_NAMES_MAX (8L * 1024 * 1024)
static unsigned long g_in, g_out;
static unsigned long g_requests;     /* since hare_start (hare_stats) */
static clients g_clients;            /* browsers, not sockets (clients.h) */

/* The second card's place (below, "the second card") */
static void card2_why(char *out, size_t n);
static bool card2_part_away(const char *path);

/* ---- randomness ------------------------------------------------------ */

/* /dev/urandom or nothing.
 *
 * Not rand(): the PIN is the only thing standing between a stranger on the
 * same network and this device's filesystem, and a PIN seeded from the clock
 * is one a person can work out from when the screen was opened. If urandom
 * cannot be read, the feature refuses to start rather than falling back to
 * something weaker - a lock that is sometimes not a lock is worse than an
 * obvious failure to open the door. */
static bool rand_bytes(void *out, size_t n)
{
	FILE *f = fopen("/dev/urandom", "rb");
	size_t got;

	if (!f) return false;
	got = fread(out, 1, n, f);
	fclose(f);
	return got == n;
}

static bool make_pin(void)
{
	unsigned char b[PIN_LEN];
	int i;

	if (!rand_bytes(b, sizeof b)) return false;
	/* Modulo 10 on a uniform byte is very slightly biased toward the low
	 * digits - 256 is not a multiple of 10. At four digits against a lockout
	 * of five tries that is not a distinction anybody can use, and the
	 * rejection loop it would take to remove costs more clarity than it buys.
	 * Written down so the next reader does not have to work out whether it
	 * was noticed. */
	for (i = 0; i < PIN_LEN; i++) g_pin[i] = (char)('0' + b[i] % 10);
	g_pin[PIN_LEN] = '\0';
	return true;
}

static bool make_token(char *out)
{
	static const char hex[] = "0123456789abcdef";
	unsigned char b[TOKEN_LEN / 2];
	int i;

	if (!rand_bytes(b, sizeof b)) return false;
	for (i = 0; i < (int)sizeof b; i++) {
		out[i * 2]     = hex[b[i] >> 4];
		out[i * 2 + 1] = hex[b[i] & 15];
	}
	out[TOKEN_LEN] = '\0';
	return true;
}

/* Length-independent compare, so the time this takes says nothing about how
 * much of the secret was right. Four digits and a lockout make that close to
 * theater, but it is four lines and the token it also guards is not four
 * digits. */
static bool secret_eq(const char *a, const char *b, size_t n)
{
	unsigned char diff = 0;
	size_t i;

	for (i = 0; i < n; i++) diff |= (unsigned char)(a[i] ^ b[i]);
	return diff == 0;
}

/* ---- sessions --------------------------------------------------------- */

static bool session_valid(const httpd_req *r)
{
	const char *c = httpd_header(r, "Cookie");
	const char *p;
	int i;

	if (!c) return false;
	p = strstr(c, "hare=");
	if (!p) return false;
	p += 5;
	if (strlen(p) < TOKEN_LEN) return false;
	for (i = 0; i < g_ntoken; i++)
		if (secret_eq(p, g_token[i], TOKEN_LEN)) return true;
	return false;
}

/* ---- JSON out, into a buffer that grows -------------------------------- */

static void hj_put(hj *o, const char *s, size_t n)
{
	if (o->bad) return;
	if (o->max && o->used + n + 1 > o->max) { o->bad = o->over = true; return; }
	if (o->used + n + 1 > o->cap) {
		size_t cap = o->cap ? o->cap : 4096;
		char *p;

		while (o->used + n + 1 > cap) cap *= 2;
		if (!(p = realloc(o->p, cap))) { o->bad = true; return; }
		o->p = p;
		o->cap = cap;
	}
	memcpy(o->p + o->used, s, n);
	o->used += n;
	o->p[o->used] = '\0';
}

/* Literals go through this, so the LENGTH IS THE COMPILER'S PROBLEM.
 *
 * Every one of these was hand-counted first, and one of them was wrong:
 * `{"path":"","entries":[` is 22 characters and was written as 21, which cut
 * off the opening bracket and emitted `"entries":{`. The browser's parser said
 * "Expected double-quoted property name at position 71", which is a true and
 * completely unhelpful description of a missing bracket sixty characters
 * earlier. Nothing in C requires a human to count a string literal. */
/* The "" in front makes anything but a literal a compile error: given an
 * expression, sizeof measures a pointer, which is how an artist's covers went
 * out as seven bytes of garbage on 2026-10-05. */
#define JLIT(j, s) hj_put((j), "" s, sizeof (s) - 1)

void hj_lit(hj *o, const char *s) { hj_put(o, s, strlen(s)); }

void hj_str(hj *o, const char *s)
{
	JLIT(o, "\"");
	for (; *s; s++) {
		unsigned char c = (unsigned char)*s;
		char esc[8];

		/* Only what JSON requires. Everything else, including the UTF-8 that
		 * a filename on this card is, goes through untouched - re-encoding it
		 * would be inventing an opinion about text that nothing here has. */
		if (c == '"' || c == '\\') { esc[0] = '\\'; esc[1] = (char)c; hj_put(o, esc, 2); }
		else if (c == '\n') JLIT(o, "\\n");
		else if (c == '\r') JLIT(o, "\\r");
		else if (c == '\t') JLIT(o, "\\t");
		else if (c < 0x20) { snprintf(esc, sizeof esc, "\\u%04x", c); hj_put(o, esc, 6); }
		else hj_put(o, (const char *)&c, 1);
	}
	JLIT(o, "\"");
}

void hj_int(hj *o, int v)
{
	char num[16];

	snprintf(num, sizeof num, "%d", v);
	hj_lit(o, num);
}

char *hj_done(hj *o, size_t *len, char *why, size_t wn)
{
	if (o->bad || !o->p) {
		free(o->p);
		snprintf(why, wn, "%s", T(S_HARE_NO_MEMORY));
		return NULL;
	}
	*len = o->used;
	return o->p;
}

static void jfmt(hj *j, const char *fmt, ...)
{
	char tmp[256];
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = vsnprintf(tmp, sizeof tmp, fmt, ap);
	va_end(ap);
	if (n > 0) hj_put(j, tmp, (size_t)n < sizeof tmp ? (size_t)n : sizeof tmp - 1);
}

static const char *mime_for(const char *path)
{
	const char *dot = strrchr(path, '.');

	if (!dot) return "application/octet-stream";
	if (!strcasecmp(dot, ".html")) return "text/html; charset=utf-8";
	if (!strcasecmp(dot, ".css"))  return "text/css; charset=utf-8";
	if (!strcasecmp(dot, ".js"))   return "text/javascript; charset=utf-8";
	if (!strcasecmp(dot, ".json")) return "application/json";
	if (!strcasecmp(dot, ".png"))  return "image/png";
	/* The mark is an SVG, and X-Content-Type-Options: nosniff means a browser
	 * will NOT guess when this table does not know an extension - it refuses
	 * to render it at all. Which is the right behavior and exactly why the
	 * header is set; it also means a missing row here is a broken image
	 * rather than a slightly wrong one. */
	if (!strcasecmp(dot, ".svg"))  return "image/svg+xml";
	if (!strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg")) return "image/jpeg";
	if (!strcasecmp(dot, ".ttf"))  return "font/ttf";
	/* A ROM is a download, not something a browser should try to render. */
	return "application/octet-stream";
}

/* ---- the routes ------------------------------------------------------- */

static void note(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(g_last, sizeof g_last, fmt, ap);
	va_end(ap);
}

/* A write in ROMs, `rel` its path there ("nds/images/x.png"): a console's
 * folder itself, its gamelist.xml or anything in one of EmulationStation's
 * media folders in it (images, videos, media...: lib_es_media_dir) has the
 * folder's index (src/esmedia.h) built again when a game of it next asks,
 * so a gamelist.xml or a folder of pictures sent from this page shows on
 * its next listing, not after the next rescan. Anything else in the folder
 * leaves the index be: a batch of games does not have the list read again
 * for each. */
static void es_wrote(const char *root, const char *rel)
{
	char folder[XFER_NAME_MAX + 1], first[XFER_NAME_MAX + 1];
	const char *slash = strchr(rel, '/'), *in, *end;

	if (!slash) {
		es_forget_folder(root, rel);
		return;
	}
	if ((size_t)(slash - rel) >= sizeof folder) return;
	snprintf(folder, sizeof folder, "%.*s", (int)(slash - rel), rel);
	in = slash + 1;
	end = strchr(in, '/');
	if (!end) end = in + strlen(in);
	if ((size_t)(end - in) >= sizeof first) return;
	snprintf(first, sizeof first, "%.*s", (int)(end - in), in);
	if ((!*end && !strcasecmp(first, "gamelist.xml")) || lib_es_media_dir(first))
		es_forget_folder(root, folder);
}

/* Did that write land somewhere the shelf reads?
 *
 * Only the ROM, Music, Audiobooks and Videos roots count, and the second
 * card, whose games the shelves read too; MP4 is a shelf too. A save state, a
 * BIOS image or a renamed folder under Saves changes nothing the launcher
 * displays, and making those trigger a rescan would mean pulling a hundred
 * games off the card to react to a file nobody is looking at. Prefix match on
 * the resolved absolute path, so it is asking about where the bytes actually
 * went rather than what the URL said.
 */
static void note_write(const char *abs)
{
	int i;

	for (i = 0; i < xfer_root_count(); i++) {
		const xfer_root *rt = xfer_root_at(i);
		size_t n;

		if (strcmp(rt->name, "roms") != 0 && strcmp(rt->name, "music") != 0 &&
		    strcmp(rt->name, "books") != 0 && strcmp(rt->name, "videos") != 0 && !rt->card2)
			continue;
		n = strlen(rt->path);
		if (!strncmp(abs, rt->path, n) && (abs[n] == '/' || abs[n] == '\0')) {
			g_shelf_changed = true;
			if (!strcmp(rt->name, "roms") && abs[n] == '/') es_wrote(rt->path, abs + n + 1);
			/* The second card's EmulationStation index is its games
			 * folder's (src/esmedia.h, by root), as the shelf reads it */
			if (rt->card2) {
				const char *games = xfer_card2_games();
				size_t gl = strlen(games);

				if (gl && !strncmp(abs, games, gl) && abs[gl] == '/' && abs[gl + 1])
					es_wrote(games, abs + gl + 1);
			}
		}
	}
}

bool hare_shelf_changed(void) { return g_shelf_changed; }

void hare_set_logs(bool (*pack)(char *path, size_t pn, char *name, size_t nn))
{
	g_pack_logs = pack;
}

void hare_set_before_delete(void (*fn)(const char *abs)) { g_before_delete = fn; }
void hare_set_after_rename(void (*fn)(const char *from, const char *to, bool tidied))
{
	g_after_rename = fn;
}

/* ---- Tidy names --------------------------------------------------------
 *
 * A music or audiobook folder's names as the shelf shows them, made real on
 * the card: its tracks' and its own (mp4lib's ml_tidy_file and
 * ml_tidy_folder, the shelf's own rules, so the two cannot disagree). GET
 * lists what would change and POST changes it. A name that would land on one
 * already there, or on another track's new one, is skipped and never
 * overwritten. Files first, the folder last, and the launcher told of the
 * folder's new name to move what it keeps under the old one. */
#define TIDY_MAX 400
typedef struct {
	char from[XFER_NAME_MAX + 1], to[XFER_NAME_MAX + 1];
	bool folder, skip;
} tidy_item;

/* The music or audiobooks root a folder is inside, and not the root itself */
/* The root `abs`, resolved, is in or is: NULL for none */
static const xfer_root *move_root(const char *abs)
{
	for (int i = 0; i < xfer_root_count(); i++) {
		const xfer_root *rt = xfer_root_at(i);
		size_t n = strlen(rt->path);

		if (!strncmp(abs, rt->path, n) && (abs[n] == '/' || !abs[n])) return rt;
	}
	return NULL;
}

/* ---- files on a card, never through a link ------------------------------
 *
 * Every write, rename and delete the page makes on a card goes from the root
 * the path is in, each folder on the way opened from the one before with no
 * link followed, and the file named in its opened folder (src/pathat.h). The
 * second card can be ext4, which has links, and a check of a path before its
 * use is a race: a link can be put in between. The system card's folders go
 * the same way, so the two are never written by different rules. */

/* The root `abs` is in, opened, and its path under it in *rel ("" for the
 * root itself); -1 outside every root */
static int card_at(const char *abs, const char **rel)
{
	const xfer_root *rt = move_root(abs);
	size_t n;

	if (!rt) {
		errno = EPERM;
		return -1;
	}
	n = strlen(rt->path);
	*rel = abs[n] == '/' ? abs + n + 1 : abs + n;
	return at_root(rt->path);
}

/* at_open, at_lstat, at_unlink and at_rename on resolved paths, and a new
 * folder made in its opened parent; -1 with errno, as they are */
static int card_open(const char *abs, int flags, mode_t mode)
{
	const char *rel;
	int root = card_at(abs, &rel), fd, err;

	if (root < 0) return -1;
	fd = at_open(root, rel, flags, mode);
	err = errno;
	close(root);
	errno = err;
	return fd;
}

static int card_lstat(const char *abs, struct stat *st)
{
	const char *rel;
	int root = card_at(abs, &rel), r, err;

	if (root < 0) return -1;
	r = at_lstat(root, rel, st);
	err = errno;
	close(root);
	errno = err;
	return r;
}

static int card_unlink(const char *abs, int flags)
{
	const char *rel;
	int root = card_at(abs, &rel), r, err;

	if (root < 0) return -1;
	r = at_unlink(root, rel, flags);
	err = errno;
	close(root);
	errno = err;
	return r;
}

/* Both under one root: a move stays in its root, a rename in its folder */
static int card_rename(const char *from, const char *to)
{
	const char *rf, *rt;
	int root = card_at(from, &rf), r, err;

	if (root < 0) return -1;
	if (move_root(to) != move_root(from)) {
		close(root);
		errno = EXDEV;
		return -1;
	}
	rt = to + (rf - from);
	r = at_rename(root, rf, rt);
	err = errno;
	close(root);
	errno = err;
	return r;
}

static int card_mkdir(const char *abs)
{
	const char *rel, *leaf;
	int root = card_at(abs, &rel), dir, r, err;

	if (root < 0) return -1;
	dir = at_parent(root, rel, false, &leaf);
	r = dir < 0 ? -1 : mkdirat(dir, leaf, 0777);
	err = errno;
	if (dir >= 0) close(dir);
	close(root);
	errno = err;
	return r;
}

/* The folder that holds `abs`, opened as at_parent does, and its name in it
 * in *leaf: for a sink (httpd_want_body_in) */
static int card_parent(const char *abs, const char **leaf)
{
	const char *rel;
	int root = card_at(abs, &rel), dir, err;

	if (root < 0) return -1;
	dir = at_parent(root, rel, false, leaf);
	err = errno;
	close(root);
	errno = err;
	return dir;
}

/* A file to send, opened from its root with no link followed, a plain file
 * (at_open: never a FIFO, which would hold the server, or a device): its
 * descriptor for httpd_reply_fd, or -1 with the reply set */
static int card_read(httpd_req *r, const char *abs)
{
	int fd = card_open(abs, O_RDONLY, 0);

	if (fd < 0) {
		if (errno == ENOENT || errno == ENOTDIR) httpd_reply_status(r, 404, "no such file");
		else httpd_reply_status(r, 403, "cannot read that");
	}
	return fd;
}

/* The folder that holds `path`, opened, and its name in it in *leaf: from
 * its root with no link followed for a path on a card (card_parent); else
 * by its path, a folder of the launcher's own (the update's, hare_set_update) */
static int parent_of(const char *path, const char **leaf)
{
	char dir[XFER_PATH_MAX];
	const char *slash = strrchr(path, '/');

	if (move_root(path)) return card_parent(path, leaf);
	if (!slash || slash == path || !slash[1] || (size_t)(slash - path) >= sizeof dir) {
		errno = EINVAL;
		return -1;
	}
	memcpy(dir, path, (size_t)(slash - path));
	dir[slash - path] = '\0';
	*leaf = slash + 1;
	return at_root(dir);
}

/* A part-file, deleted by its name in its folder: a link of its name goes
 * itself, never what it points at */
static int part_drop(const char *part)
{
	const char *leaf;
	int dir = parent_of(part, &leaf), r, err;

	if (dir < 0) return -1;
	r = unlinkat(dir, leaf, 0);
	err = errno;
	close(dir);
	errno = err;
	return r;
}

/* A part-file in place under its file's name, in the one folder both are in */
static int part_place(const char *part, const char *file)
{
	const char *leaf, *name = strrchr(file, '/');
	int dir = parent_of(part, &leaf), r, err;

	if (dir < 0) return -1;
	if (!name || (size_t)(name - file) != (size_t)(leaf - 1 - part) || strncmp(file, part, (size_t)(name - file))) {
		close(dir);
		errno = EXDEV;
		return -1;
	}
	r = renameat(dir, leaf, dir, name + 1);
	err = errno;
	close(dir);
	errno = err;
	return r;
}

static const xfer_root *tidy_root(const char *abs)
{
	int i;

	for (i = 0; i < xfer_root_count(); i++) {
		const xfer_root *rt = xfer_root_at(i);
		size_t n = strlen(rt->path);

		if (strcmp(rt->name, "music") && strcmp(rt->name, "books")) continue;
		if (!strncmp(abs, rt->path, n) && abs[n] == '/' && abs[n + 1]) return rt;
	}
	return NULL;
}

static int tidy_by_from(const void *a, const void *b)
{
	return strcmp(((const tidy_item *)a)->from, ((const tidy_item *)b)->from);
}

/* What Tidy names would do to the folder at `abs`, or -1 when it can't be read */
static int tidy_plan(const char *abs, const xfer_root *rt, tidy_item *it, int max)
{
	const char *base = strrchr(abs, '/') + 1;
	size_t plen = (size_t)(base - 1 - abs);
	char path[XFER_PATH_MAX], artist[XFER_NAME_MAX + 1] = "";
	struct stat st;
	struct dirent *e;
	DIR *d;
	int n = 0, i, k;

	if (!(d = opendir(abs))) return -1;
	while ((e = readdir(d)) && n < max - 1) {
		if (e->d_name[0] == '.' || !ml_is_audio(e->d_name)) continue;
		if (!ml_tidy_file(e->d_name, it[n].to, sizeof it[n].to) || !xfer_name_ok(it[n].to))
			continue;
		snprintf(it[n].from, sizeof it[n].from, "%s", e->d_name);
		it[n].folder = false;
		n++;
	}
	closedir(d);
	qsort(it, (size_t)n, sizeof *it, tidy_by_from);
	for (i = 0; i < n; i++) {
		/* A name too long for the card's paths is skipped, like one taken */
		it[i].skip = snprintf(path, sizeof path, "%s/%s", abs, it[i].to) >= (int)sizeof path ||
		             stat(path, &st) == 0;
		for (k = 0; k < i && !it[i].skip; k++)
			if (!it[k].skip && !strcmp(it[k].to, it[i].to)) it[i].skip = true;
	}
	/* The folder, by its artist when it sits in one: Music/<artist>/<album> */
	if (plen > strlen(rt->path)) {
		const char *pb = abs + plen;

		while (pb > abs && pb[-1] != '/') pb--;
		snprintf(artist, sizeof artist, "%.*s", (int)(abs + plen - pb), pb);
	}
	if (ml_tidy_folder(base, artist[0] ? artist : NULL, it[n].to, sizeof it[n].to) &&
	    xfer_name_ok(it[n].to)) {
		snprintf(it[n].from, sizeof it[n].from, "%s", base);
		it[n].folder = true;
		it[n].skip = snprintf(path, sizeof path, "%.*s/%s", (int)plen, abs, it[n].to) >=
		             (int)sizeof path || stat(path, &st) == 0;
		n++;
	}
	return n;
}

void hare_set_art(char *(*wanted)(size_t *len, char *why, size_t wn),
                  hare_art_fn match, hare_art_fn crc, hare_art_fn nointro)
{
	g_art_wanted = wanted;
	g_art_match = match;
	g_art_crc = crc;
	g_art_nointro = nointro;
}

void hare_set_sgdb(hare_sgdb_fn fn)
{
	g_sgdb = fn;
}

void hare_set_albums(char *(*wanted)(size_t *len, char *why, size_t wn),
                     char *(*pick)(int id, const char *json, size_t n,
                                   size_t *len, char *why, size_t wn))
{
	g_albums_wanted = wanted;
	g_albums_pick = pick;
}

void hare_set_after_write(void (*fn)(const char *abs)) { g_after_write = fn; }

void hare_set_share(const hare_share *share)
{
	memset(&g_share, 0, sizeof g_share);
	memset(g_share_token, 0, sizeof g_share_token);
	g_share_on = share && share->token && strlen(share->token) == TOKEN_LEN &&
	             share->route && share->allowed;
	if (!g_share_on) return;
	g_share = *share;
	memcpy(g_share_token, share->token, TOKEN_LEN);
	g_share.token = g_share_token;
}

void hare_set_captive(const char *addr)
{
	snprintf(g_captive, sizeof g_captive, "%s", addr ? addr : "");
}

void hare_set_cable(bool cable) { g_cable = cable; }

void hare_set_ssh(const char *who)
{
	snprintf(g_ssh, sizeof g_ssh, "%s", who ? who : "");
}

void hare_set_folder_color(unsigned (*color)(const char *folder))
{
	g_folder_color = color;
}

void hare_set_folder_icon(const char *(*icon)(const char *folder))
{
	g_folder_icon = icon;
}

void hare_set_icons(const char *dir)
{
	snprintf(g_icons, sizeof g_icons, "%s", dir ? dir : "");
}

void hare_set_update(hare_update_fn fn) { g_update = fn; }
void hare_set_space(bool (*fn)(const char *root, long long *free, long long *total)) { g_space = fn; }

void hare_set_card2(const char *slot,
                    bool (*system)(const char *folder, const char **name, const char **icon,
                                   unsigned *color))
{
	snprintf(g_card2_slot, sizeof g_card2_slot, "%s", slot ? slot : "");
	g_card2_system = slot ? system : NULL;
}

void hare_close_after(void) { g_closing = true; note("%s", T(S_HARE_CLOSING)); }
bool hare_closing(void) { return g_closing; }
int  hare_inflight(void) { return g_uploads + g_sends + hare_paused(); }
unsigned hare_quiet_ms(void) { return now_ms32() - g_last_req; }
void hare_shelf_seen(void) { g_shelf_changed = false; }

/* A picture's key, as the shelf names its art: capitals, digits, _ */
static bool icon_key_ok(const char *k, size_t n)
{
	size_t i;

	if (n < 1 || n > 32) return false;
	for (i = 0; i < n; i++)
		if (!((k[i] >= 'A' && k[i] <= 'Z') || (k[i] >= '0' && k[i] <= '9') || k[i] == '_'))
			return false;
	return true;
}

/* A hook's JSON answer, or its reason as a 500. Its length by address: each
 * caller passes the hook's call itself as json, with &len, and C leaves the
 * order of a call's arguments open, so a length passed by value could be
 * read before the hook wrote it. x86_64's GCC reads it first: every answer
 * went out empty (2026-12-03, check-hare and check-portal on Ubuntu). */
static void reply_json(httpd_req *r, char *json, const size_t *len, const char *why,
                       const char *fallback)
{
	if (!json) {
		httpd_reply_status(r, 500, why[0] ? why : fallback);
		return;
	}
	httpd_reply(r, 200, "application/json", json, *len, NULL);
	free(json);
}

/* ---- a folder and everything in it ----------------------------------------
 *
 * From the folder's own descriptor down (src/pathat.h): each folder in it
 * opened from the one above with O_NOFOLLOW, each name looked at and deleted
 * in its folder (fstatat, unlinkat), so a link is counted and deleted itself
 * and never followed, whatever is put in while it walks. Deep enough for any
 * album or disc game; a folder deeper than this is counted as too big rather
 * than half deleted. */
#define TREE_DEPTH 12

/* A folder in `dir`, opened with no link followed, or -1 */
static int sub_dir(int dir, const char *name)
{
	return openat(dir, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
}

/* Files and folders in the folder `dir` (a descriptor this keeps), stopping
 * once past `cap` */
static int tree_count(int dir, int depth, int cap, int *files, int *folders)
{
	DIR *d;
	struct dirent *e;
	int n = 0, fd;

	if (depth > TREE_DEPTH) return cap + 1;
	if ((fd = fcntl(dir, F_DUPFD_CLOEXEC, 0)) < 0) return 0;
	if (!(d = fdopendir(fd))) { close(fd); return 0; }
	while ((e = readdir(d)) && n <= cap) {
		struct stat st;

		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		if (fstatat(dir, e->d_name, &st, AT_SYMLINK_NOFOLLOW) != 0) continue;
		n++;
		if (S_ISDIR(st.st_mode)) {
			int sub = sub_dir(dir, e->d_name);

			(*folders)++;
			if (sub >= 0) {
				n += tree_count(sub, depth + 1, cap - n, files, folders);
				close(sub);
			}
		} else {
			(*files)++;
		}
	}
	closedir(d);
	return n;
}

/* Everything in the folder `dir`, deleted; the folder itself is its
 * caller's to delete, by its name in its own folder */
static bool tree_empty(int dir, int depth)
{
	DIR *d;
	struct dirent *e;
	bool ok = true;
	int fd;

	if (depth > TREE_DEPTH || (fd = fcntl(dir, F_DUPFD_CLOEXEC, 0)) < 0) return false;
	if (!(d = fdopendir(fd))) { close(fd); return false; }
	while ((e = readdir(d))) {
		struct stat st;

		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		if (fstatat(dir, e->d_name, &st, AT_SYMLINK_NOFOLLOW) != 0) continue;
		if (S_ISDIR(st.st_mode)) {
			int sub = sub_dir(dir, e->d_name);

			if (sub < 0) { ok = false; continue; }
			ok = tree_empty(sub, depth + 1) && ok;
			close(sub);
			if (unlinkat(dir, e->d_name, AT_REMOVEDIR) != 0) ok = false;
		} else if (unlinkat(dir, e->d_name, 0) != 0) {
			ok = false;
		}
	}
	closedir(d);
	return ok;
}

/* tree_count of the folder at a resolved path, -1 when it will not open */
static int tree_count_at(const char *abs, int cap, int *files, int *folders)
{
	const char *rel;
	int root = card_at(abs, &rel), dir, n;

	if (root < 0) return -1;
	dir = at_dir(root, rel, false);
	close(root);
	if (dir < 0) return -1;
	n = tree_count(dir, 0, cap, files, folders);
	close(dir);
	return n;
}

/* The folder at a resolved path with everything in it, deleted */
static bool tree_delete_at(const char *abs)
{
	const char *rel;
	int root = card_at(abs, &rel), dir;
	bool ok;

	if (root < 0) return false;
	if ((dir = at_dir(root, rel, false)) < 0) {
		close(root);
		return false;
	}
	ok = tree_empty(dir, 0);
	close(dir);
	ok = at_unlink(root, rel, AT_REMOVEDIR) == 0 && ok;
	close(root);
	return ok;
}

/* The name a listing shows for a path, or "" for a root. */
static const char *base_of(const char *p)
{
	const char *s = strrchr(p, '/');
	return s ? s + 1 : p;
}

/* An album's cover where MP4 reads one, as a path the page can ask for:
 * <parent>/.media/<album>.jpg or .png (what Album Art fetched, or the files
 * carried), else a cover or folder picture in the album's own folder.
 * `abs`/`req` are the folder being listed, `name` the album in it. */
static bool album_cover(const char *abs, const char *req, const char *name,
                        char *cover, size_t cn)
{
	static const struct { const char *pre, *post; } WAYS[] = {
		{ ".media/", ".jpg" }, { ".media/", ".png" },
		{ "", "/cover.jpg" }, { "", "/cover.png" }, { "", "/cover.jpeg" },
		{ "", "/folder.jpg" }, { "", "/folder.png" }, { "", "/folder.jpeg" },
	};
	size_t i;

	for (i = 0; i < sizeof WAYS / sizeof WAYS[0]; i++) {
		char have[XFER_PATH_MAX];
		struct stat cs;

		if (snprintf(have, sizeof have, "%s/%s%s%s", abs, WAYS[i].pre, name,
		             WAYS[i].post) >= (int)sizeof have) continue;
		if (stat(have, &cs) != 0 || cs.st_size <= 0) continue;
		return snprintf(cover, cn, "%s/%s%s%s", req, WAYS[i].pre, name,
		                WAYS[i].post) < (int)cn;
	}
	return false;
}

static int cmp_str(const void *a, const void *b)
{
	return strcasecmp(*(const char *const *)a, *(const char *const *)b);
}

/* An artist's folder, as a picture: up to four of its albums' covers, the
 * albums in name order, as "covers":[...]. Eric's, 2026-10-05 - an artist
 * row had nothing beside it while its albums one level in all had covers.
 * `abs`/`req` are the folder being listed, `artist` the folder in it. */
#define ARTIST_COVERS 4

static void artist_covers(hj *j, const char *abs, const char *req, const char *artist)
{
	char dir[XFER_PATH_MAX], rdir[XFER_PATH_MAX], cover[XFER_PATH_MAX];
	char *names[256];
	int n = 0, i, shown = 0;
	DIR *d;
	struct dirent *e;

	if (snprintf(dir, sizeof dir, "%s/%s", abs, artist) >= (int)sizeof dir ||
	    snprintf(rdir, sizeof rdir, "%s/%s", req, artist) >= (int)sizeof rdir ||
	    !(d = opendir(dir)))
		return;
	while ((e = readdir(d)) && n < (int)(sizeof names / sizeof names[0])) {
		if (e->d_name[0] == '.') continue;
		if ((names[n] = strdup(e->d_name))) n++;
	}
	closedir(d);
	qsort(names, (size_t)n, sizeof names[0], cmp_str);
	for (i = 0; i < n; i++) {
		if (shown < ARTIST_COVERS && album_cover(dir, rdir, names[i], cover, sizeof cover)) {
			/* Two JLITs, not one with a ?: inside: JLIT takes the length of a
			 * literal from sizeof, and of an expression that is a pointer's.
			 * Each cover went out as seven bytes of whatever followed, and a
			 * Music folder of artists would not open (2026-10-05). */
			if (shown++) JLIT(j, ",");
			else         JLIT(j, ",\"covers\":[");
			hj_str(j, cover);
		}
		free(names[i]);
	}
	if (shown) JLIT(j, "]");
}

/* Whether a folder holds songs of its own, and so is an album where MP4
 * reads one, rather than an artist's folder of albums. Read until the first:
 * the page gives an album a cover's slot, and an artist none (2026-10-05, an
 * outline beside every artist read as a cover missing). */
static bool holds_songs(const char *dir)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	bool found = false;

	while (d && !found && (e = readdir(d)))
		found = e->d_name[0] != '.' && ml_is_audio(e->d_name);
	if (d) closedir(d);
	return found;
}

/* ---- a game's picture and video ------------------------------------------
 *
 * Beside each game in ROMs, what the shelf shows for it, found by the
 * launcher's own lookup (src/esmedia.h's game_media): its cover and video
 * snap in its console's .media first, then the ones EmulationStation left
 * (gamelist.xml, images/, videos/, media/...: DESIGN.md 11.40), so the page
 * and the handheld can never give a game different ones (2026-11-20, metior
 * on the Discord: "The web interface doesn't read from the EmulationStation
 * folder structure for images and video like the OS itself does"). The page
 * had looked only in the listed folder's .media, which missed every ES card
 * and every game in a folder of games, whose cover the shelf keeps in its
 * console's .media.
 *
 * An entry is asked about as the shelf names its game (src/library.c's
 * walk_game): its console's folder, the first past roms/; its launch path
 * in that folder; and its name, the file's stem, or a folder's own name (a
 * disc set, a ScummVM game), which is its cover's name too. EmulationStation's
 * index of a folder is the launcher's, built once and kept (es_build), so a
 * listing reads gamelist.xml only the first time any of its games is asked
 * about, here or on the shelf; then each game costs the stats the shelf's
 * cover costs it. Built here, in File Transfer's loop, where the listing
 * reads the folder already; the shelf leaves it to the covers' worker. */

/* Where a listing of `req` is among a console's games: the console's
 * folder, and the listed folder in it ("" for its own) in *sub. False for
 * ROMs itself and for anything that holds no games: a dot folder (.media,
 * where covers are) or one of EmulationStation's media folders, which the
 * shelf never reads for games either (lib_es_media_dir). */
static bool games_at(const char *req, char *folder, size_t fn, const char **sub)
{
	const char *f, *slash, *p;

	if (strncmp(req, "roms/", 5) || !req[5]) return false;
	f = req + 5;
	slash = strchr(f, '/');
	if (f[0] == '.' ||
	    snprintf(folder, fn, "%.*s", slash ? (int)(slash - f) : (int)strlen(f), f) >= (int)fn)
		return false;
	*sub = slash ? slash + 1 : "";
	for (p = *sub; *p;) {
		const char *e = strchr(p, '/');
		char part[XFER_NAME_MAX + 1];
		size_t len = e ? (size_t)(e - p) : strlen(p);

		if (len >= sizeof part) return false;
		snprintf(part, sizeof part, "%.*s", (int)len, p);
		if (part[0] == '.' || lib_es_media_dir(part)) return false;
		if (!e) break;
		p = e + 1;
	}
	return true;
}

/* Entry `entry` of a listing at games_at's place: its picture (ES_COVER) or
 * video (ES_VIDEO), as the page's path to it, "roms/...", into `out` */
static bool game_art(const char *roms, const char *folder, const char *sub, const char *entry,
                     bool dir, es_kind kind, char *out, size_t n)
{
	char file[XFER_PATH_MAX], name[XFER_NAME_MAX + 1], abs[XFER_PATH_MAX];
	size_t rl = strlen(roms);
	char *dot;

	if (snprintf(file, sizeof file, "%s%s%s", sub, *sub ? "/" : "", entry) >= (int)sizeof file ||
	    snprintf(name, sizeof name, "%s", entry) >= (int)sizeof name)
		return false;
	if (!dir && (dot = strrchr(name, '.')) && dot != name) *dot = '\0';
	if (!game_media(roms, folder, file, name, kind, true, abs, sizeof abs)) return false;
	/* Every answer is under ROMs; anything that is not is not named */
	if (strncmp(abs, roms, rl) || abs[rl] != '/') return false;
	return snprintf(out, n, "roms%s", abs + rl) < (int)n;
}

/* The ROMs root on the card, or NULL */
static const char *roms_root(void)
{
	for (int i = 0; i < xfer_root_count(); i++)
		if (!strcmp(xfer_root_at(i)->name, "roms")) return xfer_root_at(i)->path;
	return NULL;
}

static void route_list(httpd_req *r)
{
	/* Two forms of the same path, and the difference matters.
	 *
	 * `raw` is what the browser sent, still percent-encoded, and it is what
	 * xfer_resolve must be given: that function decodes and validates in one
	 * step precisely so nobody can do those in the wrong order.
	 *
	 * `req` is the decoded form, and it is what goes into the JSON. The API
	 * speaks decoded paths in its bodies and encoded ones in its URLs, which
	 * is the only combination that survives a round trip: echoing the encoded
	 * form back put "roms%2FNES" in the breadcrumb and then encoded it again
	 * on the next click. */
	char  raw[XFER_PATH_MAX], req[XFER_PATH_MAX], abs[XFER_PATH_MAX], hid[4];
	hj    j;
	DIR  *d;
	struct dirent *e;
	bool  first = true;
	/* Dot names - .media, where covers go, and a Mac's ._ files - are not
	 * what anyone opened the page for, and .media was in every console
	 * (2026-11-06). Shown when the page asks: Settings' "Show hidden
	 * folders". */
	bool  hidden = httpd_query(r, "hidden", hid, sizeof hid)[0] == '1';
	/* A folder per system lives in two roots: the consoles in ROMs, and
	 * their save states, which the launcher files under the same names */
	bool  systems;
	/* A folder of a console's games, whose entries come with their
	 * pictures and videos (game_art): the console's folder, and the listed
	 * one in it */
	char  console[XFER_NAME_MAX + 1];
	const char *sub = "", *roms = roms_root();
	bool  games;
	/* In the second card's place, where a name may be a link (xfer.h): a
	 * link is not listed. Its games folder holds its consoles' folders,
	 * by the card's own names (hare_set_card2's system). */
	bool  card2, card2_games;

	httpd_query(r, "p", raw, sizeof raw);
	if (raw[0] && !xfer_decode(raw, req, sizeof req)) {
		httpd_reply_status(r, 400, T(S_HARE_NOT_PATH));
		return;
	}
	if (!raw[0]) req[0] = '\0';

	/* No path means the roots themselves, which are not a directory anywhere
	 * on the card and so cannot be listed by reading one. */
	if (!raw[0]) {
		int i;

		j = (hj){ .max = 4096 };
		JLIT(&j, "{\"path\":\"\",");
		/* USB File Transfer's SSH, user@address, for the page to show */
		if (g_ssh[0]) {
			JLIT(&j, "\"ssh\":");
			hj_str(&j, g_ssh);
			JLIT(&j, ",");
		}
		JLIT(&j, "\"entries\":[");
		for (i = 0; i < xfer_root_count(); i++) {
			const xfer_root *rt = xfer_root_at(i);

			/* The second card while cardslot has said nothing: no place */
			if (rt->card2 && xfer_card2_state() == XFER_CARD2_NONE) continue;
			if (!first) JLIT(&j, ",");
			first = false;
			JLIT(&j, "{\"name\":");
			hj_str(&j, rt->label);
			JLIT(&j, ",\"path\":");
			hj_str(&j, rt->name);
			JLIT(&j, ",\"dir\":true,\"size\":0");
			/* The second card's place, and while it is not in, why */
			if (rt->card2) {
				JLIT(&j, ",\"card2\":true");
				if (xfer_card2_state() != XFER_CARD2_IN) {
					char why[160];

					card2_why(why, sizeof why);
					JLIT(&j, ",\"out\":true,\"why\":");
					hj_str(&j, why);
				}
			}
			JLIT(&j, "}");
		}
		JLIT(&j, "]}");
		if (j.bad) httpd_reply_status(r, 500, j.over ? T(S_HARE_LISTING_OVER)
		                                             : T(S_HARE_NO_MEMORY));
		else httpd_reply(r, 200, "application/json", j.p, j.used, NULL);
		free(j.p);
		return;
	}

	if (!xfer_resolve(raw, abs, sizeof abs)) {
		httpd_reply_status(r, 403, T(S_HARE_CANNOT_LOOK));
		return;
	}
	/* The folder opened from its root with no link followed, and each name
	 * looked at in it (src/pathat.h). One that will not open says why in
	 * the words the page shows: not there; a link, nowhere to look; else
	 * (a damaged card's folder gives EIO) the card would not show it. */
	{
		const char *rel;
		int root = card_at(abs, &rel), fd = root < 0 ? -1 : at_dir(root, rel, false), err = errno;

		if (root >= 0) close(root);
		d = fd < 0 ? NULL : fdopendir(fd);
		if (!d && fd >= 0) {
			err = errno;
			close(fd);
		}
		if (!d) {
			if (err == ENOENT || err == ENOTDIR) httpd_reply_status(r, 404, T(S_HARE_NO_FOLDER));
			else if (err == ELOOP || err == EPERM) httpd_reply_status(r, 403, T(S_HARE_CANNOT_LOOK));
			else httpd_reply_status(r, 500, T(S_HARE_COULD_NOT_LOOK));
			return;
		}
	}
	systems = !strcmp(req, "roms") || !strcmp(req, "states");
	card2 = !strncmp(req, "card2", 5) && (!req[5] || req[5] == '/');
	card2_games = card2 && !strcmp(abs, xfer_card2_games());
	games = roms && games_at(req, console, sizeof console, &sub);

	j = (hj){ .max = JSON_MAX };
	JLIT(&j, "{\"path\":");
	hj_str(&j, req);
	JLIT(&j, ",\"entries\":[");

	while ((e = readdir(d))) {
		char full[XFER_PATH_MAX];
		struct stat st;
		size_t n = strlen(e->d_name);

		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		if (e->d_name[0] == '.' && !hidden) continue;
		/* A transfer that died left this behind; it is not a file anyone
		 * asked for and showing it invites someone to try to use it. */
		if (n > 5 && !strcmp(e->d_name + n - 5, ".part")) continue;
		if (snprintf(full, sizeof full, "%s/%s", abs, e->d_name) >= (int)sizeof full)
			continue;
		/* On the second card a link is not listed; elsewhere a name is
		 * described as it always was */
		if (card2 && e->d_type == DT_LNK) continue;
		if (fstatat(dirfd(d), e->d_name, &st, card2 ? AT_SYMLINK_NOFOLLOW : 0) == 0) {
			if (card2 && S_ISLNK(st.st_mode)) continue;
		} else {
			/* Gone since the folder was read: not listed. One the card
			 * will not describe (a damaged exFAT folder gives EIO) is
			 * listed as the folder names it, a folder unless it says a
			 * file, so the rest of the listing comes and opening it says
			 * why; never the whole listing refused for it. */
			if (errno == ENOENT || (card2 && e->d_type == DT_LNK)) continue;
			memset(&st, 0, sizeof st);
			st.st_mode = e->d_type == DT_REG ? S_IFREG : S_IFDIR;
		}

		{
			char child[XFER_PATH_MAX];

			/* Skipped rather than truncated. A cut path is not this file's
			 * path, it is some other file's - and the browser would send it
			 * back as though it meant this one. Better to be absent from the
			 * listing than to be a name for the wrong thing. */
			if (snprintf(child, sizeof child, "%s/%s", req, e->d_name)
			    >= (int)sizeof child)
				continue;
			if (!first) JLIT(&j, ",");
			first = false;
			JLIT(&j, "{\"name\":");
			hj_str(&j, e->d_name);
			JLIT(&j, ",\"path\":");
			hj_str(&j, child);

			/* A game's cover and video, where the shelf finds them
			 * (game_art): a file's, and a folder's that is a game of its
			 * own. Not a dot folder's, nor one of EmulationStation's media
			 * folders. The page draws the cover beside the game; the video
			 * it does not draw in 1.1.0 (my call, 2026-11-20): it is named
			 * for a later design (DESIGN.md 11.40). */
			if (games && (S_ISREG(st.st_mode) ||
			              (S_ISDIR(st.st_mode) && e->d_name[0] != '.' && !lib_es_media_dir(e->d_name)))) {
				char art[XFER_PATH_MAX];

				if (game_art(roms, console, sub, e->d_name, S_ISDIR(st.st_mode), ES_COVER,
				             art, sizeof art)) {
					JLIT(&j, ",\"cover\":");
					hj_str(&j, art);
				}
				if (game_art(roms, console, sub, e->d_name, S_ISDIR(st.st_mode), ES_VIDEO,
				             art, sizeof art)) {
					JLIT(&j, ",\"video\":");
					hj_str(&j, art);
				}
			}
			/* A console's color and its pixel art on its folder, in ROMs
			 * and Save States: the icon the shelf draws, on a tile in the
			 * console's color. Every system the card knows, not only the
			 * shelves with games: the shelf hides an empty one, and its
			 * folder showed no color (Atomiswave, 2026-11-06). */
			if (S_ISDIR(st.st_mode) && systems && e->d_name[0] != '.') {
				const char *icon = g_folder_icon ? g_folder_icon(e->d_name) : NULL;
				unsigned c = g_folder_color ? g_folder_color(e->d_name) : 0xFFFFFFFFu;

				if (c <= 0xFFFFFF) jfmt(&j, ",\"color\":\"%06X\"", c);
				if (icon && icon_key_ok(icon, strlen(icon))) {
					JLIT(&j, ",\"icon\":");
					hj_str(&j, icon);
				}
				/* A console's own folder: the page offers no move, rename
				 * or delete of it (the routes refuse them all the same) */
				if (xfer_console(full)) JLIT(&j, ",\"console\":true");
			}
			/* And on the second card, a system's folder by the card's own
			 * name ("psx"): its art and color, the system's name for the
			 * page to say under it, and its console's protection */
			if (S_ISDIR(st.st_mode) && card2_games && e->d_name[0] != '.') {
				const char *sname = NULL, *icon = NULL;
				unsigned c = 0xFFFFFFFFu;

				if (g_card2_system && g_card2_system(e->d_name, &sname, &icon, &c)) {
					if (c <= 0xFFFFFF) jfmt(&j, ",\"color\":\"%06X\"", c);
					if (icon && icon_key_ok(icon, strlen(icon))) {
						JLIT(&j, ",\"icon\":");
						hj_str(&j, icon);
					}
					if (sname && sname[0]) {
						JLIT(&j, ",\"system\":");
						hj_str(&j, sname);
					}
				}
				if (xfer_console(full)) JLIT(&j, ",\"console\":true");
			}
			/* And an album's or a book's, for a folder in Music or
			 * Audiobooks. An artist's folder has none, and shows none. */
			if (S_ISDIR(st.st_mode) && e->d_name[0] != '.' &&
			    (!strncmp(req, "music", 5) || !strncmp(req, "books", 5))) {
				char cover[XFER_PATH_MAX];

				if (holds_songs(full)) {
					JLIT(&j, ",\"album\":true");
					if (album_cover(abs, req, e->d_name, cover, sizeof cover)) {
						JLIT(&j, ",\"cover\":");
						hj_str(&j, cover);
					}
				} else {
					artist_covers(&j, abs, req, e->d_name);
				}
			}
		}
		jfmt(&j, ",\"dir\":%s,\"size\":%lld}",
		     S_ISDIR(st.st_mode) ? "true" : "false", (long long)st.st_size);
	}
	closedir(d);
	JLIT(&j, "]}");

	if (j.bad) httpd_reply_status(r, 500, j.over ? T(S_HARE_FOLDER_OVER)
	                                              : T(S_HARE_NO_MEMORY));
	else httpd_reply(r, 200, "application/json", j.p, j.used, NULL);
	free(j.p);
}

/* ---- the page's trailer ---------------------------------------------------
 *
 * Over the USB cable Safari never hands the page the answer to a PUT whose
 * body is an exact multiple of 131,072 bytes (128 KiB): the file lands whole,
 * this answers, and the page sat at 100% on that file for good, the queue
 * behind it stopped with it. fetch() hears the answer, but Safari then keeps
 * that connection busy for good, and it has six to a host.
 *
 * So the page sends a file of such a size with these 16 bytes after it, and
 * says so in the URL, trailer=16 (app.js, trailed()), and the body is never
 * a multiple of 128 KiB. Here the bytes are checked, every one, and cut off
 * the part-file before it takes the file's name: on the card, exactly what
 * the person chose. Every PUT of a file the page makes goes that way - the
 * uploads, the covers it fetches, the System Update files - and from any
 * browser, over either link: there is no telling Safari apart, and no need.
 *
 * An upload that does not say so (curl, a script, an older page) is stored
 * as sent, whatever its end. One that says another length, is shorter than
 * the trailer, or does not end with it is refused: nothing it carried is
 * stored, the file of that name is as it was, and its part-file goes. The
 * bytes are text a person can read in a capture, and long enough that a file
 * that happens to end in them, sent by a page that forgot them, is not a
 * worry. */
#define TRAILER "--zyperos-pad--\n"
#define TRAILER_LEN (sizeof TRAILER - 1)

/* How many bytes at the end of a PUT's body are the page's trailer: 0 when
 * the request does not say, TRAILER_LEN when it does, -1 when it says
 * something else or its body is too short to end with one */
static long trailer_of(const httpd_req *r)
{
	char want[8], got[8];

	if (!httpd_query(r, "trailer", got, sizeof got)[0]) return 0;
	snprintf(want, sizeof want, "%zu", TRAILER_LEN);
	if (strcmp(got, want) || httpd_content_len(r) < (long)TRAILER_LEN) return -1;
	return (long)TRAILER_LEN;
}

/* The trailer off a part-file that arrived whole: its last TRAILER_LEN bytes
 * checked to be it, then cut. False, with the part-file as it was, when they
 * are not or the cut fails: the caller removes it, and nothing is stored. */
static bool trailer_off(const char *part)
{
	char end[TRAILER_LEN];
	struct stat st;
	const char *leaf;
	bool ok;
	int dir = parent_of(part, &leaf), fd;

	if (dir < 0) return false;
	/* By its name in its folder, a plain file and no link (at_open) */
	fd = at_open(dir, leaf, O_RDWR, 0);
	close(dir);
	if (fd < 0) return false;
	ok = fstat(fd, &st) == 0 && st.st_size >= (off_t)TRAILER_LEN &&
	     pread(fd, end, sizeof end, st.st_size - (off_t)TRAILER_LEN) == (ssize_t)sizeof end &&
	     !memcmp(end, TRAILER, sizeof end) &&
	     ftruncate(fd, st.st_size - (off_t)TRAILER_LEN) == 0;
	if (close(fd) != 0) ok = false;
	return ok;
}

/* A part-file as a request's sink (httpd_want_body_in), opened in its folder
 * as at_open opens a file: a new one (`at` < 0) with O_EXCL once whatever a
 * transfer that died left under its name is deleted by that name; one that
 * goes on as it is, from byte `at`. False when it cannot be: a link, a FIFO
 * or a device under its name, or a link on the way to it. */
static bool sink_into(httpd_req *r, const char *part, long long at)
{
	const char *leaf;
	int dir = parent_of(part, &leaf), fd;
	bool ok;

	if (dir < 0) return false;
	if (at < 0 && unlinkat(dir, leaf, 0) != 0 && errno != ENOENT) {
		close(dir);
		return false;
	}
	fd = at_open(dir, leaf, O_WRONLY | O_CREAT | (at < 0 ? O_EXCL : 0), 0666);
	ok = fd >= 0 && httpd_want_body_in(r, dir, leaf, fd, at);
	close(dir);
	return ok;
}

/* Is there room for `want` more bytes where `path` is going? */
static bool room_for(const char *path, long long want)
{
	struct statvfs vfs;
	char dir[XFER_PATH_MAX];
	char *slash;

	snprintf(dir, sizeof dir, "%s", path);
	slash = strrchr(dir, '/');
	if (slash) *slash = '\0';
	if (statvfs(dir, &vfs) != 0) return true;      /* cannot tell: allow it */
	return (double)vfs.f_bavail * (double)vfs.f_frsize >= (double)want + (double)HARE_RESERVE;
}

/* A card's free and whole size, as the page adds a batch up against: the
 * card root `rt` is on (ROMs's, the system card; the second card's own) */
static bool space_of(const xfer_root *rt, long long *free, long long *total)
{
	struct statvfs vfs;

	if (!rt) return false;
	if (g_space) return g_space(rt->name, free, total);
	if (statvfs(rt->path, &vfs) != 0) return false;
	*free = (long long)vfs.f_bavail * (long long)vfs.f_frsize;
	*total = (long long)vfs.f_blocks * (long long)vfs.f_frsize;
	return true;
}

/* ---- where the part-files are ---------------------------------------------
 *
 * A part-file a transfer that died left behind is hidden from listings, and
 * keeps its folder from being deleted, so they went at every open. They were
 * found by a walk of every root four folders deep with a stat of every entry,
 * on the open's first frame. On my Pixel 2 (2026-12-02)
 * USB File Transfer took 3.2 s to open, all of it that phase ("xfer: opened
 * in 3204 ms (link 7, art 0, systems 2, server and SSH 3195)"): a card of some
 * 31,600 entries in its roots, 29,781 of them in Roms, which find walked in
 * 6.8 s cold and 1.7 s warm. It found no part at all.
 *
 * So the server writes down where it makes them, rather than looking: every
 * part-file's path is a line of PARTS_LIST, in the card's shared folder,
 * written and synced to the card before the part's first byte, so a power cut
 * cannot leave a part the list does not name. The open goes through the list
 * and not the card (parts_open): a listed part that is still there, inside a
 * root and not one the page may go on with (kept_part) goes, and the list is
 * written again with what is left.
 *
 * A card from before the list has none, and its roots are walked once for the
 * parts an older server left (walk_step), then the list is written, so it is
 * the last. Not in the open: on my Pixel 2 (2026-12-03), the first USB
 * File Transfer of 1.1.1-link.3 on my card, three minutes after USB Drive
 * gave the card back, the open took 9.4 s, all of it that walk ("xfer: opened
 * in 9447 ms (link 17, art 1, systems 4, server and SSH 9425)"), and the
 * Computer Connected question stood frozen on the screen for all of it, the
 * loading bar drawn only after. So the walk is the server's slice of each
 * poll, as httpd's bytes are (WALK_SLICE_MS), with the page already up; and
 * it reads only the folders, by the type readdir gives every name, with an
 * lstat for a .part name alone, as fts(3) does with FTS_NOSTAT. The old walk
 * made a stat, an exFAT lookup, of each of the 29,780 names in his Roms
 * (find, which does the same, took 3.3 s over them warm that night) when
 * only the folders and the parts matter.
 *
 * Until that walk ends the card has no list, so a walk a close cuts short is
 * walked again by the next open: a part this open makes meanwhile is listed
 * in memory only (parts_note), and is the next walk's should this one not
 * end. The walk takes only a part from before the open began (walk_part).
 *
 * In between, the list keeps to the parts that may still be there: once
 * nothing is being received, the lines of parts that are gone come off it
 * (parts_settle), so a batch of thousands of files leaves no more on it than
 * what is paused. A file or folder the page renames or moves takes its parts'
 * new paths onto the list before it goes (parts_follow).
 *
 * In .userdata/shared, beside the save states' folder and not in it: the parts
 * are in the card's roots, whichever handheld made them, and no root the page
 * shows has it. Only this server's parts are on it, and only they go: a
 * download's or a cover's part another part of the launcher is writing is
 * not this file's to take. System Update's files over the cable are not
 * listed either: they wait in <userdata>/update/cable/, outside every root,
 * and that folder goes whole at every start and close (up_cable_tidy). */
#define PARTS_LIST "transfer-parts.txt"

static char   g_plist[XFER_PATH_MAX];   /* the list's path: hare_start */
static char **g_parts;                  /* the parts it names that may be there */
static int    g_nparts, g_parts_cap;
static int    g_plines;                 /* lines in the file: g_nparts, or more */
static bool   g_parts_whole;            /* g_parts holds every part the file names */
static bool   g_parts_unsure;           /* a listed part may have gone since */

/* The walk of a card with no list yet (walk_step): the folders open on the
 * way down, a root and three below it as the walk at every open reached,
 * and where. */
#define WALK_DEPTH    4
/* Its share of a poll, in ms: a frame's few, as httpd's POLL_BUDGET is its
 * bytes', so the screen draws and the page is served all the while */
#define WALK_SLICE_MS 4u

static struct {
	bool     on;                        /* walking: no list on the card yet */
	int      root;                      /* the next root to walk */
	int      depth;                     /* folders open in dir[] */
	DIR     *dir[WALK_DEPTH];
	size_t   len[WALK_DEPTH];           /* path's length at each of them */
	char     path[XFER_PATH_MAX];       /* the deepest one's */
	time_t   since;                     /* a part changed since is not one from before */
	unsigned t0;
	int      folders, removed;
} g_walk;

static int parts_find(const char *path)
{
	int i;

	for (i = 0; i < g_nparts; i++)
		if (!strcmp(g_parts[i], path)) return i;
	return -1;
}

/* Into g_parts, once. False with no memory for it. */
static bool parts_keep(const char *path)
{
	char *s;

	if (parts_find(path) >= 0) return true;
	if (g_nparts == g_parts_cap) {
		int cap = g_parts_cap ? g_parts_cap * 2 : 8;
		char **grown = realloc(g_parts, (size_t)cap * sizeof *grown);

		if (!grown) return false;
		g_parts = grown;
		g_parts_cap = cap;
	}
	if (!(s = strdup(path))) return false;
	g_parts[g_nparts++] = s;
	return true;
}

static void parts_clear(void)
{
	int i;

	for (i = 0; i < g_nparts; i++) free(g_parts[i]);
	free(g_parts);
	g_parts = NULL;
	g_nparts = g_parts_cap = 0;
}

/* A rename on the card for good: the folder it is in, synced */
static bool dir_sync(const char *path)
{
	char dir[XFER_PATH_MAX];
	char *sl;
	bool ok;
	int fd;

	snprintf(dir, sizeof dir, "%s", path);
	if (!(sl = strrchr(dir, '/')) || sl == dir) return false;
	*sl = '\0';
	if ((fd = open(dir, O_RDONLY | O_CLOEXEC)) < 0) return false;
	ok = fsync(fd) == 0;
	if (close(fd) != 0) ok = false;
	return ok;
}

/* A part-file about to be made at `path`: on the list, and the list on the
 * card, before its first byte. A part listed already (one that goes on) is
 * as it was. False when the card would not take the line, the file as it was
 * before: then the part is not made. */
static bool parts_note(const char *path)
{
	char line[XFER_PATH_MAX + 2], end = '\n';
	struct stat st;
	int n, fd;
	bool ok;

	if (parts_find(path) >= 0) return true;
	if (!g_plist[0] || strchr(path, '\n') || strlen(path) >= XFER_PATH_MAX || !parts_keep(path))
		return false;
	/* The card not walked yet: in memory only, for the walk's end to write.
	 * A list made now would say the card was walked; this part, should the
	 * walk not end, is one the next open's walk finds. */
	if (g_walk.on) {
		g_parts_unsure = true;
		return true;
	}
	fd = open(g_plist, O_RDWR | O_APPEND | O_CREAT | O_CLOEXEC, 0666);
	ok = fd >= 0 && fstat(fd, &st) == 0;
	/* The line whole or not at all: a piece of one would run into the next.
	 * Should a piece be there all the same (the cut back failed), the line
	 * starts after it, and the piece is a line of its own nobody can use. */
	if (ok && st.st_size > 0 && pread(fd, &end, 1, st.st_size - 1) != 1) end = 0;
	n = snprintf(line, sizeof line, "%s%s\n", end == '\n' ? "" : "\n", path);
	if (ok && (write(fd, line, (size_t)n) != n || fsync(fd) != 0)) {
		ok = false;
		if (ftruncate(fd, st.st_size) != 0)
			fprintf(stderr, "hare: a piece of a line is left on the list of part-files: %s\n", strerror(errno));
	}
	if (fd >= 0 && close(fd) != 0) ok = false;
	if (!ok) {
		free(g_parts[--g_nparts]);
		return false;
	}
	if (g_plines < INT_MAX) g_plines++;
	g_parts_unsure = true;
	return true;
}

/* The list on the card as g_parts has it: emptied in place when it names
 * nothing (should the card lose that, the next open looks up lines of parts
 * that are gone, and nothing else), else written whole beside it and renamed
 * over it (atomic.h). False, the file as it was, on failure: it still names
 * every part there may be, and more. */
static bool parts_write(void)
{
	FILE *f;
	int i, fd;

	/* No list before the walk of a card without one ends (walk_done) */
	if (g_walk.on) return true;
	/* Memory ran out for a line: what is listed in the file only is known
	 * nowhere else, and stays there */
	if (!g_parts_whole) { errno = ENOMEM; return false; }
	if (!g_nparts) {
		if ((fd = open(g_plist, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666)) < 0) return false;
		if (close(fd) != 0) return false;
		g_plines = 0;
		return true;
	}
	if (!(f = atomic_open(g_plist, 0666))) return false;
	for (i = 0; i < g_nparts; i++) fprintf(f, "%s\n", g_parts[i]);
	/* The rename on the card before a line is added to what it put there */
	if (!atomic_commit(f, g_plist) || !dir_sync(g_plist)) return false;
	g_plines = g_nparts;
	return true;
}

/* Nothing is being received: the parts that are gone come off the list, and
 * the file follows when it names more than that. A part still there stays,
 * however it came to be, for the next open to take. */
static void parts_settle(void)
{
	int i, n = 0;

	g_parts_unsure = false;
	for (i = 0; i < g_nparts; i++) {
		struct stat st;

		if (!card2_part_away(g_parts[i]) && card_lstat(g_parts[i], &st) != 0 &&
		    (errno == ENOENT || errno == ENOTDIR)) {
			free(g_parts[i]);
			continue;
		}
		g_parts[n++] = g_parts[i];
	}
	g_nparts = n;
	if (g_plines > g_nparts && !parts_write())
		fprintf(stderr, "hare: the list of part-files was not written again: %s\n", strerror(errno));
}

/* `from` about to be renamed or moved to `to`: the parts listed in it are
 * listed again by where they are going, before they go (the old lines come
 * off once they are gone). False when the card would not take a line: then
 * nothing is moved. */
static bool parts_follow(const char *from, const char *to)
{
	char moved[XFER_PATH_MAX];
	size_t n = strlen(from);
	int i, count = g_nparts;

	for (i = 0; i < count; i++) {
		const char *p = g_parts[i];

		if (strncmp(p, from, n) || (p[n] != '\0' && p[n] != '/')) continue;
		if (snprintf(moved, sizeof moved, "%s%s", to, p + n) >= (int)sizeof moved || !parts_note(moved))
			return false;
	}
	return true;
}

/* ---- the entry points httpd calls ------------------------------------ */

/* What a request has put on the screen, so on_end knows it has more to say. */
enum { TAG_SENDING = 1, TAG_RECEIVING = 2 };

/* ---- uploads that go on from where they broke ---------------------------
 *
 * A player's adapter lost the router for a few seconds in the middle of a
 * 517 MB PlayStation disc, as it did every few minutes on his network, and
 * the whole upload went each time (2026-11-14): its part-file went with its
 * connection. Now the page says which file it is sending (size= and mod=
 * on the PUT, its whole size and its time), and the part of one that breaks
 * is kept: GET /api/upload says how much of it is here, and the next PUT of
 * the same file goes on from there (from=). The file takes its name only once
 * it is whole, as every upload does.
 *
 * Which file a part is of: where it is going, its size and its time, as the
 * page's File has them - not a number the page makes up, so a page loaded
 * again, or opened at the handheld's new address, sends the same file with
 * the same three and it goes on. Kept here, in memory; the bytes are in
 * <name>.part as every upload's, and on the list of parts as every one is
 * (PARTS_LIST). Nothing to trust once the launcher starts again (a power cut
 * can leave a part's end unwritten), when the open takes every part on the
 * list as it always took them (parts_open). A File Transfer closed and opened
 * again keeps them.
 *
 * A part nobody goes on with goes HARE_KEEP_MS after its last byte; at once
 * when the page stops it (DELETE /api/upload), when another file goes to its
 * name, at Cancel now (hare_drop_paused), and the oldest when there are more
 * than KEPT_MAX. A file in place keeps its key as long, so a page that lost
 * the answer to its last PUT in the drop hears it is done rather than sending
 * it again. */
#define KEPT_MAX     8
/* A kept upload's connection may say nothing this long (httpd_set_idle): TCP
 * can carry it over a Wi-Fi drop shorter than that by itself, and one that
 * really went is ended by the PUT that goes on from it */
#define KEPT_IDLE_MS 60000u

typedef struct {
	bool       used;
	bool       done;           /* in place under its name */
	char       abs[XFER_PATH_MAX];
	long long  size, mod;
	unsigned   last;           /* kept_now() at its last byte, or when placed */
	httpd_req *writer;         /* the request writing it now, or NULL: paused */
	long long  from;           /* where that request's body starts in it */
} kept_up;

static kept_up g_kept[KEPT_MAX];
static unsigned (*g_clock)(void) = now_ms32;

void hare_set_clock(unsigned (*now)(void)) { g_clock = now ? now : now_ms32; }
static unsigned kept_now(void) { return g_clock(); }

static bool part_of(const char *abs, char *part, size_t n)
{
	return snprintf(part, n, "%s.part", abs) < (int)n;
}

static kept_up *kept_find(const char *abs)
{
	int i;

	for (i = 0; i < KEPT_MAX; i++)
		if (g_kept[i].used && !strcmp(g_kept[i].abs, abs)) return &g_kept[i];
	return NULL;
}

static kept_up *kept_writing(const httpd_req *r)
{
	int i;

	for (i = 0; i < KEPT_MAX; i++)
		if (g_kept[i].used && g_kept[i].writer == r) return &g_kept[i];
	return NULL;
}

/* Its writer ended by someone else - the PUT that goes on from it, the page
 * stopping it, a part pushed out: the connection closed with what arrived
 * kept (httpd_drop), and counted out as on_end would have */
static void kept_unwrite(kept_up *k)
{
	if (!k->writer) return;
	httpd_drop(k->writer);
	k->writer = NULL;
	k->last = kept_now();
	if (g_uploads > 0) g_uploads--;
}

/* Gone: its writer ended, and its part with it unless it is in place */
static void kept_forget(kept_up *k)
{
	char part[XFER_PATH_MAX];

	kept_unwrite(k);
	if (!k->done && part_of(k->abs, part, sizeof part)) part_drop(part);
	memset(k, 0, sizeof *k);
	g_parts_unsure = true;          /* its line comes off (parts_settle) */
}

/* A place for one more: a free one, or the one that goes - a file in place
 * before a paused part, a paused part before one being written, and of
 * those the oldest */
static kept_up *kept_slot(void)
{
	kept_up *out = NULL;
	unsigned now = kept_now();
	int i, rank = 3;

	for (i = 0; i < KEPT_MAX; i++)
		if (!g_kept[i].used) return &g_kept[i];
	for (i = 0; i < KEPT_MAX; i++) {
		kept_up *k = &g_kept[i];
		int r = k->done ? 0 : !k->writer ? 1 : 2;

		if (r < rank || (r == rank && now - k->last > now - out->last)) { out = k; rank = r; }
	}
	kept_forget(out);
	return out;
}

/* How much of it is here: all of it once in place; what its writer has had,
 * or the part's size with nobody writing it; never past the file's size (a
 * break can leave part of the page's trailer after the file's last byte) */
static long long kept_have(const kept_up *k)
{
	char part[XFER_PATH_MAX];
	struct stat st;
	long long have = 0;

	if (k->done) return k->size;
	if (k->writer) have = k->from + httpd_body_got(k->writer);
	else if (part_of(k->abs, part, sizeof part) && card_lstat(part, &st) == 0 && S_ISREG(st.st_mode))
		have = (long long)st.st_size;
	return have < k->size ? have : k->size;
}

/* The parts nobody went on with for HARE_KEEP_MS, and the keys of files in
 * place as long ago: gone */
static void kept_tick(void)
{
	unsigned now = kept_now();
	int i;

	for (i = 0; i < KEPT_MAX; i++) {
		kept_up *k = &g_kept[i];

		if (!k->used || k->writer || now - k->last <= HARE_KEEP_MS) continue;
		if (!k->done) note(T(S_HARE_FAILED), base_of(k->abs));
		kept_forget(k);
	}
}

/* Is `path` a part the page may still go on with? The open leaves it
 * (parts_open, walk_part). */
static bool kept_part(const char *path)
{
	char part[XFER_PATH_MAX];
	int i;

	for (i = 0; i < KEPT_MAX; i++)
		if (g_kept[i].used && !g_kept[i].done && part_of(g_kept[i].abs, part, sizeof part) &&
		    !strcmp(part, path))
			return true;
	return false;
}

int hare_paused(void)
{
	unsigned now = kept_now();
	int i, n = 0;

	for (i = 0; i < KEPT_MAX; i++)
		if (g_kept[i].used && !g_kept[i].done && !g_kept[i].writer &&
		    now - g_kept[i].last < HARE_PAUSE_MS)
			n++;
	return n;
}

void hare_drop_paused(void)
{
	int i;

	for (i = 0; i < KEPT_MAX; i++)
		if (g_kept[i].used && !g_kept[i].done) kept_forget(&g_kept[i]);
}

/* ---- the second card -----------------------------------------------------
 *
 * On a handheld with a second card slot (hare_set_card2) the card is a place
 * of its own after ROMs (xfer_set_card2): listed while cardslot has a state
 * to read, holding files only while the card is mounted. The server follows
 * cardslot's state file by its changes, never by reading it again and
 * again, through the launcher's one follower (src/card2lib.h's card2_follow,
 * in hare_poll as in the shelf's loop): whichever calls it first takes the
 * news, and card2_gen tells the other that the state moved. When the card
 * goes - pulled out, or let go of before Eject or Flash Drive takes it
 * (card2_on_let_go) - nothing new goes to it or comes from it, and every
 * file the page has open on it is closed: an upload that says which file it
 * is pauses with its part kept on the card, to go on with when the card is
 * back; any other upload's part goes; a download is cut. */

/* The follower's count of state changes the place last took (card2_gen) */
static unsigned g_card2_gen;

/* What the place says while the card is not in: its slot by name */
static void card2_why(char *out, size_t n)
{
	snprintf(out, n, T(S_HARE_CARD2_OUT), g_card2_slot);
}

/* A folder directly in the card's games folder that is a system's, as
 * xfer_set_card2 asks */
static bool card2_known(const char *folder)
{
	return g_card2_system(folder, NULL, NULL, NULL);
}

/* One request into the second card, ended now that it is not in (httpd_each) */
static void card2_end(httpd_req *r, void *ctx)
{
	char raw[XFER_PATH_MAX], dec[XFER_PATH_MAX];
	int tag = httpd_tag(r);
	kept_up *k;

	(void)ctx;
	if (!xfer_card2_out(httpd_query(r, "p", raw, sizeof raw))) return;
	if (tag == TAG_RECEIVING && (k = kept_writing(r))) {
		kept_unwrite(k);
		note(T(S_HARE_PAUSED), base_of(k->abs));
		return;
	}
	if (tag == TAG_RECEIVING) {
		if (g_uploads > 0) g_uploads--;
		g_parts_unsure = true;           /* its part goes with it (httpd_drop) */
		if (xfer_decode(raw, dec, sizeof dec)) note(T(S_HARE_FAILED), base_of(dec));
	}
	if (tag == TAG_SENDING && g_sends > 0) g_sends--;
	httpd_drop(r);
}

/* cardslot's state, into the place's: in with its games folder while it is
 * mounted, out otherwise, and no place while there is no state to read.
 * Going out, what the page has open on the card is closed (card2_end). */
static void card2_place_follow(void)
{
	const card2_state *st = card2_now();
	char games[XFER_PATH_MAX];
	bool was_in = xfer_card2_state() == XFER_CARD2_IN;

	if (!g_card2_slot[0]) return;
	g_card2_gen = card2_gen();
	if (st->state == CARD2_NONE) xfer_card2_set(XFER_CARD2_NONE, NULL);
	else if (st->state == CARD2_MOUNTED && card2_games_root(card2_mount_path(), games, sizeof games))
		xfer_card2_set(XFER_CARD2_IN, games);
	else xfer_card2_set(XFER_CARD2_OUT, NULL);
	if (was_in && xfer_card2_state() == XFER_CARD2_OUT) httpd_each(card2_end, NULL);
}

/* Eject or Flash Drive takes the card next (card2_let_go): out now, before
 * cardslot says so, and its files closed */
static void card2_let_go_portal(void)
{
	if (xfer_card2_state() != XFER_CARD2_IN) return;
	xfer_card2_set(XFER_CARD2_OUT, NULL);
	httpd_each(card2_end, NULL);
}

/* A part-file's line on the second card while the card is not in: left on
 * the list, for an open with the card back to take, rather than taken for
 * a part that is gone */
static bool card2_part_away(const char *path)
{
	const char *mount = card2_mount_path();
	size_t n = strlen(mount);

	return g_card2_slot[0] && xfer_card2_state() != XFER_CARD2_IN &&
	       !strncmp(path, mount, n) && path[n] == '/';
}

/* A request into the second card's place while it is out: why, whatever the
 * route. The routes' own xfer_resolve refuses it all the same. */
static bool card2_refused(httpd_req *r, bool done)
{
	char raw[XFER_PATH_MAX], why[160];

	if (!xfer_card2_out(httpd_query(r, "p", raw, sizeof raw)) &&
	    !(!strcmp(httpd_path(r), "/api/move") && xfer_card2_out(httpd_query(r, "to", raw, sizeof raw))))
		return false;
	if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
	card2_why(why, sizeof why);
	/* 410, which no other answer here is: not 409, which an upload hears
	 * as "go on from another byte" and a new folder as "already there" */
	httpd_reply_status(r, 410, why);
	return true;
}

/* The newest paused part: its bytes here, and its whole size, for the
 * screen's bar while nothing arrives. False with none. */
static bool kept_newest(long long *got, long long *total)
{
	const kept_up *best = NULL;
	unsigned now = kept_now();
	int i;

	for (i = 0; i < KEPT_MAX; i++) {
		const kept_up *k = &g_kept[i];

		if (!k->used || k->done || k->writer || now - k->last >= HARE_PAUSE_MS) continue;
		if (!best || now - k->last < now - best->last) best = k;
	}
	if (!best) return false;
	*got = kept_have(best);
	*total = best->size;
	return true;
}

/* A whole number from the query as the page writes one: digits, with a minus
 * first where `neg` allows one (a file's time before 1970). False when it is
 * not there or is anything else. */
static bool query_num(const httpd_req *r, const char *key, bool neg, long long *out)
{
	char v[24];
	const char *p = v;

	httpd_query(r, key, v, sizeof v);
	if (neg && *p == '-') p++;
	if (!*p || strlen(p) > 18) return false;
	for (; *p; p++) if (*p < '0' || *p > '9') return false;
	*out = strtoll(v, NULL, 10);
	return true;
}

static bool query_has(const httpd_req *r, const char *key)
{
	char v[4];

	return httpd_query(r, key, v, sizeof v)[0] != '\0';
}

/* Which file an upload is (size= and mod=), and for a PUT where it starts
 * (from=): 1 with all of them, 0 with none - a PUT as it always was - and -1
 * for anything between or malformed */
static int upload_key(const httpd_req *r, bool put, long long *size, long long *mod,
                      long long *from)
{
	bool any = query_has(r, "size") || query_has(r, "mod") || (put && query_has(r, "from"));

	if (!any) return 0;
	if (!query_num(r, "size", false, size) || !query_num(r, "mod", true, mod)) return -1;
	if (!put) return 1;
	if (!query_num(r, "from", false, from) || *from > *size) return -1;
	return 1;
}

/* 409: not from where this one asked, and how much is here, in a header the
 * page reads and in words a person can */
static void reply_have(httpd_req *r, long long have)
{
	char head[64], num[24], words[160], body[200];
	int n;

	snprintf(head, sizeof head, "X-Upload-Have: %lld\r\n", have);
	snprintf(num, sizeof num, "%lld", have);
	snprintf(words, sizeof words, T(S_HARE_HAVE), num);
	n = snprintf(body, sizeof body, "409 Conflict\n%s\n", words);
	if (n < 0 || n >= (int)sizeof body) n = 0;
	httpd_reply(r, 409, "text/plain; charset=utf-8", body, (size_t)n, head);
}

/* A cover into a console's or an album's .media: the folder is made by what
 * puts the first cover there (mk/payload.sh no longer ships an empty one per
 * console), so it is made here, that one level and only under a folder that
 * is there. */
static void media_dir(const char *abs)
{
	char dir[XFER_PATH_MAX];
	char *sl;

	snprintf(dir, sizeof dir, "%s", abs);
	if ((sl = strrchr(dir, '/'))) {
		*sl = '\0';
		if (!strcmp(base_of(dir), ".media")) card_mkdir(dir);
	}
}

/* A PUT that says which file it is, before its body: on from where it says,
 * or refused with nothing changed */
static void put_kept(httpd_req *r, const char *abs, long trail, long long size, long long mod,
                     long long from)
{
	char part[XFER_PATH_MAX];
	kept_up *k = kept_find(abs);
	bool same = k && !k->done && k->size == size && k->mod == mod;

	/* Closing after the file on its way: that file, paused, still goes on */
	if (g_closing && !same) {
		httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		httpd_reply_status(r, 503, T(S_HARE_CLOSING_REPLY));
		return;
	}
	if (!xfer_name_ok(base_of(abs))) {
		httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		httpd_reply_status(r, 400, T(S_HARE_BAD_NAME));
		return;
	}
	/* The body is the rest of the file, and the trailer when it says so */
	if (trail < 0 || (long long)httpd_content_len(r) - trail != size - from) {
		httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		httpd_reply_status(r, 400, T(S_HARE_NOT_AS_SENT));
		return;
	}
	if (!part_of(abs, part, sizeof part)) {
		httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		httpd_reply_status(r, 400, T(S_HARE_LONG_NAME));
		return;
	}
	/* Another file under this name, or the same one in place already: from
	 * the start, or refused when it asks to go on */
	if (k && !same) {
		if (from > 0) {
			httpd_want_body(r, HTTPD_BODY_NONE, NULL);
			reply_have(r, 0);
			return;
		}
		kept_forget(k);
		k = NULL;
	}
	/* A broken request still writing it - the client's hang-up lost with
	 * the network - ends here, what it had on the card, and this goes on.
	 * From exactly what is here, from the start too: a browser sends a PUT
	 * that broke on a connection it had kept open again by itself, the
	 * whole of it, and the page never hears of it (Chrome, seen in
	 * tools/portal-check.py). That one is refused with what is here, so the
	 * page asks and goes on from there, rather than the part going back to
	 * nothing. */
	if (k) kept_unwrite(k);
	if (from != (k ? kept_have(k) : 0)) {
		httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		reply_have(r, k ? kept_have(k) : 0);
		return;
	}
	/* Room for what is still to come: the part holds the rest already */
	if (!room_for(abs, size - from)) {
		httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		httpd_reply_status(r, 507, T(S_HARE_NO_ROOM));
		return;
	}
	media_dir(abs);
	/* On the list before the part is made (parts_note); one that goes on is
	 * on it already */
	if (!parts_note(part) || !sink_into(r, part, from)) {
		httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		httpd_reply_status(r, 500, T(S_HARE_NOT_PLACED));
		return;
	}
	if (!k) {
		k = kept_slot();
		k->used = true;
		snprintf(k->abs, sizeof k->abs, "%s", abs);
		k->size = size;
		k->mod = mod;
	}
	k->writer = r;
	k->from = from;
	k->last = kept_now();
	httpd_set_idle(r, KEPT_IDLE_MS);
	g_uploads++;
	snprintf(g_file, sizeof g_file, "%s", base_of(abs));
	note(T(S_HARE_RECEIVING), base_of(abs));
	httpd_set_tag(r, TAG_RECEIVING);
}

/* An upload in place: 200, and X-Closing with it while the handheld is
 * closing after the files on their way. This was one of them, and the screen
 * closes the server as soon as the last is in, so this answer is where the
 * page hears that nothing more goes, before it starts the next file: GET
 * /api/state's "closing" is asked every two seconds, and a file that ended
 * sooner had the next one go to a server that was gone, which the page took
 * for a Wi-Fi drop */
static void reply_placed(httpd_req *r)
{
	httpd_reply(r, 200, "text/plain", "ok", 2, g_closing ? "X-Closing: 1\r\n" : NULL);
}

/* Its body is here: the trailer off, the file whole, and in place under its
 * name; or refused, and the part gone with its key */
static void put_kept_done(httpd_req *r, kept_up *k, long trail)
{
	char part[XFER_PATH_MAX];
	struct stat st;

	if (g_uploads > 0) g_uploads--;
	httpd_set_tag(r, 0);
	k->writer = NULL;
	k->last = kept_now();
	if (!part_of(k->abs, part, sizeof part) || (trail && !trailer_off(part)) ||
	    card_lstat(part, &st) != 0 || !S_ISREG(st.st_mode) || (long long)st.st_size != k->size) {
		note(T(S_HARE_FAILED), base_of(k->abs));
		kept_forget(k);
		httpd_reply_status(r, 400, T(S_HARE_NOT_AS_SENT));
		return;
	}
	if (part_place(part, k->abs) != 0) {
		note(T(S_HARE_FAILED), base_of(k->abs));
		kept_forget(k);
		httpd_reply_status(r, 500, T(S_HARE_NOT_PLACED));
		return;
	}
	k->done = true;
	note_write(k->abs);
	if (g_after_write) g_after_write(k->abs);
	if (g_share_on && g_share.placed) g_share.placed(k->abs);
	note(T(S_HARE_RECEIVED), base_of(k->abs));
	reply_placed(r);
}

/* GET: how much of that file is here; DELETE: its part, gone */
static void route_upload(httpd_req *r, bool del)
{
	char req[XFER_PATH_MAX], abs[XFER_PATH_MAX], json[160];
	long long size, mod, have = 0, from;
	struct stat st;
	kept_up *k;
	bool busy = false, done = false;
	int n;

	httpd_query(r, "p", req, sizeof req);
	if (!xfer_resolve(req, abs, sizeof abs)) {
		httpd_reply_status(r, 403, T(S_HARE_CANNOT_WRITE));
		return;
	}
	if (!xfer_name_ok(base_of(abs)) || upload_key(r, false, &size, &mod, &from) != 1) {
		httpd_reply_status(r, 400, T(S_HARE_BAD_NAME));
		return;
	}
	k = kept_find(abs);
	if (k && (k->size != size || k->mod != mod)) k = NULL;     /* another file's */
	/* In place, unless it is not there as it was placed any more */
	if (k && k->done && !(card_lstat(abs, &st) == 0 && S_ISREG(st.st_mode) && (long long)st.st_size == size)) {
		kept_forget(k);
		k = NULL;
	}
	if (del) {
		if (k && !k->done) {
			note(T(S_HARE_FAILED), base_of(abs));
			kept_forget(k);
		}
		httpd_reply(r, 200, "text/plain", "ok", 2, NULL);
		return;
	}
	if (k) {
		have = kept_have(k);
		busy = k->writer != NULL;
		done = k->done;
	}
	n = snprintf(json, sizeof json, "{\"have\":%lld,\"size\":%lld,\"busy\":%s,\"done\":%s}",
	             have, size, busy ? "true" : "false", done ? "true" : "false");
	httpd_reply(r, 200, "application/json", json, (size_t)n, NULL);
}


/* A request is over. Only the two that put something on the screen have
 * anything to add to it.
 *
 * An upload still tagged never reached its second call - its body did not
 * arrive whole - so it failed however the connection ended, and its part-file
 * goes when httpd releases the request; or, one that said which file it is,
 * paused, its part kept for the page to go on with. A download says whether it went out
 * whole. */
static void on_end(httpd_req *r, bool whole, void *ctx)
{
	char req[XFER_PATH_MAX], abs[XFER_PATH_MAX];
	int tag = httpd_tag(r);
	kept_up *k;

	(void)ctx;
	if (!tag) return;
	/* An upload that says which file it is broke: kept to go on with */
	if (tag == TAG_RECEIVING && (k = kept_writing(r))) {
		k->writer = NULL;
		k->last = kept_now();
		if (g_uploads > 0) g_uploads--;
		note(T(S_HARE_PAUSED), base_of(k->abs));
		return;
	}
	/* Logs and an update's file name no root path: counted all the same */
	httpd_query(r, "p", req, sizeof req);
	if (!xfer_resolve(req, abs, sizeof abs)) {
		if (tag == TAG_SENDING && g_sends > 0) g_sends--;
		if (tag == TAG_RECEIVING && g_uploads > 0) g_uploads--;
		return;
	}
	if (tag == TAG_SENDING && g_sends > 0) g_sends--;
	if (tag == TAG_RECEIVING) {
		if (g_uploads > 0) g_uploads--;
		note(T(S_HARE_FAILED), base_of(abs));
	} else if (whole) {
		note(T(S_HARE_SENT), base_of(abs));
	} else {
		note(T(S_HARE_FAILED), base_of(abs));
	}
}

static void on_request(httpd_req *r, bool done, void *ctx)
{
	const char *m = httpd_method(r);
	const char *path = httpd_path(r);

	(void)ctx;
	/* A browser asked: File Transfer's last step (linksteps.h), and who it
	 * is, by its address and its session, for the count of browsers */
	if (!done) {
		const char *c = httpd_header(r, "Cookie"), *p = c ? strstr(c, "hare=") : NULL;
		char key[CLIENTS_KEY] = "";

		g_requests++;
		if (p && session_valid(r)) snprintf(key, sizeof key, "%.*s", CLIENTS_KEY - 1, p + 5);
		clients_note(&g_clients, httpd_peer(r), key, now_ms32());
	}

	/* Share Games (hare_set_share): its own routes, the sender's sign-in,
	 * and an upload of a file the player took. Nothing else of File
	 * Transfer's answers, its page neither. */
	if (g_share_on) {
		bool up = !strcmp(path, "/api/upload") && (!strcmp(m, "GET") || !strcmp(m, "DELETE"));
		bool put = !strcmp(path, "/api/file") && !strcmp(m, "PUT");

		if (!strncmp(path, "/share/", 7)) {
			g_share.route(r, done);
			return;
		}
		if (strcmp(path, "/api/auth") != 0) {
			char req[XFER_PATH_MAX], dec[XFER_PATH_MAX];
			long long size = -1;
			bool signed_in = session_valid(r);

			/* The path as the share named it: decoded, as xfer_resolve
			 * reads it after */
			httpd_query(r, "p", req, sizeof req);
			if (!signed_in || !(up || put) || !query_num(r, "size", false, &size) ||
			    !xfer_decode(req, dec, sizeof dec) || !g_share.allowed(dec, size)) {
				if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, signed_in ? 403 : 401, "not a file of this share");
				return;
			}
		}
	}

	/* The hotspot (hotspot.h): every name is the handheld there, so a
	 * request for another host is a phone checking for the internet, and
	 * the way to the page is the answer that opens its sign-in sheet on it
	 * (captive.h). Out of it, captive.js, the sheet's note, is empty. */
	if (g_captive[0] && !captive_host_is(httpd_header(r, "Host"), g_captive)) {
		char body[128], loc[96];
		int n = snprintf(body, sizeof body, "<a href=\"/\">%s</a>\n", T(S_CAPTIVE_LINK));

		if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		snprintf(loc, sizeof loc,
		         "Location: http://%s/\r\nCache-Control: no-store\r\n", g_captive);
		httpd_reply(r, 302, "text/html; charset=utf-8", body,
		            n > 0 && n < (int)sizeof body ? (size_t)n : 0, loc);
		return;
	}
	if (!g_captive[0] && !strcmp(path, "/web/captive.js")) {
		if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		httpd_reply(r, 200, "text/javascript; charset=utf-8", "", 0, NULL);
		return;
	}

	/* ---- the parts that need no session ----------------------------- */
	if (!done && !strcmp(m, "POST") && !strcmp(path, "/api/auth")) {
		if (httpd_content_len(r) > (g_share_on ? TOKEN_LEN : 16)) {
			httpd_reply_status(r, 400, "that is not a PIN");
			return;
		}
		httpd_want_body(r, HTTPD_BODY_MEM, NULL);
		return;
	}
	if (done && !strcmp(path, "/api/auth")) {
		size_t n;
		const char *body = httpd_body(r, &n);
		char cookie[128];

		if (now_ms32() < g_locked_until) {
			note("%s", T(S_HARE_LOCKED));
			httpd_reply_status(r, 429, "too many wrong PINs - wait a moment");
			return;
		}
		if (g_share_on ? n != TOKEN_LEN || !secret_eq(body, g_share_token, TOKEN_LEN)
		               : n != PIN_LEN || !secret_eq(body, g_pin, PIN_LEN)) {
			g_wrong++;
			if (++g_tries >= MAX_TRIES) {
				g_locked_until = now_ms32() + LOCKOUT_MS;
				g_tries = 0;
				note("%s", T(S_HARE_LOCKED));
			} else {
				note(T(S_HARE_WRONG_PIN), g_tries, MAX_TRIES);
			}
			/* The page says how many are left before the wait, which the
			 * device alone knows: a reload starts the page's own count over. */
			if (g_tries == 0) {
				httpd_reply_status(r, 401, "wrong PIN, now wait 30 seconds");
			} else {
				char why[48];

				snprintf(why, sizeof why, "wrong PIN, %d %s left", MAX_TRIES - g_tries,
				         MAX_TRIES - g_tries == 1 ? "try" : "tries");
				httpd_reply_status(r, 401, why);
			}
			return;
		}
		g_tries = 0;
		if (g_ntoken >= MAX_SESSIONS) g_ntoken = 0;    /* oldest falls off */
		if (!make_token(g_token[g_ntoken])) {
			httpd_reply_status(r, 500, "no randomness available");
			return;
		}
		snprintf(cookie, sizeof cookie,
		         "Set-Cookie: hare=%s; Path=/; HttpOnly; SameSite=Strict\r\n",
		         g_token[g_ntoken]);
		g_ntoken++;
		g_signed = true;
		note("%s", T(S_HARE_SIGNED_IN));
		httpd_reply(r, 200, "text/plain", "ok", 2, cookie);
		return;
	}

	/* The page's words, in the language that is on (MENU > Language): its
	 * file in res/web/i18n, which tools/i18n.py writes, or English's where
	 * the language has none (the host's pseudo-locale). The page loads it
	 * before its script, so the PIN prompt needs it too. One URL for every
	 * language, and the tag is the file's (httpd_reply_static), so a browser
	 * asks every time and a new language is never answered with the last. */
	if (!done && !strcmp(m, "GET") && !strcmp(path, "/i18n.js")) {
		char file[XFER_PATH_MAX];
		struct stat st;
		int n = snprintf(file, sizeof file, "%s/i18n/%s.js", g_web, lang_code(i18n_lang()));

		if (n < 0 || n >= (int)sizeof file || stat(file, &st) != 0)
			n = snprintf(file, sizeof file, "%s/i18n/en.js", g_web);
		if (n < 0 || n >= (int)sizeof file) { httpd_reply_status(r, 404, "no"); return; }
		httpd_reply_static(r, file, mime_for(file));
		return;
	}

	/* Which link the page came over, for the name it shows (hare_set_cable):
	 * a line of script the page reads before its own, answered here rather
	 * than kept in res/web, so the page's files stay the same over either
	 * link, a card's older web folder (which never asks) still loads, and
	 * nothing a browser keeps from one link names the other: no tag and
	 * build_head's no-store, where the page's files are tagged and kept.
	 * Asked by no page from before it, and missing from a server that does
	 * not answer it, the page is Wi-Fi's, as it always was. */
	if (!done && !strcmp(m, "GET") && !strcmp(path, "/link.js")) {
		static const char usb[] = "window.ZYPEROS_LINK = \"usb\";\n";
		static const char wifi[] = "window.ZYPEROS_LINK = \"wifi\";\n";

		httpd_reply(r, 200, "text/javascript; charset=utf-8", g_cable ? usb : wifi,
		            g_cable ? sizeof usb - 1 : sizeof wifi - 1, NULL);
		return;
	}

	/* The page and its assets. Served before the session check, because the
	 * page IS the PIN prompt - requiring a session to reach it would be a
	 * lock on the door to the lock. */
	if (!done && !strcmp(m, "GET") &&
	    (!strcmp(path, "/") || !strncmp(path, "/web/", 5))) {
		char file[XFER_PATH_MAX];
		const char *name = !strcmp(path, "/") ? "index.html" : path + 5;

		/* From res/web on the card, so the page can be restyled without a
		 * rebuild. The name is checked the same way a rename target is:
		 * these are assets, not a directory to browse. */
		if (!xfer_name_ok(name)) { httpd_reply_status(r, 404, "no"); return; }
		if (snprintf(file, sizeof file, "%s/%s", g_web, name) >= (int)sizeof file) {
			httpd_reply_status(r, 404, "no");
			return;
		}
		httpd_reply_static(r, file, mime_for(name));
		return;
	}

	/* ---- everything below needs one --------------------------------- */
	if (!session_valid(r)) {
		if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		httpd_reply_status(r, 401, "sign in first");
		return;
	}
	/* A signed-in browser asking is someone using it: what keeps a File
	 * Transfer hidden behind the shelf open (hare_quiet_ms). Counted only
	 * here, past the session, so guessing at the PIN never does. */
	if (!done) g_last_req = now_ms32();

	/* The second card's place while the card is not in: why, whatever was
	 * asked of it */
	if (card2_refused(r, done)) return;

	if (!strcmp(path, "/api/list")) {
		if (!done) { httpd_want_body(r, HTTPD_BODY_NONE, NULL); }
		if (done || httpd_content_len(r) == 0) route_list(r);
		return;
	}

	/* The shelf's pixel art for a folder (hare_set_icons): /icons/NES.png is
	 * <dir>/NES-still.png. The key is checked letter by letter, so nothing
	 * but a picture of that folder can be named. Tagged and asked again each
	 * time, as the page's own files are (httpd_reply_static): with a day's
	 * max-age a browser kept the old art for a day after an update changed
	 * it (1.0.5's new folder art, 2026-11-13). An unchanged picture costs a
	 * 304. */
	if (!strncmp(path, "/icons/", 7) && !strcmp(m, "GET")) {
		const char *k = path + 7, *dot = strrchr(k, '.');
		char file[XFER_PATH_MAX];

		if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		if (!g_icons[0] || !dot || strcmp(dot, ".png") || !icon_key_ok(k, (size_t)(dot - k)) ||
		    snprintf(file, sizeof file, "%s/%.*s-still.png", g_icons, (int)(dot - k), k) >= (int)sizeof file) {
			httpd_reply_status(r, 404, "no such picture");
			return;
		}
		httpd_reply_static(r, file, "image/png");
		return;
	}

	/* What the page asks before a batch and while one goes: the card's room
	 * (free, whole, and what it keeps whatever is sent), and whether the
	 * handheld is closing File Transfer after the files on their way. */
	if (!strcmp(path, "/api/state") && !strcmp(m, "GET")) {
		long long room = -1, whole = -1, kept = 0;
		hj j = { .max = 1024 };
		int i;

		if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		space_of(xfer_root_at(0), &room, &whole);
		/* The parts kept to go on with: on the card, so counted in free */
		for (i = 0; i < KEPT_MAX; i++)
			if (g_kept[i].used && !g_kept[i].done) kept += kept_have(&g_kept[i]);
		jfmt(&j, "{\"closing\":%s,\"free\":%lld,\"total\":%lld,\"reserve\":%lld,\"uploads\":%d,"
		     "\"paused\":%d,\"kept\":%lld",
		     g_closing ? "true" : "false", room, whole, (long long)HARE_RESERVE, g_uploads,
		     hare_paused(), kept);
		/* The second card's room beside the system card's, while it is a
		 * place: its own free and whole size while it is in; while it is
		 * out, none, and why */
		if (xfer_card2_state() != XFER_CARD2_NONE) {
			long long room2 = -1, whole2 = -1;
			bool in = xfer_card2_state() == XFER_CARD2_IN;

			for (i = 0; in && i < xfer_root_count(); i++)
				if (xfer_root_at(i)->card2) space_of(xfer_root_at(i), &room2, &whole2);
			jfmt(&j, ",\"card2\":{\"in\":%s,\"free\":%lld,\"total\":%lld",
			     in ? "true" : "false", room2, whole2);
			if (!in) {
				char why[160];

				card2_why(why, sizeof why);
				JLIT(&j, ",\"why\":");
				hj_str(&j, why);
			}
			JLIT(&j, "}");
		}
		JLIT(&j, "}");
		if (j.bad) httpd_reply_status(r, 500, T(S_HARE_NO_MEMORY));
		else httpd_reply(r, 200, "application/json", j.p, j.used, NULL);
		free(j.p);
		return;
	}

	/* System Update over the cable: see hare_set_update. */
	if (!strncmp(path, "/api/update", 11)) {
		int op = !strcmp(path, "/api/update") && !strcmp(m, "GET") ? HARE_UPDATE_STATE
		       : !strcmp(path, "/api/update/file") && !strcmp(m, "PUT") ? HARE_UPDATE_FILE
		       : !strcmp(path, "/api/update/check") && !strcmp(m, "POST") ? HARE_UPDATE_CHECK
		       : !strcmp(path, "/api/update/install") && !strcmp(m, "POST") ? HARE_UPDATE_INSTALL
		       : !strcmp(path, "/api/update/restart") && !strcmp(m, "POST") ? HARE_UPDATE_RESTART
		       : -1;
		char name[128], dest[XFER_PATH_MAX], part[XFER_PATH_MAX + 8], why[160] = "";
		size_t len = 0;
		long trail;
		char *json;

		if (op < 0 || !g_update) {
			if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
			httpd_reply_status(r, 404, op < 0 ? "no such thing" : "no updates here");
			return;
		}
		httpd_query(r, "name", name, sizeof name);
		if (op != HARE_UPDATE_FILE) {
			if (!done) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				if (httpd_content_len(r) > 0) return;   /* answered once it is gone */
			}
			reply_json(r, g_update(op, name, NULL, 0, &len, why, sizeof why), &len, why, T(S_HARE_COULD_NOT));
			return;
		}
		/* A file: where it goes is the hook's to say, before a byte lands */
		dest[0] = '\0';
		if (!done) {
			if (g_closing) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 503, T(S_HARE_CLOSING_REPLY));
				return;
			}
			/* The page's trailer, as for any file (trailer_of) */
			if ((trail = trailer_of(r)) < 0) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 400, T(S_HARE_NOT_AS_SENT));
				return;
			}
			json = g_update(HARE_UPDATE_FILE, name, dest, sizeof dest, &len, why, sizeof why);
			if (!json || !dest[0] || snprintf(part, sizeof part, "%s.part", dest) >= (int)sizeof part) {
				free(json);
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 400, why[0] ? why : T(S_HARE_NOT_UPDATE_FILE));
				return;
			}
			free(json);
			if (!room_for(dest, httpd_content_len(r) - trail)) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 507, T(S_HARE_NO_ROOM));
				return;
			}
			/* Not on the list of part-files (PARTS_LIST): the hook's folder
			 * is outside every root, and goes whole without it */
			if (!sink_into(r, part, -1)) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 500, T(S_HARE_NOT_PLACED));
				return;
			}
			g_uploads++;
			snprintf(g_file, sizeof g_file, "%s", name);
			note(T(S_HARE_RECEIVING), name);
			httpd_set_tag(r, TAG_RECEIVING);
			return;
		}
		if (g_uploads > 0) g_uploads--;
		httpd_set_tag(r, 0);
		json = g_update(HARE_UPDATE_FILE, name, dest, sizeof dest, &len, why, sizeof why);
		free(json);
		if (!dest[0] || snprintf(part, sizeof part, "%s.part", dest) >= (int)sizeof part) {
			httpd_reply_status(r, 500, T(S_HARE_NOT_PLACED));
			return;
		}
		if ((trail = trailer_of(r)) < 0 || (trail && !trailer_off(part))) {
			part_drop(part);
			httpd_reply_status(r, 400, T(S_HARE_NOT_AS_SENT));
			note(T(S_HARE_FAILED), name);
			return;
		}
		if (part_place(part, dest) != 0) {
			part_drop(part);
			httpd_reply_status(r, 500, T(S_HARE_NOT_PLACED));
			note(T(S_HARE_FAILED), name);
			return;
		}
		note(T(S_HARE_RECEIVED), name);
		reply_json(r, g_update(HARE_UPDATE_FILED, name, dest, sizeof dest, &len, why, sizeof why),
		           &len, why, T(S_HARE_COULD_NOT));
		return;
	}

	/* Box art: which games want covers, and which cover each gets from a
	 * collection's names. See hare_set_art. */
	if (!strcmp(path, "/api/art/wanted") && !strcmp(m, "GET")) {
		char why[128] = "";
		size_t len = 0;
		char *json;

		if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		if (!g_art_wanted) { httpd_reply_status(r, 404, "no box art here"); return; }
		if (!(json = g_art_wanted(&len, why, sizeof why))) {
			httpd_reply_status(r, 500, why[0] ? why : T(S_HARE_COULD_NOT_LOOK));
			return;
		}
		httpd_reply(r, 200, "application/json", json, len, NULL);
		free(json);
		return;
	}
	/* The same body either way: a collection's names to match by, or its
	 * No-Intro list to match what they left by checksum. */
	if ((!strcmp(path, "/api/art/match") || !strcmp(path, "/api/art/crc") ||
	     !strcmp(path, "/api/art/nointro")) && !strcmp(m, "POST")) {
		hare_art_fn fn = !strcmp(path, "/api/art/crc") ? g_art_crc
		               : !strcmp(path, "/api/art/nointro") ? g_art_nointro : g_art_match;
		char raw[XFER_PATH_MAX], folder[XFER_PATH_MAX], why[128] = "";
		size_t len = 0;
		char *body, *json;

		if (!done) {
			long n = httpd_content_len(r);

			if (!fn) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 404, "no box art here");
				return;
			}
			if (n <= 0 || n > ART_NAMES_MAX) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 413, T(S_HARE_NOT_NAMES));
				return;
			}
			httpd_want_body(r, HTTPD_BODY_FILE, ART_NAMES_TMP);
			return;
		}
		httpd_query(r, "s", raw, sizeof raw);
		body = file_read(ART_NAMES_TMP, ART_NAMES_MAX + 1, &len);
		remove(ART_NAMES_TMP);
		if (!raw[0] || !xfer_decode(raw, folder, sizeof folder)) {
			free(body);
			httpd_reply_status(r, 400, T(S_HARE_WHICH_SHELF));
			return;
		}
		if (!body) { httpd_reply_status(r, 500, T(S_HARE_NAMES_LOST)); return; }
		json = fn(folder, body, &len, why, sizeof why);
		free(body);
		if (!json) {
			httpd_reply_status(r, 500, why[0] ? why : T(S_HARE_COULD_NOT_MATCH));
			return;
		}
		note(T(S_HARE_BOX_ART), folder);
		httpd_reply(r, 200, "application/json", json, len, NULL);
		free(json);
		return;
	}

	/* Album covers: which albums want one, and which release a search reply
	 * names. See hare_set_albums. */
	if (!strcmp(path, "/api/albums/wanted") && !strcmp(m, "GET")) {
		char why[128] = "";
		size_t len = 0;

		if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		if (!g_albums_wanted) { httpd_reply_status(r, 404, "no album covers here"); return; }
		reply_json(r, g_albums_wanted(&len, why, sizeof why), &len, why, T(S_HARE_COULD_NOT_LOOK));
		return;
	}
	if (!strcmp(path, "/api/albums/pick") && !strcmp(m, "POST")) {
		char idq[16], why[128] = "";
		size_t len = 0, n;
		char *reply;

		if (!done) {
			long cl = httpd_content_len(r);

			if (!g_albums_pick) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 404, "no album covers here");
				return;
			}
			if (cl <= 0 || cl > PICK_MAX) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 413, T(S_HARE_NOT_SEARCH));
				return;
			}
			httpd_want_body(r, HTTPD_BODY_FILE, PICK_TMP);
			return;
		}
		httpd_query(r, "id", idq, sizeof idq);
		reply = file_read(PICK_TMP, PICK_MAX + 1, &n);
		remove(PICK_TMP);
		if (!idq[0] || !reply) {
			free(reply);
			httpd_reply_status(r, 400, T(S_HARE_WHICH_ALBUM));
			return;
		}
		n = strlen(reply);
		reply_json(r, g_albums_pick(atoi(idq), reply, n, &len, why, sizeof why),
		           &len, why, T(S_HARE_COULD_NOT_PICK));
		free(reply);
		return;
	}

	/* The SteamGridDB key: given and taken off, never read back. See
	 * hare_set_sgdb. */
	if (!strncmp(path, "/api/sgdb", 9)) {
		int op = !strcmp(path, "/api/sgdb") && !strcmp(m, "GET") ? HARE_SGDB_STATE
		       : !strcmp(path, "/api/sgdb/key") && !strcmp(m, "POST") ? HARE_SGDB_KEY
		       : !strcmp(path, "/api/sgdb/remove") && !strcmp(m, "POST") ? HARE_SGDB_REMOVE
		       : -1;
		char why[128] = "";
		size_t len = 0, n = 0;
		const char *body = NULL;

		if (!done) {
			long cl = httpd_content_len(r);

			if (op < 0 || !g_sgdb) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 404, op < 0 ? "no such thing" : "no SteamGridDB here");
				return;
			}
			if (op == HARE_SGDB_KEY) {
				if (cl <= 0 || cl > SGDB_BODY_MAX) {
					httpd_want_body(r, HTTPD_BODY_NONE, NULL);
					httpd_reply_status(r, 413, T(S_HARE_NOT_KEY));
					return;
				}
				httpd_want_body(r, HTTPD_BODY_MEM, NULL);
				return;
			}
			httpd_want_body(r, HTTPD_BODY_NONE, NULL);
			if (cl > 0) return;     /* answered once the body is gone */
		}
		if (op == HARE_SGDB_KEY) body = httpd_body(r, &n);
		reply_json(r, g_sgdb(op, body ? body : "", n, &len, why, sizeof why),
		           &len, why, T(S_HARE_COULD_NOT));
		/* The key itself, in the request's own buffer: gone before httpd
		 * frees it, so no later allocation can hand it on. */
		if (body && n) memset((char *)body, 0, n);
		if (op == HARE_SGDB_KEY) note("%s", T(S_HARE_SGDB_CHECKING));
		else if (op == HARE_SGDB_REMOVE) note("%s", T(S_HARE_SGDB_REMOVED));
		return;
	}

	/* Download logs: packed when asked, named for the day, and sent. The
	 * pack is removed as soon as it is open - the stream keeps it alive - so
	 * nothing is left in /tmp however the download ends. */
	if (!strcmp(path, "/api/logs") && !strcmp(m, "GET")) {
		char pack[XFER_PATH_MAX], name[128], extra[256];

		if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		if (!g_pack_logs || !g_pack_logs(pack, sizeof pack, name, sizeof name)) {
			httpd_reply_status(r, 500, T(S_HARE_LOGS_FAILED));
			return;
		}
		snprintf(extra, sizeof extra,
		         "Content-Disposition: attachment; filename=\"%s\"\r\n", name);
		if (httpd_reply_file(r, pack, "application/gzip", extra)) {
			note("%s", T(S_HARE_LOGS));
			httpd_set_tag(r, TAG_SENDING);
			g_sends++;
		}
		remove(pack);
		return;
	}

	if (!strcmp(path, "/api/file") && !strcmp(m, "GET")) {
		char req[XFER_PATH_MAX], abs[XFER_PATH_MAX];
		char extra[XFER_PATH_MAX + 64];

		if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		httpd_query(r, "p", req, sizeof req);
		if (!xfer_resolve(req, abs, sizeof abs)) {
			httpd_reply_status(r, 403, T(S_HARE_CANNOT_LOOK));
			return;
		}
		/* Named, so a browser saves it as itself rather than as "file". The
		 * name is quoted and cannot contain a quote - xfer_name_ok refused
		 * control bytes and the filesystem refuses the rest. */
		if (snprintf(extra, sizeof extra,
		             "Content-Disposition: attachment; filename=\"%s\"\r\n",
		             base_of(abs)) >= (int)sizeof extra) {
			/* Dropped whole rather than cut. A truncated header has no
			 * closing quote and no CRLF, so it does not become a shorter
			 * header - it becomes a broken response, with the next header
			 * running into this one. The download still works; the browser
			 * just names the file from the URL. */
			extra[0] = '\0';
		}
		/* A cover drawn beside a game in the list (thumb=1) is not a download
		 * anyone asked for: a folder of them would fill the screen's last
		 * line with covers, one after another. */
		{
			char thumb[4];

			if (httpd_query(r, "thumb", thumb, sizeof thumb)[0]) {
				httpd_reply_fd(r, card_read(r, abs), mime_for(abs), NULL);
				return;
			}
		}
		if (g_closing) {
			httpd_reply_status(r, 503, T(S_HARE_CLOSING_REPLY));
			return;
		}
		/* Only once the file is really going out: a 404 said "sending" too. */
		if (httpd_reply_fd(r, card_read(r, abs), mime_for(abs), extra[0] ? extra : NULL)) {
			note(T(S_HARE_SENDING), base_of(abs));
			httpd_set_tag(r, TAG_SENDING);
			g_sends++;
		}
		return;
	}

	/* How much of a file the handheld holds, to go on from; or its part
	 * gone (the uploads that go on from where they broke, above) */
	if (!strcmp(path, "/api/upload") && (!strcmp(m, "GET") || !strcmp(m, "DELETE"))) {
		if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		route_upload(r, !strcmp(m, "DELETE"));
		return;
	}

	if (!strcmp(path, "/api/file") && !strcmp(m, "PUT")) {
		char req[XFER_PATH_MAX], abs[XFER_PATH_MAX];
		long trail = trailer_of(r);
		long long size = 0, mod = 0, from = 0;
		int key = upload_key(r, true, &size, &mod, &from);
		kept_up *k;

		httpd_query(r, "p", req, sizeof req);
		if (!xfer_resolve(req, abs, sizeof abs)) {
			if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
			httpd_reply_status(r, 403, T(S_HARE_CANNOT_WRITE));
			return;
		}
		/* One that says which file it is: kept when it breaks, and on from
		 * where the last one stopped */
		if (!done && key < 0) {
			httpd_want_body(r, HTTPD_BODY_NONE, NULL);
			httpd_reply_status(r, 400, T(S_HARE_NOT_AS_SENT));
			return;
		}
		if (!done && key > 0) {
			put_kept(r, abs, trail, size, mod, from);
			return;
		}
		if (done && (k = kept_writing(r))) {
			put_kept_done(r, k, trail);
			return;
		}
		if (!done) {
			char part[XFER_PATH_MAX];

			if (g_closing) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 503, T(S_HARE_CLOSING_REPLY));
				return;
			}
			/* Before room_for, because a name the card cannot store is not a
			 * space problem and must not be reported as one. xfer_resolve
			 * checks where a path goes, not whether its last component is a
			 * legal filename here - that is this call. */
			if (!xfer_name_ok(base_of(abs))) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 400, T(S_HARE_BAD_NAME));
				return;
			}
			/* A trailer this does not know, before a byte lands: refused
			 * here, nothing is written and nothing replaced */
			if (trail < 0) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 400, T(S_HARE_NOT_AS_SENT));
				return;
			}
			/* The file's own size, without the page's trailer */
			if (!room_for(abs, httpd_content_len(r) - trail)) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 507, T(S_HARE_NO_ROOM));
				return;
			}
			media_dir(abs);
			/* Into a part-file and renamed at the end, so a transfer that
			 * dies halfway leaves the original alone rather than replacing it
			 * with the front half of something else. The same argument as
			 * atomic.c makes for every config this launcher writes, and it
			 * matters more here: the thing being replaced may be the only
			 * copy of a save. */
			if (snprintf(part, sizeof part, "%s.part", abs) >= (int)sizeof part) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 400, T(S_HARE_LONG_NAME));
				return;
			}
			/* On the list before its first byte (parts_note), and made in
			 * its folder from the root with no link followed (sink_into) */
			if (!parts_note(part) || !sink_into(r, part, -1)) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 500, T(S_HARE_NOT_PLACED));
				return;
			}
			g_uploads++;
			snprintf(g_file, sizeof g_file, "%s", base_of(abs));
			note(T(S_HARE_RECEIVING), base_of(abs));
			httpd_set_tag(r, TAG_RECEIVING);
			return;
		}
		{
			char part[XFER_PATH_MAX];

			/* Checked again, though the first call already refused a name
			 * this long: the two have to agree about where the bytes went,
			 * and "it cannot happen here because of something forty lines
			 * up" is a thing that stops being true when one of them moves. */
			if (g_uploads > 0) g_uploads--;
			/* The body is here. What happens to it is said below, not by
			 * on_end. */
			httpd_set_tag(r, 0);
			if (snprintf(part, sizeof part, "%s.part", abs) >= (int)sizeof part) {
				httpd_reply_status(r, 500, T(S_HARE_LONG_NAME));
				return;
			}
			/* What the page sent, and nothing it added: the trailer checked
			 * and cut, or the whole part-file goes and the file of this name
			 * stays as it was */
			if (trail < 0 || (trail && !trailer_off(part))) {
				part_drop(part);
				httpd_reply_status(r, 400, T(S_HARE_NOT_AS_SENT));
				note(T(S_HARE_FAILED), base_of(abs));
				return;
			}
			if (part_place(part, abs) != 0) {
				part_drop(part);
				httpd_reply_status(r, 500, T(S_HARE_NOT_PLACED));
				note(T(S_HARE_FAILED), base_of(abs));
				return;
			}
			note_write(abs);
			if (g_after_write) g_after_write(abs);
			if (g_share_on && g_share.placed) g_share.placed(abs);
			note(T(S_HARE_RECEIVED), base_of(abs));
			reply_placed(r);
		}
		return;
	}

	if (!strcmp(path, "/api/rename") && !strcmp(m, "POST")) {
		char req[XFER_PATH_MAX], to[XFER_NAME_MAX];
		char abs[XFER_PATH_MAX], dst[XFER_PATH_MAX];
		char *slash;
		bool music;

		if (!done) { httpd_want_body(r, HTTPD_BODY_NONE, NULL); return; }
		httpd_query(r, "p", req, sizeof req);
		httpd_query(r, "to", to, sizeof to);
		if (!xfer_resolve(req, abs, sizeof abs)) {
			httpd_reply_status(r, 403, T(S_HARE_CANNOT_WRITE));
			return;
		}
		/* A folder a delete may never take keeps its name too: a root, and a
		 * console's own folder, the name the shelf looks for its games by
		 * (xfer_console). Its games and folders rename as before. */
		{
			const char *why = NULL;
			struct stat st;

			if (card_lstat(abs, &st) == 0 && S_ISDIR(st.st_mode) &&
			    xfer_delete_rule(abs, &why) == XFER_DEL_NO) {
				httpd_reply_status(r, 403, why && why[0] ? why : T(S_HARE_CANNOT_RENAME));
				return;
			}
		}
		/* The destination is decoded HERE and checked as one name. It is not
		 * run through xfer_resolve, because a rename names a sibling: letting
		 * it be a path would let a rename move a file to another root. */
		{
			char dec[XFER_NAME_MAX];

			if (!xfer_decode(to, dec, sizeof dec) || !xfer_name_ok(dec)) {
				httpd_reply_status(r, 400, T(S_HARE_BAD_NAME));
				return;
			}
			snprintf(dst, sizeof dst, "%s", abs);
			slash = strrchr(dst, '/');
			if (!slash) { httpd_reply_status(r, 400, T(S_HARE_CANNOT_RENAME)); return; }
			if ((size_t)(slash - dst) + 1 + strlen(dec) >= sizeof dst) {
				httpd_reply_status(r, 400, T(S_HARE_LONG_NAME));
				return;
			}
			strcpy(slash + 1, dec);
		}
		/* The parts in it listed where they are going first (parts_follow) */
		if (!parts_follow(abs, dst)) {
			httpd_reply_status(r, 500, T(S_HARE_NOT_PLACED));
			return;
		}
		/* In Music or Audiobooks, MP4 stopped first if it plays this or from
		 * in here, and the launcher told after, as for Tidy names */
		music = tidy_root(abs) != NULL;
		if (music && g_before_delete) g_before_delete(abs);
		if (card_rename(abs, dst) != 0) {
			httpd_reply_status(r, 500, strerror(errno));
			return;
		}
		if (music && g_after_rename) g_after_rename(abs, dst, false);
		note_write(dst);
		note_write(abs);   /* it left one name and arrived at another */
		note(T(S_HARE_RENAMED), base_of(dst));
		httpd_reply(r, 200, "text/plain", "ok", 2, NULL);
		return;
	}

	if (!strcmp(path, "/api/tidy") && (!strcmp(m, "GET") || !strcmp(m, "POST"))) {
		static tidy_item it[TIDY_MAX];
		char req[XFER_PATH_MAX], abs[XFER_PATH_MAX], from[XFER_PATH_MAX], to[XFER_PATH_MAX];
		const xfer_root *rt;
		bool apply = !strcmp(m, "POST");
		int n, i, renamed = 0, skipped = 0;
		struct stat st;
		hj j = { 0 };

		if (!done) { httpd_want_body(r, HTTPD_BODY_NONE, NULL); if (apply) return; }
		httpd_query(r, "p", req, sizeof req);
		if (!xfer_resolve(req, abs, sizeof abs)) {
			httpd_reply_status(r, 403, T(S_HARE_CANNOT_WRITE));
			return;
		}
		if (card_lstat(abs, &st) != 0 || !S_ISDIR(st.st_mode)) {
			httpd_reply_status(r, 404, T(S_HARE_NOT_FOLDER));
			return;
		}
		if (!(rt = tidy_root(abs))) {
			httpd_reply_status(r, 400, T(S_HARE_TIDY_WHERE));
			return;
		}
		if ((n = tidy_plan(abs, rt, it, TIDY_MAX)) < 0) {
			httpd_reply_status(r, 500, strerror(errno));
			return;
		}
		if (apply) {
			/* MP4 stopped first if it plays from in here */
			if (n && g_before_delete) g_before_delete(abs);
			for (i = 0; i < n; i++) {
				if (it[i].skip) { skipped++; continue; }
				if (it[i].folder) continue;
				if (snprintf(from, sizeof from, "%s/%s", abs, it[i].from) >= (int)sizeof from ||
				    snprintf(to, sizeof to, "%s/%s", abs, it[i].to) >= (int)sizeof to) {
					skipped++;
					continue;
				}
				/* Its parts listed where they are going first (parts_follow) */
				if (parts_follow(from, to) && card_rename(from, to) == 0) renamed++; else skipped++;
			}
			snprintf(from, sizeof from, "%s", abs);
			for (i = 0; i < n; i++) {
				if (!it[i].folder || it[i].skip) continue;
				if (snprintf(to, sizeof to, "%.*s/%s", (int)(strrchr(abs, '/') - abs), abs,
				             it[i].to) >= (int)sizeof to) {
					skipped++;
					continue;
				}
				if (parts_follow(from, to) && card_rename(from, to) == 0) {
					renamed++;
					note_write(from);
					snprintf(abs, sizeof abs, "%s", to);
				} else {
					skipped++;
				}
			}
			/* Once, whatever was renamed: the folder's old path and its new */
			if (renamed && g_after_rename) g_after_rename(from, abs, true);
			note_write(abs);
			note(TN(S_HARE_TIDIED, renamed), renamed, base_of(abs));
		}
		j.max = 512 + (size_t)n * (2 * XFER_NAME_MAX + 64);
		if (apply) {
			jfmt(&j, "{\"renamed\":%d,\"skipped\":%d,\"folder\":", renamed, skipped);
			hj_str(&j, strrchr(abs, '/') + 1);
			JLIT(&j, "}");
		} else {
			JLIT(&j, "{\"items\":[");
			for (i = 0; i < n; i++) {
				if (i) JLIT(&j, ",");
				JLIT(&j, "{\"from\":");
				hj_str(&j, it[i].from);
				JLIT(&j, ",\"to\":");
				hj_str(&j, it[i].to);
				jfmt(&j, ",\"folder\":%s,\"skip\":%s}", it[i].folder ? "true" : "false",
				     it[i].skip ? "true" : "false");
			}
			JLIT(&j, "]}");
		}
		if (j.bad)  httpd_reply_status(r, 500, j.over ? T(S_HARE_REPLY_LONG)
		                                              : T(S_HARE_NO_MEMORY));
		else        httpd_reply(r, 200, "application/json", j.p, j.used, NULL);
		free(j.p);
		return;
	}

	if (!strcmp(path, "/api/delete") && !strcmp(m, "POST")) {
		char req[XFER_PATH_MAX], abs[XFER_PATH_MAX];
		struct stat st;

		if (!done) { httpd_want_body(r, HTTPD_BODY_NONE, NULL); return; }
		httpd_query(r, "p", req, sizeof req);
		if (!xfer_resolve(req, abs, sizeof abs)) {
			httpd_reply_status(r, 403, T(S_HARE_CANNOT_WRITE));
			return;
		}
		if (card_lstat(abs, &st) != 0) { httpd_reply_status(r, 404, T(S_HARE_NOT_THERE)); return; }
		/* A folder goes as xfer_delete_rule says, and only with everything
		 * in it when the page asked for that by name (all=1), having shown
		 * what is inside first - see /api/count. It was rmdir alone once:
		 * one click should not take a whole system's ROMs, and a folder
		 * that had to be emptied first was a confirmation nobody had to
		 * design. That still holds where it matters, and an album or a
		 * book no longer has to be emptied a file at a time. */
		if (S_ISDIR(st.st_mode)) {
			const char *why;
			xfer_del rule = xfer_delete_rule(abs, &why);
			char all[4];

			httpd_query(r, "all", all, sizeof all);
			if (rule == XFER_DEL_NO) { httpd_reply_status(r, 403, why); return; }
			if (card_unlink(abs, AT_REMOVEDIR) != 0) {
				int files = 0, folders = 0, n;

				if (rule != XFER_DEL_ALL) { httpd_reply_status(r, 409, why); return; }
				if (strcmp(all, "1") != 0) {
					httpd_reply_status(r, 409, T(S_HARE_NOT_EMPTY));
					return;
				}
				n = tree_count_at(abs, HARE_DELETE_MAX, &files, &folders);
				if (n < 0 || n > HARE_DELETE_MAX) {
					httpd_reply_status(r, 413, T(S_HARE_TOO_MUCH));
					return;
				}
				if (g_before_delete) g_before_delete(abs);
				if (!tree_delete_at(abs)) {
					httpd_reply_status(r, 500, T(S_HARE_PARTLY_DELETED));
					note_write(abs);
					return;
				}
			}
		} else if (card_unlink(abs, 0) != 0) {
			httpd_reply_status(r, 500, strerror(errno));
			return;
		}
		note_write(abs);
		note(T(S_HARE_DELETED), base_of(abs));
		httpd_reply(r, 200, "text/plain", "ok", 2, NULL);
		return;
	}

	/* What deleting a folder would take, asked before the page asks you:
	 * how much is in it, and whether it may go whole, only empty, or not at
	 * all - xfer_delete_rule, with the reason when it will not. */
	if (!strcmp(path, "/api/count") && !strcmp(m, "GET")) {
		char req[XFER_PATH_MAX], abs[XFER_PATH_MAX];
		const char *why, *rule;
		int files = 0, folders = 0, n;
		struct stat st;
		hj j = { 0 };

		if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		httpd_query(r, "p", req, sizeof req);
		if (!xfer_resolve(req, abs, sizeof abs)) {
			httpd_reply_status(r, 403, T(S_HARE_CANNOT_LOOK));
			return;
		}
		if (card_lstat(abs, &st) != 0 || !S_ISDIR(st.st_mode)) {
			httpd_reply_status(r, 404, T(S_HARE_NOT_FOLDER));
			return;
		}
		switch (xfer_delete_rule(abs, &why)) {
		case XFER_DEL_ALL:   rule = "all";   break;
		case XFER_DEL_EMPTY: rule = "empty"; break;
		default:             rule = "no";    break;
		}
		n = tree_count_at(abs, HARE_DELETE_MAX, &files, &folders);
		j.max = 512;
		jfmt(&j, "{\"files\":%d,\"folders\":%d,\"too_many\":%s,\"rule\":\"%s\",\"why\":",
		     files, folders, n > HARE_DELETE_MAX ? "true" : "false", rule);
		hj_str(&j, why);
		jfmt(&j, "}");
		if (j.bad)  httpd_reply_status(r, 500, j.over ? T(S_HARE_REPLY_LONG)
		                                              : T(S_HARE_NO_MEMORY));
		else        httpd_reply(r, 200, "application/json", j.p, j.used, NULL);
		free(j.p);
		return;
	}

	/* Drag and drop on the page (2026-11-13): entry `p` - a file, or a
	 * folder, a disc set whole - into folder `to`, on the card. A loose
	 * sheet takes the files it names beside it and the files kept by its
	 * stem (src/sheet.h), so a .cue never leaves its .bin behind. All or
	 * nothing: a name already in `to` refuses the whole move, and says
	 * which. A game's art, saves and states go by its name, which a move
	 * does not change, so they stay where they are. */
	if (!strcmp(path, "/api/move") && !strcmp(m, "POST")) {
		static char from[MOVE_MAX][XFER_PATH_MAX], into[MOVE_MAX][XFER_PATH_MAX];
		static sheet_names sn;
		char req[XFER_PATH_MAX], toq[XFER_PATH_MAX], abs[XFER_PATH_MAX], dir[XFER_PATH_MAX];
		char parent[XFER_PATH_MAX], msg[512];
		const char *base, *with[2];
		const xfer_root *rt;
		struct stat st, ds;
		int n = 0, i, moved;
		bool music;

		if (!done) { httpd_want_body(r, HTTPD_BODY_NONE, NULL); return; }
		httpd_query(r, "p", req, sizeof req);
		httpd_query(r, "to", toq, sizeof toq);
		if (!xfer_resolve(req, abs, sizeof abs) || !xfer_resolve(toq, dir, sizeof dir)) {
			httpd_reply_status(r, 403, T(S_HARE_CANNOT_WRITE));
			return;
		}
		/* Within one root, and never a root itself (the query is still
		 * encoded: the resolved paths are what say it). A game moves among
		 * its console's folders; nothing crosses into Saves or the states. */
		rt = move_root(abs);
		if (!rt || rt != move_root(dir) || !strcmp(abs, rt->path)) {
			httpd_reply_status(r, 400, T(S_HARE_CANNOT_MOVE));
			return;
		}
		if (card_lstat(abs, &st) != 0) { httpd_reply_status(r, 404, strerror(errno)); return; }
		/* A folder only when a delete would take it whole: a console's own
		 * folder under ROMs, or one in BIOS or Saves, stays where the shelf
		 * and the cores look for it (xfer_delete_rule) */
		if (S_ISDIR(st.st_mode)) {
			const char *why = NULL;

			if (xfer_delete_rule(abs, &why) != XFER_DEL_ALL) {
				httpd_reply_status(r, 403, why ? why : T(S_HARE_CANNOT_MOVE));
				return;
			}
		}
		if (card_lstat(dir, &ds) != 0 || !S_ISDIR(ds.st_mode)) {
			httpd_reply_status(r, 400, T(S_HARE_CANNOT_MOVE));
			return;
		}
		base = base_of(abs);
		snprintf(parent, sizeof parent, "%.*s", (int)(base - 1 - abs), abs);
		/* Into the folder it is in already: nothing to do */
		if (!strcmp(parent, dir)) { httpd_reply(r, 200, "text/plain", "ok", 2, NULL); return; }
		/* A folder into itself, or a folder in it */
		if (!strcmp(dir, abs) || (!strncmp(dir, abs, strlen(abs)) && dir[strlen(abs)] == '/')) {
			httpd_reply_status(r, 400, T(S_HARE_MOVE_INTO_ITSELF));
			return;
		}
		snprintf(from[n], XFER_PATH_MAX, "%s", abs);
		if (snprintf(into[n], XFER_PATH_MAX, "%s/%s", dir, base) >= XFER_PATH_MAX) {
			httpd_reply_status(r, 400, T(S_HARE_LONG_NAME));
			return;
		}
		n++;
		if (S_ISREG(st.st_mode)) {
			char stem[XFER_NAME_MAX + 1];
			const char *dot = strrchr(base, '.');
			int k, nw;

			sn.n = 0;
			sn.outside = false;
			if (sheet_is(base)) sheet_read(parent, base, &sn, 0);
			nw = sheet_sides(base, with);
			snprintf(stem, sizeof stem, "%.*s", dot && dot != base ? (int)(dot - base) : (int)strlen(base), base);
			for (k = 0; k < nw && sn.n < SHEET_NAMES; k++)
				snprintf(sn.name[sn.n++], SHEET_PATH, "%s.%s", stem, with[k]);
			/* Only what is there, beside it in its own folder: a sheet's
			 * name in another folder, or one that leaves it, stays put */
			for (k = 0; k < sn.n && n < MOVE_MAX; k++) {
				struct stat ts;
				bool dup = false;

				size_t nl = strlen(sn.name[k]);

				if (strchr(sn.name[k], '/') || !strcasecmp(sn.name[k], base)) continue;
				/* Nothing a root keeps from the page, by a sheet's naming it */
				if (rt->no_cfg && nl > 4 && !strcasecmp(sn.name[k] + nl - 4, ".cfg")) continue;
				snprintf(from[n], XFER_PATH_MAX, "%s/%s", parent, sn.name[k]);
				for (i = 0; i < n; i++)
					if (!strcmp(from[i], from[n])) dup = true;
				if (dup || card_lstat(from[n], &ts) != 0 || !S_ISREG(ts.st_mode)) continue;
				if (snprintf(into[n], XFER_PATH_MAX, "%s/%s", dir, sn.name[k]) >= XFER_PATH_MAX) {
					httpd_reply_status(r, 400, T(S_HARE_LONG_NAME));
					return;
				}
				n++;
			}
		}
		/* A name already in the folder: the whole move refused, by name */
		for (i = 0; i < n; i++) {
			struct stat ts;

			if (card_lstat(into[i], &ts) == 0) {
				snprintf(msg, sizeof msg, T(S_HARE_MOVE_EXISTS), base_of(into[i]), base_of(dir));
				httpd_reply_status(r, 409, msg);
				return;
			}
		}
		/* The parts in them listed where they are going first (parts_follow) */
		for (i = 0; i < n; i++)
			if (!parts_follow(from[i], into[i])) {
				httpd_reply_status(r, 500, T(S_HARE_NOT_PLACED));
				return;
			}
		/* In Music or Audiobooks, MP4 stopped first if it plays this, and
		 * the launcher told after, as for a rename */
		music = tidy_root(abs) != NULL;
		if (music && g_before_delete) g_before_delete(abs);
		for (moved = 0; moved < n; moved++)
			if (card_rename(from[moved], into[moved]) != 0) break;
		if (moved < n) {
			int err = errno;

			/* Back where they were, what went, so a game is never split */
			while (moved-- > 0) card_rename(into[moved], from[moved]);
			httpd_reply_status(r, err == EXDEV ? 400 : 500,
			                   err == EXDEV ? T(S_HARE_CANNOT_MOVE) : strerror(err));
			return;
		}
		if (music && g_after_rename) g_after_rename(abs, into[0], false);
		for (i = 0; i < n; i++) {
			note_write(into[i]);
			note_write(from[i]);   /* it left one folder and arrived in another */
		}
		note(T(S_HARE_MOVED), base);
		httpd_reply(r, 200, "text/plain", "ok", 2, NULL);
		return;
	}

	if (!strcmp(path, "/api/mkdir") && !strcmp(m, "POST")) {
		char req[XFER_PATH_MAX], abs[XFER_PATH_MAX];

		if (!done) { httpd_want_body(r, HTTPD_BODY_NONE, NULL); return; }
		httpd_query(r, "p", req, sizeof req);
		if (!xfer_resolve(req, abs, sizeof abs)) {
			httpd_reply_status(r, 403, T(S_HARE_CANNOT_WRITE));
			return;
		}
		if (!xfer_name_ok(base_of(abs))) {
			httpd_reply_status(r, 400, T(S_HARE_BAD_NAME));
			return;
		}
		if (card_mkdir(abs) != 0) {
			httpd_reply_status(r, 409, strerror(errno));
			return;
		}
		note(T(S_HARE_MADE), base_of(abs));
		httpd_reply(r, 200, "text/plain", "ok", 2, NULL);
		return;
	}

	if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
	httpd_reply_status(r, 404, "no such thing here");
}

/* ---- opening and closing --------------------------------------------- */

/* Part-files from a transfer that died: gone at open rather than at close,
 * because the death that leaves one is usually the death that stops close
 * from running. Not a part the page may still go on with (kept_part): those
 * go by their own clock (kept_tick), which runs first. */

/* Every part the page may go on with on the list, whatever the file said:
 * true when one was not on it */
static bool parts_list_kept(void)
{
	char part[XFER_PATH_MAX];
	bool changed = false;
	int i;

	for (i = 0; i < KEPT_MAX; i++) {
		struct stat st;

		if (!g_kept[i].used || g_kept[i].done || !part_of(g_kept[i].abs, part, sizeof part) ||
		    parts_find(part) >= 0 || card_lstat(part, &st) != 0)
			continue;
		if (!parts_keep(part)) g_parts_whole = false;
		changed = true;
	}
	return changed;
}

/* A .part the walk met (walk_step): gone when an older server left it - a
 * file changed before this open began, on no list and not one the page may
 * go on with. One changed since is somebody's at work, as the walk now runs
 * beside them: an upload of this open's, a cover MP4 writes in a root's
 * .media (src/mp4d/cover.c), a download's. FAT keeps a file's time in 2 s
 * steps, rounded down, so `since` is 2 s before the open. One that would not
 * go is listed, for the next open, as parts_open keeps one. */
static void walk_part(const char *path)
{
	struct stat st;

	if (card_lstat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_mtime >= g_walk.since ||
	    kept_part(path) || parts_find(path) >= 0)
		return;
	if (part_drop(path) == 0) g_walk.removed++;
	else if (errno != ENOENT && !parts_keep(path)) g_parts_whole = false;
}

/* Into folder `path`, one deeper: false past WALK_DEPTH, or when it will not
 * open */
static bool walk_enter(const char *path)
{
	size_t n = strlen(path);
	DIR *d;

	if (g_walk.depth >= WALK_DEPTH || n >= sizeof g_walk.path || !(d = opendir(path))) return false;
	memcpy(g_walk.path, path, n + 1);
	g_walk.dir[g_walk.depth] = d;
	g_walk.len[g_walk.depth] = n;
	g_walk.depth++;
	g_walk.folders++;
	return true;
}

/* Out of the deepest folder, back in the one above */
static void walk_leave(void)
{
	closedir(g_walk.dir[--g_walk.depth]);
	if (g_walk.depth > 0) g_walk.path[g_walk.len[g_walk.depth - 1]] = '\0';
}

/* Cut short (hare_stop): every folder closed, and still no list, so the next
 * open walks the card again */
static void walk_stop(void)
{
	while (g_walk.depth > 0) walk_leave();
	g_walk.on = false;
}

/* Every root walked: the list written, with the parts the page may go on
 * with and those this open made meanwhile (parts_note), so it is the last */
static void walk_done(void)
{
	walk_stop();
	parts_list_kept();
	g_plines = 0;
	if (!parts_write()) {
		fprintf(stderr, "hare: the list of part-files was not written: %s\n", strerror(errno));
		g_plines = INT_MAX;          /* not what g_parts has: written again at a settle */
	}
	fprintf(stderr, "hare: the card had no list of part-files: its roots walked once, %d folders, "
	        "%d parts from before removed, in %u ms\n", g_walk.folders, g_walk.removed,
	        now_ms32() - g_walk.t0);
}

/* The walk's slice of a poll: names for WALK_SLICE_MS, at least one. Only a
 * folder is gone into and only a .part name looked at, by the type readdir
 * gives each name (an lstat where the file system gives none): a link is
 * neither, so the walk never leaves the roots by one. */
static void walk_step(void)
{
	const unsigned t0 = now_ms32();

	do {
		char full[XFER_PATH_MAX];
		struct dirent *e;
		unsigned char type;
		size_t n;

		if (g_walk.depth == 0) {
			const xfer_root *rt;

			if (g_walk.root >= xfer_root_count()) { walk_done(); return; }
			rt = xfer_root_at(g_walk.root++);
			/* Not the second card's mount while the card is not in it */
			if (!rt->card2 || xfer_card2_state() == XFER_CARD2_IN) walk_enter(rt->path);
			continue;
		}
		if (!(e = readdir(g_walk.dir[g_walk.depth - 1]))) {
			walk_leave();
			continue;
		}
		n = strlen(e->d_name);
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") ||
		    snprintf(full, sizeof full, "%s/%s", g_walk.path, e->d_name) >= (int)sizeof full)
			continue;
		type = e->d_type;
		if (type == DT_UNKNOWN) {
			struct stat st;

			if (lstat(full, &st) != 0) continue;
			type = S_ISDIR(st.st_mode) ? DT_DIR : S_ISREG(st.st_mode) ? DT_REG : DT_UNKNOWN;
		}
		if (type == DT_DIR) walk_enter(full);
		else if (type == DT_REG && n > 5 && !strcmp(e->d_name + n - 5, ".part")) walk_part(full);
	} while (now_ms32() - t0 < WALK_SLICE_MS);
}

/* The parts a transfer that died left, gone, by the list (PARTS_LIST): a
 * lookup for each line, and none for the rest of the card. When the card has
 * no list yet, or one that cannot be read to its end, its roots are walked by
 * the polls after (walk_step), not here, and the list is written at the
 * walk's end, so that walk is the last. Every part the page may go on with
 * stays, and is on the list after, whatever the file said. False when the
 * list's path does not fit. */
static bool parts_open(const char *shared_dir)
{
	char *line = NULL;
	size_t cap = 0;
	ssize_t len;
	bool walk, changed = false;
	FILE *f;
	int lines = 0;

	walk_stop();
	parts_clear();
	g_parts_whole = true;
	g_parts_unsure = false;
	if (snprintf(g_plist, sizeof g_plist, "%s/%s", shared_dir, PARTS_LIST) >= (int)sizeof g_plist) {
		g_plist[0] = '\0';
		return false;
	}
	f = fopen(g_plist, "r");
	walk = !f;
	while (f && (len = getline(&line, &cap, f)) > 0) {
		struct stat st;

		lines++;
		/* A line the card has whole, its end written and no NUL in it, that
		 * names a part in a root as the server makes them, and a file. The
		 * rest is not this file's to remove: off the list, and left. */
		if (line[len - 1] != '\n' || strlen(line) != (size_t)len) { changed = true; continue; }
		line[--len] = '\0';
		/* One on the second card while it is out: kept for an open with
		 * the card in */
		if (len > 5 && !strcmp(line + len - 5, ".part") && card2_part_away(line)) {
			if (!parts_keep(line)) g_parts_whole = false;
			continue;
		}
		if (len <= 5 || strcmp(line + len - 5, ".part") || !xfer_inside(line)) {
			changed = true;
			continue;
		}
		if (card_lstat(line, &st) != 0) {
			/* Gone; or the card would not say, and it stays listed */
			if (errno == ENOENT || errno == ENOTDIR) changed = true;
			else if (!parts_keep(line)) g_parts_whole = false;
			continue;
		}
		if (!S_ISREG(st.st_mode)) { changed = true; continue; }
		/* One the page may go on with stays, and so does one that would not
		 * go, for the next open; the rest go */
		if (kept_part(line) || (part_drop(line) != 0 && errno != ENOENT)) {
			if (!parts_keep(line)) g_parts_whole = false;
			continue;
		}
		changed = true;
	}
	if (f) {
		if (ferror(f)) walk = true;   /* the parts named past where it broke */
		fclose(f);
	}
	free(line);
	if (walk) {
		memset(&g_walk, 0, sizeof g_walk);
		g_walk.on = true;
		g_walk.since = time(NULL) - 2;
		g_walk.t0 = now_ms32();
		g_plines = 0;
		return true;
	}
	if (parts_list_kept()) changed = true;
	g_plines = lines;
	if ((changed || lines != g_nparts) && !parts_write()) {
		fprintf(stderr, "hare: the list of part-files was not written: %s\n", strerror(errno));
		g_plines = INT_MAX;          /* not what g_parts has: written again at a settle */
	}
	return true;
}

bool hare_start(const char *roms_dir, const char *card_dir,
                const char *shared_dir, const char *web_dir)
{
	/* 80 first, so the address on the screen is one somebody can type without
	 * a colon in it. It needs root, which this process has; 8080 is there for
	 * anything that has taken 80 already. The checks build with HARE_PORTS 0,
	 * a port the kernel picks, so two of them never want the same one. */
#ifndef HARE_PORTS
#define HARE_PORTS 80, 8080, 8081
#endif
	static const int ports[] = { HARE_PORTS };
	int i;

	/* The second card's place, where the handheld has a slot for one
	 * (hare_set_card2): the state as the launcher's follower has it now
	 * (read by it the first time), and its changes after */
	xfer_set_card2(g_card2_slot[0] ? card2_mount_path() : NULL,
	               g_card2_system ? card2_known : NULL);
	xfer_init(roms_dir, card_dir, shared_dir);
	if (g_card2_slot[0]) {
		card2_follow();
		card2_place_follow();
		card2_on_let_go(card2_let_go_portal);
	}
	snprintf(g_web, sizeof g_web, "%s", web_dir);
	if (!make_pin()) return false;
	g_ntoken = 0;
	g_tries = 0;
	g_wrong = 0;
	g_signed = false;
	g_locked_until = 0;
	g_uploads = 0;
	g_sends = 0;
	g_closing = false;
	g_last_req = now_ms32();
	g_file[0] = '\0';
	g_shelf_changed = false;
	g_in = g_out = 0;
	g_last[0] = '\0';
	g_requests = 0;
	clients_clear(&g_clients);

	/* A root that is missing is one nobody can make: the page does not edit
	 * the roots themselves, and the card's top level is not a root. v1.0
	 * shipped no Music/, and updating only ZyperOS/ does not bring one. The
	 * shared folder holds the states' root and the list of part-files. EEXIST
	 * is the usual answer and is ignored with the rest. Never the second
	 * card's: its top is its mount, cardslot's to make. */
	kept_tick();
	mkdir(shared_dir, 0777);
	for (i = 0; i < xfer_root_count(); i++)
		if (!xfer_root_at(i)->card2) mkdir(xfer_root_at(i)->path, 0777);
	/* The parts a transfer that died left, by the list of them: not a walk
	 * of the card, which held the first frame for seconds (PARTS_LIST). A
	 * card with no list is walked by the polls after (walk_step). */
	if (!parts_open(shared_dir)) return false;

	if (!httpd_start(ports, (int)(sizeof ports / sizeof ports[0]))) return false;
	note("%s", T(S_HARE_WAITING));
	return true;
}

void hare_stop(void)
{
	int i;

	/* The uploads being written pause with their connections, which
	 * httpd_stop closes with their parts kept and no httpd_end */
	for (i = 0; i < KEPT_MAX; i++)
		if (g_kept[i].used && g_kept[i].writer) {
			g_kept[i].writer = NULL;
			g_kept[i].last = kept_now();
		}
	httpd_stop();
	/* The PIN and every session die with the screen. There is nothing left
	 * listening and nothing left to guess at. */
	memset(g_pin, 0, sizeof g_pin);
	memset(g_token, 0, sizeof g_token);
	g_ntoken = 0;
	g_uploads = 0;
	g_sends = 0;
	g_closing = false;
	/* A walk of a card with no list, cut short: no list yet, so the next
	 * open walks it again (walk_step) */
	walk_stop();
	/* The list of part-files down to the paused ones, which the next open
	 * reads again (parts_open) */
	parts_settle();
	parts_clear();
	g_captive[0] = '\0';   /* the next screen says again whether it is one */
	g_cable = false;       /* and which link it is */
	g_card2_slot[0] = '\0'; /* and whether the handheld has a second card */
	g_card2_system = NULL;
	hare_set_share(NULL);  /* and whether it is a share's */
}

long long hare_kept_bytes(const char *abs)
{
	kept_up *k = abs ? kept_find(abs) : NULL;

	return k ? kept_have(k) : 0;
}

const char *hare_pin(void) { return g_pin; }
int hare_wrong_pins(void) { return g_wrong; }
bool hare_signed_once(void) { return g_signed; }
int hare_port(void) { return httpd_port(); }

int hare_poll(void)
{
	unsigned long in = 0, out = 0;
	int did = httpd_poll(on_request, on_end, NULL);

	/* The second card in, out or let go of, as cardslot says */
	if (g_card2_slot[0]) {
		card2_follow();
		if (card2_gen() != g_card2_gen) card2_place_follow();
	}
	kept_tick();
	/* The lines of the parts that are gone off the list (parts_settle): once
	 * after uploads, when none is being received, so no part on it is still
	 * to be made */
	if (g_uploads > 0) g_parts_unsure = true;
	else if (g_parts_unsure) parts_settle();
	/* A card with no list of part-files: its walk, a slice at a time */
	if (g_walk.on) walk_step();
	httpd_traffic(&in, &out);
	g_in += in;
	g_out += out;
	return did;
}

void hare_status(hare_stats *out)
{
	if (!out) return;
	{
		const char *open[64];
		int n = httpd_peers(open, 64);

		out->clients = clients_count(&g_clients, open, n, now_ms32());
	}
	out->requests = g_requests;
	out->in = g_in;
	out->out = g_out;
	out->uploads = g_uploads;
	out->sends = g_sends;
	snprintf(out->last, sizeof out->last, "%s", g_last);
	snprintf(out->file, sizeof out->file, "%s", g_file);
	/* What arrives now, or with nothing arriving the paused upload's kept
	 * bytes: the screen's bar stays where the file stopped */
	if (!httpd_body_progress(&out->up_got, &out->up_total) && !kept_newest(&out->up_got, &out->up_total))
		out->up_got = out->up_total = 0;
	out->paused = hare_paused();
	g_in = g_out = 0;
}
