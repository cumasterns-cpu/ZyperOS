/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * What the side lights show, as pure functions: no files, no clock of its
 * own, so check.c runs every rule on the host. gauge.c reads the battery, the
 * setting and the launcher's lines, and shows what lights_frame says.
 *
 * Bits: bit 0 is battery0 (the bottom light's red), bit 1 battery1 (its
 * green), bits 2 to 4 the three green lights above it, bottom to top.
 */
#ifndef GAUGE_LIGHTS_H
#define GAUGE_LIGHTS_H

#define L_RED    (1 << 0)
#define L_GREEN  (1 << 1)
#define L_ALL    (L_GREEN | (L_GREEN << 1) | (L_GREEN << 2) | (L_GREEN << 3))

#define LOW          10     /* under this, off the cable, the red flash */
#define VERY_LOW     5      /* under this, the red flash comes twice as often */
#define IDLE_MS      30000  /* nothing moving: look at the battery this often */
#define PREVIEW_HOLD_MS 2500  /* a preview stays this long past its last line */
#define MOVE_HOLD_MS 1500   /* files moving: the wave stays this long after the
                             * last "move" line, so a sender may look once a
                             * second and the wave never stops between */

/* MENU > Side Lights: which parts show. The setting file holds one of the
 * four words older gauges know first (auto, charging, low, off: the bar and
 * the red flash), then a word for each new part, "level" to show it or
 * "-level" not to; a part the file does not name is on after "auto" and off
 * after the other three. So an older gauge reads the battery parts right, and
 * a card that never had the file, or still has today's bare "auto", gets
 * every part. Battery Level is the one part off whatever the first word: it
 * shows only once the file says "battery" (from my test of 1.0.6,
 * 2026-11-17), so a card that never turned it on sees what it saw before. */
struct lights_cfg {
	int bar;     /* the charging bar, on the cable */
	int low;     /* the red flash, under LOW off the cable */
	int level;   /* the volume or brightness while it changes */
	int done;    /* files and covers: the wave while files move to or from
	              * the card, a climb when files or covers finish */
	int cheer;   /* a sparkle when an achievement unlocks */
	int battery; /* the level all the time, still, as L2+R2 shows it, under
	              * everything else: off the cable, and on it with the bar
	              * off */

	/* RGB lights (a frame board, below): MENU > LED Lights' Color, Effect,
	 * Brightness and zones. The lights at rest, when nothing else shows:
	 * `rest` REST_OFF as it ships (dark, as before), REST_STEADY or
	 * REST_BREATHE ("rest=steady", "rest=breathe"); `rgb` their colour,
	 * 0xRRGGBB ("rgb=RRGGBB": the launcher works the theme's accent out,
	 * as the gauge cannot); `glow` how bright every light is, the four's
	 * and the rest colour alike, GLOW_MEDIUM as it ships ("glow=low",
	 * "glow=high"); `unlit` the zones the rest colour leaves dark, their
	 * words as the board's FRAME_ZONES names them ("unlit=left,right").
	 * An older gauge leaves these words alone. */
	int rest;
	unsigned rgb;
	int glow;
	char unlit[64];
};

enum { REST_OFF, REST_STEADY, REST_BREATHE };
enum { GLOW_LOW, GLOW_MEDIUM, GLOW_HIGH, GLOW_LEVELS };
#define BREATHE_MS      4000   /* one breath, dim to bright and back */
#define BREATHE_STEP_MS 100    /* a step of it */

/* The patterns that come and go (lights_frame shows the newest) */
enum { LE_NONE, LE_LEVEL, LE_DONE, LE_CHEER };

/* The way files move, for the wave */
enum { MV_IN, MV_OUT };

/* MENU > Side Lights' previews: the part under the cursor; PV_REST the
 * look at rest (Color, Effect, Brightness and the zones' rows) */
enum { PV_NONE, PV_BAR, PV_LOW, PV_LEVEL, PV_DONE, PV_CHEER, PV_BATTERY, PV_REST };

struct lights_state {
	/* The battery, as gauge.c last read it */
	int  pct;
	int  plugged;
	int  held;        /* on the cable, the charger holding it at its limit */
	long bar_at;      /* when the cable came or went: the bar starts again */
	long low_at;      /* when it fell under LOW or VERY_LOW: the flash's phase */
	int  known;       /* read at least once */

	/* The launcher's: the newest pattern */
	int  ev;
	long ev_at;       /* when the pattern began */
	long ev_last;     /* LE_LEVEL: the last change, which it holds after */
	int  ev_val, ev_max, ev_vol;

	/* Files moving to and from the card ("move IN OUT"): a layer of its
	 * own, under the patterns above, for as long as the lines come */
	int  mv_on;
	unsigned long long mv_in, mv_out;   /* bytes a second each way, as last said */
	long mv_last;     /* the last line */
	long mv_next;     /* when the wave steps next */
	int  mv_step;     /* the step of the run showing, 0 to 7 */
	int  mv_way;      /* MV_IN or MV_OUT: the run's, chosen as it begins */

	/* MENU > Side Lights: the row under the cursor, its part in a loop */
	int  pv_part;     /* PV_*, PV_NONE for none */
	long pv_at;       /* when it began: the loop's phase */
	long pv_last;     /* its last line */
	/* PV_REST's look, as its line says it */
	int  pv_rest, pv_glow;
	unsigned pv_rgb;

	long asked_at;    /* L2+R2 (SIGUSR1), or -1 */

	/* The launcher's "dark on": every light dark under the preview and
	 * L2+R2, which are asked for, until "dark off" (ZyperOS's FN switch on
	 * Lights Off) */
	int  dark;
	/* What lights_frame leaves for a frame board's text (lights_look_of):
	 * how bright a lit channel is now, and the rest colour, when it shows */
	int  glow_now;    /* GLOW_* */
	int  rest_on;     /* the rest colour shows this frame */
	unsigned rest_rgb;
	int  rest_scale;  /* of 1000: Breathe's step, 1000 steady */
	long rest_at;     /* when it began to show, Breathe's phase; -1 not showing */
};

void lights_parse(struct lights_cfg *c, const char *text);
void lights_init(struct lights_state *s);

/* The battery now. Moves the bar's start when the cable comes or goes, and
 * the red flash's when the level falls under LOW or VERY_LOW. */
void lights_battery(struct lights_state *s, int pct, int plugged, int held, long now);

/* One line from the launcher, without its newline (and on RGB lights
 * "preview rest RRGGBB EFFECT GLOW", EFFECT off|steady|breathe and GLOW
 * low|medium|high: the look at rest as Color, Effect or Brightness's choice
 * under the cursor would make it, on the zones that are on, over
 * everything but L2+R2, as a part's preview is):
 *   "level volume V MAX", "level brightness V MAX"   while it changes
 *   "done"                                           files or covers finished
 *   "cheer"                                          an achievement unlocked
 *   "move IN OUT"                                    files moving to (IN) and
 *                                                    from (OUT) the card, bytes
 *                                                    a second each way, while
 *                                                    they move; "move 0 0" when
 *                                                    they stop
 *   "preview bar|low|level|done|cheer|battery"       MENU > Side Lights' row
 *                                                    under the cursor: that
 *                                                    part in a loop, On or Off,
 *                                                    over everything but L2+R2,
 *                                                    until PREVIEW_HOLD_MS past
 *                                                    the last line or "preview
 *                                                    off"; the same part said
 *                                                    again goes on, not over
 *   "dark on", "dark off"                            every light dark, the low
 *                                                    red too, but a preview and
 *                                                    L2+R2; until "dark off"
 * Anything else is left alone, so a newer launcher can say more. A part the
 * setting turns off is not shown, and not kept for later. */
void lights_line(struct lights_state *s, const struct lights_cfg *c, const char *line, long now);

/* L2+R2: the level, flashed, over everything */
void lights_ask(struct lights_state *s, long now);

/* The lights at `now`, and in *wait the ms until they could change (IDLE_MS
 * when nothing moves). Clears a pattern that is over. */
int lights_frame(const struct lights_cfg *c, struct lights_state *s, long now, int *wait);

/* The level as lights, for L2+R2 */
int lights_level_bits(int pct);

/*
 * One light that is red or green and never dark: the R36S's, one GPIO
 * (gpio2 PB5) with the red LED lit while it is high and the green one while
 * it is low, as its own firmware drives it (its "Change LED to Red.sh"
 * writes 1 for red, "Change LED to Green.sh" 0 for green, and its
 * batt_life_warning.py.green keeps it green and turns it red when the
 * battery is low). The same setting and lines as the four, each part as a
 * colour can say it, green the rest:
 *
 *   Charging Bar       red while it charges, green when full or held at the
 *                      charge limit
 *   Low Battery        the four's red flash, the same times, over the rest
 *   Files and Covers   files moving: red for the filling half of each run of
 *                      the wave, green for the emptying half, at the wave's
 *                      pace; Done: red as the climb reaches the top, twice
 *   Achievements       the sparkle's two pairs as red and green in turn
 *
 * Battery Level and Volume and Brightness are not shown: one light cannot
 * say four levels or eight steps, and the one it could say, under 10%, is
 * Low Battery's (lights_one_parts turns them off). L2+R2 is not offered
 * there (ZyperOS's R36S profile), and is ignored.
 *
 * L_RED for red, 0 for green; *wait as lights_frame's.
 */
int lights_one(const struct lights_cfg *c, struct lights_state *s, long now, int *wait);

/* The setting as one light reads it: Battery Level and Volume and Brightness
 * off whatever the line says, so their lines are not taken (a level line
 * would cut a Done short and show nothing). gauge.c, after lights_parse. */
void lights_one_parts(struct lights_cfg *c);

/*
 * A board's own facts, from its /etc/default/gauge (gauge.c, BOARD): KEY=value
 * lines, a value in quotes or not. `key`'s value into out (n bytes, always
 * ended): 1 when the line is there with a value, else 0 and out "". So the
 * Pixel 2 needs no file, and the TrimUI Brick names its own battery, charger,
 * setting and LEDs (board/brick/rootfs-overlay/etc/default/gauge). The R36S
 * names its setting, its one light (ONE_LIGHT, lights_one) and its charger:
 * the DC port's line, a gpio-charger in its device tree (dc-charger), as the
 * RK817's plug-in bit does not follow that port
 * (board/r36s/rootfs-overlay/etc/default/gauge).
 *
 * gauge.c reads the file whole, up to LIGHTS_BOARD_MAX - 1 bytes, and says
 * so in the kernel's log when one is longer: a cut file loses its last
 * lines without a word. The Smart Pro's grew to 2062 bytes when its zones
 * came, past the 2047 read then, and its FRAME_ZONES lost "right" and all
 * of "left" but LED 1. tools/rgblights-check.c holds every board's file
 * under this.
 */
#define LIGHTS_BOARD_MAX 8192
int lights_default(const char *text, const char *key, char *out, unsigned long n);

/*
 * The four lights on a board whose LEDs are one chain of RGB LEDs written as
 * a frame (the TrimUI Brick's 23, /sys/class/led/frame from its kernel patch
 * 0046: a word "RRGGBB" an LED, LED 0 first): which LEDs are each light,
 * bottom to top, and how bright a lit channel is. The bits above become
 * colours: the bottom light red (bit 0), green (bit 1) or amber (both), the
 * three above it green.
 */
#define FRAME_LEDS_MAX 64
#define FRAME_NONE     0xff

#define FRAME_ZONES_MAX 8
#define FRAME_ZONE_WORD 16

struct lights_map {
	int count;                           /* the LEDs in the chain */
	unsigned char light[FRAME_LEDS_MAX]; /* each LED's light, 0 to 3, or FRAME_NONE */
	int level;                           /* a lit channel, 1 to 255 */
	/* A lit channel at each Brightness, GLOW_LOW to GLOW_HIGH: the board's
	 * FRAME_LEVELS, or `level` at all three */
	int levels[GLOW_LEVELS];
	/* The zones a player turns on and off for the rest colour, where the
	 * board says which LEDs are where (FRAME_ZONES): each LED's zone, or
	 * FRAME_NONE, and each zone's word. 0 zones: none named. */
	int zones;
	unsigned char zone[FRAME_LEDS_MAX];
	char zone_word[FRAME_ZONES_MAX][FRAME_ZONE_WORD];
};

/* `groups` is four groups of LEDs, bottom to top, a space between them, each
 * "A-B" or "A" or "A,B,C" ("0-5 6-11 12-17 18-22"); `count` the LEDs in the
 * chain (1 to FRAME_LEDS_MAX), `level` a lit channel's value. 0, and the map
 * all dark, when the groups are not four, name an LED past the chain, or one
 * LED twice. */
int lights_map_parse(struct lights_map *m, const char *groups, int count, int level);

/* The board's FRAME_LEVELS: three lit channels, Low, Medium and High, each
 * 1 to 255 and none under the one before ("20 40 60"). 0, and the map's
 * levels left at its level, when they are not three such numbers. */
int lights_map_levels(struct lights_map *m, const char *levels);

/* The board's FRAME_ZONES: up to FRAME_ZONES_MAX zones, a space between
 * them, each "word:LEDs" with the LEDs as a light's group is written
 * ("center:0 left:1-11 right:12-22"), a word of letters up to
 * FRAME_ZONE_WORD - 1. 0, and no zones, when a zone names an LED past the
 * chain, one LED twice, or one word twice. */
int lights_map_zones(struct lights_map *m, const char *zones);

/* The zones a setting's `unlit` names (cfg's), a bit each in the board's
 * order; a word the board does not name is left alone */
unsigned lights_map_unlit(const struct lights_map *m, const char *words);

/* How a frame board draws a frame besides the four lights' bits: how bright
 * a lit channel is, and the rest colour where it shows */
struct lights_look {
	int glow;          /* GLOW_*: the map's levels[glow] */
	int rest;          /* 1: the rest colour on the LEDs it lights */
	unsigned rgb;      /* 0xRRGGBB, at the lit channel's level */
	int scale;         /* of 1000 (Breathe's step) */
	unsigned unlit;    /* zones it leaves dark (lights_map_unlit) */
};

/* The look lights_frame left in `s`, with the setting's dark zones */
void lights_look_of(const struct lights_state *s, unsigned unlit, struct lights_look *out);

/* `bits` (lights_frame's) as the frame's text, every LED's word and a
 * newline, into out (cap bytes, ended): its length, or 0 when it does not
 * fit. A lit light at `look`'s level (NULL: the map's level); at rest, the
 * rest colour scaled so its brightest channel is that level, times its
 * scale, on every LED of a zone that is on (and every LED where the board
 * names no zones). The colour is the screen's, sRGB, so each channel is the
 * light its number stands for (sRGB's curve) before it is scaled: an LED's
 * channel is light itself. */
unsigned long lights_frame_text(const struct lights_map *m, int bits, const struct lights_look *look,
                                char *out, unsigned long cap);

#endif
