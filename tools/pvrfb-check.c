/* SPDX-License-Identifier: GPL-3.0-only */
/* The pvrfb video driver's answer to SDL_GetWindowWMInfo, and what it tells a
 * program when the program sets its window's size or full screen (the Brick's
 * and the Smart Pro's SDL2, plastron's board/brick/patches/sdl2/0001-pvrfb-
 * video-driver.patch), each called the way SDL calls a driver's. The
 * functions themselves are cut out of the patch by tools/pvrfb-check.py into
 * pvrfb-wminfo.inc, pvrfb-display.inc and pvrfb-size.inc, so what runs here is
 * the driver's own code, built against this computer's SDL 2 headers.
 *
 * SDL 2.32.10's SDL_GetWindowWMInfo (src/video/SDL_video.c) puts
 * SDL_SYSWM_UNKNOWN in info->subsystem, then returns what the driver's
 * GetWindowWMInfo returns. The driver has no window system to describe, so it
 * must answer as SDL's other drivers without one do (raspberry, vita, psp,
 * pandora): yes for a program built with SDL 2, the subsystem left unknown,
 * and not a byte written into info->info, whose size is the one in the
 * headers the program was built with; no, with an error, for a newer major
 * version.
 *
 * Every window on pvrfb is the whole display. SDL 2.32.10 calls a driver's
 * SetWindowSize after a program sets the size of a window that is not full
 * screen, and its SetWindowFullscreen whenever a window goes in or out of
 * full screen, also from SDL_SetWindowSize on a shown full-screen window.
 * Each must send SDL_WINDOWEVENT_RESIZED at the display's size (as
 * KMSDRM_DirtySurfaces does), whatever was asked: a program that draws at the
 * size it asked for until it hears otherwise (MonoGame, under Stardew Valley's
 * port) then draws at the display's. SDL_SendWindowEvent and
 * SDL_GetDisplayDriverData are SDL's own inside functions; here they are stood
 * in for, the first keeping what was sent.
 *
 *   make check-pvrfb
 */
#include <stdio.h>
#include <string.h>

#include "SDL.h"
#include "SDL_syswm.h"

typedef struct SDL_VideoDevice SDL_VideoDevice;
typedef struct SDL_VideoDisplay SDL_VideoDisplay;
#define _THIS SDL_VideoDevice *_this

#include "pvrfb-wminfo.inc"
#include "pvrfb-display.inc"

/* The display the driver read from fb0, and the index it was asked by */
static SDL_DisplayData the_display;
static int display_asked = -1;

void *SDL_GetDisplayDriverData(int displayIndex)
{
    display_asked = displayIndex;
    return &the_display;
}

/* What the driver sent */
static struct {
    SDL_Window *window;
    Uint8 event;
    int data1, data2;
} sent[8];
static int nsent;

int SDL_SendWindowEvent(SDL_Window *window, Uint8 windowevent, int data1, int data2)
{
    if (nsent < (int)(sizeof(sent) / sizeof(sent[0]))) {
        sent[nsent].window = window;
        sent[nsent].event = windowevent;
        sent[nsent].data1 = data1;
        sent[nsent].data2 = data2;
    }
    nsent++;
    return 1;
}

#include "pvrfb-size.inc"

static int failures;

static void expect(int ok, const char *what)
{
    if (!ok) {
        printf("  FAIL: %s\n", what);
        failures++;
    }
}

static int untouched(const struct SDL_SysWMinfo *info)
{
    const Uint8 *p = (const Uint8 *)&info->info;
    size_t i;

    for (i = 0; i < sizeof(info->info); i++) {
        if (p[i] != 0xA5) {
            return 0;
        }
    }
    return 1;
}

/* As SDL_GetWindowWMInfo does it, with the union filled with a pattern
 * first, so any byte the driver writes there shows */
static SDL_bool ask(Uint8 major, Uint8 minor, Uint8 patch, struct SDL_SysWMinfo *info)
{
    memset(info, 0xA5, sizeof(*info));
    info->version.major = major;
    info->version.minor = minor;
    info->version.patch = patch;
    info->subsystem = SDL_SYSWM_UNKNOWN;
    SDL_ClearError();
    return PVRFB_WMINFO(NULL, NULL, info);
}

/* After one call: at least one event, every one SDL_WINDOWEVENT_RESIZED for
 * this window at the display's size, and the display asked for is the first */
static int told_display(SDL_Window *window)
{
    int i;

    if (nsent < 1 || nsent > (int)(sizeof(sent) / sizeof(sent[0])) || display_asked != 0) {
        return 0;
    }
    for (i = 0; i < nsent; i++) {
        if (sent[i].window != window || sent[i].event != SDL_WINDOWEVENT_RESIZED ||
            sent[i].data1 != the_display.width || sent[i].data2 != the_display.height) {
            return 0;
        }
    }
    return 1;
}

static void reset(void)
{
    nsent = 0;
    display_asked = -1;
}

/* The two calls, on a display of w x h: whatever size the program set (SDL
 * has already put it in the window when it calls SetWindowSize), the program
 * is told the display's */
static void window_size(int w, int h, const char *name)
{
    static char stand_in;
    SDL_Window *window = (SDL_Window *)&stand_in;
    char what[200];
    int i;

    the_display.width = w;
    the_display.height = h;
    the_display.bpp = 32;

    reset();
    PVRFB_SETSIZE(NULL, window);
    snprintf(what, sizeof(what), "%s, %dx%d: after a program sets another size (SetWindowSize), "
             "it is told the window is %dx%d (SDL_WINDOWEVENT_RESIZED)", name, w, h, w, h);
    expect(told_display(window), what);

    for (i = 0; i < 2; i++) {
        SDL_bool fs = i ? SDL_TRUE : SDL_FALSE;

        reset();
        PVRFB_SETFULLSCREEN(NULL, window, NULL, fs);
        snprintf(what, sizeof(what), "%s, %dx%d: when a window goes %s full screen "
                 "(SetWindowFullscreen), the program is told it is %dx%d (SDL_WINDOWEVENT_RESIZED)",
                 name, w, h, fs ? "into" : "out of", w, h);
        expect(told_display(window), what);
    }
}

int main(void)
{
    struct SDL_SysWMinfo info;
    SDL_version mine;
    char what[160];
    static const Uint8 olds[][3] = { { 2, 0, 0 }, { 2, 0, 5 }, { 2, 0, 15 }, { 2, 32, 10 } };
    size_t i;

    SDL_VERSION(&mine);
    expect(ask(mine.major, mine.minor, mine.patch, &info) == SDL_TRUE,
           "a program built with these SDL headers is answered");
    expect(info.subsystem == SDL_SYSWM_UNKNOWN, "the subsystem stays SDL_SYSWM_UNKNOWN");
    expect(untouched(&info), "nothing is written into info->info");

    for (i = 0; i < sizeof(olds) / sizeof(olds[0]); i++) {
        snprintf(what, sizeof(what), "a program built with SDL %u.%u.%u is answered, "
                 "the subsystem unknown, info->info untouched",
                 olds[i][0], olds[i][1], olds[i][2]);
        expect(ask(olds[i][0], olds[i][1], olds[i][2], &info) == SDL_TRUE &&
               info.subsystem == SDL_SYSWM_UNKNOWN && untouched(&info), what);
    }

    expect(ask(SDL_MAJOR_VERSION + 1, 0, 0, &info) == SDL_FALSE,
           "a program built with a newer major version is refused");
    expect(SDL_GetError()[0] != '\0', "the refusal says why (SDL_GetError)");
    expect(info.subsystem == SDL_SYSWM_UNKNOWN && untouched(&info),
           "a refusal writes nothing either");

    window_size(1024, 768, "the Brick");
    window_size(1280, 720, "the Smart Pro");

    if (failures) {
        printf("pvrfb's GetWindowWMInfo, SetWindowSize and SetWindowFullscreen: %d failed\n",
               failures);
        return 1;
    }
    printf("pvrfb's SDL_GetWindowWMInfo: yes for SDL 2 programs (%u.%u.%u and 4 older), "
           "subsystem unknown, info->info untouched; no for SDL %d\n",
           mine.major, mine.minor, mine.patch, SDL_MAJOR_VERSION + 1);
    printf("pvrfb's SetWindowSize and SetWindowFullscreen: the program is told the window is "
           "the display, 1024x768 (the Brick) and 1280x720 (the Smart Pro), in and out of "
           "full screen\n");
    return 0;
}
