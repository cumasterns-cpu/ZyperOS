/* SPDX-License-Identifier: MPL-2.0 */
/* The launcher's units on the panel, the ports' side (canvasfit.h,
 * ZyperOS's src/canvasfit.h): the panel's lit height, which the launcher
 * says with each game from the profile it wears (RUN panel_h_um=,
 * diatom_port_panel), and the scale a surface the panel's shape takes with
 * it. The level bar, On-Screen Stats and the notices are drawn at it: on
 * the GPU path (gles_draw.h's unit_scale) and on the Brick's CPU path. One
 * Diatom runs every handheld its image carries, two panels of one size but
 * not of one glass among them (the Brick's and the Brick Pro's 1024x768),
 * so the surface alone cannot say it. Included by port/pixel2.c (and the
 * ports that include it) and port/brick.c after canvasfit.h. */

/* Written by the emulation thread at RUN, read by the presenting one */
static int g_panel_um;

void diatom_port_panel(int lit_h_um)
{
	__atomic_store_n(&g_panel_um, lit_h_um > 0 ? lit_h_um : 0, __ATOMIC_RELAXED);
}

/* Output pixels per unit of the canvas a surface w x h (the whole panel, as
 * it is seen) and the panel's lit height make: 0.625 on the 640x480 panels,
 * 1 on the Brick's 1024x768, 0.789 on the Smart Pro's 1280x720 */
static inline float panel_unit_scale(int w, int h)
{
	return canvasfit_surface_scale(w, h, (float)__atomic_load_n(&g_panel_um, __ATOMIC_RELAXED) / 1000.0f);
}
