/* What port/fbrefresh.h takes from <linux/fb.h>, for test/fbrefresh_test.c
 * on a machine that has no Linux headers (macOS). The names and the
 * FB_ROTATE_ values are the kernel's; only the fields the header reads are
 * here. Test fixture. */
#ifndef DIATOM_TEST_FAKE_LINUX_FB_H
#define DIATOM_TEST_FAKE_LINUX_FB_H

#include <stdint.h>

#define FB_ROTATE_UR  0
#define FB_ROTATE_CW  1
#define FB_ROTATE_UD  2
#define FB_ROTATE_CCW 3

struct fb_var_screeninfo {
	uint32_t xres, yres;
	uint32_t pixclock;
	uint32_t left_margin, right_margin;
	uint32_t upper_margin, lower_margin;
	uint32_t hsync_len, vsync_len;
	uint32_t rotate;
};

#endif /* DIATOM_TEST_FAKE_LINUX_FB_H */
