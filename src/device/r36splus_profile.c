/* SPDX-License-Identifier: GPL-3.0-only */
/* The R36S Plus as a profile (src/device/profile.h): the R36S's board
 * ("R36S Plus-V20 2025-03-18" on it) with a 4 in 720x720 panel, so the
 * R36S's image carries it (config/handhelds: "r36splus r36s"). Its stock
 * device tree has the R36S's keys, sticks, sound, card slots and USB on the
 * same pins, and the same RK3326 and RK817; what is its own is the panel, a
 * Sitronix ST7703 at 720x720 that scans as it is seen.
 *
 * So everything here is the R36S's (src/device/r36s_profile.c says why each
 * is so) but its names and its screen, and tools/devices-check.c holds the
 * rest to the R36S's. A square panel makes its canvas square, and its 71.8
 * mm of glass makes it 1056 x 1056 units (src/canvas.h: a unit no larger
 * than the R36S's): a little more than the 4:3 block's width, and more
 * rows. Its 3D drawing is
 * its own (r36splus_model.c), from photos of real ones. */
#include "profile.h"
#include "r36s_buttons.h"
#include "../i18n_ids.h"   /* S_XFER_CABLE_A_TO_C */
#include "r36s_input.h"
#include "r36s_gpio.h"      /* its tree is the R36S's, its panel an overlay */
#include "r36s_levels.h"     /* R36S_BOOST_VOL_CELLS */
#include "../sidelights.h"   /* LP_BAR ... */

/* The R36S's core options (src/device/r36s_coreopts.c), in its image */
extern const dev_default dev_coreopts_r36s[];

const device_profile device_profile_r36splus = {
	.id = "r36splus",
	.name = "R36S Plus",
	.short_name = "R36S Plus",
	.kernel = "ROCKNIX",
	.userdata = "r36s",
	.boot_label = "R36SBOOT",
	.screen = {
		/* 720x720 as it scans (its stock tree's mode). Its glass: 4.0 in
		 * at 1:1, 71.8 mm a side by the diagonal; the stock tree's 153 x 85
		 * mm is another panel's, and no unit has been measured yet */
		.panel_w = 720, .panel_h = 720, .turn = 0,
		.active_w_mm = 71.8f, .active_h_mm = 71.8f,
		.aspect_w = 1, .aspect_h = 1,
		.still = true,
	},
	.chords = {
		.bright = DEV_BRIGHT_MENU_VOL,
		.menu_on_release = true,
		.lr2_taps = false,
		.home_chord = true,
		.battery_chord = false,
		.stick_dpad = true,
	},
	.input = R36S_INPUT,
	.sdl_pad = R36S_SDL_PAD,
	.buttons = r36s_buttons,
	.n_buttons = (int)(sizeof r36s_buttons / sizeof r36s_buttons[0]),
	.model = &td_model_r36splus,
	.bluetooth = false,
	.gpu_shaders = true,
	.gpu_frames = true,
	.coreopts = dev_coreopts_r36s,
	.speaker_mono = true,
	.boost_vol_cells = R36S_BOOST_VOL_CELLS,
	.rumble = false,
	.stick_gains = true,
	.player2 = true,
	.link_wifi = true,
	.link_cable = true,
	.usb_shared_port = true,
	/* The R36S's OTG port and its policy (r36s_profile.c says why): the
	 * R36S's image holds it a host (its usbrole's ROLE=host), so the
	 * launcher must know it as one, and make it a computer's USB device
	 * only while File Transfer over the cable or the Link Cable holds it.
	 * Its Wi-Fi chip (0bda:0179) is on that controller's one port, no hub
	 * between (a Plus-V20's log), so the port is free for a computer only
	 * while the chip is off the bus, as on an R36S with a chip of its own */
	.usb_port = { .host_default = true, .udc_peer = true, .cable_hint = S_XFER_CABLE_A_TO_C },
	/* Two card slots, the R36S's: TF1 (sdmmc, the system card) and TF2
	 * (sdio). Both stock trees for its board (arkos4clone's r36splus and
	 * dArkOSen-R36S's for board 2551) turn both controllers on, with the
	 * R36S's card-detect pins: gpio0 PA3 for sdmmc, gpio3 PB6 for sdio. Its
	 * card runs the R36S's tree with only the panel's overlay on top, so TF2
	 * is mmcblk1 and the R36S's cardslot mounts it. Not yet tried with a
	 * card in TF2 on a Plus */
	.card_slots = 2,
	.slot2_name = "TF2",
	.no_charge_limit = true,
	.screen_colors = true,
	.side_lights = (1u << LP_BAR) | (1u << LP_LOW) | (1u << LP_DONE) | (1u << LP_CHEER),
	/* Wi-Fi inside: a USB Realtek chip on the board (RTL8188ETV class,
	 * 0bda:0179), which the R36S's card finds as wlan0 as it finds an
	 * adapter's. Its words say "connect in MENU", not "plug in an adapter"
	 * (emptyhome.c, dl_screen.c). Which driver binds (rtl8188eu or
	 * rtl8xxxu) is not yet in a log from a Plus (docs/devices/r36s.md) */
	.wifi = DEV_WIFI_BUILTIN,
	.thermal_zones = r36s_zones,
	.batt_empty_mv = 0,
	/* The R36S's lines: it boots the R36S's tree with its panel as an
	 * overlay (plastron's board/r36s/overlays/panel-plus.dts) */
	.gpio = R36S_GPIO,
	.n_gpio = (int)(sizeof R36S_GPIO / sizeof R36S_GPIO[0]),
	/* The port's 5 V: the R36S's tree's */
	.usb_5v = "vcc_host",
};
