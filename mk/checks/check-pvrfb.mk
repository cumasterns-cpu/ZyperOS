CHECKS += check-pvrfb
#| the Brick's and the Smart Pro's SDL2 video driver, pvrfb (plastron's
#| `board/brick/patches/sdl2/0001-pvrfb-video-driver.patch`), answers `SDL_GetWindowWMInfo`: its
#| `PVRFB_Create` sets `GetWindowWMInfo`, and that function, cut out of the patch and run against
#| this computer's SDL 2 headers, says yes to SDL 2 programs (2.0.0, 2.0.5, 2.0.15, 2.32.10 and the
#| headers' own) with the subsystem left `SDL_SYSWM_UNKNOWN` and not a byte written into
#| `info->info`, and no, with an error, to a newer major version, as SDL's drivers without a window
#| system answer (raspberry, vita, psp, pandora); every window is the whole display and the program
#| hears it: `PVRFB_Create` sets `VIDEO_DEVICE_QUIRK_FULLSCREEN_ONLY` (SDL_CreateWindow puts every
#| window full screen on the display's one mode) and the driver's `CreateSDLWindow` writes none of
#| the window's place, size or flags behind SDL's back, and its `SetWindowSize` and
#| `SetWindowFullscreen`, cut out and run the same way with `SDL_SendWindowEvent` and
#| `SDL_GetDisplayDriverData` stood in for, send `SDL_WINDOWEVENT_RESIZED` at the display's size
#| (1024x768, 1280x720) and nothing else, in and out of full screen, as SDL's kmsdrm driver does;
#| the new file's hunk holds the lines its header says; every defconfig with
#| `BR2_PACKAGE_PVR_GE8300` takes `board/brick/patches`; the driver as on 1.1.1, with no
#| `GetWindowWMInfo`, fails (Mina the Hollower's port drew nothing there), and so does the one of
#| 1.1.2-rc.2, with no `SetWindowSize` or `SetWindowFullscreen` (Stardew Valley's port drew a
#| picture wider than the 1024x768 Brick, cut at the right)
