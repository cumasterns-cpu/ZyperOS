/* SPDX-License-Identifier: GPL-3.0-only */
/* Share Games' receiving end on the host (src/share.h): a handheld on its
 * home, over a scratch card, for tools/share-check.py.
 *
 *     build-native/share-serve CARD WEB NAME [space=FREE_BYTES]
 *
 * It listens (ZYPEROS_SHARE_PORT, else SHARE_PORT) and prints a line at each
 * change: "stage NAME", and while an offer is asked "row KIND STATE BYTES
 * TITLE" for each row and "take BYTES FREE", and "landed FOLDER FILE" as a
 * game is in. A line on stdin is its player or the network: "take", "no",
 * "card N", "close", "cut" (every connection ended, as a network that went
 * ends them), "away" and "back" (nothing answered meanwhile, as a handheld
 * out of range). No SDL. */
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "../src/hare.h"
#include "../src/httpd.h"
#include "../src/i18n.h"
#include "../src/share.h"

static const char *const STAGE[] = { "off", "listening", "opening", "asking", "moving", "held", "done", "refused" };
static const char *const KIND[] = { "new", "checking", "same", "other", "no-room", "bios" };
static const char *const STATE[] = { "wait", "moving", "in", "skipped", "left" };
static unsigned long long g_space;

static bool space(int card, unsigned long long *b)
{
	(void)card;
	*b = g_space;
	return true;
}

static void landed(const char *folder, const char *dir, const char *file)
{
	printf("landed\t%s\t%s\t%s\n", folder, dir, file);
	fflush(stdout);
}

static unsigned now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (unsigned)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000);
}

static void cut_all(void)
{
	for (int fd = 3; fd < 1024; fd++) {
		struct sockaddr_storage a;
		socklen_t n = sizeof a;

		if (fd != httpd_fd() && getpeername(fd, (struct sockaddr *)&a, &n) == 0) shutdown(fd, SHUT_RDWR);
	}
}

int main(int argc, char **argv)
{
	char roms[1024], shared[1024], said[8192] = "", now_said[8192];
	struct pollfd in = { .fd = 0, .events = POLLIN };
	share_recv_cfg cfg;
	bool away = false;

	if (argc < 4) {
		fprintf(stderr, "usage: %s CARD WEB NAME [space=BYTES]\n", argv[0]);
		return 2;
	}
	i18n_set(LANG_EN);
	snprintf(roms, sizeof roms, "%s/Roms", argv[1]);
	snprintf(shared, sizeof shared, "%s/.userdata/shared", argv[1]);
	memset(&cfg, 0, sizeof cfg);
	cfg.roms = roms;
	cfg.card = argv[1];
	cfg.shared = shared;
	cfg.web = argv[2];
	cfg.landed = landed;
	if (argc > 4 && !strncmp(argv[4], "space=", 6)) {
		g_space = strtoull(argv[4] + 6, NULL, 10);
		cfg.free = space;
	}
	share_recv_init(&cfg);
	share_recv_listen(true, argv[3]);
	printf("ready\n");
	fflush(stdout);
	for (;;) {
		share_row rows[64];
		char from[32];
		unsigned long long take = 0, freeb = 0;
		int n, k = 0;

		if (!away) {
			share_recv_tick(now_ms());
			if (share_recv_serving()) hare_poll();
		}
		/* What it shows, said once a change */
		k += snprintf(now_said + k, sizeof now_said - (size_t)k, "stage\t%s\n", STAGE[share_recv_stage_now()]);
		if (share_recv_stage_now() >= SR_ASKING) {
			n = share_recv_rows(from, sizeof from, rows, 64, &take, &freeb);
			for (int i = 0; i < n && k < (int)sizeof now_said - 200; i++)
				k += snprintf(now_said + k, sizeof now_said - (size_t)k, "row\t%s\t%s\t%llu\t%s\n",
				              KIND[rows[i].kind], STATE[rows[i].state], rows[i].bytes, rows[i].title);
			if (k < (int)sizeof now_said - 64)
				k += snprintf(now_said + k, sizeof now_said - (size_t)k, "take\t%llu\t%llu\tfrom\t%s\n", take, freeb, from);
		}
		if (strcmp(now_said, said)) {
			snprintf(said, sizeof said, "%s", now_said);
			fputs(said, stdout);
			printf("--\n");
			fflush(stdout);
		}
		if (poll(&in, 1, 4) > 0) {
			char b[64];
			ssize_t r = read(0, b, sizeof b - 1);

			if (r <= 0) break;
			b[r] = '\0';
			if (!strncmp(b, "take", 4)) printf("took\t%d\n", share_recv_take());
			if (!strncmp(b, "no", 2)) share_recv_no();
			if (!strncmp(b, "card ", 5)) share_recv_card(atoi(b + 5));
			if (!strncmp(b, "close", 5)) share_recv_close();
			if (strstr(b, "cut")) cut_all();
			if (strstr(b, "away")) away = true;
			if (strstr(b, "back")) away = false;
			fflush(stdout);
		}
	}
	share_recv_close();
	return 0;
}
