/* SPDX-License-Identifier: GPL-3.0-only */
/* The panel's refresh rate from an fbdev framebuffer's timings, for a port's
 * display lock (Timing's Smooth): the pixel clock over the whole frame, the
 * panel's lines and the blanking around them.
 *
 * The timings are the panel's own; xres and yres are the framebuffer's. Where
 * the driver turns the framebuffer onto the panel a quarter, the two are not
 * the same way round, and the driver says so in var.rotate: the panel's
 * lines are then yres long and it scans xres of them. Upstream's fbdev
 * drivers do it so (omapfb's check_fb_var: xres and yres swapped for
 * FB_ROTATE_CW and FB_ROTATE_CCW, the porches and syncs the display's), and
 * so does Allwinner's disp2: dev_fb.c fills pixclock and the porches from the
 * LCD's timings, and fb_g2d_rot.c, where the device tree has
 * disp_rotation_used, turns fb0 by the G2D and writes the turn into
 * var.rotate in the G2D's own codes (include/linux/g2d_driver.h), not
 * FB_ROTATE_'s.
 *
 * The TrimUI Smart Pro's fb0 is 1280x720, turned 270 degrees onto its
 * 720x1280 panel (rotate 0x300): an 880x1320 frame at 69 MHz, 59.40 Hz. Read
 * as 1280 + 160 by 720 + 40 it was 63.05 Hz, 6% fast: past the 1% Smooth
 * locks within and the 2% the flip thread's pans may move it, so no game
 * locked there. The Brick's fb0 is not turned: 1080x784 at 51 MHz, 60.23 Hz,
 * which its pans measure (60.233 Hz, the median of 54 games' logs).
 *
 * pixclock is the rate the panel gets. Both panels are MIPI DSI in video
 * mode, where the DSI times the frame, and the A133's DSI PHY makes its own
 * clock from the 24 MHz crystal (de_dsi.c, dsi_comb_dphy_pll_set: 24 MHz x
 * 138 / 8 = 414 Mbit/s a lane, 69 MHz of 24-bit pixels on four lanes; 306
 * for the Brick's 51), exactly. The TCON's clock, which the kernel log shows
 * rounded (414 to 408 MHz, 306 to 300), only fills the DSI's FIFO, ahead of
 * it. The Brick's measured 60.233 Hz is the PHY's 60.232, not the TCON's
 * 59.05.
 *
 * Plain C, header only: test/fbrefresh_test.c. */
#ifndef DIATOM_FBREFRESH_H
#define DIATOM_FBREFRESH_H

#include <linux/fb.h>
#include <stdbool.h>

/* The quarter turns Allwinner's disp2 writes into var.rotate (G2D_ROT_90 and
 * G2D_ROT_270); fbdev's own are FB_ROTATE_CW and FB_ROTATE_CCW */
#define FBREFRESH_G2D_ROT_90  0x100u
#define FBREFRESH_G2D_ROT_270 0x300u

/* The frame the rate is made from */
typedef struct {
	unsigned w, h;            /* the panel's own: lines w long, h of them */
	unsigned htotal, vtotal;  /* the same with the blanking */
	bool     turned;          /* the framebuffer turned a quarter onto it */
} fbrefresh_frame;

static inline bool fbrefresh_quarter(unsigned rotate)
{
	return rotate == FBREFRESH_G2D_ROT_90 || rotate == FBREFRESH_G2D_ROT_270 ||
	       rotate == FB_ROTATE_CW || rotate == FB_ROTATE_CCW;
}

/* The rate, Hz, and the frame it comes from (f may be NULL); 0 when the
 * timings are missing or make no sense */
static inline double fbrefresh_hz(const struct fb_var_screeninfo *v, fbrefresh_frame *f)
{
	fbrefresh_frame fr;
	double hz;

	fr.turned = fbrefresh_quarter(v->rotate);
	fr.w      = fr.turned ? v->yres : v->xres;
	fr.h      = fr.turned ? v->xres : v->yres;
	fr.htotal = fr.w + v->left_margin + v->right_margin + v->hsync_len;
	fr.vtotal = fr.h + v->upper_margin + v->lower_margin + v->vsync_len;
	if (f) *f = fr;
	if (!v->pixclock || !v->left_margin || !v->upper_margin) return 0;
	hz = 1e12 / ((double)v->pixclock * fr.htotal * fr.vtotal);
	return hz >= 30 && hz <= 120 ? hz : 0;
}

#endif /* DIATOM_FBREFRESH_H */
