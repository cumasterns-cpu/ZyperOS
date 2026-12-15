/* SPDX-License-Identifier: GPL-3.0-only */
/* Developer Tools' Network page (DESIGN.md 11.80): the cable and Wi-Fi side
 * by side, then what the USB port is doing (a host, and what is plugged into
 * it; or a gadget, and what is at its far end), the cable's addresses, the name
 * zyperos.local answers on, SSH, and on A a check of the internet, one
 * fetch of zyperos.com on a thread of its own, its time or its failure.
 * The cheap reads twice a second; Wi-Fi's, the supplicant's, every two. */
#include "devtools_page.h"

#include "app.h"            /* net_internet */
#include "cableid.h"
#include "mdns.h"
#include "net.h"
#include "panel.h"
#include "sshlink.h"
#include "status.h"         /* status_rssi_dbm */
#include "usbpeer.h"        /* plat_usb_peer, plat_usb_power */
#include "uisound.h"
#include "wifi.h"

#include <dirent.h>
#include <stdlib.h>
#include <string.h>

#define NW_URL       "https://zyperos.com/"
#define NW_TIMEOUT_S 8
#define NW_WIFI_MS   2000
#define NW_ROWS      12

static struct {
	char     cable[48], peer[48];
	char     gadget[48], port[160];
	bool     computer;         /* a computer on the cable now (plat_usb_peer) */
	bool     linked;           /* ...and the link up to it: usb0's carrier, the gadget configured */
	char     ssid[64], ip[64], signal[48];
	char     gw[64], dns[96];      /* the default route's gateway, the name servers */
	wifi_state ws;
	bool     way_out;
	unsigned read_at, wifi_at, route_at;
	dt_row   rows[NW_ROWS];
	char     v[NW_ROWS][96];
	int      nrows, sel, top;
	/* the check: its thread, done, its ms (-1 failed) */
	SDL_Thread  *th;
	SDL_atomic_t done, ms;
	bool         ran;
	unsigned     t0;
} g_nw;

static int check(void *unused)
{
	static char body[2048];
	const unsigned t0 = SDL_GetTicks();
	long got;

	(void)unused;
	got = net_get_buf(NW_URL, NULL, 0, body, sizeof body, NW_TIMEOUT_S);
	SDL_AtomicSet(&g_nw.ms, got >= 0 ? (int)(SDL_GetTicks() - t0) : -1);
	fprintf(stderr, "devtools: internet: %s, %u ms\n", got >= 0 ? "answered" : "no answer", SDL_GetTicks() - t0);
	SDL_AtomicSet(&g_nw.done, 1);
	return 0;
}

static bool checking(void) { return g_nw.th && !SDL_AtomicGet(&g_nw.done); }

/* The first file `file` under any entry of the class `dir`: its first line */
static bool class_first(const char *dir, const char *file, char *out, size_t n)
{
	char path[512];
	DIR *d = opendir(dt_path(dir, path, sizeof path));
	struct dirent *e;
	bool got = false;

	out[0] = '\0';
	while (d && !got && (e = readdir(d))) {
		char abs[300];

		if (e->d_name[0] == '.') continue;
		snprintf(abs, sizeof abs, "%s/%s/%s", dir, e->d_name, file);
		got = dt_read(abs, out, n);
	}
	if (d) closedir(d);
	return got;
}

/* The network interface a USB device's interfaces made ("wlan0"), "" none */
static void usb_net(const char *dev, char *out, size_t n)
{
	char path[512];
	DIR *d = opendir(dt_path("/sys/bus/usb/devices", path, sizeof path));
	struct dirent *e;
	const size_t dl = strlen(dev);

	out[0] = '\0';
	while (d && !out[0] && (e = readdir(d))) {
		char abs[300], p2[512];
		DIR *nd;
		struct dirent *ne;

		if (strncmp(e->d_name, dev, dl) || e->d_name[dl] != ':') continue;
		snprintf(abs, sizeof abs, "/sys/bus/usb/devices/%s/net", e->d_name);
		if (!(nd = opendir(dt_path(abs, p2, sizeof p2)))) continue;
		while ((ne = readdir(nd)))
			if (ne->d_name[0] != '.') {
				snprintf(out, n, "%s", ne->d_name);
				break;
			}
		closedir(nd);
	}
	if (d) closedir(d);
}

/* What is plugged into the port as a host: each USB device past the root
 * hubs, by its product's name (or its ids), and the interface it made:
 * "802.11ac WLAN Adapter (Wi-Fi, wlan0)". How many */
static int usb_devices(char *out, size_t n)
{
	char path[512];
	DIR *d = opendir(dt_path("/sys/bus/usb/devices", path, sizeof path));
	struct dirent *e;
	int k = 0;

	out[0] = '\0';
	while (d && (e = readdir(d))) {
		char abs[300], name[64], vid[16], pid[16], net[32];
		size_t at = strlen(out);

		if (e->d_name[0] == '.' || !strncmp(e->d_name, "usb", 3) || strchr(e->d_name, ':')) continue;
		snprintf(abs, sizeof abs, "/sys/bus/usb/devices/%s/product", e->d_name);
		if (!dt_read(abs, name, sizeof name)) {
			snprintf(abs, sizeof abs, "/sys/bus/usb/devices/%s/idVendor", e->d_name);
			if (!dt_read(abs, vid, sizeof vid)) continue;
			snprintf(abs, sizeof abs, "/sys/bus/usb/devices/%s/idProduct", e->d_name);
			if (!dt_read(abs, pid, sizeof pid)) pid[0] = '\0';
			snprintf(name, sizeof name, "%s:%s", vid, pid);
		}
		usb_net(e->d_name, net, sizeof net);
		if (net[0] && !strncmp(net, "wlan", 4))
			snprintf(out + at, n - at, "%s%s (Wi-Fi, %s)", k ? ", " : "", name, net);
		else if (net[0])
			snprintf(out + at, n - at, "%s%s (%s)", k ? ", " : "", name, net);
		else
			snprintf(out + at, n - at, "%s%s", k ? ", " : "", name);
		k++;
	}
	if (d) closedir(d);
	return k;
}

/* The supplicant's signal_poll ("RSSI=-56\nLINKSPEED=72\n...", lines a
 * font draws as a box between them) as words: "-56 dBm · 72 Mbps" */
static void signal_words(const char *poll, char *out, size_t n)
{
	const char *ls = strstr(poll, "LINKSPEED=");
	int dbm, at = 0;

	out[0] = '\0';
	if (status_rssi_dbm(poll, &dbm)) at = snprintf(out, n, "%d dBm", dbm);
	if (ls && (ls == poll || ls[-1] == '\n') && at >= 0 && (size_t)at < n)
		snprintf(out + at, n - (size_t)at, "%s%d Mbps", at ? " \xc2\xb7 " : "", atoi(ls + 10));
}

void dt_usb_port(char *out, size_t n, const char *peer)
{
	char role[24], udc[32], devs[160];
	const int nd = usb_devices(devs, sizeof devs);
	usb_power up;
	const bool told = plat_usb_power(&up) && up.known;
	/* What is on the cable, as the handheld knows it and File Transfer
	 * reads it (plat_usb_peer: the Pixel 2's power in and its PHY's
	 * charger detection, a held port's gadget, the Brick's link owner) */
	const usb_peer pe = plat_usb_peer();
	const bool has_role = class_first("/sys/class/usb_role", "role", role, sizeof role);
	const bool has_udc = class_first("/sys/class/udc", "state", udc, sizeof udc);
	bool host;

	/* A host: usbrole says so where it runs, else the role switch */
	if (told) host = up.host;
	else if (has_role) host = !strcmp(role, "host");
	else host = pe == USB_PEER_UNKNOWN && nd > 0;
	if (host) {
		snprintf(out, n, "Host \xc2\xb7 %s", nd ? devs : "Nothing Plugged In");
		return;
	}
	switch (pe) {
	case USB_PEER_COMPUTER:
		snprintf(out, n, "Gadget \xc2\xb7 A Computer%s%s", peer && *peer ? ", " : "", peer ? peer : "");
		return;
	case USB_PEER_CHARGER:
		snprintf(out, n, "Gadget \xc2\xb7 A Charger");
		return;
	case USB_PEER_NONE:
		/* nothing gives power: empty, or something that wants power from
		 * the port, which usbrole has the plug's question for */
		snprintf(out, n, told && usbpower_waits(&up) ? "Gadget \xc2\xb7 Something Waits for Power"
		                                              : "Nothing Plugged In");
		return;
	case USB_PEER_UNKNOWN:
		break;
	}
	/* No word from the handheld (a computer's shots): the controllers' */
	if (has_udc && !strcmp(udc, "configured"))
		snprintf(out, n, "Gadget \xc2\xb7 A Computer%s%s", peer && *peer ? ", " : "", peer ? peer : "");
	else if (has_udc && strcmp(udc, "not attached"))
		snprintf(out, n, "Gadget \xc2\xb7 A Computer, %s", udc);
	else if (has_udc) snprintf(out, n, "Gadget \xc2\xb7 Nothing Attached");
	else if (has_role) snprintf(out, n, "%s", role);
	else snprintf(out, n, "No USB Port Found");
}

/* The default route's gateway and its interface, "" for none: the line of
 * /proc/net/route with destination 0 and the gateway flag (RTF_GATEWAY), its
 * gateway in hex, the bytes in the network's order */
static void gateway_of(char *out, size_t n)
{
	char all[2048], *line, *save = NULL;

	out[0] = '\0';
	if (dt_read_all("/proc/net/route", all, sizeof all) < 0) return;
	for (line = strtok_r(all, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
		char ifc[32];
		unsigned dst, gw, flags;

		if (sscanf(line, "%31s %x %x %x", ifc, &dst, &gw, &flags) == 4 && dst == 0 && (flags & 2u)) {
			snprintf(out, n, "%u.%u.%u.%u \xc2\xb7 %s", gw & 255u, gw >> 8 & 255u, gw >> 16 & 255u,
			         gw >> 24 & 255u, ifc);
			return;
		}
	}
}

/* The name servers /etc/resolv.conf names, in its order, ", " between them;
 * "" for none */
static void dns_of(char *out, size_t n)
{
	char all[2048], *line, *save = NULL;
	size_t at = 0;

	out[0] = '\0';
	if (dt_read_all("/etc/resolv.conf", all, sizeof all) < 0) return;
	for (line = strtok_r(all, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
		char ns[64];

		if (sscanf(line, " nameserver %63s", ns) != 1 || at + strlen(ns) + 3 >= n) continue;
		at += (size_t)snprintf(out + at, n - at, "%s%s", at ? ", " : "", ns);
	}
}

static void read_all(unsigned now)
{
	int n = 0;

	/* The cable is a link only while usb0 has a carrier and the gadget a
	 * computer's session: its address stays on usb0 when the cable goes and
	 * when the port becomes a host for a Wi-Fi adapter, and is no link then
	 * (*2026-12-12, on a Pixel 2: usb0's address showed with the dongle in,
	 * and after it came out*) */
	{
		char carrier[8], own[48];
		/* a computer on the cable, as the handheld knows it (plat_usb_peer):
		 * on the Pixel 2 the gadget controller says "configured" and usb0
		 * keeps its carrier after the cable comes out, so neither alone
		 * says a computer is there (*2026-12-12: "A Computer" and both
		 * addresses with nothing plugged in*); where the handheld cannot
		 * tell (a computer's shots), the controllers alone */
		const usb_peer pe = plat_usb_peer();

		class_first("/sys/class/udc", "state", g_nw.gadget, sizeof g_nw.gadget);
		g_nw.computer = pe == USB_PEER_COMPUTER || (pe == USB_PEER_UNKNOWN && !strcmp(g_nw.gadget, "configured"));
		g_nw.linked = g_nw.computer && dt_read("/sys/class/net/usb0/carrier", carrier, sizeof carrier) &&
		              !strcmp(carrier, "1") && !strcmp(g_nw.gadget, "configured");
		if (!g_nw.linked || !sshlink_if_addr("usb0", g_nw.cable, sizeof g_nw.cable)) g_nw.cable[0] = '\0';
		if (!g_nw.linked || !cableid_if_peer("usb0", own, sizeof own, g_nw.peer, sizeof g_nw.peer))
			g_nw.peer[0] = '\0';
	}
	/* what the port is doing: a host and what is in it, or a gadget and its
	 * far end (dt_usb_port); the gadget controller's own word under it */
	dt_usb_port(g_nw.port, sizeof g_nw.port, g_nw.peer);
	if (plat_has_wifi() && (!g_nw.wifi_at || now - g_nw.wifi_at >= NW_WIFI_MS)) {
		char poll[256];

		g_nw.ws = wifi_status(g_nw.ssid, sizeof g_nw.ssid, g_nw.ip, sizeof g_nw.ip);
		g_nw.signal[0] = '\0';
		if (g_nw.ws == WIFI_CONNECTED && wifi_signal_poll(poll, sizeof poll)) signal_words(poll, g_nw.signal, sizeof g_nw.signal);
		g_nw.wifi_at = now ? now : 1;
	}
	if (!g_nw.route_at || now - g_nw.route_at >= NW_WIFI_MS) {
		gateway_of(g_nw.gw, sizeof g_nw.gw);
		dns_of(g_nw.dns, sizeof g_nw.dns);
		g_nw.route_at = now ? now : 1;
	}
	g_nw.way_out = net_internet(NULL);
#define ROW(label, ...) do { snprintf(g_nw.v[n], sizeof g_nw.v[n], __VA_ARGS__); \
		g_nw.rows[n] = (dt_row){ (label), g_nw.v[n], false }; n++; } while (0)
	ROW("USB Port", "%s", g_nw.port);
	/* the gadget controller's own word, while a computer is there to give
	 * it meaning */
	if (g_nw.gadget[0] && g_nw.computer) ROW("Gadget State", "%s", g_nw.gadget);
	ROW("Cable Address", "%s", g_nw.cable[0] ? g_nw.cable : "Not Connected");
	if (g_nw.peer[0]) ROW("Computer", "%s", g_nw.peer);
	ROW("zyperos.local", "%s", mdns_ready() ? (mdns_name()[0] ? mdns_name() : "Answers") : "Not Answering");
	ROW("SSH", "%s", sshlink_on() ? "Listening" : "Off");
	if (sshlink_on()) ROW("SSH Sessions", "%d", sshlink_sessions());
	ROW("Gateway", "%s", g_nw.gw[0] ? g_nw.gw : "None");
	ROW("DNS", "%s", g_nw.dns[0] ? g_nw.dns : "None");
	ROW("A Way Out", "%s", g_nw.way_out ? "Yes" : "No Route");
	if (checking()) ROW("Internet", "Checking\xe2\x80\xa6");
	else if (g_nw.ran && SDL_AtomicGet(&g_nw.ms) < 0) ROW("Internet", "No Answer");
	else if (g_nw.ran) ROW("Internet", "zyperos.com \xc2\xb7 %d ms", SDL_AtomicGet(&g_nw.ms));
	else ROW("Internet", "A Checks");
#undef ROW
	g_nw.nrows = n;
}

/* A tile of the readout: its name over two lines */
static void tile(app *a, int x, int y, int w, const char *name, const char *l1, const char *l2)
{
	const ds_theme *t = theme();
	const int h = 3 * ui_font_line(UI_F_META) + 4 * DS_GRID;

	const int room = w - 2 * DT_ROW_IN;

	/* each line in the tile's own room: one longer slides in it (dt_text),
	 * never past the tile's edge */
	ui_round_rect(a->r, &(SDL_Rect){ x, y, w, h }, DS_RADIUS_CARD, dt_col(t->raised));
	dt_line_room(a, x + DT_ROW_IN, y + DS_GRID, name, t->text, -1, room);
	dt_line_room(a, x + DT_ROW_IN, y + DS_GRID + ui_font_line(UI_F_META) + DS_GRID / 2, l1, t->text_soft, -1, room);
	dt_line_room(a, x + DT_ROW_IN, y + DS_GRID + 2 * ui_font_line(UI_F_META) + DS_GRID, l2, t->text_dim, -1, room);
}

static void body(app *a, const SDL_Rect *r)
{
	SDL_Rect ro, rw;
	const int th = 3 * ui_font_line(UI_F_META) + 4 * DS_GRID;
	char l1[96], l2[96];

	dt_split(r, DT_READOUT_W, th + 2 * DS_GRID, &ro, &rw);
	{
		const bool wide = dt_wide(r);
		const int tw = wide ? ro.w : (ro.w - 3 * DS_GRID) / 2;

		/* a link: its address and the computer's; none: in plain words,
		 * and why where the port is a host for something else */
		if (g_nw.linked) {
			snprintf(l1, sizeof l1, "%s", g_nw.cable[0] ? g_nw.cable : "Connected, no address");
			snprintf(l2, sizeof l2, "%s", g_nw.peer[0] ? g_nw.peer : "A computer");
		} else if (!strncmp(g_nw.port, "Host", 4)) {
			snprintf(l1, sizeof l1, "Not in use");
			snprintf(l2, sizeof l2, "The port is a host");
		} else if (g_nw.computer) {
			snprintf(l1, sizeof l1, "Not connected");
			snprintf(l2, sizeof l2, "A computer, no link yet");
		} else {
			snprintf(l1, sizeof l1, "Not connected");
			snprintf(l2, sizeof l2, "Nothing plugged in");
		}
		tile(a, ro.x, ro.y, tw, "Cable \xc2\xb7 usb0", l1, l2);
		if (!plat_has_wifi()) {
			snprintf(l1, sizeof l1, "No radio here");
			l2[0] = '\0';
		} else if (g_nw.ws == WIFI_CONNECTED) {
			snprintf(l1, sizeof l1, "%s%s%s", g_nw.ssid, g_nw.signal[0] ? " \xc2\xb7 " : "", g_nw.signal);
			snprintf(l2, sizeof l2, "%s", g_nw.ip);
		} else {
			snprintf(l1, sizeof l1, "%s", g_nw.ws == WIFI_OFF ? "Off" : g_nw.ws == WIFI_IDLE ? "Not connected" : "Connecting");
			l2[0] = '\0';
		}
		if (wide) tile(a, ro.x, ro.y + th + 2 * DS_GRID, tw, "Wi-Fi", l1, l2);
		else tile(a, ro.x + tw + 3 * DS_GRID, ro.y, tw, "Wi-Fi", l1, l2);
	}
	g_nw.top = dt_list(a, &rw, g_nw.rows, g_nw.nrows, g_nw.sel, g_nw.top);
	dt_foot(a, r, (key_hint[]){ { "A", "Check Internet" }, { "Y", "Snapshot" }, { "L1/R1", "Page" },
	                            { "B", "Back" } }, 4);
}

static void enter(void)
{
	g_nw.sel = g_nw.top = 0;
	g_nw.wifi_at = 0;
	g_nw.route_at = 0;
	read_all(plat_now_ms());
	g_nw.read_at = plat_now_ms();
}

static void leave(void)
{
	/* a fetch under way ends by its own timeout; nobody waits for it */
	if (g_nw.th && SDL_AtomicGet(&g_nw.done)) {
		SDL_WaitThread(g_nw.th, NULL);
		g_nw.th = NULL;
	}
}

static void keys(app *a)
{
	if (g_nw.nrows && in_repeat(&a->in, IN_UP)) g_nw.sel = list_step_heard(a, IN_UP, g_nw.nrows, g_nw.sel);
	if (g_nw.nrows && in_repeat(&a->in, IN_DOWN)) g_nw.sel = list_step_heard(a, IN_DOWN, g_nw.nrows, g_nw.sel);
	if (!a->in.pressed[IN_ACCEPT]) return;
	if (checking()) {
		uisound_play(DS_SOUND_DENY);
		return;
	}
	if (g_nw.th) SDL_WaitThread(g_nw.th, NULL);
	SDL_AtomicSet(&g_nw.done, 0);
	g_nw.ran = true;
	if (!(g_nw.th = SDL_CreateThread(check, "devtools-net", NULL))) {
		SDL_AtomicSet(&g_nw.ms, -1);
		SDL_AtomicSet(&g_nw.done, 1);
	}
	uisound_play(DS_SOUND_ACCEPT);
}

static bool back(app *a) { (void)a; return false; }

static void snap(FILE *f)
{
	int i;

	fprintf(f, "Wi-Fi: %s %s %s %s\n", plat_has_wifi() ? (g_nw.ws == WIFI_CONNECTED ? "connected" : "not connected")
	                                                   : "no radio", g_nw.ssid, g_nw.ip, g_nw.signal);
	for (i = 0; i < g_nw.nrows; i++) fprintf(f, "%s: %s\n", g_nw.rows[i].l, g_nw.rows[i].v);
}

static void line(char *out, size_t n)
{
	char addr[48];

	if (sshlink_if_addr("usb0", addr, sizeof addr)) snprintf(out, n, "usb0 %s", addr);
	else snprintf(out, n, "%s", net_internet(NULL) ? "Online" : "Offline");
}

static unsigned tick(unsigned now)
{
	unsigned key = 0;
	int i;

	if (now - g_nw.read_at >= DS_MS_DEV_READ || (g_nw.th && SDL_AtomicGet(&g_nw.done) && g_nw.read_at < now)) {
		read_all(now);
		g_nw.read_at = now;
	}
	redraw_at(checking() ? now + 100 : g_nw.read_at + DS_MS_DEV_READ);
	for (i = 0; i < g_nw.nrows; i++) key = key * 33u + (unsigned)strlen(g_nw.v[i]) + (unsigned)g_nw.v[i][0];
	return key + (unsigned)g_nw.sel * 7u;
}

static bool no_run(void) { return false; }

static bool shot(app *a, const char *what)
{
	if (strcmp(what, "network")) return false;
	enter();
	dt_page_draw(a);
	return true;
}

const dt_page_ops devtools_network_ops = {
	.enter = enter, .leave = leave, .keys = keys, .back = back, .body = body, .snap = snap,
	.line = line, .tick = tick, .wants_run = no_run, .run = NULL, .shot = shot,
};
