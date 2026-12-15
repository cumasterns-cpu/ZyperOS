/* SPDX-License-Identifier: GPL-3.0-only */
/* The panel's refresh rate from fb0's timings (port/fbrefresh.h), with fb0's
 * values as Allwinner's disp2 fills them on the two A133 handhelds (pixclock
 * from lcd_dclk_freq, the porches and syncs from the LCD's timings, as
 * disp_lcd.c's get_timings makes them, xres and yres fb0's, rotate the G2D's
 * code for its turn).
 *
 * The TrimUI Smart Pro's fb0 is 1280x720, turned onto its 720x1280 panel:
 * read without the turn, 1280 + 160 by 720 + 40, the rate was 63.05 Hz, not
 * the panel's 59.40, and Timing's Smooth never locked a game there (the
 * logs: "at the core's own 59.7275 fps, not the display's 63.052 Hz"). This
 * fails if the Smart Pro's rate is not its panel's, if a Game Boy does not
 * lock to it, if the Brick's moves, or if a half turn or an unturned fb0 is
 * read as a quarter. Offline: the header and src/pace.c. */
#include <math.h>
#include <stdio.h>

#include "fbrefresh.h"
#include "pace.h"

static int g_fail, g_pass;

static void ck(int cond, const char *what)
{
	if (cond) {
		g_pass++;
		return;
	}
	g_fail++;
	printf("  FAIL %s\n", what);
}

/* fb0's var from the panel's device tree values (lcd_dclk_freq in MHz, and
 * lcd_x, lcd_y, lcd_ht, lcd_hbp, lcd_hspw, lcd_vt, lcd_vbp, lcd_vspw) and
 * fb0's own size and turn, as disp2 fills it */
static struct fb_var_screeninfo var_of(unsigned mhz, unsigned x, unsigned y, unsigned ht,
                                       unsigned hbp, unsigned hspw, unsigned vt, unsigned vbp,
                                       unsigned vspw, unsigned fb_w, unsigned fb_h, unsigned rotate)
{
	struct fb_var_screeninfo v = { 0 };

	v.pixclock     = 1000000000u / (mhz * 1000u);   /* dev_fb.c: 1e9 / pixel_clk in kHz */
	v.left_margin  = hbp - hspw;
	v.right_margin = ht - hbp - x;
	v.hsync_len    = hspw;
	v.upper_margin = vbp - vspw;
	v.lower_margin = vt - vbp - y;
	v.vsync_len    = vspw;
	v.xres         = fb_w;
	v.yres         = fb_h;
	v.rotate       = rotate;
	return v;
}

/* The Smart Pro: lcd 720x1280, 69 MHz, ht 880 hbp 88 hspw 4, vt 1320 vbp 9
 * vspw 4 (TrimUI's tree and ours); fb0 1280x720, degree0 3 */
static struct fb_var_screeninfo smartpro(unsigned rotate)
{
	return var_of(69, 720, 1280, 880, 88, 4, 1320, 9, 4, 1280, 720, rotate);
}

/* The Brick: lcd 1024x768, 51 MHz, ht 1080 hbp 20 hspw 4, vt 784 vbp 9
 * vspw 4; fb0 1024x768, not turned */
static struct fb_var_screeninfo brick(unsigned rotate)
{
	return var_of(51, 1024, 768, 1080, 20, 4, 784, 9, 4, 1024, 768, rotate);
}

int main(void)
{
	const double gb = 59.7275;   /* Gambatte's and mGBA's own rate */
	struct fb_var_screeninfo v;
	fbrefresh_frame f;
	double hz;
	char what[160];

	/* The Smart Pro, turned 270 degrees as its tree has it (G2D_ROT_270) */
	v = smartpro(FBREFRESH_G2D_ROT_270);
	ck(v.pixclock == 14492, "Smart Pro: fb0's pixclock is the logs' 14492 ps");
	hz = fbrefresh_hz(&v, &f);
	snprintf(what, sizeof what, "Smart Pro: its panel's 59.40 Hz (got %.3f; 63.05 is fb0 read unturned)", hz);
	ck(fabs(hz - 59.404) < 0.001, what);
	ck(f.turned && f.w == 720 && f.h == 1280 && f.htotal == 880 && f.vtotal == 1320,
	   "Smart Pro: the frame is the panel's 720x1280 of 880x1320, fb0 turned onto it");
	ck(pace_lock_ratio(hz, gb) > 0, "Smart Pro: a Game Boy (59.7275 fps) locks to its panel");
	ck(pace_lock_ratio(1e12 / (14492.0 * 1440 * 760), gb) == 0,
	   "Smart Pro: the old 1440x760 reading (63.05 Hz) is too far to lock, the bug this fixes");

	/* The other quarter turns: the G2D's 90 and fbdev's own codes */
	v = smartpro(FBREFRESH_G2D_ROT_90);
	ck(fabs(fbrefresh_hz(&v, NULL) - 59.404) < 0.001, "turned 90 degrees (G2D_ROT_90): the same frame");
	v = smartpro(FB_ROTATE_CW);
	ck(fabs(fbrefresh_hz(&v, NULL) - 59.404) < 0.001, "fbdev's FB_ROTATE_CW: the same frame");
	v = smartpro(FB_ROTATE_CCW);
	ck(fabs(fbrefresh_hz(&v, NULL) - 59.404) < 0.001, "fbdev's FB_ROTATE_CCW: the same frame");

	/* The Brick, not turned: as before, and as its pans measure (60.233) */
	v = brick(0);
	ck(v.pixclock == 19607, "Brick: fb0's pixclock is the logs' 19607 ps");
	hz = fbrefresh_hz(&v, &f);
	snprintf(what, sizeof what, "Brick: 60.235 Hz, as before (got %.3f)", hz);
	ck(fabs(hz - 60.235) < 0.001, what);
	ck(!f.turned && f.w == 1024 && f.h == 768 && f.htotal == 1080 && f.vtotal == 784,
	   "Brick: the frame is fb0's own 1024x768 of 1080x784");
	ck(pace_lock_ratio(hz, gb) > 0, "Brick: a Game Boy still locks");

	/* A half turn keeps the lines the panel's way round */
	v = brick(0x200);   /* G2D_ROT_180 */
	ck(fabs(fbrefresh_hz(&v, NULL) - 60.235) < 0.001, "turned 180 degrees (G2D_ROT_180): not swapped");
	v = brick(FB_ROTATE_UD);
	ck(fabs(fbrefresh_hz(&v, NULL) - 60.235) < 0.001, "fbdev's FB_ROTATE_UD: not swapped");

	/* No timings, no rate */
	v = smartpro(FBREFRESH_G2D_ROT_270);
	v.pixclock = 0;
	ck(fbrefresh_hz(&v, NULL) == 0, "no pixclock: 0, no lock");
	v = smartpro(FBREFRESH_G2D_ROT_270);
	v.left_margin = 0;
	ck(fbrefresh_hz(&v, NULL) == 0, "no porches: 0, no lock");

	printf("fbrefresh: %d passed, %d failed\n", g_pass, g_fail);
	return g_fail ? 1 : 0;
}
