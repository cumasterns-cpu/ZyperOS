/* SPDX-License-Identifier: GPL-3.0-only */
/* The Powkiddy RGB20S's 3D drawing as data (src/device/td_model.h), in
 * millimetres: its measures are rgb20s_measures.h's, each with where it
 * comes from, and the few that no picture showed in its GUESSED block.
 *
 * Its layout, its own: the glass from near the top edge down past the
 * middle; under it the two sticks either side and the speaker's slots
 * between them; SELECT and START under the slots, and FN, a crescent, under
 * them; the d-pad low on the left and A B X Y low on the right (A
 * right, B bottom, X top, Y left). The sticks are pressed as L3 and R3. The
 * left side: POWER, a pill, and the reset key under it (art only); the
 * right side: the volume rocker, VOL+ towards the top. The body is a thin
 * part and, from a ridge across the back above the middle, a grip behind
 * it: the four shoulders stand side by side on the ridge, L1 and R1
 * outside, as the R36S's stand on its back ledge. So the R36S's slab art
 * draws it with its own measures and marks (src/tourdevice.c,
 * SLAB_RGB20S). No SDL. */
#include "td_model.h"
#include "rgb20s_measures.h"

/* The front at half the depth before the middle; a side key RGB20S_SIDE_IN
 * behind it */
#define SIDE_X  (-RGB20S_DEPTH / 2.0f + RGB20S_SIDE_IN)

static const td_part rgb20s_parts[] = {
	{ TD_DPAD,   TD_FACE_FRONT, RGB20S_DPAD_X, RGB20S_DPAD_Z, RGB20S_DPAD_R },
	{ TD_A,      TD_FACE_FRONT, RGB20S_A_X, RGB20S_A_Z, RGB20S_FACE_R },
	{ TD_B,      TD_FACE_FRONT, RGB20S_B_X, RGB20S_B_Z, RGB20S_FACE_R },
	{ TD_X,      TD_FACE_FRONT, RGB20S_X_X, RGB20S_X_Z, RGB20S_FACE_R },
	{ TD_Y,      TD_FACE_FRONT, RGB20S_Y_X, RGB20S_Y_Z, RGB20S_FACE_R },
	/* FN, a crescent: its half width */
	{ TD_MENU,   TD_FACE_FRONT, 0.0f, RGB20S_FN_Z, RGB20S_FN_R },
	{ TD_SELECT, TD_FACE_FRONT, -RGB20S_SELSTART_X, RGB20S_SELSTART_Z, RGB20S_SELSTART_R },
	{ TD_START,  TD_FACE_FRONT, RGB20S_SELSTART_X, RGB20S_SELSTART_Z, RGB20S_SELSTART_R },
	/* Pressed as L3 and R3 (and the left one moving as the d-pad) */
	{ TD_L3,     TD_FACE_FRONT, -RGB20S_STICK_X, RGB20S_STICK_Z, RGB20S_STICK_CAP },
	{ TD_R3,     TD_FACE_FRONT, RGB20S_STICK_X, RGB20S_STICK_Z, RGB20S_STICK_CAP },
	/* POWER on the left side; the volume rocker on the right, its two
	 * halves meeting at its middle */
	{ TD_POWER,  TD_FACE_LEFT,  SIDE_X, RGB20S_POWER_Z, RGB20S_POWER_R },
	{ TD_VOLUP,  TD_FACE_RIGHT, SIDE_X, RGB20S_VOL_Z + RGB20S_VOL_R, RGB20S_VOL_R },
	{ TD_VOLDN,  TD_FACE_RIGHT, SIDE_X, RGB20S_VOL_Z - RGB20S_VOL_R, RGB20S_VOL_R },
	/* Paddles side by side on the back's ridge, standing up to their
	 * tops: their half widths, L1 and R1 near the body's edges */
	{ TD_L1,     TD_FACE_LEDGE, -RGB20S_L1_X, RGB20S_SHOULDER_Z, RGB20S_L1_R },
	{ TD_L2,     TD_FACE_LEDGE, -RGB20S_L2_X, RGB20S_SHOULDER_Z, RGB20S_L2_R },
	{ TD_R2,     TD_FACE_LEDGE, RGB20S_L2_X, RGB20S_SHOULDER_Z, RGB20S_L2_R },
	{ TD_R1,     TD_FACE_LEDGE, RGB20S_L1_X, RGB20S_SHOULDER_Z, RGB20S_L1_R },
};

/* Drawn flat (td_model.h): desk mode's window and the Simulator's. The
 * black RGB20S of the maker's pictures: a black body, light grey keys, A B
 * X Y's letters on their caps, FN on its key (a pill here: the flat
 * drawing has no crescent), SELECT and START printed over theirs, the two
 * sticks, no side lights */
static const td_flat_key rgb20s_flat_keys[] = {
	{ .key = TD_X, .label = "X", .hint = TD_HINT_ABOVE },
	{ .key = TD_Y, .label = "Y", .hint = TD_HINT_LEFT },
	{ .key = TD_A, .label = "A", .hint = TD_HINT_RIGHT },
	{ .key = TD_B, .label = "B", .hint = TD_HINT_BELOW },
	{ .key = TD_MENU, .label = "FN", .hint = TD_HINT_BELOW, .thick = RGB20S_FN_H },
	{ .key = TD_SELECT, .hint = TD_HINT_LEFT },
	{ .key = TD_START, .hint = TD_HINT_RIGHT },
	{ .key = TD_L1, .label = "L1", .hint = TD_HINT_ON },
	{ .key = TD_L2, .label = "L2", .hint = TD_HINT_ON },
	{ .key = TD_R2, .label = "R2", .hint = TD_HINT_ON },
	{ .key = TD_R1, .label = "R1", .hint = TD_HINT_ON },
	{ .key = TD_VOLUP, .label = "+", .hint = TD_HINT_LEFT },
	{ .key = TD_VOLDN, .label = "-", .hint = TD_HINT_LEFT },
	{ .key = TD_POWER, .hint = TD_HINT_RIGHT },
};
/* SELECT's and START's words 5.6 over their keys; POWER's and VOL's beside
 * the body, turned */
static const td_flat_label rgb20s_flat_labels[] = {
	{ "SELECT", -RGB20S_SELSTART_X, RGB20S_SELSTART_Z + 5.6f, false },
	{ "START", RGB20S_SELSTART_X, RGB20S_SELSTART_Z + 5.6f, false },
	{ "POWER", -(RGB20S_BODY_W / 2.0f + 3.6f), RGB20S_POWER_Z, true },
	{ "VOL", RGB20S_BODY_W / 2.0f + 3.6f, RGB20S_VOL_Z, true },
};
static const td_flat_stick rgb20s_flat_sticks[] = {
	{ -RGB20S_STICK_X, RGB20S_STICK_Z, RGB20S_STICK_WELL, RGB20S_STICK_CAP },
	{ RGB20S_STICK_X, RGB20S_STICK_Z, RGB20S_STICK_WELL, RGB20S_STICK_CAP },
};
static const td_flat rgb20s_flat = {
	.corner = RGB20S_CORNER_TOP,
	.margin_x = 6.0f, .margin_top = 4.0f, .margin_bottom = 2.5f,
	.glass = { 0, RGB20S_GLASS_Z, RGB20S_GLASS_W, RGB20S_GLASS_H }, .glass_r = 1.5f,
	.screen = { 0, RGB20S_GLASS_Z, RGB20S_SCREEN_W, RGB20S_SCREEN_H },
	.dpad_arm = 3.6f,
	.side_out = 0.8f, .side_w = RGB20S_SIDE_W, .shoulder_rise = 0.65f, .shoulder_h = 3.6f,
	.body_hi = 0x3A3B3E, .body = 0x2A2B2E, .body_lo = 0x1C1D1F, .recess_c = 0x161719,
	.cap = 0x9C9EA1, .cap_down = 0x7C7E81, .marking = 0xB4B6B9, .glass_c = 0x0A0B0D, .light_off = 0x161719,
	.keys = rgb20s_flat_keys, .n_keys = (int)(sizeof rgb20s_flat_keys / sizeof rgb20s_flat_keys[0]),
	.labels = rgb20s_flat_labels, .n_labels = (int)(sizeof rgb20s_flat_labels / sizeof rgb20s_flat_labels[0]),
	.sticks = rgb20s_flat_sticks, .n_sticks = (int)(sizeof rgb20s_flat_sticks / sizeof rgb20s_flat_sticks[0]),
};

/* The bottom edge (tools/build-rgb20s-model.py, its places a guess there):
 * DC, the jack and OTG, DC and OTG 11.5 mm either side of the jack, 8.8 mm
 * wide; a USB Wi-Fi adapter goes into OTG */
static const td_port rgb20s_ports[] = {
	{ -11.5f, 8.8f, TD_PORT_USBC, false, false },
	{ 0.0f, 3.6f, TD_PORT_JACK, false, false },
	{ 11.5f, 8.8f, TD_PORT_USBC, true, true },
};

const td_model td_model_rgb20s = {
	.name = "Powkiddy RGB20S",
	.art = TD_ART_RGB20S,
	.body_w = RGB20S_BODY_W,
	.body_h = RGB20S_BODY_H,
	/* FN, SELECT and START are the middle (START's edge 11.1 out); Y,
	 * from 14.45, is the right's */
	.lean_centre = 12.5f,
	.parts = rgb20s_parts,
	.n_parts = (int)(sizeof rgb20s_parts / sizeof rgb20s_parts[0]),
	/* The R36S's views: it is as tall (120 against 119) and a little
	 * wider */
	.front = { 10.0f, 2.4f, 0.0f },
	.right = { 52.0f, 2.65f, 0.0f },
	.left = { -52.0f, 2.65f, 0.0f },
	.both = { 10.0f, 2.4f, 0.0f },
	.top = { 10.0f, 2.4f, 0.0f },
	.back = { 160.0f, 2.25f, 20.0f },
	.tab = { 10.0f, 2.1f, 0.0f },
	/* Every vertex of every pose and turn, a halo's faint edge too, as
	 * --handheld-box measures it under --device rgb20s (src/tourdevice.c,
	 * td_box_holds), with a unit or more to spare: the R36S's boxes, the
	 * tutorial's 6 further left and 2 wider for its 3 mm more across, and the
	 * Controls tab's 3 further left, 4 wider and 4 taller, its shoulders'
	 * tips standing out behind it: x 2.0 to 227.5 and y 9.9 to 301.7 */
	.keep_tour = { 4, 85, 258, 354 },
	.keep_tab = { 114, 148, 230, 304 },
	.flat = &rgb20s_flat,
	.ports = rgb20s_ports,
	.n_ports = (int)(sizeof rgb20s_ports / sizeof rgb20s_ports[0]),
};
