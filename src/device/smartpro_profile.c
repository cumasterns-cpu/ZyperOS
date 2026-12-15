/* SPDX-License-Identifier: GPL-3.0-only */
/* The TrimUI Smart Pro (TG5040) as a profile (src/device/profile.h). It is
 * the Brick's board (the same A133 family and plastron's kernel for it) with
 * its own panel: 4.96 in at 720x1280, mounted turned, 109.8 x 61.8 mm of
 * glass (a 16:9 panel of that diagonal). Its canvas is 16:9 too, and its
 * 61.8 mm of glass makes it 1624 x 912 (src/canvas.h: a unit no larger than
 * the R36S's), scaled onto the whole panel (src/device/brick.c).
 *
 * From a static read of TrimUI's firmware 1.1.1 (the plan's Task 1): the
 * panel is turned a quarter, 270 as on the Pixel 2 (TrimUI's kernel turns
 * its 1280x720 framebuffer by 3, 270 degrees, onto the panel), and its
 * thermal zones are the Brick's (the same device tree nodes). Which way a
 * quarter turn goes is still to see on a Smart Pro; only that it is a
 * quarter is used yet (src/device/brick.c). Its own handheld beside the
 * tutorial's lessons and on the Controls tab (src/device/smartpro_model.c).
 *
 * Its controls: every button and both sticks come through two small
 * controllers on serial ports (the plan's Task 3), which ZyperOS's reader
 * turns into one gamepad. It has no brightness keys, so brightness is MENU
 * with a volume key, as on the Pixel 2, and MENU is seen when it is let go.
 * The sticks have no launcher button of their own (src/inbutton.h): the
 * left one is the d-pad's (src/stickpad.h). As printed (TrimUI's manual):
 * SELECT a square, START a play triangle, MENU TrimUI's mark, so its word
 * (no vendor's logo is a glyph), as on the Brick. Its table and its pad as
 * SDL knows it are src/device/smartpro_input.h's. */
#include "profile.h"
#include "smartpro_input.h"
#include "brick_gpio.h"   /* the same SoC and tree lines as the Brick's */
#include "../sidelights.h"   /* LIGHTS_ALL */
#include "../fnswitch.h"    /* FNS_NOTHING */
#include "../i18n_ids.h"     /* S_LIGHTS_ZONE_CENTER ... */

/* The Brick's core options (src/device/brick_coreopts.c), which its build
 * links too: the same A133P and PowerVR GE8300, and none measured on either
 * yet */
extern const dev_default dev_coreopts_brick[];

static const dev_button smartpro_buttons[] = {
	{ IN_UP,     "UP",     DEV_CAP_DPAD,     DEV_ICON_NONE, 0 },
	{ IN_DOWN,   "DOWN",   DEV_CAP_DPAD,     DEV_ICON_NONE, 0 },
	{ IN_LEFT,   "LEFT",   DEV_CAP_DPAD,     DEV_ICON_NONE, 0 },
	{ IN_RIGHT,  "RIGHT",  DEV_CAP_DPAD,     DEV_ICON_NONE, 0 },
	{ IN_ACCEPT, "A",      DEV_CAP_ROUND,    DEV_ICON_NONE, 0 },
	{ IN_BACK,   "B",      DEV_CAP_ROUND,    DEV_ICON_NONE, 0 },
	{ IN_X,      "X",      DEV_CAP_ROUND,    DEV_ICON_NONE, 0 },
	{ IN_Y,      "Y",      DEV_CAP_ROUND,    DEV_ICON_NONE, 0 },
	{ IN_L1,     "L1",     DEV_CAP_SHOULDER, DEV_ICON_NONE, 0 },
	{ IN_R1,     "R1",     DEV_CAP_SHOULDER, DEV_ICON_NONE, 0 },
	{ IN_L2,     "L2",     DEV_CAP_SHOULDER, DEV_ICON_NONE, 0 },
	{ IN_R2,     "R2",     DEV_CAP_SHOULDER, DEV_ICON_NONE, 0 },
	{ IN_SELECT, "SELECT", DEV_CAP_ROUND,    DEV_ICON_SQUARE, 0 },
	{ IN_START,  "START",  DEV_CAP_ROUND,    DEV_ICON_PLAY,   0 },
	{ IN_MENU,   "MENU",   DEV_CAP_ROUND,    DEV_ICON_NONE, 0 },
	{ IN_VOLUP,  "VOL+",   DEV_CAP_PILL,     DEV_ICON_NONE, 0 },
	{ IN_VOLDN,  "VOL-",   DEV_CAP_PILL,     DEV_ICON_NONE, 0 },
	{ IN_POWER,  "POWER",  DEV_CAP_ROUND,    DEV_ICON_NONE, 0 },
};

/* The A133's zones as the Brick's device tree names them, until the Smart
 * Pro's own is read (the plan's Task 1) */
static const char *const smartpro_zones[] = { "cpu_thermal_zone", "gpu_thermal_zone", NULL };

/* LED Lights' zones (src/device/profile.h, light_zones) */
static const dev_light_zone smartpro_zones_lit[] = {
	{ "center", S_LIGHTS_ZONE_CENTER },
	{ "left",   S_LIGHTS_ZONE_LEFT },
	{ "right",  S_LIGHTS_ZONE_RIGHT },
	{ NULL, 0 },
};

const device_profile device_profile_smartpro = {
	.id = "smartpro",
	.name = "TrimUI Smart Pro",
	.short_name = "Smart Pro",
	/* Allwinner's Linux 4.9 for the A133, the Brick's board's
	 * (plastron/THIRD-PARTY.md) */
	.kernel = "Allwinner",
	.userdata = "smartpro",
	.boot_label = "SMARTBOOT",
	.screen = {
		.panel_w = 720, .panel_h = 1280, .turn = 270,
		.active_w_mm = 109.8f, .active_h_mm = 61.8f,
		.aspect_w = 16, .aspect_h = 9,
		.still = false,
	},
	/* And Home, MENU+START held a second: zyhome runs in its payload
	 * (src/device/smartpro_build.c) and reads sppad's MENU and START, as on
	 * the Pixel 2 and the Brick */
	.chords = {
		.bright = DEV_BRIGHT_MENU_VOL,
		.menu_on_release = true,
		/* L2 and R2 are keys of their own (SMARTPRO_INPUT), so together
		 * they are the battery on its lights, as on the Brick */
		.lr2_taps = true,
		.battery_chord = true,
		.home_chord = true,
	},
	.input = SMARTPRO_INPUT,
	.sdl_pad = SMARTPRO_SDL_PAD,
	.buttons = smartpro_buttons,
	.n_buttons = (int)(sizeof smartpro_buttons / sizeof smartpro_buttons[0]),
	.model = &td_model_smartpro,
	.bluetooth = true,
	/* The old screens' shaders and the GPU consoles (N64, Dreamcast, PSP,
	 * Saturn, NAOMI, Atomiswave) on the GPU path, as on the Brick, whose
	 * PowerVR it shares and which has them on in releases from 1.1.0. Off,
	 * the launcher hid those systems' shelves (moroboshi69's N64 games,
	 * 2026-11-30) */
	.gpu_shaders = true,
	.gpu_frames = true,
	.coreopts = dev_coreopts_brick,
	.speaker_mono = false,
	/* Its switch on the bottom edge, PH19 (gpio243) as the Brick's: TrimUI's
	 * own start script for it exports the pin as "DIP Switch PH19", its
	 * input daemon reads it, and its scene daemon runs the action the player
	 * picked for it at each change. ZyperOS read nothing there until MENU >
	 * System > FN Switch, so it does Nothing on a new card; which way is on
	 * is taken as the Brick's (1 on) and is not yet seen on a unit */
	.fn_switch = true,
	.fn_switch_job = FNS_NOTHING,
	/* PH3 (GPIO 227) on BLDO3, as the Brick's, run as a duty cycle
	 * (diatom/port/brick_motor.h): moroboshi69 felt the Hardware Check buzz
	 * it (2026-11-30), and its log shows bldo3 on at 3.3 V and gpio227
	 * pulsed. TrimUI's own firmware, NextUI and Knulli drive the same pin */
	.rumble = true,
	/* sppad's gain for each stick direction (tools/sppad.h), given by the
	 * calibration (src/device/sppad_sticks.c) */
	.stick_gains = true,
	/* NES Player 2 on its own radio's hotspot (hostapd on its XR829,
	 * plastron's shared defconfig) and on the USB cable to a computer
	 * (usb0, its own address, src/cableid.h), the Brick's system's. Not yet tried on a Smart Pro */
	.player2 = true,
	/* The Link Cable over its own Wi-Fi, the same hotspot as Player 2's. Not
	 * on the USB cable: its kernel is the Brick's, with the USB host
	 * (src/device/brick_profile.c), but its AXP2202's Type-C logic is off
	 * (TrimUI's own tree: pmu_usb_typec_used 0), so usbrole never sees a
	 * sink on its port and never makes it the host; and whether another
	 * handheld's port takes it for a sink to feed is not known */
	.link_wifi = true,
	.link_cable = false,
	.usb_shared_port = false,
	.card_slots = 1,          /* one card slot */
	/* The A133's TCON gamma table and its display engine's saturation, as
	 * on the Brick (src/panelgamma_sunxi.h) */
	.screen_colors = true,
	/* Its 23 LEDs (plastron's board/smartpro gauge file): the light at the
	 * bottom centre and a ring of 11 round each stick, every part as the
	 * Brick's (moroboshi69's Hardware Check walk, 2026-11-30) */
	.side_lights = LIGHTS_ALL,
	/* RGB, with Color, Effect and Brightness at rest; and its three
	 * places one by one, as its gauge file's FRAME_ZONES names them: the
	 * centre light (LED 0) and the rings round the left (1-11) and right
	 * (12-22) sticks, moroboshi69's walk of them */
	.rgb_lights = true,
	.light_zones = smartpro_zones_lit,
	.wifi = DEV_WIFI_BUILTIN,
	.thermal_zones = smartpro_zones,
	/* 3.40 V, the Brick's: the same AXP717 and a 4.2 V cell. The chip's own
	 * power-off voltage is its reset value, 2.6 V (REG 24 bits 6:4 at 0, the
	 * AXP717's datasheet), which plastron's kernel never writes, and
	 * TrimUI's tree names a safe voltage of 3.5 V (charger0's pmu_safe_vol,
	 * firmware 1.1.1). Nothing measured on a Smart Pro */
	.batt_empty_mv = 3400,
	.gpio = SMARTPRO_GPIO,
	.n_gpio = (int)(sizeof SMARTPRO_GPIO / sizeof SMARTPRO_GPIO[0]),
	/* The port's 5 V: the AXP2202's DRIVEVBUS (sun50iw10p1-trimui-smartpro.dts) */
	.usb_5v = "axp2202-drivevbus",
};
