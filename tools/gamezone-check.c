/* SPDX-License-Identifier: GPL-3.0-only */
/* A game's clock in the zone chosen in Date & Time, from the launcher to
 * Diatom:
 *
 *   make check-diatom     (after Diatom's own checks; needs its desktop build)
 *
 * launch.sh starts Diatom with no zone, so a core's localtime read UTC: a
 * Pokemon game's day and night came at the wrong hours. The launcher holds
 * the zone in TZ (plat_clock_zone) and sends it with every game's RUN
 * (src/resident.c), and Diatom sets it before the core loads. This drives the
 * launcher's own resident.c, with the device stubbed out, against a real
 * Diatom on a socket of its own, and reads Diatom's log: the zone arrives and
 * is in force, the same zone again is no change, a new zone in Date & Time
 * reaches the next game with no restart, and a Diatom started again (as
 * launch.sh does after a crash) has it from its first game. The core is one
 * that does not exist: the zone is set on the way to loading it, before any
 * core could read a clock, so none is needed.
 */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../src/device.h"
#include "../src/i18n.h"
#include "../src/platform.h"

static int failures;

#define CHECK(c, ...) do { if (!(c)) { printf("  FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); putchar('\n'); failures++; } else { printf("  ok   "); printf(__VA_ARGS__); putchar('\n'); } } while (0)

/* Paths and spawn/i18n that plat_resident_restart reads; unused by the
 * zone tests below, but linked because resident.c holds the restart. */
const char *P_ROOT = "/tmp";
const char *P_CARD = "/tmp";
lang i18n_lang(void) { return LANG_EN; }
const char *lang_code(lang l) { (void)l; return "en"; }
long plat_spawn_detached_pid(char *const argv[], const char *const envkv[],
                             const char *workdir)
{
	(void)argv; (void)envkv; (void)workdir;
	return -1;
}

/* ---- the device, stubbed: resident.c's other neighbours ------------------ */

void device_display_release(void) {}
/* The profile the launcher wears: its glass, for RUN's panel_h_um */
static const device_profile worn = { .id = "desktop", .screen = { .active_h_mm = 48.8f } };
const device_profile *plat_profile(void) { return &worn; }
void device_display_take(void) {}
unsigned device_game_wait(unsigned ms) { return ms; }
void device_levels_forget(void) {}
bool device_power_pressed(void) { return false; }
/* POWER's hold (src/powerhold.h): none under way, and no click with music */
int plat_power_hold(void) { return -1; }
bool plat_power_clicked(void) { return false; }
bool plat_power_by_music(void) { return false; }
int  plat_brightness_get(void) { return -1; }
void plat_brightness_set(int level) { (void)level; }
int  plat_coreopt_count(const char *tag) { (void)tag; return 0; }
void plat_coreopts_invalidate(void) {}

const char *plat_coreopt(const char *tag, int i) { (void)tag; (void)i; return NULL; }
bool plat_mute_poll(bool own_volume) { (void)own_volume; return false; }
/* The FN switch (src/fnswitch.h): none here */
bool fns_poll(bool own_volume) { (void)own_volume; return false; }
bool fns_ffwd_held(void) { return false; }
bool plat_muted(void) { return false; }
void plat_set_power_pressed(bool on) { (void)on; }
void plat_side_lights_say(const char *line) { (void)line; }
bool plat_terminating(void) { return false; }
const char *plat_turbo_map(const char *tag) { (void)tag; return NULL; }
int  plat_volume_get(void) { return -1; }
void plat_volume_set_pct(int pct) { (void)pct; }
/* The boost past the top (src/levels.c): none kept, none taken back */
int  levels_boost(int kind) { (void)kind; return 0; }
void levels_from_game(int kind, int level, int boost) { (void)kind; (void)level; (void)boost; }
void levels_game_boost(int kind, int boost) { (void)kind; (void)boost; }
int  side_lights_level_line(char *out, size_t cap, bool volume, int val, int max)
{
	(void)volume; (void)val; (void)max;
	if (cap) out[0] = '\0';
	return 0;
}

unsigned plat_now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (unsigned)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

/* ---- a Diatom of its own ------------------------------------------------- */

/* How long a wait below waits, in ms, on the monotonic clock. Each returns as soon as what it
 * waits for holds, so this is only how long a broken Diatom keeps the check (2026-11-24). */
#define WAIT_MS 30000

static const char *g_bin;
static char g_sock[64], g_log[64];
static pid_t g_pid = -1;

static void diatom_start(void)
{
	unsigned until;

	unlink(g_sock);
	fflush(stdout);
	if ((g_pid = fork()) == 0) {
		FILE *e = freopen(g_log, "w", stderr);

		(void)e;
		if (!freopen("/dev/null", "w", stdout)) _exit(127);
		/* Diatom's own zone is none, as launch.sh starts it */
		unsetenv("TZ");
		setenv("SDL_VIDEODRIVER", "dummy", 1);
		setenv("SDL_RENDER_DRIVER", "software", 1);
		setenv("SDL_AUDIODRIVER", "dummy", 1);
		execl(g_bin, g_bin, "--socket", g_sock, (char *)NULL);
		_exit(127);
	}
	/* Diatom's socket path is there once it listens, never before
	 * (diatom/src/proto.c), so a connect from here on is taken */
	for (until = plat_now_ms() + WAIT_MS; access(g_sock, F_OK) != 0 && plat_now_ms() < until; ) usleep(10000);
	if (access(g_sock, F_OK) != 0) {
		printf("FAIL Diatom (%s) never listened on %s\n", g_bin, g_sock);
		exit(1);
	}
}

/* Diatom stopped as the launcher stops it (plat_resident_restart): SIGTERM,
 * and a SIGKILL if it is still there after the wait. One that outlives the
 * SIGTERM is a failure of its own, said as one: a waitpid with no end made
 * that a check-diatom that never ended, three hours in a merge gate
 * (2026-11-30). */
static void diatom_stop(void)
{
	unsigned until;

	if (g_pid > 0) {
		kill(g_pid, SIGTERM);
		for (until = plat_now_ms() + WAIT_MS; waitpid(g_pid, NULL, WNOHANG) == 0; usleep(10000)) {
			if (plat_now_ms() < until) continue;
			CHECK(false, "Diatom (pid %d) stops on SIGTERM", (int)g_pid);
			kill(g_pid, SIGKILL);
			waitpid(g_pid, NULL, 0);
			break;
		}
	}
	g_pid = -1;
	unlink(g_sock);
}

/* How many times Diatom's log says `needle` */
static int said(const char *needle)
{
	char line[512];
	int n = 0;
	FILE *f;

	if (!(f = fopen(g_log, "r"))) return -1;
	while (fgets(line, sizeof line, f))
		if (strstr(line, needle)) n++;
	fclose(f);
	return n;
}

/* One game, as the launcher starts one with the zone it holds now: Date &
 * Time's plat_clock_zone, then resident.c's RUN, and Diatom's answer to it:
 * the core cannot load, so an ERROR, which Diatom sends once it has set the
 * zone and written that to its log. Read as the Player 2 page reads an answer
 * (plat_resident_sync_line), so the log is read once the RUN is done with,
 * not after a moment for it: 400 ms was not always enough on a loaded Mac
 * (2026-11-24). */
static void game(const char *zone)
{
	char out[512] = "";

	if (zone) plat_clock_zone(zone);
	CHECK(plat_resident_send(&(plat_game_run){ .tag = "GBA", .core = "/nonexistent/core.so",
	                                      .rom = "/nonexistent/game.gba" }),
	      "RUN sent (%s)", zone ? zone : "the zone as it was");
	CHECK(plat_resident_sync_line("ERROR\t", out, sizeof out, WAIT_MS),
	      "Diatom answered it: %s", out[0] ? out : "(nothing)");
}

/* As platform.c's: the zone in TZ, for this process and what it sends */
void plat_clock_zone(const char *id)
{
	if (!id || !id[0]) return;
	setenv("TZ", id, 1);
	tzset();
}

int main(int argc, char **argv)
{
	if (argc != 2) {
		fprintf(stderr, "usage: %s DIATOM\n", argv[0]);
		return 2;
	}
	g_bin = argv[1];
	snprintf(g_sock, sizeof g_sock, "/tmp/gamezone-check-%d.sock", (int)getpid());
	snprintf(g_log, sizeof g_log, "/tmp/gamezone-check-%d.log", (int)getpid());
	setenv("ZYPEROS_DIATOM_SOCKET", g_sock, 1);
	signal(SIGPIPE, SIG_IGN);

	printf("a game's clock in the chosen zone:\n");
	diatom_start();
	game("Asia/Tokyo");
	CHECK(said("time zone Asia/Tokyo, +0900") == 1, "Diatom has the launcher's zone, +0900");
	game(NULL);
	CHECK(said("time zone Asia/Tokyo") == 1, "the same zone again changes nothing");
	game("America/Sao_Paulo");
	CHECK(said("time zone America/Sao_Paulo, -0300") == 1,
	      "a zone chosen in Date & Time reaches the next game, no restart");

	/* Diatom started again, as launch.sh does when it dies: a new process
	 * with no zone, and the launcher's connection to the old one gone */
	diatom_stop();
	diatom_start();
	game(NULL);
	CHECK(said("time zone America/Sao_Paulo, -0300") == 1,
	      "a Diatom started again has the zone from its first game");
	diatom_stop();
	unlink(g_log);

	if (failures) printf("%d FAILED\n", failures);
	else printf("ok: the chosen zone reaches every game's clock\n");
	return failures != 0;
}
