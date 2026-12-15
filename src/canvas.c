/* SPDX-License-Identifier: GPL-3.0-only */
/* The canvas's size (src/canvas.h) */
#include "canvas.h"

/* A 4:3 handheld's until canvas_init: the 1024 x 768 every screen was made
 * in */
int canvas_w = CANVAS_W, canvas_h = CANVAS_H;

int canvas_w_for(int aspect_w, int aspect_h, float lit_h_mm)
{
	return canvasfit_for(aspect_w, aspect_h, lit_h_mm).w;
}

void canvas_init(const device_profile *p)
{
	const canvasfit_size c = p ? canvasfit_for(p->screen.aspect_w, p->screen.aspect_h,
	                                           p->screen.active_h_mm)
	                           : (canvasfit_size){ CANVAS_W, CANVAS_H };

	canvas_w = c.w;
	canvas_h = c.h;
}
