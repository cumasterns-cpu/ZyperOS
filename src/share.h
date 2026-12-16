/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef ZYPEROS_SHARE_H
#define ZYPEROS_SHARE_H

/* Share Games: games, with their covers and videos, copied from one ZyperOS
 * handheld to another (DESIGN.md 11.84). This is the engine of both ends; the
 * screens are src/share_screen.c's.
 *
 *   finding     the launchers' own datagram on SHARE_PORT, beside Sync's and
 *               the Link Cable's: the sender asks who is there (WHO) and each
 *               handheld that listens answers with its name (HERE). One
 *               listens while its home shows on a network (my pick: Asks on
 *               its home), never in a game; on its own network while
 *               Receive is open (my pick: Receive makes it).
 *   the offer   the sender names an offer (OFFER), the other one opens File
 *               Transfer's server for it alone (src/hare.h's share mode) and
 *               says where (OPEN), and the sender posts its list there: each
 *               game, its files by File Transfer's roots, sizes and times,
 *               and the BIOS files its system reads. The other one checks
 *               each against its card: a game whose files are there at
 *               those sizes is summed on both ends (CRC-32, zlib's), the
 *               same sums are "Already here", others "Another copy here"
 *               and stay as they are (my pick: Keep the one there); the
 *               rest is new, in the order sent while the card's room holds
 *               (HARE_RESERVE kept free), the rest "No room". Then its
 *               player says Take Them or Not Now.
 *   the files   taken, the sender signs in with a token made for this share
 *               and sends each file the other one took as the File Transfer
 *               page sends an upload, to the path the other one chose: what
 *               it keeps first (GET /api/upload), then the rest (PUT
 *               /api/file from that byte). A connection that breaks keeps
 *               the part there; the sender asks again every two seconds and
 *               goes on from the byte kept, for as long as the page would
 *               (HARE_PAUSE_MS). Nothing it did not take is accepted there,
 *               at any path or size.
 *
 * The receiving end runs on the launcher's own thread (share_tick, and
 * hare_poll for its server), its sums on a thread of their own; the sending
 * end on a thread of its own, its screens reading a snapshot (share_send_now).
 * No SDL: tools/share-serve.c and tools/share-send.c run each end over a
 * scratch card for tools/share-check.py. */

#include <stdbool.h>
#include <stddef.h>

#include "sendplan.h"

#define SHARE_PORT        56397   /* beside Sync's 56398 and the Link Cable's 56399 */
#define SHARE_NAME_MAX    24      /* LINK_NAME_MAX */
#define SHARE_NEAR        6
#define SHARE_GAMES       48      /* games in one offer */
#define SHARE_FILES       1024    /* files in one offer, BIOS files with them */
#define SHARE_TITLE_MAX   96
#define SHARE_SEEN_MS     3000u   /* a handheld not heard this long is gone */
#define SHARE_HELD_MS     6000u   /* no byte this long while files move: the other one is out of reach (LINK_LOST_MS) */
#define SHARE_ASK_EVERY_MS 2000u  /* a sender that lost the other one asks this often (the page's RESUME.ask) */

/* ---- who is near --------------------------------------------------------- */

typedef struct {
	char name[SHARE_NAME_MAX];
	char addr[16];
	unsigned seen;
} share_near;

/* ---- a game in an offer, as each end sees it ------------------------------- */

typedef enum {
	SG_NEW,        /* not on the other card: it goes */
	SG_CHECKING,   /* there at the same sizes: its sums are being compared */
	SG_SAME,       /* there, the same bytes: Already here */
	SG_OTHER,      /* there in another copy: it stays as it is */
	SG_NO_ROOM,    /* new, past the room the other card has */
	SG_BIOS,       /* a BIOS file the other card lacks, for a game that goes */
} share_game_kind;

typedef enum {
	SF_WAIT, SF_MOVING, SF_IN, SF_SKIPPED, SF_LEFT
} share_file_state;

typedef struct {
	char title[SHARE_TITLE_MAX];   /* the shelf's name, or the BIOS file's */
	char folder[64];               /* its Roms folder (a BIOS file: the system's it is for) */
	share_game_kind kind;
	unsigned long long bytes;      /* its files' sizes */
	unsigned long long done;       /* of them, on the other card */
	share_file_state state;
} share_row;

/* ---- the receiving end --------------------------------------------------- */

typedef enum {
	SR_OFF,        /* not listening */
	SR_LISTENING,  /* answering WHO, waiting for an offer */
	SR_OPENING,    /* an offer named: its list on its way */
	SR_ASKING,     /* its list in: the player's yes or no */
	SR_MOVING,     /* taken: files coming */
	SR_HELD,       /* taken, no byte for SHARE_HELD_MS: the other one out of reach */
	SR_DONE,       /* every file it took in (or the sender stopped) */
	SR_REFUSED,    /* Not Now: said to the sender */
} share_recv_stage;

/* Where the receiving card's folders are, and its server's files: the
 * launcher's P_ROMS, P_CARD, the shared folder and res/web, as hare_start
 * takes them. `dest` names where a system's games go on the card the
 * player picked (0 the System Card, 1 the Second Card): the File Transfer
 * page path of that system's folder there ("roms/Game Boy Advance",
 * "card2/roms/gba"); NULL is the System Card's "roms/<folder>" alone.
 * `free` the room on that card, in bytes; NULL asks statvfs of P_ROMS. */
typedef struct {
	const char *roms, *card, *shared, *web;
	bool (*dest)(const char *folder, int card, char *out, size_t n);
	bool (*free)(int card, unsigned long long *bytes);
	/* A game whose every file is in, by its folder and launch path there
	 * (the page path's tail): for its shelf */
	void (*landed)(const char *folder, const char *page_dir, const char *file);
} share_recv_cfg;

void share_recv_init(const share_recv_cfg *cfg);
/* Listen or not: on while the home shows on a network (the launcher's
 * pass says so each time), off in a game and while File Transfer has its
 * server. `self` is this handheld's name (link_self_name). Off while an
 * offer is asked or its files move does nothing: those go on. */
void share_recv_listen(bool on, const char *self);
/* One pass: datagrams read, the offer's list parsed, sums compared, the
 * stage moved on. The launcher polls hare (hare_poll) as File Transfer does
 * while share_recv_serving() says so. */
void share_recv_tick(unsigned now_ms);
bool share_recv_serving(void);
share_recv_stage share_recv_stage_now(void);
/* The offer as the player sees it: who sends, the rows (games, then BIOS
 * files), what it takes and the card's room. Rows `max` at most; the count. */
int  share_recv_rows(char *from, size_t fn, share_row *rows, int max,
                     unsigned long long *take, unsigned long long *free);
/* Two cards (the Card row, my pick): which one it goes to, 0 or 1, from the
 * room each has, and the player's pick */
void share_recv_card(int card);
int  share_recv_card_now(void);
/* The player's answer: Take Them (false when nothing would go), Not Now */
bool share_recv_take(void);
void share_recv_no(void);
/* Stop: the share's server closed, its parts deleted (Cancel Now), or the
 * page left after the end */
void share_recv_close(void);

/* ---- the sending end ------------------------------------------------------- */

typedef enum {
	SS_IDLE,
	SS_LOOKING,    /* Send To: asking who is there */
	SS_OFFERING,   /* the offer named, its list sent */
	SS_ASKING,     /* the other one's player has it */
	SS_MOVING,     /* taken: files going */
	SS_HELD,       /* the other one out of reach: asking again */
	SS_DONE,       /* every file taken is in */
	SS_STOPPED,    /* Stop After This Game, or Cancel Now: the rest stayed */
	SS_REFUSED,    /* the other one said Not Now */
	SS_FAILED,     /* the other one never answered, or gave up on it */
} share_send_stage;

typedef struct {
	share_send_stage stage;
	char to[SHARE_NAME_MAX];
	int  nrows;
	share_row rows[SHARE_GAMES + 8];
	int  cur;                       /* the row moving, -1 none */
	unsigned long long total, done; /* the bytes of the rows that go, and of them in */
	unsigned rate;                  /* bytes a second, the last few seconds */
} share_send_view;

/* Send To: while on, ask who is there every second (WHO, broadcast and to
 * `also`, an address or NULL: the other one's own network's, 10.42.1.1) */
void share_look(bool on, const char *self, const char *also);
int  share_near_list(share_near *out, int max);
/* One game to send: its title and key, and its files (sp_list_make's) */
typedef struct {
	const char *title, *folder, *tag, *file;
	const sp_list *files;
} share_game;
/* The BIOS files a game's system reads, found in this card's Bios/: their
 * names under it, for systems.cfg's disc BIOS (folder: the system's) */
typedef struct {
	const char *rel, *abs, *folder;
} share_bios;
/* Send `games` to the handheld at `addr`; false when one is on its way. */
bool share_send(const char *self, const char *to_name, const char *addr, const share_game *games, int ngames,
                const share_bios *bios, int nbios);
void share_send_now(share_send_view *out);
/* Stop After This Game, or Cancel Now (its part deleted there) */
void share_send_stop(bool now);
/* The send is over and seen: back to idle */
void share_send_forget(void);

#endif
