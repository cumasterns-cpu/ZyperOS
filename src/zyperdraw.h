/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef ZYPEROS_ZYPERDRAW_H
#define ZYPEROS_ZYPERDRAW_H

/* Zyper and the heart as the launcher draws them, Zyper's shadow on Beard,
 * and the battery's reading with Auto Off's question that every screen
 * asks. Each is described in src/zyperdraw.c. */
#include "app.h"
#include "status.h"
#include "zyper.h"
#include "zyperrig.h"

#include <SDL.h>
#include <stdbool.h>

/* The heart, about (cx, cy), `rad` its radius */
void draw_heart(SDL_Renderer *r, float cx, float cy, float rad,
                SDL_Color col);
/* Zyper, the Zyper module's pixel art (src/zyper.h): his head about its
 * middle, `h` units tall at rest, in the rig's pose `p`; `dim` fades him
 * toward the ground */
void draw_zyper_pose(SDL_Renderer *r, float cx, float cy, float h,
                     const zr_pose *p, float dim, Uint8 alpha);
/* ...popping in or out by `scale`, a cell at a time */
void draw_zyper_scaled(SDL_Renderer *r, float cx, float cy, float h, const zr_pose *p,
                       float scale, float dim, Uint8 alpha);
/* ...in a tilt and a tongue alone */
void draw_zyper(SDL_Renderer *r, float cx, float cy, float h,
                float tilt, float tongue, float dim, Uint8 alpha);
/* His shadow, on Beard only, drawn before him */
void zyper_shadow_draw(SDL_Renderer *r, float cx, float cy, float h,
                       float tilt, float k);
/* His whole body from the side, Try It's hero, his feet on `ground` about
 * `cx`, and what he has besides his pose (NULL for none): his cape's colors
 * (the accent, src/zyper.h's ZY_CAPE), where he is off his place as he flies
 * (by whole cells; his shadow stays on the ground), and his z's asleep */
typedef struct {
	uint32_t cape, cape_in;   /* 0xRRGGBB */
	float    sx, lift;        /* units: along the screen, and up off the ground */
	float    zees;            /* how much his z's show, 0 to 1 */
	uint32_t zees_t;          /* ...ms since they began (zy_zee_at) */
} zy_body_extra;
void draw_zyper_body(SDL_Renderer *r, const zy_body_pose *p, int face, float cx, float ground,
                     float shadow, uint32_t now, const zy_body_extra *x);
/* His z's asleep (zy_zee), over a head `h` tall about (cx, cy) as
 * draw_zyper_pose draws it, on its cells: from the cell nearest (ax, ay)
 * up and to the right, `t` ms after they began, `alpha` of them */
void draw_zyper_zees(SDL_Renderer *r, float cx, float cy, float h, float ax, float ay, uint32_t t,
                     float alpha);
/* His frames, his shadows and his body's texture let go, before the
 * renderer goes */
void zyper_textures_free(void);

/* The battery, as the corner, Diatom's disc and Auto Off read it */
bool battery_now(int *pct, bool *charging);
bool battery_empty(void);
/* Minutes of use left before the battery reaches BATT_EMPTY_PCT, where the
 * handheld saves and powers off, at its average use since the cable came
 * out (src/battery_eta.h), and before it at the last known average use; -1
 * while there is none to give: on the cable, no fall's worth of time yet
 * since then and no use known from before. */
int battery_minutes_left(void);
/* The same with the gauge's own estimate (batt_gauge_left, -1 for none)
 * blended in by `gauge_weight` percent (batt_cur_weight) over the last known
 * use: it carries the time until the average has earned its place */
int battery_minutes_left_with(int gauge_min, int gauge_weight);
/* The average since the cable came out, kept over a power-off: written to
 * the device's database at the power-off (battery_eta_keep), and taken back
 * once at the start before the first reading (battery_eta_restore), which
 * drops it if a charge came in between (batt_eta_load). The last known
 * average use (battery_use) is written there too, at the power-off and as
 * the cable comes, and stays: each start reads it */
void battery_eta_keep(void);
void battery_eta_restore(void);
/* Has the player been away long enough to power the device off? */
bool idle_due(app *a);
/* The update program at work on an update (downloading, checking its files,
 * installing): Auto Off waits for it, as it waits for the charger (main.c) */
bool up_working(void);
/* The PortMaster installer at work, whichever screen is up (launch_screen.c) */
bool pm_installing(void);
/* Any job in the background at all - those, the Downloads lanes, the library
 * read and what the loops say (src/taskhold.h) - and that or the charger:
 * what holds Auto Off's clock. The one rule for every job; see
 * src/zyperdraw.c. */
bool long_task_busy(void);
bool idle_held(void);

/* 0 when the battery is fine or charging, 1 when it is low, 2 when it is
 * critical: status_batt_level's, for Diatom's disc over a game. */
static inline int battery_level(void)
{
	int pct;
	bool charging;

	return battery_now(&pct, &charging) ? status_batt_level(pct, charging) : 0;
}

/* Both halves of Auto Off poll the same cable state the corner shows. The
 * shelf asks even on idle passes, so plugging in does not wait for a draw. */
static inline bool on_charger(void)
{
	bool charging;

	battery_now(NULL, &charging);
	return charging;
}

#endif
