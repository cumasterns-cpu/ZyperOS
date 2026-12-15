/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef ZYPEROS_USBDRIVE_PICS_H
#define ZYPEROS_USBDRIVE_PICS_H

/* The pictures usbdrive shows (plastron's package/usbdrive), which the
 * launcher draws (src/usbdrive_screen.c) and the device's
 * plat_save_screen_hidden saves (src/device/brick.c): the canvas at 480
 * rows, at 480 over its height both ways, 640 x 480 on a 4:3 canvas
 * (0.625), 855 x 480 on a 16:9 one 768 high and 854 x 480 on the Smart
 * Pro's 1624 x 912 (480 over 912). usbdrive takes a picture's width from
 * its file, its 480 rows as ever, and the atlas's from its size line.
 * UD_PX is a place in units on them, rounded down; UD_PX_UP a length, up to
 * the pixel it ends in. */
#include "platform.h"   /* ZYPEROS_SCREEN_W, ZYPEROS_SCREEN_H */

/* usbdrive's own: the rows of every picture it shows, a file's format and
 * not a place on a screen (the one typed number, which the launcher's
 * usbdrive_screen.c and the Brick's plat_save_screen_hidden each typed
 * before) */
#define UD_SAVE_H    480
#define UD_PX(u)     ((u) * UD_SAVE_H / ZYPEROS_SCREEN_H)
#define UD_PX_UP(u)  (((u) * UD_SAVE_H + ZYPEROS_SCREEN_H - 1) / ZYPEROS_SCREEN_H)
#define UD_SAVE_W    UD_PX(ZYPEROS_SCREEN_W)

#endif
