/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef ZYPEROS_SYNCD_H
#define ZYPEROS_SYNCD_H

/* Sync (DESIGN.md 11.83): saves, states and the chosen settings kept the
 * same on a player's handhelds, phone and computer, on Syncthing
 * (package/syncthing in plastron), behind ZyperOS's own screens
 * (src/sync_screen.h). Off until the player turns it on: a card that never
 * opens MENU > Connections > Sync changes nothing and starts nothing.
 *
 * The engine. Syncthing runs as the launcher's child while Sync is on and
 * the handheld is on the home with a network (src/syncrule.h), its
 * configuration, keys and database in .userdata/<handheld>/sync (each
 * handheld its own device), its web page and REST API on 127.0.0.1 alone
 * with a key made here (src/stapi.h); its log in logs/syncthing.log. It is
 * the first thing the kernel takes back if a game needs the memory
 * (oom_score_adj 1000): it is started again on the home.
 *
 *   a game starts   the newer save of it from another device first, while
 *                   the loading picture says so (B plays without it); two
 *                   saves of it met, the player picks (src/syncconfl.h);
 *                   then the process is stopped (SIGSTOP): no CPU at all
 *                   while the game runs, so no frame is ever lost to it
 *   a game ends     the process goes on (SIGCONT), Favorites, Play Time and
 *                   the settings written out (src/synclists.h,
 *                   src/syncgroups.h), and the game's folders scanned at
 *                   once, so its save leaves as it ends
 *   on the home     Syncthing works as files change and devices appear;
 *                   the launcher reads its events a second apart for the
 *                   top bar's mark and MENU's row (src/syncrule.h)
 *
 * Syncthing's defaults stay for the rest: global discovery, relays and NAT
 * traversal on, so two devices paired once find each other from any
 * network, always over TLS from end to end; usage and crash reports off;
 * every folder versioned (Staggered, 30 days).
 *
 * Pairing two handhelds (my pick: Compare a Code): the handhelds with Sync
 * on hear each other on the Wi-Fi by a datagram of the launchers' own
 * (SYNCD_BEACON_PORT: who is here, with its device ID and its name, which
 * Syncthing's own local discovery does not carry). One adds the other's
 * device; the other's Syncthing sees it ask (its pending devices, the ID
 * proved by TLS) and its launcher asks the player, both showing the six
 * digits of src/syncpair.h; A on each shares the folders both ways. A phone
 * or a computer: the devices running Syncthing this one finds, by name and
 * the first seven of their ID (Syncthing's local discovery heard them, or
 * they ask to connect already), less the handhelds; the one picked is added
 * and the folders are shared with it, and the player accepts this handheld
 * on its Syncthing page, by this one's name and ID.
 *
 * Nothing here waits on Syncthing on the launcher's thread. Every REST
 * request, Syncthing's stop and the card's work that comes with them run on
 * a thread of Sync's own; the calls below only read what it last found, or
 * leave it a job and return at once. A job the player waits on (a device
 * added or taken out) has a number: the screens show their loading state
 * until syncd_job_now says it is done. Its folders go to Syncthing as one
 * change of its config, however many there are: Syncthing saves its whole
 * config to the card at every change asked. */

#include <stdbool.h>
#include <stddef.h>

#include "config.h"
#include "syncconfl.h"
#include "syncpair.h"
#include "syncgroups.h"
#include "syncrule.h"

#define SYNCD_PORT        8384     /* Syncthing's GUI port, on 127.0.0.1 only */
#define SYNCD_BEACON_PORT 56398    /* the launchers' word to each other, beside the Link Cable's */
#define SYNCD_DEVICES     16
#define SYNCD_NEAR        8
#define SYNCD_NAME        64
#define SYNCD_ID          64

/* The launcher's facts at a pass (src/syncrule.h's sync_facts, the game's
 * own flag kept here) */
typedef struct {
	bool radio, network, charging, hot;
	int battery;
} syncd_facts;

/* At the start: this handheld's name ("Pixel 2 7F2A", the Link Cable's),
 * whether the image has Syncthing, and the card's systems (their Roms
 * folders' names, whose save folders Sync may make, and their cores,
 * "mgba, gpsp", which the states' folder lists) */
void syncd_init(const char *name, bool engine, const char *const *systems, const char *const *cores, int nsys);

/* Every pass out of a game (tick_theme's): the engine started, continued
 * or stopped as the facts say; its events read a second apart; the
 * pairing's datagrams. True when what the row or the mark say changed
 * (a redraw). */
bool syncd_tick(const syncd_facts *f, unsigned now_ms);

/* This handheld's model, its device id ("pixel2"): the cores' options and
 * the cores picked sync only between handhelds of one model
 * (src/syncgroups.h) */
void syncd_set_model(const char *model);

/* MENU's switch: on starts it (at the next pass), off stops the process
 * (its config and the card's files stay); either returns at once */
bool syncd_on(void);
void syncd_set_on(bool on);
/* On, and Syncthing started but not answering yet: the screens say
 * Starting; failed, it ended or refused before it answered */
bool syncd_starting(void);
bool syncd_failed(void);
/* Whether the image has the engine: the row is there only then */
bool syncd_engine(void);
sync_run syncd_run(void);

/* What Syncs' switches (src/syncgroups.h): the folders shared follow */
unsigned syncd_groups(void);
void syncd_set_group(sync_group g, bool on);

/* The row's words and the top bar's mark */
void syncd_value(char *out, size_t n);
sync_mark syncd_mark(int *pct);

/* ---- the devices --------------------------------------------------------- */

typedef struct {
	char id[SYNCD_ID];
	char name[SYNCD_NAME];
	char via[SYNCD_NAME];   /* the computer that introduced it, by name; "" for one paired here */
	bool connected;
	long long seen;         /* unix time this one last saw it connected, 0 never */
	/* Connected, as Syncthing last said: whether it said, the files that
	 * still go to it and the ones that still come here */
	bool known;
	int to_send, to_get;
} syncd_device;

int  syncd_devices(syncd_device *out, int max);
/* A page that shows the devices is open: read every pass, not only as
 * they change */
void syncd_watch(bool on);

/* A job the player waits on, 0 for none. Done means Syncthing has it and
 * the folders follow: a device added and the folders shared with it, or
 * taken out and the folders no longer shared. */
typedef unsigned syncd_job;
typedef enum { SYNCD_JOB_RUNNING, SYNCD_JOB_DONE, SYNCD_JOB_FAILED } syncd_job_state;
syncd_job_state syncd_job_now(syncd_job j);

/* The newest job put, a scan too (a game's end puts its folders' scans),
 * 0 for none: done once Sync's thread has run it, and every one before it */
syncd_job syncd_job_last(void);

/* Stop syncing with one: out of Syncthing's devices; the files stay */
syncd_job syncd_device_remove(const char *id);

/* Syncthing looking at a folder for changes now */
bool syncd_scanning(void);
/* A folder Syncthing will not sync, as it says (its error state): the card
 * too full for it (how many MB it found free, -1 not known, and how many
 * Sync keeps free, SYNCFOLDERS_MIN_FREE_MB), or another error (its log says
 * which). The row says so, never Not Synced Yet. */
typedef enum { SYNCD_TROUBLE_NONE, SYNCD_TROUBLE_SPACE, SYNCD_TROUBLE_FOLDER } syncd_trouble_kind;
syncd_trouble_kind syncd_trouble(long *free_mb, long *need_mb);
const char *syncd_self_name(void);
const char *syncd_self_id(void);

/* ---- pairing a handheld --------------------------------------------------- */

typedef enum {
	SYNCD_PAIR_NONE,
	SYNCD_PAIR_ASKED,      /* this one picked the other; the code is shown here */
	SYNCD_PAIR_WAITING,    /* A here; waiting for the other's */
	SYNCD_PAIR_DONE,       /* both said yes */
	SYNCD_PAIR_REFUSED     /* the other said no, or this one did */
} syncd_pair_state;

/* The handhelds with Sync on that answered on this Wi-Fi (a datagram is
 * sent asking as this is called, at most a second apart) */
int  syncd_near(syncd_device *out, int max);
/* Pick one of them: its device added, its launcher told */
bool syncd_pair_pick(const char *id);
/* A on the code's page here; B anywhere (no) */
void syncd_pair_yes(void);
void syncd_pair_no(void);
syncd_pair_state syncd_pair_now(char *name, size_t nn, char *code, size_t cn);
/* Another handheld asks this one (its Syncthing saw it, and its launcher
 * said so): its name and the code; false for none */
bool syncd_incoming(char *name, size_t nn, char *code, size_t cn);

/* ---- a phone or a computer ----------------------------------------------- */

#define SYNCD_FOUND 12

/* A device running Syncthing this one found: heard on the Wi-Fi (Syncthing's
 * local discovery), or asking to connect already (Syncthing's pending
 * devices, which carry its name). Never a handheld with Sync on (Add a
 * Handheld finds those), this one, or one Syncthing has already. */
typedef struct {
	char id[SYNCD_ID];
	char name[SYNCD_NAME];             /* its own, once it asked; "" when only heard */
	char addr[48];                     /* where it was heard; "" for none */
	char short_id[SYNCPAIR_SHORT_MAX]; /* its ID's first seven, as Syncthing's page starts it */
	bool asks;                         /* asking to connect already */
} syncd_found;

/* Add a Phone or Computer is open: what is found is read every pass */
void syncd_look(bool on);
/* The ones found, in the order first found, so a row stays where it was */
int  syncd_found_list(syncd_found *out, int max);
/* The player picked one: added to Syncthing, and nothing more (no folder,
 * no introducer): a device on the Wi-Fi can tell any name, a computer's
 * too. One that asks already is accepted so. */
syncd_job syncd_hub_pick(const syncd_found *d);
/* The one picked since */
typedef enum {
	SYNCD_HUB_WAITING,     /* not connected yet: the player adds this handheld there */
	SYNCD_HUB_CONNECTED,   /* connected: its ID for the player to check here (A) */
	SYNCD_HUB_SHARING,     /* confirmed: trusted, the folders offered to it */
	SYNCD_HUB_LINKED       /* it shares a folder back */
} syncd_hub_kind;
/* Its state, its name once Syncthing has it, and its ID */
syncd_hub_kind syncd_hub_state(char *name, size_t n, char *id, size_t in);
/* A on its ID, connected: trusted, the folders shared with it, and it the
 * handhelds' introducer, as after Pair From Away */
syncd_job syncd_hub_confirm(void);
/* The page left: one not linked is no longer trusted and taken out again;
 * a linked one stays, no longer watched */
void syncd_hub_stop(void);

/* ---- pairing from away (a computer or a phone on another network) ------- *
 * Pair From Away shows this handheld's device ID as a QR code (and as text
 * behind X): the player adds it in Syncthing there (Add Remote Device), and
 * once that device reaches this one, over global discovery or a relay, it
 * is a pending device here and the page asks. Accepted, it is added as the
 * handhelds' introducer, as a computer found on the Wi-Fi is. */
bool syncd_away_pending(char *id, size_t in, char *name, size_t nn);
syncd_job syncd_away_accept(const char *id, const char *name);
void syncd_away_dismiss(const char *id);
/* Syncthing up and answering: the pages that add a device need it */
bool syncd_ready(void);
/* Its process, 0 for none (tools/syncd-check.c reads its state) */
long syncd_engine_pid(void);

/* ---- a game's edges ------------------------------------------------------- */

/* A game of a system whose Roms folder is `folder`: the folder its battery
 * save is in. <card>/Saves/<folder> where its .srm is there already (a
 * game with no .srm anywhere: its .rtc), or Sync syncs saves (the folder
 * made, its save copied in from Saves/ the first time, its .rtc with it:
 * src/syncsaves.h); else <card>/Saves, as always. A cartridge's clock
 * (.rtc) alone never decides it while the game has a save. */
void syncd_save_dir(const char *folder, const char *stem, char *out, size_t n);

/* Before the start: is a newer copy of the game's save or state on its way
 * from a device this one reaches? 1 yes (its name, and how far, 0 to 100,
 * -1 not known), 2 a device just connected has not given its word on the
 * game's folders yet (its name: a newer save may be there), 3 one of the
 * BIOS files the game's system takes (`bios`, names in Bios/ with commas,
 * "" none) is on its way (its name), 0 nothing to wait for, -1 asked and
 * not answered yet (Sync's
 * thread asks Syncthing, again a quarter of a second apart while the start
 * waits). The start says it is done with syncd_fetch_done. */
int  syncd_fetching(const char *folder, const char *stem, const char *state_base, const char *bios, char *from,
                    size_t fn, int *pct);
void syncd_fetch_done(void);
/* Two versions of the game met: its battery save, its auto state, or both,
 * changed on two devices that could not reach each other, so Syncthing
 * kept the other one as a conflict copy. Both, newer first: the files as
 * they are here, and the other device's copies, each with where it was
 * made (the device's name) and how long that device played the game. The
 * pick takes the save AND the auto state (and its picture) of that device
 * together, so Continue goes on from where it was played; the others go to
 * the older copies (.stversions), and no conflict copy stays in a shared
 * folder. `state_base` is the auto state's name less ".auto.state". */
typedef struct {
	syncconfl_file f;               /* its newest file: when, and who made it */
	char save[SYNCCONFL_NAME];      /* its battery save in the system's folder ("" none) */
	char state[SYNCCONFL_NAME];     /* its auto state in the states' folder ("" none) */
	char where[SYNCD_NAME];
	long played_s;
} syncd_conflict;
bool syncd_conflict_find(const char *folder, const char *stem, const char *state_base, const char *tag,
                         const char *file, syncd_conflict out[2]);
bool syncd_conflict_pick(const char *folder, const char *stem, const char *state_base, const syncd_conflict *pick);

/* Who last changed a game's auto state (`rel`, its path in the states'
 * folder), as Syncthing's database says (src/dsbios.h says why a start
 * wants to know): 1 another device, its name into `name`; 0 this one, not
 * known, or Sync not running; -1 asked and not answered yet (Sync's thread
 * asks Syncthing; ask again) */
int  syncd_state_by(const char *rel, char *name, size_t n);

/* What Syncs' BIOS group judges Bios/'s files by: the firmware lines
 * (systems_cfg's), copied; given once, after syncd_init */
void syncd_bios_sizes(const cfg_firmware *fw, int n);
/* The card's files may have changed (the library read again: after File
 * Transfer, a USB drive, a card back from a computer): Sync's thread looks
 * at Bios/ again before Syncthing scans it (src/syncbios.h) */
void syncd_bios_look(void);

/* The game runs: the process stopped. Ends: it goes on, and the game's
 * files are scanned at once (`folder` its system's, `state_base` its states'
 * names' start) */
void syncd_game_begin(void);
void syncd_game_end(const char *folder);
/* The shelf's own pass: a game that ended by a way that did not say so
 * (it never started) ended */
void syncd_game_over(void);

/* Power off: Sync's thread ended, then Syncthing told to stop and waited
 * for, so its database is whole (the one wait on the launcher's thread,
 * as the handheld goes off) */
void syncd_quit(void);

/* What the last merge brought from the others, a group a bit, taken once:
 * the launcher reloads what it shows (src/sync_screen.c) */
unsigned syncd_changed_take(void);

/* A shot's made-up state (--sync KIND, src/sync_screen.h's sync_shot):
 * nothing started and nothing asked, three devices, two handhelds near, two
 * computers heard, and the pairing, the row's words as KIND says */
void syncd_shot(const char *kind);

#endif
