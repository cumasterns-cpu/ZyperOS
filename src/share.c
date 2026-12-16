/* SPDX-License-Identifier: GPL-3.0-only */
/* Share Games' engine, both ends. See share.h for the protocol. */
#include "share.h"
#include "card2io.h"
#include "hare.h"
#include "httpd.h"
#include "xfer.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>

#define REL_MAX       512
#define LIST_MAX      (256 * 1024)   /* an offer's list, or its sums, at most */
#define OPEN_MS       10000u         /* an offer named whose list never came */
#define GONE_MS       30000u         /* an offer whose sender stopped asking */
#define WORD          "ZSHARE1"

typedef struct {
	char root[8];                /* "roms" or "bios" */
	char rel[REL_MAX];           /* under it, as the sender's card has it */
	unsigned long long size;
	long long mod;
	int row;
	char abs[REL_MAX + 256];     /* the sender's file; the receiver's place for it */
	char dest[REL_MAX + 64];     /* the receiver's page path for it */
	bool take, in;
	unsigned long crc_here, crc_there;
	bool has_here, has_there, asked;
} sfile;

typedef struct {
	char file[REL_MAX];          /* a game's launch path, under its folder */
	char tag[16];
} srow_key;

static unsigned now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (unsigned)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000);
}

static int share_port(void)
{
	const char *p = getenv("ZYPEROS_SHARE_PORT");

	return p && *p ? atoi(p) : SHARE_PORT;
}

static void say(const char *fmt, ...)
{
	va_list ap;

	fprintf(stderr, "share: ");
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fputc('\n', stderr);
}

/* A name or a path from the other handheld: no control character, no tab */
static bool clean(const char *s)
{
	for (; *s; s++)
		if ((unsigned char)*s < 0x20 || *s == 0x7f) return false;
	return true;
}

/* A path under a root: not empty, not absolute, no "." or ".." part, no
 * backslash. xfer_resolve checks it again where it lands. */
static bool rel_ok(const char *rel)
{
	const char *p = rel;

	if (!*rel || *rel == '/' || strchr(rel, '\\') || !clean(rel) || strlen(rel) >= REL_MAX) return false;
	while (*p) {
		const char *e = strchr(p, '/');
		size_t n = e ? (size_t)(e - p) : strlen(p);

		if (n == 0 || (n == 1 && p[0] == '.') || (n == 2 && p[0] == '.' && p[1] == '.')) return false;
		p += n;
		if (*p == '/') p++;
	}
	return true;
}

/* Fields of a tab-separated line, in place: how many */
static int fields(char *line, char **out, int max)
{
	int n = 0;

	while (n < max) {
		char *t = strchr(line, '\t');

		out[n++] = line;
		if (!t) break;
		*t = '\0';
		line = t + 1;
	}
	return n;
}

static unsigned long file_crc(const char *abs, const volatile bool *cancel)
{
	static unsigned char buf[1 << 16];
	unsigned long crc = crc32(0L, Z_NULL, 0);
	ssize_t got;
	int fd = card2io_open(abs, O_RDONLY, 0);

	if (fd < 0) return 0;
	while ((got = read(fd, buf, sizeof buf)) > 0 && !*cancel) crc = crc32(crc, buf, (uInt)got);
	close(fd);
	return crc;
}

/* ---- datagrams ----------------------------------------------------------- */

static int udp_open(int port)
{
	struct sockaddr_in a;
	int one = 1, s = socket(AF_INET, SOCK_DGRAM, 0);

	if (s < 0) return -1;
	fcntl(s, F_SETFD, FD_CLOEXEC);
	fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
	setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
	setsockopt(s, SOL_SOCKET, SO_BROADCAST, &one, sizeof one);
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons((unsigned short)port);
	a.sin_addr.s_addr = htonl(INADDR_ANY);
	if (bind(s, (struct sockaddr *)&a, sizeof a) < 0) {
		close(s);
		return -1;
	}
	return s;
}

/* "ZSHARE1<TAB>word<TAB>fields...", to `addr` (NULL: everyone) */
static void udp_say(int s, const char *addr, int port, const char *word, const char *fmt, ...)
{
	struct sockaddr_in a;
	char msg[512];
	int n = snprintf(msg, sizeof msg, WORD "\t%s", word);
	va_list ap;

	if (s < 0 || n < 0) return;
	if (fmt) {
		msg[n++] = '\t';
		va_start(ap, fmt);
		n += vsnprintf(msg + n, sizeof msg - (size_t)n, fmt, ap);
		va_end(ap);
	}
	if (n <= 0 || (size_t)n >= sizeof msg) return;
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons((unsigned short)port);
	if (!addr) a.sin_addr.s_addr = htonl(INADDR_BROADCAST);
	else if (inet_pton(AF_INET, addr, &a.sin_addr) != 1) return;
	sendto(s, msg, (size_t)n, 0, (struct sockaddr *)&a, sizeof a);
}

/* One datagram: its word's fields after "ZSHARE1", the sender's address and
 * port; -1 for none waiting, 0 for one that is not ours */
static int udp_read(int s, char *buf, size_t bn, char **f, int max, char *from, int *fport)
{
	struct sockaddr_in a;
	socklen_t al = sizeof a;
	ssize_t n;

	if (s < 0) return -1;
	n = recvfrom(s, buf, bn - 1, 0, (struct sockaddr *)&a, &al);
	if (n <= 0) return -1;
	buf[n] = '\0';
	if (n && buf[n - 1] == '\n') buf[n - 1] = '\0';
	if (!inet_ntop(AF_INET, &a.sin_addr, from, 16)) return 0;
	*fport = ntohs(a.sin_port);
	if (strncmp(buf, WORD "\t", sizeof WORD)) return 0;
	return fields(buf + sizeof WORD, f, max);
}

/* ======================================================================== */
/* ---- the receiving end ---------------------------------------------------- */

static struct {
	share_recv_cfg cfg;
	bool listen;
	char self[SHARE_NAME_MAX];
	int udp;
	share_recv_stage stage;
	unsigned since, seen;                    /* the stage's start; the sender's last request */
	char from[SHARE_NAME_MAX], addr[16], offer[24];
	char token[40];
	sfile *f;
	int nf;
	share_row rows[SHARE_GAMES + 8];
	srow_key keys[SHARE_GAMES + 8];
	int nrows;
	int card;
	unsigned long long take, free;
	unsigned long long moved;                /* bytes in, at the last pass */
	unsigned last_move;
	bool stopped;
	/* the sums of the files that may be the same, on a thread */
	pthread_t sum_th;
	bool sum_running;
	volatile bool sum_cancel;
	pthread_mutex_t mu;
	char list_path[96];
} R = { .udp = -1, .mu = PTHREAD_MUTEX_INITIALIZER };

void share_recv_init(const share_recv_cfg *cfg)
{
	R.cfg = *cfg;
	snprintf(R.list_path, sizeof R.list_path, "/tmp/zyperos-share-list-%d", (int)getpid());
}

bool share_recv_serving(void)
{
	return R.stage >= SR_OPENING;
}

share_recv_stage share_recv_stage_now(void)
{
	return R.stage;
}

static void sums_stop(void)
{
	if (!R.sum_running) return;
	R.sum_cancel = true;
	pthread_join(R.sum_th, NULL);
	R.sum_running = false;
	R.sum_cancel = false;
}

static void recv_forget(void)
{
	sums_stop();
	free(R.f);
	R.f = NULL;
	R.nf = R.nrows = 0;
	R.offer[0] = R.from[0] = R.addr[0] = '\0';
	R.take = R.free = R.moved = 0;
	R.stopped = false;
	memset(R.token, 0, sizeof R.token);
}

void share_recv_close(void)
{
	if (R.stage >= SR_OPENING) {
		/* Cancel Now's part, or a broken one nobody will go on with */
		hare_drop_paused();
		hare_stop();
		unlink(R.list_path);
	}
	recv_forget();
	R.stage = R.listen ? SR_LISTENING : SR_OFF;
	R.since = now_ms();
}

void share_recv_listen(bool on, const char *self)
{
	if (self) snprintf(R.self, sizeof R.self, "%s", self);
	R.listen = on;
	if (on && R.udp < 0) R.udp = udp_open(share_port());
	if (!on && R.stage <= SR_LISTENING) {
		if (R.udp >= 0) close(R.udp);
		R.udp = -1;
		R.stage = SR_OFF;
	}
	if (on && R.stage == SR_OFF && R.udp >= 0) R.stage = SR_LISTENING;
}

/* The page path a system's folder has on the card the player picked */
static bool dest_dir(const char *folder, char *out, size_t n)
{
	if (R.cfg.dest) return R.cfg.dest(folder, R.card, out, n);
	return snprintf(out, n, "roms/%s", folder) < (int)n;
}

static unsigned long long card_free(void)
{
	unsigned long long b = 0;
	struct statvfs v;

	if (R.cfg.free) return R.cfg.free(R.card, &b) ? b : 0;
	if (statvfs(R.cfg.roms, &v) != 0) return 0;
	return (unsigned long long)v.f_bavail * v.f_frsize;
}

static bool exists_as(const char *abs, unsigned long long *size)
{
	struct stat st;

	if (card2io_lstat(abs, &st) != 0 || !S_ISREG(st.st_mode)) return false;
	*size = (unsigned long long)st.st_size;
	return true;
}

static void *sums_run(void *arg)
{
	(void)arg;
	for (int i = 0; i < R.nf && !R.sum_cancel; i++) {
		unsigned long c;

		pthread_mutex_lock(&R.mu);
		if (!R.f[i].asked || R.f[i].has_here) { pthread_mutex_unlock(&R.mu); continue; }
		pthread_mutex_unlock(&R.mu);
		c = file_crc(R.f[i].abs, &R.sum_cancel);
		pthread_mutex_lock(&R.mu);
		R.f[i].crc_here = c;
		R.f[i].has_here = !R.sum_cancel;
		pthread_mutex_unlock(&R.mu);
	}
	return NULL;
}

/* Each game against the card the player picked, then the room */
static void decide(void)
{
	unsigned long long avail;
	int i, j;

	sums_stop();
	R.free = card_free();
	avail = R.free > (unsigned long long)HARE_RESERVE ? R.free - (unsigned long long)HARE_RESERVE : 0;
	R.take = 0;
	for (i = 0; i < R.nf; i++) {
		sfile *f = &R.f[i];
		char dir[REL_MAX + 64];
		const char *rest;

		f->take = f->in = f->asked = f->has_here = f->has_there = false;
		f->dest[0] = f->abs[0] = '\0';
		if (!strcmp(f->root, "bios")) {
			snprintf(f->dest, sizeof f->dest, "bios/%s", f->rel);
		} else {
			share_row *r = &R.rows[f->row];

			rest = f->rel + strlen(r->folder) + 1;
			if (!dest_dir(r->folder, dir, sizeof dir) ||
			    snprintf(f->dest, sizeof f->dest, "%s/%s", dir, rest) >= (int)sizeof f->dest)
				f->dest[0] = '\0';
		}
		if (!f->dest[0] || !xfer_resolve(f->dest, f->abs, sizeof f->abs)) f->abs[0] = '\0';
	}
	for (i = 0; i < R.nrows; i++) {
		share_row *r = &R.rows[i];
		unsigned long long have;
		bool any = false, all = true, sizes = true;

		r->done = 0;
		r->state = SF_WAIT;
		if (r->kind == SG_BIOS || r->kind == SG_NO_ROOM) r->kind = r->kind == SG_BIOS ? SG_BIOS : SG_NEW;
		for (j = 0; j < R.nf; j++) {
			if (R.f[j].row != i) continue;
			if (!R.f[j].abs[0]) { all = false; sizes = false; continue; }
			if (exists_as(R.f[j].abs, &have)) {
				any = true;
				if (have != R.f[j].size) sizes = false;
			} else {
				all = false;
			}
		}
		if (r->kind == SG_BIOS) {
			/* A BIOS file the other card has in any size stays its own */
			if (any) r->state = SF_SKIPPED;
			continue;
		}
		/* The launch file there, or any of its files: there already */
		{
			char launch[REL_MAX + 64], abs[REL_MAX + 256];
			bool there = false;

			if (dest_dir(r->folder, launch, sizeof launch) &&
			    strlen(launch) + 1 + strlen(R.keys[i].file) < sizeof launch) {
				strcat(launch, "/");
				strcat(launch, R.keys[i].file);
				there = xfer_resolve(launch, abs, sizeof abs) && exists_as(abs, &have);
			}
			if (!there && !any) r->kind = SG_NEW;
			else if (all && sizes) r->kind = SG_CHECKING;
			else r->kind = SG_OTHER;
		}
		if (r->kind == SG_CHECKING)
			for (j = 0; j < R.nf; j++)
				if (R.f[j].row == i) R.f[j].asked = true;
	}
	/* The room: new games in the order sent while it holds, then each BIOS
	 * file for a game that goes */
	for (i = 0; i < R.nrows; i++) {
		share_row *r = &R.rows[i];

		if (r->kind != SG_NEW) continue;
		if (r->bytes > avail) { r->kind = SG_NO_ROOM; continue; }
		avail -= r->bytes;
		R.take += r->bytes;
		for (j = 0; j < R.nf; j++) if (R.f[j].row == i) R.f[j].take = true;
	}
	for (i = 0; i < R.nrows; i++) {
		share_row *r = &R.rows[i];
		bool wanted = false;

		if (r->kind != SG_BIOS || r->state == SF_SKIPPED) continue;
		for (j = 0; j < R.nrows; j++)
			if (R.rows[j].kind == SG_NEW && !strcmp(R.rows[j].folder, r->folder)) wanted = true;
		if (!wanted || r->bytes > avail) { r->state = SF_SKIPPED; continue; }
		avail -= r->bytes;
		R.take += r->bytes;
		for (j = 0; j < R.nf; j++) if (R.f[j].row == i) R.f[j].take = true;
	}
	R.sum_cancel = false;
	R.sum_running = pthread_create(&R.sum_th, NULL, sums_run, NULL) == 0;
}

/* The sums in: a game whose every file has both is the same or another copy */
static void sums_settle(void)
{
	pthread_mutex_lock(&R.mu);
	for (int i = 0; i < R.nrows; i++) {
		share_row *r = &R.rows[i];
		bool known = true, same = true;

		if (r->kind != SG_CHECKING) continue;
		for (int j = 0; j < R.nf; j++) {
			if (R.f[j].row != i) continue;
			if (!R.f[j].has_here || !R.f[j].has_there) { known = false; break; }
			if (R.f[j].crc_here != R.f[j].crc_there) same = false;
		}
		if (known) r->kind = same ? SG_SAME : SG_OTHER;
	}
	pthread_mutex_unlock(&R.mu);
}

/* The offer's list: "ZSHARE1<TAB>name", then a "game" line and its "file"
 * lines, and "bios" lines */
static bool parse_list(const char *path)
{
	FILE *fp = fopen(path, "r");
	static char line[4 * REL_MAX];
	char *fl[8];
	int n, cur = -1;
	bool ok = true, first = true;

	if (!fp) return false;
	free(R.f);
	R.f = calloc(SHARE_FILES, sizeof *R.f);
	R.nf = R.nrows = 0;
	if (!R.f) { fclose(fp); return false; }
	while (ok && fgets(line, sizeof line, fp)) {
		size_t len = strlen(line);

		if (len && line[len - 1] == '\n') line[--len] = '\0';
		n = fields(line, fl, 8);
		if (first) {
			first = false;
			ok = n >= 1 && !strcmp(fl[0], WORD);
			continue;
		}
		if (!strcmp(fl[0], "game") && n == 5) {
			share_row *r;

			if (R.nrows >= SHARE_GAMES || !clean(fl[1]) || !rel_ok(fl[2]) || strchr(fl[2], '/') ||
			    !clean(fl[3]) || !rel_ok(fl[4])) { ok = false; break; }
			cur = R.nrows++;
			r = &R.rows[cur];
			memset(r, 0, sizeof *r);
			snprintf(r->title, sizeof r->title, "%s", fl[1]);
			snprintf(r->folder, sizeof r->folder, "%s", fl[2]);
			snprintf(R.keys[cur].tag, sizeof R.keys[cur].tag, "%s", fl[3]);
			snprintf(R.keys[cur].file, sizeof R.keys[cur].file, "%s", fl[4]);
			r->kind = SG_NEW;
		} else if (!strcmp(fl[0], "file") && n == 5 && cur >= 0) {
			sfile *f;

			if (R.nf >= SHARE_FILES || strcmp(fl[1], "roms") || !rel_ok(fl[2]) ||
			    strncmp(fl[2], R.rows[cur].folder, strlen(R.rows[cur].folder)) ||
			    fl[2][strlen(R.rows[cur].folder)] != '/') { ok = false; break; }
			f = &R.f[R.nf++];
			snprintf(f->root, sizeof f->root, "roms");
			snprintf(f->rel, sizeof f->rel, "%s", fl[2]);
			f->size = strtoull(fl[3], NULL, 10);
			f->mod = strtoll(fl[4], NULL, 10);
			f->row = cur;
			R.rows[cur].bytes += f->size;
		} else if (!strcmp(fl[0], "bios") && n == 5) {
			share_row *r;
			sfile *f;

			if (R.nrows >= SHARE_GAMES + 8 || R.nf >= SHARE_FILES || !rel_ok(fl[1]) || !rel_ok(fl[4]) ||
			    strchr(fl[4], '/')) { ok = false; break; }
			r = &R.rows[R.nrows];
			memset(r, 0, sizeof *r);
			snprintf(r->title, sizeof r->title, "%s", fl[1]);
			snprintf(r->folder, sizeof r->folder, "%s", fl[4]);
			r->kind = SG_BIOS;
			f = &R.f[R.nf++];
			snprintf(f->root, sizeof f->root, "bios");
			snprintf(f->rel, sizeof f->rel, "%s", fl[1]);
			f->size = strtoull(fl[2], NULL, 10);
			f->mod = strtoll(fl[3], NULL, 10);
			f->row = R.nrows++;
			r->bytes = f->size;
			cur = -1;
		} else {
			ok = false;
		}
	}
	fclose(fp);
	return ok && R.nrows > 0;
}

/* The sender's sums: "index<TAB>crc" lines */
static void parse_sums(const char *path)
{
	FILE *fp = fopen(path, "r");
	char line[64], *fl[2];

	if (!fp) return;
	pthread_mutex_lock(&R.mu);
	while (fgets(line, sizeof line, fp)) {
		int i;

		line[strcspn(line, "\n")] = '\0';
		if (fields(line, fl, 2) != 2) continue;
		i = atoi(fl[0]);
		if (i < 0 || i >= R.nf || !R.f[i].asked) continue;
		R.f[i].crc_there = strtoul(fl[1], NULL, 16);
		R.f[i].has_there = true;
	}
	pthread_mutex_unlock(&R.mu);
	fclose(fp);
}

static void reply_text(httpd_req *r, const char *body, size_t n)
{
	httpd_reply(r, 200, "text/plain; charset=utf-8", body, n, "Cache-Control: no-store\r\n");
}

/* GET /share/answer: what the sender does next */
static void route_answer(httpd_req *r)
{
	size_t cap = 256 + (size_t)R.nf * (REL_MAX + 96), n = 0;
	char *b = malloc(cap);
	bool want = false;
	int i;

	if (!b) { httpd_reply_status(r, 500, "no memory"); return; }
#define PUT(...) do { int w_ = snprintf(b + n, cap - n, __VA_ARGS__); if (w_ > 0 && (size_t)w_ < cap - n) n += (size_t)w_; } while (0)
	switch (R.stage) {
	case SR_ASKING:
		pthread_mutex_lock(&R.mu);
		for (i = 0; i < R.nf; i++) if (R.f[i].asked && !R.f[i].has_there) want = true;
		PUT("%s\n", want ? "checking" : "ask");
		for (i = 0; i < R.nf; i++) if (R.f[i].asked && !R.f[i].has_there) PUT("want\t%d\n", i);
		pthread_mutex_unlock(&R.mu);
		break;
	case SR_MOVING: case SR_HELD: case SR_DONE:
		PUT("%s\ntoken\t%s\n", R.stopped ? "over" : "take", R.token);
		for (i = 0; i < R.nf; i++) if (R.f[i].take) PUT("put\t%d\t%s\n", i, R.f[i].dest);
		break;
	case SR_REFUSED:
		PUT("no\n");
		break;
	default:
		PUT("wait\n");
	}
#undef PUT
	reply_text(r, b, n);
	free(b);
}

/* /share/...: from the handheld that named the offer alone */
static void share_route(httpd_req *r, bool done)
{
	const char *m = httpd_method(r), *path = httpd_path(r);
	char how[16];

	if (strcmp(httpd_peer(r), R.addr) != 0) {
		if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		httpd_reply_status(r, 403, "not this share's");
		return;
	}
	R.seen = now_ms();
	if ((!strcmp(path, "/share/offer") || !strcmp(path, "/share/sums")) && !strcmp(m, "POST")) {
		bool offer = !strcmp(path, "/share/offer");

		if (!done) {
			if ((offer && R.stage != SR_OPENING) || (!offer && R.stage != SR_ASKING) ||
			    httpd_content_len(r) <= 0 || httpd_content_len(r) > LIST_MAX) {
				httpd_want_body(r, HTTPD_BODY_NONE, NULL);
				httpd_reply_status(r, 400, "not now");
				return;
			}
			unlink(R.list_path);
			httpd_want_body(r, HTTPD_BODY_FILE, R.list_path);
			return;
		}
		if (offer) {
			if (!parse_list(R.list_path)) {
				httpd_reply_status(r, 400, "not a list of games");
				unlink(R.list_path);
				say("the offer from %s was no list of games", R.addr);
				return;
			}
			decide();
			R.stage = SR_ASKING;
			R.since = now_ms();
			say("%s offers %d rows, %d files", R.from, R.nrows, R.nf);
		} else {
			parse_sums(R.list_path);
		}
		unlink(R.list_path);
		reply_text(r, "ok\n", 3);
		return;
	}
	if (!done) httpd_want_body(r, HTTPD_BODY_NONE, NULL);
	if (!strcmp(path, "/share/answer") && !strcmp(m, "GET")) {
		route_answer(r);
		return;
	}
	if (!strcmp(path, "/share/end") && !strcmp(m, "POST")) {
		httpd_query(r, "how", how, sizeof how);
		if (R.stage == SR_MOVING || R.stage == SR_HELD) {
			R.stopped = strcmp(how, "done") != 0;
			if (!strcmp(how, "cancel")) hare_drop_paused();
			R.stage = SR_DONE;
			R.since = now_ms();
		} else if (R.stage == SR_ASKING || R.stage == SR_OPENING) {
			/* The sender took it back before the player answered */
			R.stage = SR_DONE;
			R.stopped = true;
		}
		reply_text(r, "ok\n", 3);
		return;
	}
	httpd_reply_status(r, 404, "no such thing here");
}

static bool share_allowed(const char *page_path, long long size)
{
	if (R.stage != SR_MOVING && R.stage != SR_HELD) return false;
	for (int i = 0; i < R.nf; i++)
		if (R.f[i].take && !R.f[i].in && (long long)R.f[i].size == size && !strcmp(R.f[i].dest, page_path))
			return true;
	return false;
}

static void share_placed(const char *abs)
{
	for (int i = 0; i < R.nf; i++) {
		sfile *f = &R.f[i];
		bool all = true;
		int row = f->row;

		if (!f->take || f->in || strcmp(f->abs, abs) != 0) continue;
		f->in = true;
		for (int j = 0; j < R.nf; j++) if (R.f[j].row == row && R.f[j].take && !R.f[j].in) all = false;
		if (all) {
			R.rows[row].state = SF_IN;
			R.rows[row].done = R.rows[row].bytes;
			if (R.rows[row].kind == SG_NEW && R.cfg.landed) {
				char dir[REL_MAX + 64];

				if (dest_dir(R.rows[row].folder, dir, sizeof dir))
					R.cfg.landed(R.rows[row].folder, dir, R.keys[row].file);
			}
		}
		return;
	}
}

/* Make the folders on the way to each file it took, from its root down,
 * with no link followed (the second card can be ext4) */
static bool folders_for(const sfile *f)
{
	char root[REL_MAX + 256], path[REL_MAX + 256];
	const char *slash = strchr(f->dest, '/');
	size_t at;

	if (!slash) return false;
	snprintf(path, sizeof path, "%.*s", (int)(slash - f->dest), f->dest);
	if (!xfer_resolve(path, root, sizeof root)) return false;
	at = strlen(root);
	snprintf(path, sizeof path, "%s", f->abs);
	for (char *p = path + at + 1; (p = strchr(p, '/')); p++) {
		*p = '\0';
		if (card2io_mkdir(path, 0777) != 0 && errno != EEXIST) return false;
		*p = '/';
	}
	return true;
}

bool share_recv_take(void)
{
	bool checking = false;

	if (R.stage != SR_ASKING) return false;
	sums_settle();
	for (int i = 0; i < R.nrows; i++) if (R.rows[i].kind == SG_CHECKING) checking = true;
	if (checking || !R.take) return false;
	for (int i = 0; i < R.nf; i++)
		if (R.f[i].take && (!R.f[i].abs[0] || !folders_for(&R.f[i]))) {
			say("no folder for %s", R.f[i].dest);
			return false;
		}
	for (int i = 0; i < R.nrows; i++)
		if (R.rows[i].kind == SG_SAME || R.rows[i].kind == SG_OTHER) R.rows[i].state = SF_SKIPPED;
	R.stage = SR_MOVING;
	R.since = R.last_move = now_ms();
	R.moved = 0;
	say("took %llu bytes from %s", R.take, R.from);
	return true;
}

void share_recv_no(void)
{
	if (R.stage != SR_ASKING) return;
	R.stage = SR_REFUSED;
	R.since = now_ms();
}

void share_recv_card(int card)
{
	if (R.stage != SR_ASKING || card == R.card) return;
	R.card = card;
	decide();
}

int share_recv_card_now(void)
{
	return R.card;
}

int share_recv_rows(char *from, size_t fn, share_row *rows, int max,
                    unsigned long long *take, unsigned long long *freeb)
{
	int n = 0;

	if (from) snprintf(from, fn, "%s", R.from);
	if (R.stage == SR_ASKING) sums_settle();
	for (int i = 0; i < R.nrows && n < max; i++) {
		share_row *r = &R.rows[i];

		/* A BIOS file the other card has already is never shown */
		if (r->kind == SG_BIOS && r->state == SF_SKIPPED && R.stage == SR_ASKING) continue;
		if (r->kind == SG_BIOS && r->state == SF_SKIPPED) continue;
		rows[n] = *r;
		if (R.stage >= SR_MOVING && r->state != SF_IN && r->state != SF_SKIPPED) {
			unsigned long long d = 0;
			bool moving = false;

			for (int j = 0; j < R.nf; j++) {
				if (R.f[j].row != i || !R.f[j].take) continue;
				if (R.f[j].in) d += R.f[j].size;
				else {
					long long h = hare_kept_bytes(R.f[j].abs);

					d += (unsigned long long)(h > 0 ? h : 0);
					if (h > 0) moving = true;
				}
			}
			rows[n].done = d;
			rows[n].state = !R.rows[i].bytes || !(r->kind == SG_NEW || r->kind == SG_BIOS) ? SF_SKIPPED
			               : R.stage == SR_DONE ? SF_LEFT : moving ? SF_MOVING : SF_WAIT;
		}
		n++;
	}
	if (take) *take = R.take;
	if (freeb) *freeb = R.free;
	return n;
}

static void recv_datagrams(unsigned now)
{
	char buf[512], from[16], *f[8];
	int n, port;

	while ((n = udp_read(R.udp, buf, sizeof buf, f, 8, from, &port)) >= 0) {
		if (n == 0) continue;
		if (!strcmp(f[0], "WHO") && R.stage == SR_LISTENING) {
			udp_say(R.udp, from, port, "HERE", "%s", R.self);
		} else if (!strcmp(f[0], "OFFER") && n >= 3) {
			hare_share hs;

			if (R.stage == SR_OPENING && !strcmp(R.offer, f[1]) && !strcmp(R.addr, from)) {
				udp_say(R.udp, from, port, "OPEN", "%s\t%d", R.offer, hare_port());
				continue;
			}
			if (R.stage != SR_LISTENING || !clean(f[1]) || !clean(f[2]) || strlen(f[1]) >= sizeof R.offer) {
				udp_say(R.udp, from, port, "BUSY", "%s", f[1]);
				continue;
			}
			recv_forget();
			snprintf(R.offer, sizeof R.offer, "%s", f[1]);
			snprintf(R.from, sizeof R.from, "%s", f[2]);
			snprintf(R.addr, sizeof R.addr, "%s", from);
			{
				/* The token, as hare makes a session's */
				static const char hex[] = "0123456789abcdef";
				unsigned char b[16];
				int fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
				bool got = fd >= 0 && read(fd, b, sizeof b) == (ssize_t)sizeof b;

				if (fd >= 0) close(fd);
				if (!got) continue;
				for (int i = 0; i < 16; i++) {
					R.token[i * 2] = hex[b[i] >> 4];
					R.token[i * 2 + 1] = hex[b[i] & 15];
				}
				R.token[32] = '\0';
			}
			memset(&hs, 0, sizeof hs);
			hs.token = R.token;
			hs.route = share_route;
			hs.allowed = share_allowed;
			hs.placed = share_placed;
			hare_set_share(&hs);
			if (!hare_start(R.cfg.roms, R.cfg.card, R.cfg.shared, R.cfg.web)) {
				say("the share's server did not start");
				hare_set_share(NULL);
				recv_forget();
				continue;
			}
			R.stage = SR_OPENING;
			R.since = R.seen = now;
			R.card = 0;
			udp_say(R.udp, from, port, "OPEN", "%s\t%d", R.offer, hare_port());
			say("offer %s from %s at %s, its server on port %d", R.offer, R.from, R.addr, hare_port());
		}
	}
}

void share_recv_tick(unsigned now)
{
	if (R.udp >= 0) recv_datagrams(now);
	switch (R.stage) {
	case SR_OPENING:
		if (now - R.since > OPEN_MS) share_recv_close();
		break;
	case SR_ASKING:
		if (now - R.seen > GONE_MS) share_recv_close();
		break;
	case SR_REFUSED:
		/* Said to the sender (its next ask), or it went */
		if (now - R.since > 3000u && now - R.seen < now - R.since) share_recv_close();
		else if (now - R.since > GONE_MS) share_recv_close();
		break;
	case SR_MOVING: case SR_HELD: {
		unsigned long long moved = 0;
		bool all = true;

		for (int i = 0; i < R.nf; i++) {
			if (!R.f[i].take) continue;
			if (R.f[i].in) moved += R.f[i].size;
			else {
				long long h = hare_kept_bytes(R.f[i].abs);

				all = false;
				moved += (unsigned long long)(h > 0 ? h : 0);
			}
		}
		if (moved != R.moved) {
			R.moved = moved;
			R.last_move = now;
			R.stage = SR_MOVING;
		} else if (now - R.last_move > SHARE_HELD_MS && now - R.seen > SHARE_HELD_MS) {
			R.stage = SR_HELD;
		}
		if (all) {
			R.stage = SR_DONE;
			R.since = now;
		} else if (R.stage == SR_HELD && now - R.last_move > HARE_PAUSE_MS) {
			R.stage = SR_DONE;
			R.stopped = true;
			R.since = now;
		}
		break;
	}
	default:
		break;
	}
}

/* ======================================================================== */
/* ---- the sending end -------------------------------------------------------- */

static struct {
	pthread_mutex_t mu;
	int udp;
	bool looking;
	char self[SHARE_NAME_MAX], also[16];
	unsigned last_who;
	share_near near[SHARE_NEAR];
	int nnear;
	/* the send */
	bool busy;
	pthread_t th;
	share_send_view v;
	volatile int stop;              /* 1: after this game, 2: now */
	sfile *f;
	int nf;
	char addr[16], offer[24], cookie[64];
	int port;
	char *list;                     /* the offer's list */
	size_t nlist;
	unsigned long long sent_at_mark;
	unsigned mark;
} S = { .mu = PTHREAD_MUTEX_INITIALIZER, .udp = -1 };

void share_look(bool on, const char *self, const char *also)
{
	pthread_mutex_lock(&S.mu);
	if (self) snprintf(S.self, sizeof S.self, "%s", self);
	snprintf(S.also, sizeof S.also, "%s", also ? also : "");
	S.looking = on;
	if (on && S.udp < 0) S.udp = udp_open(0);
	if (!on) {
		if (S.udp >= 0) close(S.udp);
		S.udp = -1;
		S.nnear = 0;
	}
	S.last_who = 0;
	pthread_mutex_unlock(&S.mu);
}

int share_near_list(share_near *out, int max)
{
	char buf[512], from[16], *f[8];
	unsigned now = now_ms();
	int n, port, k = 0;

	pthread_mutex_lock(&S.mu);
	if (S.looking && S.udp >= 0) {
		if (!S.last_who || now - S.last_who >= 1000u) {
			const char *who = getenv("ZYPEROS_SHARE_WHO");

			S.last_who = now;
			udp_say(S.udp, NULL, share_port(), "WHO", "%s", S.self);
			if (S.also[0]) udp_say(S.udp, S.also, share_port(), "WHO", "%s", S.self);
			if (who && *who) udp_say(S.udp, who, share_port(), "WHO", "%s", S.self);
		}
		while ((n = udp_read(S.udp, buf, sizeof buf, f, 8, from, &port)) >= 0) {
			int i;

			if (n < 2 || strcmp(f[0], "HERE") || !clean(f[1])) continue;
			for (i = 0; i < S.nnear; i++) if (!strcmp(S.near[i].addr, from)) break;
			if (i == S.nnear) {
				if (S.nnear >= SHARE_NEAR) continue;
				S.nnear++;
			}
			snprintf(S.near[i].name, sizeof S.near[i].name, "%s", f[1]);
			snprintf(S.near[i].addr, sizeof S.near[i].addr, "%s", from);
			S.near[i].seen = now;
		}
		/* The ones not heard lately are gone; the rest stay in the order
		 * first heard, so a row never moves under the cursor */
		for (int i = 0; i < S.nnear; i++)
			if (now - S.near[i].seen < SHARE_SEEN_MS) S.near[k++] = S.near[i];
		S.nnear = k;
	}
	for (n = 0; n < S.nnear && n < max; n++) out[n] = S.near[n];
	pthread_mutex_unlock(&S.mu);
	return n;
}

/* ---- a small blocking HTTP client, on the send's thread -------------------- */

static void url_enc(const char *s, char *out, size_t n)
{
	static const char hex[] = "0123456789ABCDEF";
	size_t o = 0;

	for (; *s && o + 4 < n; s++) {
		unsigned char c = (unsigned char)*s;

		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
		    c == '-' || c == '_' || c == '.' || c == '~') out[o++] = (char)c;
		else { out[o++] = '%'; out[o++] = hex[c >> 4]; out[o++] = hex[c & 15]; }
	}
	out[o] = '\0';
}

static int connect_to(const char *addr, int port)
{
	struct sockaddr_in a;
	struct pollfd p;
	struct timeval tv = { 15, 0 };
	int s = socket(AF_INET, SOCK_STREAM, 0), err = 0;
	socklen_t el = sizeof err;

	if (s < 0) return -1;
	fcntl(s, F_SETFD, FD_CLOEXEC);
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_port = htons((unsigned short)port);
	if (inet_pton(AF_INET, addr, &a.sin_addr) != 1) { close(s); return -1; }
	fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
	if (connect(s, (struct sockaddr *)&a, sizeof a) != 0 && errno != EINPROGRESS) { close(s); return -1; }
	p.fd = s;
	p.events = POLLOUT;
	if (poll(&p, 1, 5000) != 1 || getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &el) != 0 || err) {
		close(s);
		return -1;
	}
	fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) & ~O_NONBLOCK);
	setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
	setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
#ifdef SO_NOSIGPIPE
	{ int one = 1; setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one); }
#endif
	return s;
}

static bool send_all(int s, const void *b, size_t n)
{
	const char *p = b;

	while (n) {
#ifdef MSG_NOSIGNAL
		ssize_t w = send(s, p, n, MSG_NOSIGNAL);
#else
		ssize_t w = send(s, p, n, 0);
#endif
		if (w <= 0) return false;
		p += w;
		n -= (size_t)w;
	}
	return true;
}

/* One request: its status, -1 when the other one was not reached or the
 * connection broke. A body from memory, or `len` bytes of `fd` from `off`
 * (each chunk counted into S.v.done for the screen); the reply's body into
 * `out`, and the session's cookie into S.cookie when it sets one. */
static int http(const char *method, const char *path, const void *body, size_t blen,
                int fd, long long off, long long len, char *out, size_t outn)
{
	static char buf[1 << 16];
	char head[1024];
	int s = connect_to(S.addr, S.port), status = -1, hn;
	size_t got = 0;
	ssize_t r;

	if (out && outn) out[0] = '\0';
	if (s < 0) return -1;
	hn = snprintf(head, sizeof head, "%s %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n%s%s%sContent-Length: %lld\r\n\r\n",
	              method, path, S.addr, S.cookie[0] ? "Cookie: hare=" : "", S.cookie, S.cookie[0] ? "\r\n" : "",
	              fd >= 0 ? len : (long long)blen);
	if (hn < 0 || hn >= (int)sizeof head || !send_all(s, head, (size_t)hn)) goto out;
	if (fd < 0 && blen && !send_all(s, body, blen)) goto out;
	if (fd >= 0) {
		long long at = off, end = off + len;
		/* tools/share-check.py's slow network, to stop or cut a send on its
		 * way; never set on a handheld */
		const char *slow = getenv("ZYPEROS_SHARE_CHUNK_MS");
		int chunk_ms = slow ? atoi(slow) : 0;

		if (off > 0) say("%s goes on from byte %lld", path, off);
		while (at < end) {
			if (chunk_ms > 0) usleep((useconds_t)chunk_ms * 1000);
			ssize_t n = pread(fd, buf, (size_t)(end - at < (long long)sizeof buf ? end - at : (long long)sizeof buf), at);

			if (n <= 0 || S.stop == 2 || !send_all(s, buf, (size_t)n)) goto out;
			at += n;
			pthread_mutex_lock(&S.mu);
			S.v.done += (unsigned long long)n;
			if (S.v.cur >= 0) S.v.rows[S.v.cur].done += (unsigned long long)n;
			pthread_mutex_unlock(&S.mu);
		}
	}
	/* The reply, whole: a status line, headers, a body to the end */
	while (got + 1 < sizeof buf && (r = recv(s, buf + got, sizeof buf - 1 - got, 0)) > 0) got += (size_t)r;
	buf[got] = '\0';
	if (sscanf(buf, "HTTP/1.%*d %d", &status) != 1) { status = -1; goto out; }
	{
		char *c = strstr(buf, "Set-Cookie: hare="), *e = strstr(buf, "\r\n\r\n");

		if (c) {
			c += 17;
			snprintf(S.cookie, sizeof S.cookie, "%.*s", (int)strcspn(c, ";\r\n"), c);
		}
		if (out && outn && e) snprintf(out, outn, "%s", e + 4);
	}
out:
	close(s);
	return status;
}

static void stage(share_send_stage st)
{
	pthread_mutex_lock(&S.mu);
	S.v.stage = st;
	pthread_mutex_unlock(&S.mu);
}

/* The other one's answer to an offer, asked until it is one */
static int ask_answer(char *out, size_t n)
{
	unsigned start = now_ms(), last_ok = start;

	for (;;) {
		int st;

		if (S.stop == 2) return -1;
		st = http("GET", "/share/answer", NULL, 0, -1, 0, 0, out, n);
		if (st == 200) {
			last_ok = now_ms();
			if (strncmp(out, "wait", 4) && strncmp(out, "ask", 3) && strncmp(out, "checking", 8)) return 200;
			if (!strncmp(out, "ask", 3)) stage(SS_ASKING);
			if (!strncmp(out, "checking", 8)) {
				/* Sums of the files it asks for */
				char *sums = malloc((size_t)S.nf * 24 + 16), *p, *e;
				size_t k = 0;

				if (!sums) return -1;
				for (p = out; (p = strstr(p, "want\t")); p = e) {
					int i = atoi(p + 5);
					static const volatile bool never = false;

					e = p + 5;
					if (i < 0 || i >= S.nf || S.f[i].asked) continue;
					S.f[i].asked = true;
					k += (size_t)snprintf(sums + k, (size_t)S.nf * 24 + 16 - k, "%d\t%08lx\n", i,
					                      file_crc(S.f[i].abs, &never));
				}
				if (k) http("POST", "/share/sums", sums, k, -1, 0, 0, NULL, 0);
				free(sums);
			}
		} else if (now_ms() - last_ok > GONE_MS) {
			return -1;
		}
		usleep(500 * 1000);
	}
}

static void rows_done(int moving_file, unsigned long long moving_bytes);

/* What the other one keeps of a file: -1 for no answer, 1 when it is in */
static int kept(const sfile *f, const char *q, long long *have)
{
	char out[256], path[2048];
	int st;

	snprintf(path, sizeof path, "/api/upload?%s", q);
	st = http("GET", path, NULL, 0, -1, 0, 0, out, sizeof out);
	if (st != 200) return -1;
	{
		const char *h = strstr(out, "\"have\":"), *d = strstr(out, "\"done\":true");

		*have = h ? strtoll(h + 7, NULL, 10) : 0;
		(void)f;
		return d ? 1 : 0;
	}
}

/* One file to the other one, from what it keeps; on a break, asked again
 * every SHARE_ASK_EVERY_MS until it answers or HARE_PAUSE_MS go by */
static bool send_file(int i)
{
	sfile *f = &S.f[i];
	char enc[REL_MAX * 3 + 64], q[REL_MAX * 3 + 160], path[REL_MAX * 3 + 200];
	unsigned lost = 0;
	int fd = card2io_open(f->abs, O_RDONLY, 0);

	if (fd < 0) return false;
	url_enc(f->dest, enc, sizeof enc);
	snprintf(q, sizeof q, "p=%s&size=%llu&mod=%lld", enc, f->size, f->mod);
	for (;;) {
		long long have = 0;
		int k, st;

		if (S.stop == 2) break;
		k = kept(f, q, &have);
		if (k == 1) { close(fd); return true; }
		if (k == 0) {
			/* The other one's count is the one that counts: what it keeps,
			 * then this request's bytes as they go */
			rows_done(i, (unsigned long long)have);
			if (S.v.stage == SS_HELD) stage(SS_MOVING);
			lost = 0;
			snprintf(path, sizeof path, "/api/file?%s&from=%lld", q, have);
			st = http("PUT", path, NULL, 0, fd, have, (long long)f->size - have, NULL, 0);
			if (st == 200) { close(fd); return true; }
			if (st > 0 && st != 409) { say("%s refused: %d", f->dest, st); break; }
		}
		if (S.stop == 2) break;
		if (!lost) lost = now_ms();
		if (now_ms() - lost > HARE_PAUSE_MS) break;
		stage(SS_HELD);
		usleep(SHARE_ASK_EVERY_MS * 1000);
	}
	if (S.stop == 2) {
		snprintf(path, sizeof path, "/api/upload?%s", q);
		http("DELETE", path, NULL, 0, -1, 0, 0, NULL, 0);
	}
	close(fd);
	return false;
}

/* The bytes of each row that are in: the files done, and the one moving as
 * far as it has gone */
static void rows_done(int moving_file, unsigned long long moving_bytes)
{
	pthread_mutex_lock(&S.mu);
	S.v.done = 0;
	for (int r = 0; r < S.v.nrows; r++) S.v.rows[r].done = 0;
	for (int i = 0; i < S.nf; i++) {
		unsigned long long d = S.f[i].in ? S.f[i].size : i == moving_file ? moving_bytes : 0;

		if (!S.f[i].take) continue;
		S.v.rows[S.f[i].row].done += d;
		S.v.done += d;
	}
	pthread_mutex_unlock(&S.mu);
}

static void *send_run(void *arg)
{
	char *ans = NULL, *p, *e, path[64];
	size_t an = 256 + (size_t)S.nf * (REL_MAX + 96);
	char buf[512], from[16], *fl[8];
	int n, port, tries;
	int udp = udp_open(0);
	bool open = false;

	(void)arg;
	/* 1. The offer named, until the other one opens for it */
	for (tries = 0; tries < 10 && !open && S.stop != 2 && udp >= 0; tries++) {
		unsigned t0 = now_ms();
		unsigned long long bytes = 0;

		for (int i = 0; i < S.nf; i++) bytes += S.f[i].size;
		udp_say(udp, S.addr, share_port(), "OFFER", "%s\t%s\t%d\t%llu", S.offer, S.self, S.v.nrows, bytes);
		while (!open && now_ms() - t0 < 1000u) {
			usleep(50 * 1000);
			while ((n = udp_read(udp, buf, sizeof buf, fl, 8, from, &port)) >= 0) {
				if (n < 2 || strcmp(from, S.addr) || strcmp(fl[1], S.offer)) continue;
				if (!strcmp(fl[0], "OPEN") && n >= 3) { S.port = atoi(fl[2]); open = S.port > 0; }
				if (!strcmp(fl[0], "BUSY")) tries = 10;
			}
		}
	}
	if (udp >= 0) close(udp);
	if (!open) { stage(S.stop ? SS_STOPPED : SS_FAILED); goto out; }
	/* 2. Its list */
	if (http("POST", "/share/offer", S.list, S.nlist, -1, 0, 0, NULL, 0) != 200) { stage(SS_FAILED); goto out; }
	stage(SS_ASKING);
	/* 3. The answer */
	if (!(ans = malloc(an)) || ask_answer(ans, an) != 200) {
		if (S.stop) http("POST", "/share/end?how=cancel", NULL, 0, -1, 0, 0, NULL, 0);
		stage(S.stop ? SS_STOPPED : SS_FAILED);
		goto out;
	}
	if (!strncmp(ans, "no", 2)) { stage(SS_REFUSED); goto out; }
	if (strncmp(ans, "take", 4) || !(p = strstr(ans, "token\t"))) { stage(SS_FAILED); goto out; }
	{
		char token[40];

		snprintf(token, sizeof token, "%.*s", (int)strcspn(p + 6, "\n"), p + 6);
		for (p = ans; (p = strstr(p, "put\t")); p = e) {
			int i = atoi(p + 4);
			char *d = strchr(p + 4, '\t');

			e = p + 4;
			if (!d || i < 0 || i >= S.nf) continue;
			snprintf(S.f[i].dest, sizeof S.f[i].dest, "%.*s", (int)strcspn(d + 1, "\n"), d + 1);
			S.f[i].take = true;
		}
		/* The rows that go, and the ones that stay there */
		pthread_mutex_lock(&S.mu);
		S.v.total = 0;
		for (int r = 0; r < S.v.nrows; r++) S.v.rows[r].state = SF_SKIPPED;
		for (int i = 0; i < S.nf; i++)
			if (S.f[i].take) { S.v.rows[S.f[i].row].state = SF_WAIT; S.v.total += S.f[i].size; }
		pthread_mutex_unlock(&S.mu);
		if (http("POST", "/api/auth", token, strlen(token), -1, 0, 0, NULL, 0) != 200) { stage(SS_FAILED); goto out; }
	}
	stage(SS_MOVING);
	/* 4. The files, a row at a time */
	for (int r = 0; r < S.v.nrows && S.stop != 2; r++) {
		bool row_ok = true, any = false;

		for (int i = 0; i < S.nf && row_ok; i++) {
			if (S.f[i].row != r || !S.f[i].take) continue;
			any = true;
			pthread_mutex_lock(&S.mu);
			S.v.cur = r;
			S.v.rows[r].state = SF_MOVING;
			pthread_mutex_unlock(&S.mu);
			rows_done(-1, 0);
			if (!send_file(i)) { row_ok = false; break; }
			S.f[i].in = true;
			rows_done(-1, 0);
		}
		if (!any) continue;
		pthread_mutex_lock(&S.mu);
		S.v.rows[r].state = row_ok ? SF_IN : SF_LEFT;
		pthread_mutex_unlock(&S.mu);
		if (!row_ok) break;
		if (S.stop == 1) break;
	}
	pthread_mutex_lock(&S.mu);
	S.v.cur = -1;
	{
		bool all = true;

		for (int i = 0; i < S.nf; i++) if (S.f[i].take && !S.f[i].in) all = false;
		for (int r = 0; r < S.v.nrows; r++) if (S.v.rows[r].state == SF_WAIT) S.v.rows[r].state = SF_LEFT;
		S.v.stage = all ? SS_DONE : S.stop ? SS_STOPPED : SS_FAILED;
	}
	pthread_mutex_unlock(&S.mu);
	snprintf(path, sizeof path, "/share/end?how=%s",
	         S.v.stage == SS_DONE ? "done" : S.stop == 2 ? "cancel" : "stop");
	http("POST", path, NULL, 0, -1, 0, 0, NULL, 0);
	rows_done(-1, 0);
out:
	free(ans);
	return NULL;
}

static bool list_put(const char *fmt, ...)
{
	va_list ap;
	int w;

	for (;;) {
		size_t room = S.nlist < LIST_MAX ? LIST_MAX - S.nlist : 0;

		va_start(ap, fmt);
		w = vsnprintf(S.list + S.nlist, room, fmt, ap);
		va_end(ap);
		if (w < 0 || (size_t)w >= room) return false;
		S.nlist += (size_t)w;
		return true;
	}
}

bool share_send(const char *self, const char *to_name, const char *addr, const share_game *games, int ngames,
                const share_bios *bios, int nbios)
{
	static const char hex[] = "0123456789abcdef";
	unsigned char b[8];
	int fd;

	if (S.busy || ngames <= 0 || ngames > SHARE_GAMES || !addr) return false;
	free(S.f);
	free(S.list);
	S.f = calloc(SHARE_FILES, sizeof *S.f);
	S.list = malloc(LIST_MAX);
	S.nf = 0;
	S.nlist = 0;
	if (!S.f || !S.list) return false;
	memset(&S.v, 0, sizeof S.v);
	S.v.cur = -1;
	snprintf(S.v.to, sizeof S.v.to, "%s", to_name ? to_name : addr);
	snprintf(S.self, sizeof S.self, "%s", self ? self : "");
	snprintf(S.addr, sizeof S.addr, "%s", addr);
	S.cookie[0] = '\0';
	S.stop = 0;
	if ((fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC)) < 0) return false;
	if (read(fd, b, sizeof b) != (ssize_t)sizeof b) { close(fd); return false; }
	close(fd);
	for (int i = 0; i < 8; i++) { S.offer[i * 2] = hex[b[i] >> 4]; S.offer[i * 2 + 1] = hex[b[i] & 15]; }
	S.offer[16] = '\0';
	if (!list_put(WORD "\t%s\n", S.self)) return false;
	for (int g = 0; g < ngames; g++) {
		share_row *r = &S.v.rows[S.v.nrows];

		if (!clean(games[g].title) || !list_put("game\t%s\t%s\t%s\t%s\n", games[g].title, games[g].folder,
		                                        games[g].tag, games[g].file)) return false;
		memset(r, 0, sizeof *r);
		snprintf(r->title, sizeof r->title, "%s", games[g].title);
		snprintf(r->folder, sizeof r->folder, "%s", games[g].folder);
		r->kind = SG_NEW;
		for (int i = 0; i < games[g].files->n; i++) {
			const sp_file *sf = &games[g].files->f[i];
			sfile *f;

			if (strcmp(sf->root, "roms") || S.nf >= SHARE_FILES) return false;
			f = &S.f[S.nf++];
			snprintf(f->root, sizeof f->root, "roms");
			snprintf(f->rel, sizeof f->rel, "%s", sf->rel);
			snprintf(f->abs, sizeof f->abs, "%s", sf->abs);
			f->size = sf->size;
			f->mod = sf->mod_ms;
			f->row = S.v.nrows;
			r->bytes += f->size;
			if (!list_put("file\troms\t%s\t%llu\t%lld\n", f->rel, f->size, f->mod)) return false;
		}
		S.v.nrows++;
	}
	for (int k = 0; k < nbios && S.v.nrows < SHARE_GAMES + 8 && S.nf < SHARE_FILES; k++) {
		share_row *r = &S.v.rows[S.v.nrows];
		sfile *f = &S.f[S.nf];
		struct stat st;

		if (card2io_lstat(bios[k].abs, &st) != 0 || !S_ISREG(st.st_mode)) continue;
		memset(r, 0, sizeof *r);
		snprintf(r->title, sizeof r->title, "%s", bios[k].rel);
		snprintf(r->folder, sizeof r->folder, "%s", bios[k].folder);
		r->kind = SG_BIOS;
		r->bytes = (unsigned long long)st.st_size;
		snprintf(f->root, sizeof f->root, "bios");
		snprintf(f->rel, sizeof f->rel, "%s", bios[k].rel);
		snprintf(f->abs, sizeof f->abs, "%s", bios[k].abs);
		f->size = (unsigned long long)st.st_size;
		f->mod = (long long)st.st_mtime * 1000;
		f->row = S.v.nrows;
		if (!list_put("bios\t%s\t%llu\t%lld\t%s\n", f->rel, f->size, f->mod, r->folder)) return false;
		S.nf++;
		S.v.nrows++;
	}
	S.v.stage = SS_OFFERING;
	S.busy = pthread_create(&S.th, NULL, send_run, NULL) == 0;
	return S.busy;
}

void share_send_now(share_send_view *out)
{
	unsigned now = now_ms();

	pthread_mutex_lock(&S.mu);
	/* The rate over the last two seconds and more, for the time left */
	if (!S.mark || S.v.done < S.sent_at_mark) { S.mark = now; S.sent_at_mark = S.v.done; }
	else if (now - S.mark >= 2000u) {
		S.v.rate = (unsigned)((S.v.done - S.sent_at_mark) * 1000ull / (now - S.mark));
		S.mark = now;
		S.sent_at_mark = S.v.done;
	}
	*out = S.v;
	pthread_mutex_unlock(&S.mu);
}

void share_send_stop(bool now)
{
	S.stop = now ? 2 : 1;
}

void share_send_forget(void)
{
	if (!S.busy) return;
	S.stop = 2;
	pthread_join(S.th, NULL);
	S.busy = false;
	free(S.f);
	free(S.list);
	S.f = NULL;
	S.list = NULL;
	S.nf = 0;
	memset(&S.v, 0, sizeof S.v);
	S.v.cur = -1;
}
