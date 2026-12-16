/* SPDX-License-Identifier: GPL-3.0-only */
/* Does the logs pack hide what it says it hides?
 *
 *     make check-logpack
 *
 * The masking on lines a log really carries - a network, a headset, an
 * account, a Bluetooth address both ways BlueZ writes one - and then a whole
 * pack built from a folder of logs and System Update's log, unpacked with the
 * same tar and read back; and the ports' own logs: the newest only, each its end only, masked, and
 * never through a link out of the Ports folder.
 *
 * No SDL, no device.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>

#include "../src/logpack.h"

static int failures;

#define CHECK(cond, ...)                                                      \
	do {                                                                      \
		if (!(cond)) {                                                        \
			printf("  FAIL: ");                                               \
			printf(__VA_ARGS__);                                              \
			printf("\n        at %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
			failures++;                                                       \
		}                                                                     \
	} while (0)

static const char *const SECRETS[] = { "ReinFi", "OpenFit", "ericr", "Home", "Home 5G", "TV" };
#define NSECRETS ((int)(sizeof SECRETS / sizeof SECRETS[0]))

static void masked(const char *in, const char *want)
{
	char line[512];

	snprintf(line, sizeof line, "%s", in);
	logpack_mask_line(line, sizeof line, SECRETS, NSECRETS);
	CHECK(!strcmp(line, want), "\n        \"%s\"\n     -> \"%s\"\n  wanted \"%s\"", in, line, want);
}

static void words(void)
{
	char out[32];

	printf("a name, shortened\n");
	logpack_mask_word("ReinFi", out, sizeof out);
	CHECK(!strcmp(out, "R...i"), "first and last: %s", out);
	logpack_mask_word("ab", out, sizeof out);
	CHECK(!strcmp(out, "***"), "too short to keep two: %s", out);
}

static void lines(void)
{
	printf("lines a log really carries\n");
	masked("wifi: connected to ReinFi, 192.168.1.100", "wifi: connected to R...i, 192.168.1.100");
	masked("bt: OpenFit connected (C0:86:B3:A7:48:7F)", "bt: O...t connected (XX:XX:XX:XX:XX:7F)");
	masked("/org/bluez/hci0/dev_C0_86_B3_A7_48_7F", "/org/bluez/hci0/dev_XX_XX_XX_XX_XX_7F");
	masked("ra: signed in as ericr, twice: ericr", "ra: signed in as e...r, twice: e...r");
	masked("joined Home 5G, not Home", "joined H...G, not H...e");
	masked("a TV and a crc32=0123456789abcdef0123", "a TV and a crc32=0123456789abcdef0123");
	masked("md5 c086b3a748 and 12:34:56 stay", "md5 c086b3a748 and 12:34:56 stay");
	masked("", "");
	/* wpa_supplicant's lines (wifi.log): the name by where it stands, saved
	 * or not, escaped or not, and the BSSID by its shape */
	masked("1763071200.1: wlan0: Trying to associate with SSID 'OldCafe'",
	       "1763071200.1: wlan0: Trying to associate with SSID 'O...e'");
	masked("wlan0: SME: Trying to authenticate with c0:86:b3:a7:48:7f (SSID='Bob's Net' freq=2437 MHz)",
	       "wlan0: SME: Trying to authenticate with XX:XX:XX:XX:XX:7f (SSID='B...t' freq=2437 MHz)");
	masked("wlan0: CTRL-EVENT-SSID-TEMP-DISABLED id=0 ssid=\"Caf\\xc3\\xa9 \\\"5\\\"\" auth_failures=1",
	       "wlan0: CTRL-EVENT-SSID-TEMP-DISABLED id=0 ssid=\"C...\"\" auth_failures=1");
	masked("wlan0: CTRL-EVENT-DISCONNECTED bssid=c0:86:b3:a7:48:7f reason=4 locally_generated=1",
	       "wlan0: CTRL-EVENT-DISCONNECTED bssid=XX:XX:XX:XX:XX:7f reason=4 locally_generated=1");
	masked("wlan0: SSID '' and ssid=\"\" stay empty", "wlan0: SSID '' and ssid=\"\" stay empty");
	/* A name ending in a backslash (written \\\\), and a line cut before
	 * its closing quote: neither lets the name through */
	masked("id=0 ssid=\"Lab\\\\\" auth_failures=1", "id=0 ssid=\"L...\\\" auth_failures=1");
	masked("id=0 ssid=\"SecretPlace", "id=0 ssid=\"S...e");
	masked("with SSID 'SecretPlace", "with SSID 'S...e");
}

static void pack(void)
{
	char dir[] = "/tmp/logpack-check.XXXXXX", p[600], out[600], cmd[1400], line[512], ports[600], upd[600];
	char err[128];
	FILE *f;
	bool found_net = false, found_mac = false, found_about = false, found_sys = false, found_upd = false,
	     found_upd1 = false;
	int files = 0;

	printf("a whole pack, unpacked again\n");
	if (!mkdtemp(dir)) { perror("mkdtemp"); failures++; return; }
	snprintf(p, sizeof p, "%s/logs", dir);
	mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/logs/zyperos.log", dir);
	if ((f = fopen(p, "w"))) { fputs("wifi: connected to ReinFi\n", f); fclose(f); }
	snprintf(p, sizeof p, "%s/logs/zyperos.log.1", dir);
	if ((f = fopen(p, "w"))) { fputs("bt: headset C0:86:B3:A7:48:7F\n", f); fclose(f); }
	snprintf(p, sizeof p, "%s/logs/wifi.log", dir);
	if ((f = fopen(p, "w"))) {
		fputs("1763071200.123456: wlan0: Trying to associate with SSID 'ReinFi'\n"
		      "1763071220.654321: wlan0: CTRL-EVENT-DISCONNECTED bssid=C0:86:B3:A7:48:7F reason=4 locally_generated=1\n", f);
		fclose(f);
	}
	snprintf(p, sizeof p, "%s/logs/card-check.txt", dir);
	if ((f = fopen(p, "w"))) { fputs("status 1, from 1.2s to 3.4s after the kernel started\n", f); fclose(f); }
	snprintf(p, sizeof p, "%s/logs/crash-20261115-093000.txt", dir);
	if ((f = fopen(p, "w"))) { fputs("Kernel panic - not syncing: softlockup: hung tasks\n", f); fclose(f); }
	/* The kernel's log, written just before the pack (src/xfer_screen.c),
	 * masked as the rest */
	snprintf(p, sizeof p, "%s/logs/kernel.log", dir);
	if ((f = fopen(p, "w"))) { fputs("<6>[ 9.1] xr829: joined ReinFi\n", f); fclose(f); }
	snprintf(p, sizeof p, "%s/logs/crash-notes.md", dir);
	if ((f = fopen(p, "w"))) { fputs("not a report\n", f); fclose(f); }
	snprintf(p, sizeof p, "%s/logs/other.txt", dir);
	if ((f = fopen(p, "w"))) { fputs("not a log\n", f); fclose(f); }

	/* A system log outside the folder: the Smart Pro's controllers' reader's */
	static char sys[600];
	snprintf(sys, sizeof sys, "%s/sppad.log", dir);
	if ((f = fopen(sys, "w"))) { fputs("sppad: left stick 1050 to 2900 round 2150\n", f); fclose(f); }
	logpack_system_logs[0] = sys;
	logpack_system_logs[1] = NULL;

	/* System Update's log, in its state folder beside the logs: the one
	 * now and the one before it rotated; the rest of the folder stays out */
	snprintf(upd, sizeof upd, "%s/update", dir);
	mkdir(upd, 0755);
	snprintf(p, sizeof p, "%s/log", upd);
	if ((f = fopen(p, "w"))) {
		fputs("2026-12-09T10:00:00Z no-rollback: ZyperOS 0.2.0 needs system 0.2.0 or newer, and slot a holds 0.1.0\n", f);
		fclose(f);
	}
	snprintf(p, sizeof p, "%s/log.1", upd);
	if ((f = fopen(p, "w"))) { fputs("2026-12-01T09:00:00Z apply: went back from 0.2.0 to 0.1.0\n", f); fclose(f); }
	snprintf(p, sizeof p, "%s/status", upd);
	if ((f = fopen(p, "w"))) { fputs("state uptodate\n", f); fclose(f); }

	snprintf(p, sizeof p, "%s/logs", dir);
	snprintf(out, sizeof out, "%s/pack.tar.gz", dir);
	/* No Ports folder on the card (a handheld that runs no ports, or a card
	 * that has none yet): the pack is what it was before ports' logs */
	snprintf(ports, sizeof ports, "%s/Ports", dir);
	CHECK(logpack_build(p, upd, ports, "ZyperOS 1.0.3\nss: ericr\n",
	                    "Nov 21 22:10:01 zyperos daemon.err bluetoothd[812]: a2dp-source profile connect failed for C0:86:B3:A7:48:7F\n"
	                    "Nov 21 22:10:02 zyperos daemon.info udhcpc: lease of 192.168.1.5 obtained from ReinFi\n",
	                    SECRETS, NSECRETS,
	                    "zyperos-logs-test", out, err, sizeof err),
	      "built: %s", err);

	snprintf(cmd, sizeof cmd, "cd '%s' && tar -xzf pack.tar.gz && "
	         "ls zyperos-logs-test | wc -l | tr -d ' ' && cat zyperos-logs-test/*", dir);
	if ((f = popen(cmd, "r"))) {
		if (fgets(line, sizeof line, f)) files = atoi(line);
		while (fgets(line, sizeof line, f)) {
			if (strstr(line, "ReinFi") || strstr(line, "C0:86") || strstr(line, "ericr"))
				CHECK(0, "a name got through: %s", line);
			if (strstr(line, "R...i")) found_net = true;
			if (strstr(line, "XX:XX:XX:XX:XX:7F")) found_mac = true;
			if (strstr(line, "ss: e...r")) found_about = true;
			if (strstr(line, "left stick 1050")) found_sys = true;
			if (strstr(line, "no-rollback: ZyperOS 0.2.0 needs system 0.2.0")) found_upd = true;
			if (strstr(line, "apply: went back from 0.2.0 to 0.1.0")) found_upd1 = true;
		}
		pclose(f);
	}
	CHECK(files == 11, "three logs (wifi.log among them), the kernel's log, the system log, the card checks, a crash report, sppad.log, "
	      "System Update's two logs and about.txt, not the other files: %d", files);
	CHECK(found_sys, "the system's log from outside the folder went in");
	CHECK(found_upd && found_upd1, "System Update's log and the one before it went in: %d %d", found_upd, found_upd1);
	CHECK(found_net && found_mac && found_about,
	      "each masked, in the logs and in about.txt: %d %d %d",
	      found_net, found_mac, found_about);
	snprintf(cmd, sizeof cmd, "cd '%s' && grep -c . zyperos-logs-test/system.log && "
	         "grep -c -e udhcpc -e 192.168 zyperos-logs-test/system.log", dir);
	if ((f = popen(cmd, "r"))) {
		int kept = -1, other = -1;

		if (fgets(line, sizeof line, f)) kept = atoi(line);
		if (fgets(line, sizeof line, f)) other = atoi(line);
		pclose(f);
		CHECK(kept == 1 && other == 0, "system.log: bluetoothd's line alone, not udhcpc's: %d %d", kept, other);
	}
	snprintf(p, sizeof p, "%s/logs/system.log", dir);
	CHECK(access(p, F_OK) != 0, "no system.log left in the logs folder");
	snprintf(p, sizeof p, "%s/logs/zyperos.log", dir);
	if ((f = fopen(p, "r"))) {
		CHECK(fgets(line, sizeof line, f) && strstr(line, "ReinFi"),
		      "the log on the card is left as it was");
		fclose(f);
	}
	snprintf(cmd, sizeof cmd, "rm -rf '%s'", dir);
	if (system(cmd) != 0) { }
}

/* The system log: only bluetoothd's, bluealsa's and btplayer's lines, by
 * their tag, and in those every address, name and quoted word cut */
static void syslog_lines(void)
{
	static const char raw[] =
		"Nov 21 22:10:01 zyperos daemon.err bluetoothd[812]: profiles/audio/a2dp.c:a2dp_sink_connect() connect failed for /org/bluez/hci0/dev_C0_86_B3_A7_48_7F\n"
		"Nov 21 22:10:01 zyperos daemon.info bluetoothd[812]: Device 'Johns AirPods' found at 10.0.0.12\n"
		"Nov 21 22:10:02 zyperos daemon.warn bluealsa[815]: Couldn't register hands-free profile: \"Protocol not supported\"\n"
		"Nov 21 22:10:02 zyperos daemon.info btplayer[820]: Name: Marys Pad\n"
		"Nov 21 22:10:03 zyperos daemon.info wpa_supplicant[700]: wlan0: Trying to associate with SSID 'OpenFit'\n"
		"Nov 21 22:10:04 zyperos daemon.info udhcpc: lease of 192.168.1.5 obtained\n"
		"Nov 21 22:10:05 zyperos user.notice root: bluetoothd[812]: not a tag of its own\n"
		"Nov 21 22:10:06 zyperos daemon.info notbluetoothd[9]: a look-alike\n";
	char out[4096];
	int kept;

	printf("the system log, its Bluetooth lines alone and masked\n");
	kept = logpack_syslog(raw, out, sizeof out, SECRETS, NSECRETS);
	CHECK(kept == 4, "bluetoothd twice, bluealsa and btplayer: %d\n%s", kept, out);
	CHECK(!strstr(out, "wpa_supplicant") && !strstr(out, "udhcpc") && !strstr(out, "OpenFit") &&
	      !strstr(out, "192.168") && !strstr(out, "look-alike") && !strstr(out, "not a tag"),
	      "nothing else goes out:\n%s", out);
	CHECK(strstr(out, "dev_XX_XX_XX_XX_XX_7F") != NULL, "the address keeps its last byte:\n%s", out);
	CHECK(!strstr(out, "Johns") && strstr(out, "'J...s'") != NULL, "a quoted name cut:\n%s", out);
	CHECK(!strstr(out, "10.0.0.12") && strstr(out, "found at x.x.x.x") != NULL, "an IPv4 address hidden:\n%s", out);
	CHECK(!strstr(out, "Marys") && strstr(out, "Name: M...d") != NULL, "a Name's value cut:\n%s", out);
	CHECK(!strstr(out, "Protocol not supported") && strstr(out, "profile: \"P...d\"") != NULL,
	      "a quoted word after an apostrophe still cut:\n%s", out);
	CHECK(strstr(out, "a2dp_sink_connect() connect failed") != NULL &&
	      strstr(out, "Couldn't register hands-free profile") != NULL, "the reasons kept:\n%s", out);
	CHECK(logpack_syslog("", out, sizeof out, SECRETS, NSECRETS) == 0 && !out[0], "none from nothing");
}

/* A wifi.log far past the cap goes in as its last 256 KB, from a whole line */
static void tail(void)
{
	char dir[] = "/tmp/logpack-tail.XXXXXX", p[600], out[600], cmd[1400], line[512];
	char err[128];
	FILE *f;
	long size = 0;
	bool first = false, last = false, whole = true;
	int i;

	printf("a long wifi.log, its end only\n");
	if (!mkdtemp(dir)) { perror("mkdtemp"); failures++; return; }
	snprintf(p, sizeof p, "%s/logs", dir);
	mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/logs/wifi.log", dir);
	if ((f = fopen(p, "w"))) {
		fputs("FIRSTLINE wlan0: Trying to associate with SSID 'ReinFi'\n", f);
		for (i = 0; i < 20000; i++)
			fprintf(f, "%d.000000: wlan0: CTRL-EVENT-DISCONNECTED bssid=c0:86:b3:a7:48:7f reason=4\n", i);
		fputs("LASTLINE\n", f);
		fclose(f);
	}
	logpack_system_logs[0] = NULL;
	snprintf(p, sizeof p, "%s/logs", dir);
	snprintf(out, sizeof out, "%s/pack.tar.gz", dir);
	CHECK(logpack_build(p, NULL, NULL, "", NULL, SECRETS, NSECRETS, "t", out, err, sizeof err), "built: %s", err);
	snprintf(cmd, sizeof cmd, "cd '%s' && tar -xzf pack.tar.gz && wc -c < t/wifi.log && cat t/wifi.log", dir);
	if ((f = popen(cmd, "r"))) {
		if (fgets(line, sizeof line, f)) size = atol(line);
		if (fgets(line, sizeof line, f) && !strstr(line, ".000000: wlan0:")) whole = false;
		do {
			if (strstr(line, "FIRSTLINE")) first = true;
			if (strstr(line, "LASTLINE")) last = true;
		} while (fgets(line, sizeof line, f));
		pclose(f);
	}
	CHECK(size > 0 && size <= LOGPACK_WIFI_TAIL, "at most the cap: %ld bytes", size);
	CHECK(!first && last && whole, "its end, from a whole line: first %d last %d whole %d", first, last, whole);
	snprintf(cmd, sizeof cmd, "rm -rf '%s'", dir);
	if (system(cmd) != 0) { }
}

/* Syncthing's log (logpack_mask_syncthing): `in` masked as the pack masks
 * syncthing.log, the caller's names first */
static void st_masked(const char *in, const char *want)
{
	static const char *const NAMES[] = { "Tarik-PC" };
	char line[512];

	snprintf(line, sizeof line, "%s", in);
	logpack_mask_line(line, sizeof line, NAMES, 1);
	logpack_mask_syncthing(line, sizeof line);
	CHECK(!strcmp(line, want), "\n          %s\n       -> %s\n     want %s", in, line, want);
}

static void syncthing(void)
{
	char dir[] = "/tmp/logpack-st.XXXXXX", p[600], out[600], cmd[1400], line[1024];
	char err[128];
	static const char *const NAMES[] = { "Tarik-PC", "MFZWI3D-BONSGYC-YLTMRWG-C43ENR5-QXGG65Z-J3OXN2Y-PH7GBQG-NRTUHUZ" };
	FILE *f;
	bool in_pack = false, id = false, ip = false, name = false, why = false;

	printf("Syncthing's log: device IDs, names and addresses masked, the rest kept\n");
	/* A whole ID wherever it is, a short one as a device key's value */
	st_masked("2026-12-14 04:00:00 INF Calculated our device ID (device=MFZWI3D-BONSGYC-YLTMRWG-C43ENR5-QXGG65Z-J3OXN2Y-PH7GBQG-NRTUHUZ log.pkg=syncthing)",
	          "2026-12-14 04:00:00 INF Calculated our device ID (device=M...Z log.pkg=syncthing)");
	st_masked("INF Established secure connection (device=ABCDE27 connection.local=192.168.1.5:22000 "
	          "connection.remote=[fe80::1c2:abff:fe3d:1234%wlan0]:22000 connection.type=tcp-client)",
	          "INF Established secure connection (device=A...7 connection.local=x.x.x.x:22000 "
	          "connection.remote=[x:x]:22000 connection.type=tcp-client)");
	st_masked("INF New device connection (deviceID=QWERTY2 device.name=Tarik-PC client.version=v2.2.0 address=2001:db8::5)",
	          "INF New device connection (deviceID=Q...2 device.name=T...C client.version=v2.2.0 address=x:x)");
	/* What it is in the pack for stays: times, versions, ports, folders,
	 * errors, words in capitals */
	st_masked("2026-12-14 04:00:00 INF syncthing v2.2.0 \"Hafnium Hornet\" (go1.24 linux-arm64)",
	          "2026-12-14 04:00:00 INF syncthing v2.2.0 \"Hafnium Hornet\" (go1.24 linux-arm64)");
	st_masked("WRN Failed to start: listen tcp :22000: bind: address already in use",
	          "WRN Failed to start: listen tcp :22000: bind: address already in use");
	st_masked("INF Ready to synchronize (folder.label=Saves folder.id=zy-saves type=sendreceive)",
	          "INF Ready to synchronize (folder.label=Saves folder.id=zy-saves type=sendreceive)");
	st_masked("INF Device ABCDE27 client is \"syncthing v1.27.2\" named \"Tarik-PC\"",
	          "INF Device A...7 client is \"syncthing v1.27.2\" named \"T...C\"");
	st_masked("ERR database is locked (WARNING=ABCDEFG at 12:00:00)",
	          "ERR database is locked (WARNING=ABCDEFG at 12:00:00)");

	/* Every name the caller hands over is used, as many as a caller can
	 * give (src/xfer_screen.c: networks, headsets, accounts, Sync's
	 * devices): the last of LOGPACK_SECRETS_MAX */
	{
		static char names[LOGPACK_SECRETS_MAX][16];
		static const char *many[LOGPACK_SECRETS_MAX];
		char l2[128];
		int k;

		for (k = 0; k < LOGPACK_SECRETS_MAX; k++) {
			snprintf(names[k], sizeof names[k], "Name%03d", k);
			many[k] = names[k];
		}
		snprintf(l2, sizeof l2, "Device named Name%03d", LOGPACK_SECRETS_MAX - 1);
		logpack_mask_line(l2, sizeof l2, many, LOGPACK_SECRETS_MAX);
		CHECK(!strstr(l2, "Name"), "the last of %d names masked too: %s", LOGPACK_SECRETS_MAX, l2);
	}

	/* A line that grows as it is masked, a short name over and over, is
	 * masked to its end, never cut: 3 bytes each become 5 */
	{
		static const char *const SHORT[] = { "abc" };
		char d2[] = "/tmp/logpack-grow.XXXXXX", q[600], o2[600], c2[1400], l2[256];
		bool left = false, end = false;
		FILE *g;
		int k;

		if (mkdtemp(d2)) {
			snprintf(q, sizeof q, "%s/logs", d2);
			mkdir(q, 0755);
			snprintf(q, sizeof q, "%s/logs/zyperos.log", d2);
			if ((g = fopen(q, "w"))) {
				for (k = 0; k < 3000; k++) fputs("abc", g);
				fputs(" END\n", g);
				fclose(g);
			}
			snprintf(q, sizeof q, "%s/logs", d2);
			snprintf(o2, sizeof o2, "%s/pack.tar.gz", d2);
			CHECK(logpack_build(q, NULL, NULL, "", NULL, SHORT, 1, "g", o2, err, sizeof err), "built: %s", err);
			snprintf(c2, sizeof c2, "cd '%s' && tar -xzf pack.tar.gz && fold -w 200 g/zyperos.log", d2);
			if ((g = popen(c2, "r"))) {
				while (fgets(l2, sizeof l2, g)) {
					if (strstr(l2, "abc")) left = true;
					if (strstr(l2, "END")) end = true;
				}
				pclose(g);
			}
			CHECK(!left && end, "a growing line masked to its end: a name left %d, its end there %d", left, end);
			snprintf(c2, sizeof c2, "rm -rf '%s'", d2);
			if (system(c2) != 0) { }
		}
	}

	/* In the pack, its end, masked; the file on the card as it was */
	if (!mkdtemp(dir)) { perror("mkdtemp"); failures++; return; }
	snprintf(p, sizeof p, "%s/logs", dir);
	mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/logs/syncthing.log", dir);
	if ((f = fopen(p, "w"))) {
		/* A line longer than any buffer, the ID across where one would
		 * have cut it (4096) */
		fputs("2026-12-14 04:00:00 WRN ", f);
		for (int k = 0; k < 4060; k++) fputc('.', f);
		fputs(" device=MFZWI3D-BONSGYC-YLTMRWG-C43ENR5-QXGG65Z-J3OXN2Y-PH7GBQG-NRTUHUZ at 192.168.1.9\n", f);
		fputs("2026-12-14 04:00:00 INF Calculated our device ID (device=MFZWI3D-BONSGYC-YLTMRWG-C43ENR5-QXGG65Z-J3OXN2Y-PH7GBQG-NRTUHUZ)\n"
		      "2026-12-14 04:00:01 INF Device ABCDE27 named Tarik-PC at 192.168.1.9:22000\n"
		      "2026-12-14 04:00:02 ERR Failed to open database: database is locked\n", f);
		fclose(f);
	}
	logpack_system_logs[0] = NULL;
	snprintf(p, sizeof p, "%s/logs", dir);
	snprintf(out, sizeof out, "%s/pack.tar.gz", dir);
	CHECK(logpack_build(p, NULL, NULL, "", NULL, NAMES, 2, "st", out, err, sizeof err), "built: %s", err);
	snprintf(cmd, sizeof cmd, "cd '%s' && tar -xzf pack.tar.gz && fold -w 900 st/syncthing.log", dir);
	if ((f = popen(cmd, "r"))) {
		while (fgets(line, sizeof line, f)) {
			in_pack = true;
			if (strstr(line, "MFZWI3D") || strstr(line, "NRTUHUZ") || strstr(line, "ABCDE27")) id = true;
			if (strstr(line, "192.168")) ip = true;
			if (strstr(line, "Tarik-PC")) name = true;
			if (strstr(line, "database is locked")) why = true;
		}
		pclose(f);
	}
	CHECK(in_pack, "syncthing.log is in the pack");
	CHECK(!id && !ip && !name, "no ID, address or name in it: id %d ip %d name %d", id, ip, name);
	CHECK(why, "why it stopped is still in it");
	snprintf(p, sizeof p, "%s/logs/syncthing.log", dir);
	if ((f = fopen(p, "r"))) {
		bool kept = false;

		while (fgets(line, sizeof line, f))
			if (strstr(line, "MFZWI3D-BONSGYC")) kept = true;
		CHECK(kept, "the log on the card is left as it was");
		fclose(f);
	}
	snprintf(cmd, sizeof cmd, "rm -rf '%s'", dir);
	if (system(cmd) != 0) { }
}

/* `text` into `path`, last written at `when` (0: now) */
static void put(const char *path, const char *text, time_t when)
{
	FILE *f = fopen(path, "w");

	if (!f) { printf("  FAIL: could not write %s\n", path); failures++; return; }
	fputs(text, f);
	fclose(f);
	if (when) {
		struct utimbuf t = { when, when };

		utime(path, &t);
	}
}

/* Whether the unpacked pack in `dir` has `rel` */
static bool has(const char *dir, const char *rel)
{
	char p[1200];

	snprintf(p, sizeof p, "%s/%s", dir, rel);
	return access(p, F_OK) == 0;
}

/* The ports' own logs: PortMaster's and the newest LOGPACK_PORT_LOGS of
 * the ports', each its end only, masked, with the time it was written, and
 * nothing through a link or that is no log */
static void ports(void)
{
	char dir[] = "/tmp/logpack-ports.XXXXXX", p[600], q[600], out[600], cmd[1400], line[4096];
	char err[128], un[64];
	const time_t base = 1764720000;   /* 2025-12-03, any fixed time */
	FILE *f;
	struct stat st;
	long size = 0;
	bool first = false, last = false, whole = true, leak = false, net = false;
	int i, folders = -1;

	printf("the ports' own logs, the newest, their ends, masked, no link followed\n");
	if (!mkdtemp(dir)) { perror("mkdtemp"); failures++; return; }
	snprintf(p, sizeof p, "%s/logs", dir);           /* no log of its own */
	mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/Ports", dir);
	mkdir(p, 0755);

	/* Two more ports than the pack takes, p00 the oldest */
	for (i = 0; i < LOGPACK_PORT_LOGS + 2; i++) {
		char text[200];

		snprintf(p, sizeof p, "%s/Ports/p%02d", dir, i);
		mkdir(p, 0755);
		snprintf(p, sizeof p, "%s/Ports/p%02d/log.txt", dir, i);
		snprintf(text, sizeof text, "port p%02d: Error: libSDL2_mixer-2.0.so.0 not found\n", i);
		put(p, text, base + 60 * i);
		snprintf(p, sizeof p, "%s/Ports/p%02d.sh", dir, i);
		put(p, "#!/bin/bash\n", base + 60 * i);
	}
	/* The newest a long one: its last 256 KB, from a whole line, and a
	 * network's name and a headset's address in it masked as in any log */
	snprintf(p, sizeof p, "%s/Ports/p%02d/log.txt", dir, LOGPACK_PORT_LOGS + 1);
	if ((f = fopen(p, "w"))) {
		fputs("FIRSTLINE port start\n", f);
		for (i = 0; i < 20000; i++)
			fprintf(f, "%d: GL4ES: Warning, unsupported texture format 0x8C92\n", i);
		fputs("joined ReinFi, headset C0:86:B3:A7:48:7F\nLASTLINE\n", f);
		fclose(f);
	}
	{
		struct utimbuf t = { base + 3600, base + 3600 };

		utime(p, &t);
	}
	/* PortMaster's own, older than every port's: in all the same */
	snprintf(p, sizeof p, "%s/Ports/PortMaster", dir);
	mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/Ports/PortMaster/log.txt", dir);
	put(p, "PortMaster: pugwash started\n", base - 86400);

	/* Newer than all, but not a port's log: a link to a folder outside the
	 * Ports folder, a log that is a link to a file outside it, a log that
	 * is a folder, a folder with no log, a hidden folder, a script */
	snprintf(q, sizeof q, "%s/outside", dir);
	mkdir(q, 0755);
	snprintf(q, sizeof q, "%s/outside/log.txt", dir);
	put(q, "OUTSIDE secret file\n", base + 7200);
	snprintf(q, sizeof q, "%s/outside", dir);
	snprintf(p, sizeof p, "%s/Ports/linked", dir);
	CHECK(symlink(q, p) == 0, "a link to a folder outside");
	snprintf(p, sizeof p, "%s/Ports/leak", dir);
	mkdir(p, 0755);
	snprintf(q, sizeof q, "%s/outside/log.txt", dir);
	snprintf(p, sizeof p, "%s/Ports/leak/log.txt", dir);
	CHECK(symlink(q, p) == 0, "a log that is a link to a file outside");
	snprintf(p, sizeof p, "%s/Ports/dirlog", dir);
	mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/Ports/dirlog/log.txt", dir);
	mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/Ports/nolog", dir);
	mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/Ports/.media", dir);
	mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/Ports/.media/log.txt", dir);
	put(p, "not a port\n", base + 7200);
	snprintf(p, sizeof p, "%s/Ports/log.txt", dir);
	put(p, "a log at the top, no port's\n", base + 7200);

	logpack_system_logs[0] = NULL;
	snprintf(p, sizeof p, "%s/logs", dir);
	snprintf(q, sizeof q, "%s/Ports", dir);
	snprintf(out, sizeof out, "%s/pack.tar.gz", dir);
	CHECK(logpack_build(p, NULL, q, "", NULL, SECRETS, NSECRETS, "pk", out, err, sizeof err),
	      "built with the ports' logs alone: %s", err);
	snprintf(cmd, sizeof cmd, "cd '%s' && tar -xzf pack.tar.gz && ls pk/ports | wc -l", dir);
	if ((f = popen(cmd, "r"))) {
		if (fgets(line, sizeof line, f)) folders = atoi(line);
		pclose(f);
	}
	snprintf(un, sizeof un, "%s/pk", dir);
	CHECK(folders == LOGPACK_PORT_LOGS + 1, "PortMaster's and %d ports' logs: %d folders",
	      LOGPACK_PORT_LOGS, folders);
	CHECK(has(un, "ports/PortMaster/log.txt"), "PortMaster's own, the oldest of all, went in");
	CHECK(!has(un, "ports/p00") && !has(un, "ports/p01"), "the two oldest ports' logs stayed out");
	for (i = 2; i < LOGPACK_PORT_LOGS + 2; i++) {
		snprintf(p, sizeof p, "ports/p%02d/log.txt", i);
		CHECK(has(un, p), "a newer port's log went in: %s", p);
	}
	CHECK(!has(un, "ports/linked") && !has(un, "ports/leak") && !has(un, "ports/dirlog") &&
	      !has(un, "ports/nolog") && !has(un, "ports/.media") && !has(un, "ports/log.txt"),
	      "no link, no folder for a log, no folder with none, no hidden folder, no stray file");
	snprintf(p, sizeof p, "%s/ports/p03/log.txt", un);
	CHECK(stat(p, &st) == 0 && st.st_mtime == base + 180,
	      "the time the log was written kept: %ld, wanted %ld", (long)st.st_mtime, (long)(base + 180));

	snprintf(cmd, sizeof cmd, "cd '%s' && grep -rh . pk/ports", dir);
	if ((f = popen(cmd, "r"))) {
		while (fgets(line, sizeof line, f)) {
			if (strstr(line, "OUTSIDE") || strstr(line, "not a port") || strstr(line, "no port's"))
				leak = true;
			if (strstr(line, "ReinFi") || strstr(line, "C0:86"))
				CHECK(0, "a name got through a port's log: %s", line);
			if (strstr(line, "joined R...i, headset XX:XX:XX:XX:XX:7F")) net = true;
		}
		pclose(f);
	}
	CHECK(!leak, "nothing from outside the Ports folder, nor a log that is no port's");
	CHECK(net, "a port's log masked as any log");

	snprintf(cmd, sizeof cmd, "cd '%s' && wc -c < pk/ports/p%02d/log.txt && cat pk/ports/p%02d/log.txt",
	         dir, LOGPACK_PORT_LOGS + 1, LOGPACK_PORT_LOGS + 1);
	if ((f = popen(cmd, "r"))) {
		if (fgets(line, sizeof line, f)) size = atol(line);
		if (fgets(line, sizeof line, f) && !strstr(line, ": GL4ES: Warning")) whole = false;
		do {
			if (strstr(line, "FIRSTLINE")) first = true;
			if (strstr(line, "LASTLINE")) last = true;
		} while (fgets(line, sizeof line, f));
		pclose(f);
	}
	CHECK(size > 0 && size <= LOGPACK_WIFI_TAIL, "a long port's log, at most the cap: %ld bytes", size);
	CHECK(!first && last && whole, "its end, from a whole line: first %d last %d whole %d",
	      first, last, whole);

	snprintf(p, sizeof p, "%s/Ports/p%02d/log.txt", dir, LOGPACK_PORT_LOGS + 1);
	if ((f = fopen(p, "r"))) {
		CHECK(fgets(line, sizeof line, f) && strstr(line, "FIRSTLINE"),
		      "the port's log on the card is left as it was");
		fclose(f);
	}
	snprintf(cmd, sizeof cmd, "rm -rf '%s'", dir);
	if (system(cmd) != 0) { }
}

int main(void)
{
	printf("logpack: the logs, masked and packed\n");
	words();
	lines();
	syslog_lines();
	pack();
	tail();
	syncthing();
	ports();
	if (failures) {
		printf("\n%d failure%s\n", failures, failures == 1 ? "" : "s");
		return 1;
	}
	printf("ok\n");
	return 0;
}
