/* SPDX-License-Identifier: GPL-3.0-only */
/* The device profiles (src/device/profile.h): every profile filled in, every
 * control it has printed with something, no control twice, and today's
 * answers for each handheld in config/handhelds (the GKD Pixel 2, the TrimUI
 * Brick, the TrimUI Smart Pro, the R36S) and the host's `desktop`, which the
 * launcher's pixels depend on (docs/building.md, Devices): a handheld with no
 * answers here (FACTS) fails. No handheld's interface drawn physically
 * smaller than the Pixel 2's (size_floor). The chip's temperature from the
 * zones a profile names, on a sysfs made in a scratch folder. Then the
 * choice of a profile by its id, as --device makes it on the host. Built
 * with every profile and build, as the host build is. No SDL. */
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../src/canvas.h"
#include "../src/device/profile.h"
#include "../src/device/evcode.h"
#include "../src/sidelights.h"
#include "../src/fnswitch.h"
#include "../src/ds/button.h"
#include "../src/thermal.h"
#include "device/build.h"

static int fails, checks;

/* Every handheld in config/handhelds (src/device/handhelds.h), its profile
 * and the build of the image it runs: the loops below hold each one, so a
 * handheld added there is held here from the day it is listed. A handheld
 * with an image of its own runs that build; one another's image carries (a
 * line "id image") runs the build its card folder (.userdata) names, and
 * builds() holds that image to carry it. main() fills .b first. */
#define ZY_ROW(id) { &device_profile_##id, NULL },
static struct { const device_profile *p; const dev_build *b; } HANDHELDS[] = { ZY_HANDHELDS(ZY_ROW) };
#undef ZY_ROW
#define N_HANDHELDS ((int)(sizeof HANDHELDS / sizeof HANDHELDS[0]))

/* Each image's build, and the handhelds it carries (ZY_CARRIED_BY), as
 * " id id ": a space each side of every id */
#define ZY_CARRIED_ID(id) #id " "
#define ZY_IMAGE_ROW(id) { &device_build_##id, " " ZY_CARRIED_BY_##id(ZY_CARRIED_ID) },
static const struct { const dev_build *b; const char *carried; } IMAGES[] = { ZY_IMAGES(ZY_IMAGE_ROW) };
#undef ZY_IMAGE_ROW
#undef ZY_CARRIED_ID
#define N_IMAGES ((int)(sizeof IMAGES / sizeof IMAGES[0]))

static void ck(int cond, const char *what)
{
	checks++;
	if (!cond) { printf("  FAIL %s\n", what); fails++; }
}

static bool near(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }

/* Whether the canvas is made for a panel of this shape as it is: from a
 * 1:1 panel to a 2:1 one, 4:3, 16:9 and 3:2 among them (src/canvasfit.h).
 * The canvas a profile's glass makes at that shape is held within
 * CANVAS_W_MAX x CANVAS_H_MAX, its shape whole, in whole() */
static bool canvas_takes(int aw, int ah)
{
	return aw > 0 && ah > 0 && aw >= ah && aw <= 2 * ah;
}

static void whole(const device_profile *p)
{
	char what[128];
	int i, j;

	snprintf(what, sizeof what, "%s: named, its folders and its controls", p->id ? p->id : "?");
	ck(p->id && *p->id && p->name && *p->name && p->userdata && *p->userdata &&
	   p->boot_label && *p->boot_label && p->buttons && p->n_buttons > 0, what);
	snprintf(what, sizeof what, "%s: About thanks who made its kernel", p->id);
	ck(p->kernel && *p->kernel, what);
	/* The model as another handheld names it (the Link Cable's names):
	 * within src/link.h's LINK_MODEL_MAX (14) and printable, or the link
	 * names it ZyperOS */
	snprintf(what, sizeof what, "%s: a short name for the other handheld, 14 bytes at most", p->id);
	ck(p->short_name && *p->short_name && strlen(p->short_name) <= 14 && !strchr(p->short_name, '\t'), what);
	/* The canvas follows the panel's shape (src/canvas.h), so a shape is
	 * right when the canvas is made for it as it is, not held to its
	 * narrowest or widest */
	snprintf(what, sizeof what, "%s: a screen of a shape the canvas is made for (1:1 to 2:1)", p->id);
	ck(canvas_takes(p->screen.aspect_w, p->screen.aspect_h), what);
	snprintf(what, sizeof what, "%s: the panel's own pixels are its aspect", p->id);
	ck((p->screen.turn % 180 ? p->screen.panel_h * p->screen.aspect_h == p->screen.panel_w * p->screen.aspect_w
	                         : p->screen.panel_w * p->screen.aspect_h == p->screen.panel_h * p->screen.aspect_w),
	   what);
	snprintf(what, sizeof what, "%s: a panel and a turn of 0, 90, 180 or 270", p->id);
	ck(p->screen.panel_w > 0 && p->screen.panel_h > 0 && p->screen.turn % 90 == 0 &&
	   p->screen.turn >= 0 && p->screen.turn < 360, what);
	snprintf(what, sizeof what, "%s: the glass's size in millimetres", p->id);
	ck(p->screen.active_w_mm > 0 && p->screen.active_h_mm > 0, what);
	/* Its canvas, from its shape and its glass, within the most each way
	 * at its own shape (the most cuts a side, never the shape) */
	{
		const canvasfit_size c = canvasfit_for(p->screen.aspect_w, p->screen.aspect_h, p->screen.active_h_mm);

		snprintf(what, sizeof what, "%s: its %dx%d canvas within %dx%d, at its %d:%d", p->id, c.w, c.h,
		         CANVAS_W_MAX, CANVAS_H_MAX, p->screen.aspect_w, p->screen.aspect_h);
		ck(c.w <= CANVAS_W_MAX && c.h <= CANVAS_H_MAX &&
		   canvasfit_shaped(c, p->screen.aspect_w, p->screen.aspect_h), what);
	}
	/* The card slots, stated (0 is a profile that forgot them), and the
	 * second slot's printed name exactly where there is one (src/card2.h) */
	snprintf(what, sizeof what, "%s: one card slot or two, stated", p->id);
	ck(p->card_slots == 1 || p->card_slots == 2, what);
	snprintf(what, sizeof what, "%s: a printed name for a second slot, and only for one", p->id);
	ck(p->card_slots == 2 ? p->slot2_name && *p->slot2_name : !p->slot2_name, what);
	/* The FN switch's job on a new card is one MENU > System > FN Switch
	 * lists (src/fnswitch.h); Mute where the switch is, as every handheld
	 * with one can mute */
	snprintf(what, sizeof what, "%s: an FN switch's job on a new card is one of its jobs", p->id);
	ck(!p->fn_switch || (p->fn_switch_job >= 0 && p->fn_switch_job < FNS_JOBS), what);
	for (i = 0; i < p->n_buttons; i++) {
		const dev_button *b = &p->buttons[i];

		snprintf(what, sizeof what, "%s: button %d printed with something", p->id, i);
		ck(b->label && *b->label, what);
		snprintf(what, sizeof what, "%s: button %d a launcher button", p->id, i);
		ck(b->id >= 0 && b->id < IN_COUNT, what);
		for (j = i + 1; j < p->n_buttons; j++) {
			snprintf(what, sizeof what, "%s: button %d not listed twice", p->id, b->id);
			ck(p->buttons[j].id != b->id, what);
		}
	}
}

static bool label_is(const device_profile *p, in_button b, const char *label)
{
	const dev_button *k = dev_button_of(p, b);

	return k && !strcmp(k->label, label);
}

static void pixel2(void)
{
	const device_profile *p = &device_profile_pixel2;
	const dev_button *menu = dev_button_of(p, IN_MENU);

	ck(!strcmp(p->id, "pixel2") && !strcmp(p->userdata, "pixel2") &&
	   !strcmp(p->boot_label, "PX2BOOT"), "pixel2: its id, folder and boot label");
	ck(p->screen.panel_w == 480 && p->screen.panel_h == 640 && p->screen.turn == 270,
	   "pixel2: a 480x640 panel, turned a quarter (pixel2.c's -90)");
	ck(near(p->screen.active_w_mm, 48.8f) && near(p->screen.active_h_mm, 36.6f),
	   "pixel2: 48.8 x 36.6 mm of glass");
	ck(p->screen.still, "pixel2: a still of the panel can be saved");
	ck(p->chords.bright == DEV_BRIGHT_MENU_VOL && p->chords.menu_on_release &&
	   p->chords.lr2_taps && p->chords.home_chord && p->chords.battery_chord,
	   "pixel2: brightness on MENU+VOL, MENU on release, L2/R2 taps, Home, battery");
	ck(p->model == &td_model_pixel2 && !p->model_borrowed && !p->bluetooth && p->gpu_shaders && p->gpu_frames &&
	   p->speaker_mono && p->player2 && p->link_wifi && p->link_cable && p->usb_shared_port &&
	   p->wifi == DEV_WIFI_ADAPTER,
	   "pixel2: its own model, no Bluetooth, GPU shaders and frames, one speaker, Player 2, the Link Cable on "
	   "Wi-Fi and the USB cable, a shared port, adapter Wi-Fi");
	ck(!strcmp(p->short_name, "Pixel 2"), "pixel2: a Pixel 2 to the other handheld (\"Pixel 2 7F2A\")");
	ck(menu && !strcmp(menu->label, "MENU") && menu->cap == DEV_CAP_ROUND && menu->icon == DEV_ICON_DOTS,
	   "pixel2: MENU is the round key with three dots");
	ck(!dev_button_of(p, IN_BRIGHTUP) && !dev_button_of(p, IN_BRIGHTDN),
	   "pixel2: no brightness keys of its own");
	ck(label_is(p, IN_ACCEPT, "A") && label_is(p, IN_VOLUP, "VOL+") && label_is(p, IN_L2, "L2"),
	   "pixel2: A, VOL+ and L2 as printed");
	ck(p->batt_empty_mv == 3450,
	   "pixel2: its battery empty under 3.45 V under load, 50 mV over its 3.40 V design minimum (src/battempty.h)");
	ck(p->side_lights == LIGHTS_ALL, "pixel2: its four side lights show every part of LED Lights");
	ck(!p->rgb_lights && !p->light_zones, "pixel2: its lights are green and red LEDs on GPIO pins, not RGB");
}

static void brick(void)
{
	const device_profile *p = &device_profile_brick;
	const dev_button *menu = dev_button_of(p, IN_MENU);

	ck(!strcmp(p->id, "brick") && !strcmp(p->userdata, "brick") &&
	   !strcmp(p->boot_label, "BRICKBOOT"), "brick: its id, folder and boot label");
	ck(p->screen.panel_w == 1024 && p->screen.panel_h == 768 && p->screen.turn == 0,
	   "brick: a 1024x768 panel, not turned");
	ck(near(p->screen.active_w_mm, 65.0f) && near(p->screen.active_h_mm, 48.8f),
	   "brick: 65.0 x 48.8 mm of glass");
	ck(p->chords.bright == DEV_BRIGHT_KEYS && !p->chords.menu_on_release &&
	   p->chords.lr2_taps && p->chords.home_chord && p->chords.battery_chord,
	   "brick: brightness on its own keys, Home, and L2+R2 the battery on its LEDs (plastron's gauge)");
	ck(p->model == &td_model_brick && !p->model_borrowed && p->bluetooth && p->gpu_shaders && p->gpu_frames &&
	   !p->speaker_mono && p->player2 && p->link_wifi && p->link_cable && !p->usb_shared_port &&
	   p->wifi == DEV_WIFI_BUILTIN,
	   "brick: its own model, Bluetooth, GPU shaders and frames (from 1.1.0), two speakers, Player 2 and "
	   "the Link Cable over Wi-Fi (1.1.1) and the USB cable (its USB host), built-in Wi-Fi");
	ck(!strcmp(p->short_name, "Brick"), "brick: a Brick to the other handheld (\"Brick 0C11\")");
	ck(p->screen_colors, "brick: Screen Colors, on its display's own gamma table");
	ck(p->fn_switch && p->fn_switch_job == FNS_MUTE,
	   "brick: its side switch, the FN switch, Mute on a new card as it always was");
	ck(p->side_lights == LIGHTS_ALL, "brick: its LEDs, as four lights, show every part of LED Lights");
	ck(p->rgb_lights && !p->light_zones,
	   "brick: its LEDs RGB (Color, Effect, Brightness), no zones until a tester has seen which LED is where");
	{
		/* Its core options: some, and the Pixel 2's rumble, as its motor
		 * runs (src/device/brick_coreopts.c): both N64 cores' Rumble Pak
		 * and PrBoom's rumble */
		const dev_default *d = p->coreopts;
		bool any = false;
		int rumble = 0;

		for (; d && d->key; d++) {
			any = true;
			if ((strstr(d->key, "pak1") && !strcmp(d->value, "rumble")) ||
			    (strstr(d->key, "prboom-rumble") && !strcmp(d->value, "enabled")))
				rumble++;
		}
		ck(any && rumble == 3, "brick: its own core options, the N64's Rumble Pak and Doom's rumble in them");
	}
	ck(p->rumble, "brick: a motor games run (PH3, felt by two testers)");
	ck(menu && !strcmp(menu->label, "MENU") && menu->icon == DEV_ICON_NONE,
	   "brick: MENU is the word (no vendor mark as an icon)");
	ck(label_is(p, IN_BRIGHTDN, "F1") && label_is(p, IN_BRIGHTUP, "F2"),
	   "brick: F1 and F2 are the brightness keys");
	ck(p->batt_empty_mv == 3400,
	   "brick: its battery empty under 3.40 V under load, a careful guess until its cutoff is measured");
}

/* The Smart Pro: the Brick's board with a 16:9 panel, brightness on
 * MENU+VOL, its own drawing */
static void smartpro(void)
{
	const device_profile *p = &device_profile_smartpro;
	const dev_button *menu = dev_button_of(p, IN_MENU);

	ck(!strcmp(p->id, "smartpro") && !strcmp(p->userdata, "smartpro") &&
	   !strcmp(p->boot_label, "SMARTBOOT") && strlen(p->boot_label) <= 11,
	   "smartpro: its id, folder and boot label (a FAT label, 11 at most)");
	ck(p->screen.panel_w == 720 && p->screen.panel_h == 1280 && p->screen.turn % 180 == 90 &&
	   p->screen.aspect_w == 16 && p->screen.aspect_h == 9,
	   "smartpro: a 720x1280 panel, turned a quarter, 16:9");
	ck(near(p->screen.active_w_mm, 109.8f) && near(p->screen.active_h_mm, 61.8f),
	   "smartpro: 109.8 x 61.8 mm of glass");
	ck(p->chords.bright == DEV_BRIGHT_MENU_VOL && p->chords.menu_on_release &&
	   p->chords.lr2_taps && p->chords.home_chord && p->chords.battery_chord,
	   "smartpro: brightness on MENU+VOL, MENU on release, Home, L2+R2 the battery on its LEDs (plastron's gauge)");
	ck(p->model == &td_model_smartpro && !p->model_borrowed && p->bluetooth && p->gpu_shaders && p->gpu_frames &&
	   !p->speaker_mono && p->player2 && p->link_wifi && !p->link_cable && !p->usb_shared_port &&
	   p->wifi == DEV_WIFI_BUILTIN,
	   "smartpro: its own drawing, the Brick's board's answers, the GPU path, Player 2 and the Link Cable "
	   "over Wi-Fi as the Brick's, not on the USB cable (its Type-C logic off: never a host)");
	ck(p->fn_switch && p->fn_switch_job == FNS_NOTHING,
	   "smartpro: its switch on the bottom edge (PH19, TrimUI's \"DIP Switch\"), the FN switch, Nothing on a "
	   "new card as it did before");
	ck(dev_button_of(p, IN_SELECT)->icon == DEV_ICON_SQUARE && dev_button_of(p, IN_START)->icon == DEV_ICON_PLAY,
	   "smartpro: SELECT's square and START's triangle, as printed");
	ck(p->coreopts == device_profile_brick.coreopts && p->screen_colors && p->rumble,
	   "smartpro: the Brick's core options and Screen Colors, and its motor (PH3, felt by a tester)");
	ck(menu && !strcmp(menu->label, "MENU") && menu->icon == DEV_ICON_NONE,
	   "smartpro: MENU is the word (no vendor mark as an icon)");
	ck(!dev_button_of(p, IN_BRIGHTUP) && !dev_button_of(p, IN_BRIGHTDN),
	   "smartpro: no brightness keys of its own");
	ck(label_is(p, IN_ACCEPT, "A") && label_is(p, IN_VOLDN, "VOL-") && label_is(p, IN_R2, "R2") &&
	   label_is(p, IN_SELECT, "SELECT") && label_is(p, IN_START, "START"),
	   "smartpro: A, VOL-, R2, SELECT and START as printed");
	ck(p->side_lights == LIGHTS_ALL, "smartpro: its LEDs, as four lights, show every part of LED Lights");
	ck(p->rgb_lights && p->light_zones && !strcmp(p->light_zones[0].word, "center") &&
	   !strcmp(p->light_zones[1].word, "left") && !strcmp(p->light_zones[2].word, "right") &&
	   !p->light_zones[3].word,
	   "smartpro: its LEDs RGB, in three zones: the centre light and the two stick rings");
	ck(p->batt_empty_mv == 3400, "smartpro: the Brick's 3.40 V, the same chip and cell, until measured");
}

/* The Smart Pro S: an A523 of its own image in the Smart Pro's body, its
 * facts from TrimUI's firmware 1.0.1 (src/device/smartpros_profile.c), and
 * what ZyperOS has built for it on */
static void smartpros(void)
{
	const device_profile *p = &device_profile_smartpros;
	const dev_button *menu = dev_button_of(p, IN_MENU), *home = dev_button_of(p, IN_HOME);

	ck(!strcmp(p->id, "smartpros") && !strcmp(p->userdata, "smartpros") &&
	   !strcmp(p->boot_label, "SMARTSBOOT") && strlen(p->boot_label) <= 11,
	   "smartpros: its id, folder and boot label (a FAT label, 11 at most)");
	ck(p->screen.panel_w == 720 && p->screen.panel_h == 1280 && p->screen.turn % 180 == 90 &&
	   p->screen.aspect_w == 16 && p->screen.aspect_h == 9 &&
	   near(p->screen.active_w_mm, 109.8f) && near(p->screen.active_h_mm, 61.8f),
	   "smartpros: the Smart Pro's 720x1280 panel, turned a quarter, 16:9, 109.8 x 61.8 mm");
	ck(p->chords.bright == DEV_BRIGHT_MENU_VOL && p->chords.menu_on_release && p->chords.lr2_taps &&
	   p->chords.battery_chord && p->chords.home_chord && p->chords.home_key && p->chords.stick_dpad,
	   "smartpros: brightness on MENU+VOL, MENU on release, Home on MENU+START and on HOME, L2+R2 the "
	   "battery on its LEDs (plastron's gauge)");
	ck(p->model == &td_model_smartpros && p->gpu_shaders && p->gpu_frames && !p->speaker_mono &&
	   p->wifi == DEV_WIFI_BUILTIN && p->fn_switch && p->fn_switch_job == FNS_MUTE && p->stick_gains,
	   "smartpros: its own drawing, the GPU path, two speakers, its own Wi-Fi, the FN switch with Mute on a new card, "
	   "sppad's stick gains");
	ck(p->bluetooth, "smartpros: the AIC8800's Bluetooth, attached over its UART, as the Brick's for headsets and pads");
	{
		/* Its motor on pwm-vibrator, and only the options it needs: the
		 * N64's Rumble Pak in both cores and PrBoom's rumble */
		const dev_default *d;
		int rumble = 0, other = 0;

		for (d = p->coreopts; d && d->key; d++) {
			if ((strstr(d->key, "pak1") && !strcmp(d->value, "rumble")) ||
			    (strstr(d->key, "prboom-rumble") && !strcmp(d->value, "enabled")))
				rumble++;
			else
				other++;
		}
		ck(p->rumble && rumble == 3 && !other,
		   "smartpros: its motor (pwm-vibrator), the N64's Rumble Pak and Doom's rumble its only core options");
	}
	ck(p->side_lights == LIGHTS_ALL, "smartpros: its LEDs, as four lights, show every part of LED Lights");
	ck(p->rgb_lights && p->light_zones && p->light_zones[0].word && !strcmp(p->light_zones[0].word, "center") &&
	   !strcmp(p->light_zones[1].word, "left") && !strcmp(p->light_zones[2].word, "right") && !p->light_zones[3].word,
	   "smartpros: RGB lights in three zones, the middle light and each stick's ring, as the Smart Pro's");
	ck(p->player2 && p->link_wifi && !p->link_cable,
	   "smartpros: Player 2 and the Link Cable over Wi-Fi, as the Smart Pro's; not on the USB cable (its Type-C "
	   "chip has no driver: never a host)");
	ck(p->screen_colors, "smartpros: Screen Colors on its display engine's gamma table, as the Pixel 2's");
	ck(menu && !strcmp(menu->label, "MENU") && menu->icon == DEV_ICON_NONE && home &&
	   !strcmp(home->label, "HOME") && dev_button_of(p, IN_L3) && dev_button_of(p, IN_R3),
	   "smartpros: MENU and HOME as words, and the sticks' clicks");
	ck(!dev_button_of(p, IN_BRIGHTUP) && !dev_button_of(p, IN_BRIGHTDN),
	   "smartpros: no brightness keys of its own");
	ck(p->batt_empty_mv == 3400, "smartpros: the Smart Pro's 3.40 V, the same chip and cell, until measured");
}

/* The R36S: a start for volunteers (docs/devices/r36s.md), its facts from
 * ROCKNIX's device tree and photos of a real one */
static void r36s(void)
{
	const device_profile *p = &device_profile_r36s;
	const dev_button *menu = dev_button_of(p, IN_MENU);

	ck(!strcmp(p->id, "r36s") && !strcmp(p->userdata, "r36s") && !strcmp(p->boot_label, "R36SBOOT"),
	   "r36s: its id, folder and boot label");
	ck(p->screen.panel_w == 640 && p->screen.panel_h == 480 && p->screen.turn == 0,
	   "r36s: a 640x480 panel, not turned");
	ck(near(p->screen.active_w_mm, 70.0f) && near(p->screen.active_h_mm, 52.5f), "r36s: 3.5 in of glass at 4:3");
	ck(p->chords.bright == DEV_BRIGHT_MENU_VOL && p->chords.menu_on_release && !p->chords.lr2_taps &&
	   p->chords.home_chord && !p->chords.battery_chord,
	   "r36s: brightness on FN+VOL, FN on release, Home, one light that cannot flash four levels so L2/R2 plain keys");
	ck(p->side_lights == ((1u << LP_BAR) | (1u << LP_LOW) | (1u << LP_DONE) | (1u << LP_CHEER)),
	   "r36s: its one light, red or green, shows the charging, the low battery, files and covers and the "
	   "sparkle; not Battery Level's four steps or the volume's eight");
	ck(menu && !strcmp(menu->label, "FN") && menu->cap == DEV_CAP_ROUND && menu->icon == DEV_ICON_NONE,
	   "r36s: MENU is the round key printed FN");
	ck(!dev_button_of(p, IN_BRIGHTUP) && !dev_button_of(p, IN_BRIGHTDN), "r36s: no brightness keys of its own");
	ck(p->model == &td_model_r36s && !p->model_borrowed && !p->bluetooth && !p->rumble && p->speaker_mono &&
	   p->player2 && p->wifi == DEV_WIFI_ADAPTER, "r36s: its own model, no Bluetooth, no motor, one speaker, "
	   "Player 2 (the hotspot on an adapter, or a computer on the held port), Wi-Fi only on an adapter");
	{
		bool rumble = false, any = false;
		int i;

		for (i = 0; p->coreopts && p->coreopts[i].key; i++) {
			any = true;
			if (strstr(p->coreopts[i].key, "pak1") || strstr(p->coreopts[i].key, "rumble")) rumble = true;
		}
		ck(any && !rumble, "r36s: the Pixel 2's core options (the same chip and GPU), no rumble in them");
	}
	ck(p->batt_empty_mv == 0, "r36s: no voltage rule until its cutoff is measured");
	ck(p->card_slots == 2 && !strcmp(p->slot2_name, "TF2"), "r36s: TF1-OS and TF2-GAME, the second named TF2");
	ck(device_profile_pixel2.card_slots == 1 && device_profile_brick.card_slots == 1 &&
	   device_profile_smartpro.card_slots == 1 && device_profile_desktop.card_slots == 1,
	   "one card slot on the Pixel 2, the Brick, the Smart Pro and the host");
	ck(!strcmp(dev_menu_word(p), "FN") && !strcmp(dev_menu_word(&device_profile_pixel2), "MENU") &&
	   !strcmp(dev_menu_word(&device_profile_brick), "MENU") && !strcmp(dev_menu_word(NULL), "MENU"),
	   "the MENU key's word: FN on the R36S, MENU on the others and with no profile");
}

/* The R36S Plus: the R36S's board with a 1:1 panel, which the R36S's image
 * carries (config/handhelds). Its profile is the R36S's but its names, its
 * screen and its 3D drawing (none yet: never the R36S's), so a change to the
 * R36S's board is the Plus's too, or this says where they part. */
static void r36splus(void)
{
	const device_profile *p = &device_profile_r36splus, *r = &device_profile_r36s;
	bool keys = p->n_buttons == r->n_buttons && p->input.n_keys == r->input.n_keys;
	int i;

	ck(!strcmp(p->id, "r36splus") && !strcmp(p->name, "R36S Plus") && !strcmp(p->short_name, "R36S Plus"),
	   "r36splus: its id and names");
	ck(p->screen.panel_w == 720 && p->screen.panel_h == 720 && p->screen.turn == 0 && p->screen.aspect_w == 1 &&
	   p->screen.aspect_h == 1 && near(p->screen.active_w_mm, 71.8f) && near(p->screen.active_h_mm, 71.8f) &&
	   p->screen.still,
	   "r36splus: a 720x720 panel, not turned, 4.0 in of glass at 1:1");
	ck(p->model == &td_model_r36splus && !p->model_borrowed && p->model->art == TD_ART_R36SPLUS,
	   "r36splus: its own 3D drawing (r36splus_model.c), not the R36S's");
	ck(!strcmp(p->kernel, r->kernel) &&
	   !strcmp(p->userdata, r->userdata) && !strcmp(p->boot_label, r->boot_label),
	   "r36splus: the R36S's kernel, card folder and boot label: the R36S's image");
	for (i = 0; keys && i < p->n_buttons; i++)
		keys = p->buttons[i].id == r->buttons[i].id && !strcmp(p->buttons[i].label, r->buttons[i].label) &&
		       p->buttons[i].cap == r->buttons[i].cap && p->buttons[i].icon == r->buttons[i].icon;
	for (i = 0; keys && i < p->input.n_keys; i++)
		keys = !memcmp(&p->input.keys[i], &r->input.keys[i], sizeof p->input.keys[i]);
	ck(keys && !memcmp(p->input.stick, r->input.stick, sizeof p->input.stick) &&
	   !memcmp(&p->chords, &r->chords, sizeof p->chords) && !strcmp(p->sdl_pad.guid, r->sdl_pad.guid) &&
	   !strcmp(p->sdl_pad.name, r->sdl_pad.name) && p->sdl_pad.dpad == r->sdl_pad.dpad &&
	   p->sdl_pad.a == r->sdl_pad.a,
	   "r36splus: the R36S's keys, sticks, chords and pad: the same pins");
	for (i = 0; p->thermal_zones[i] && r->thermal_zones[i]; i++)
		if (strcmp(p->thermal_zones[i], r->thermal_zones[i])) break;
	ck(!p->thermal_zones[i] && !r->thermal_zones[i] && p->coreopts == r->coreopts &&
	   p->bluetooth == r->bluetooth && p->gpu_shaders == r->gpu_shaders && p->gpu_frames == r->gpu_frames &&
	   p->speaker_mono == r->speaker_mono && p->boost_vol_cells == r->boost_vol_cells &&
	   p->fn_switch == r->fn_switch && p->fn_switch_job == r->fn_switch_job &&
	   p->rumble == r->rumble && p->stick_gains == r->stick_gains &&
	   p->player2 == r->player2 && p->link_wifi == r->link_wifi && p->link_cable == r->link_cable &&
	   p->usb_shared_port == r->usb_shared_port && p->no_charge_limit == r->no_charge_limit &&
	   p->screen_colors == r->screen_colors && p->side_lights == r->side_lights &&
	   p->batt_empty_mv == r->batt_empty_mv,
	   "r36splus: the R36S's chip, sound, power, light, USB and sensors: the same board");
	ck(p->card_slots == r->card_slots && p->slot2_name && r->slot2_name && !strcmp(p->slot2_name, r->slot2_name),
	   "r36splus: the R36S's two card slots, the second named as the R36S's: the same board");
	/* Its own: Wi-Fi inside (a Realtek chip on its board), where the R36S
	 * has none and takes an adapter */
	ck(p->wifi == DEV_WIFI_BUILTIN && r->wifi == DEV_WIFI_ADAPTER,
	   "r36splus: Wi-Fi inside (DEV_WIFI_BUILTIN), the R36S's from an adapter");
}

/* The R36H: the R36S's board in a landscape case with no FN key, which the
 * R36S's image carries (config/handhelds). Its profile is the R36S's but
 * its names, its keys as its case has them and its 3D drawing: every R36S
 * key's button by the same name but FN, which its case has none of, and
 * the volume keys pills on its top edge, not a rocker. So a change to the
 * R36S's board is the R36H's too, or this says where they part. */
static void r36h(void)
{
	const device_profile *p = &device_profile_r36h, *r = &device_profile_r36s;
	bool keys = p->n_buttons == r->n_buttons - 1 && p->input.n_keys == r->input.n_keys - 1;
	int i, j, k;

	ck(!strcmp(p->id, "r36h") && !strcmp(p->name, "R36H") && !strcmp(p->short_name, "R36H"),
	   "r36h: its id and names");
	ck(!memcmp(&p->screen, &r->screen, sizeof p->screen), "r36h: the R36S's panels, so its screen");
	ck(p->model == &td_model_r36h && !p->model_borrowed, "r36h: its own 3D drawing, a landscape one");
	ck(!strcmp(p->kernel, r->kernel) &&
	   !strcmp(p->userdata, r->userdata) && !strcmp(p->boot_label, r->boot_label),
	   "r36h: the R36S's kernel, card folder and boot label: the R36S's image");
	ck(!dev_button_of(p, IN_MENU), "r36h: no MENU key: its case has no FN");
	for (i = 0; keys && i < r->n_buttons; i++) {
		const dev_button *b = r->buttons[i].id == IN_MENU ? NULL : dev_button_of(p, r->buttons[i].id);

		if (r->buttons[i].id == IN_MENU) continue;
		keys = b && !strcmp(b->label, r->buttons[i].label) && b->icon == r->buttons[i].icon;
	}
	/* Every code the R36S sends but MENU's, as the same button; none MENU */
	for (i = 0; keys && i < r->input.n_keys; i++) {
		bool found = r->input.keys[i].b == IN_MENU;

		for (k = 0; !found && k < p->input.n_keys; k++)
			found = !memcmp(&p->input.keys[k], &r->input.keys[i], sizeof p->input.keys[k]);
		keys = found;
	}
	for (k = 0; keys && k < p->input.n_keys; k++) keys = p->input.keys[k].b != IN_MENU;
	ck(keys && !memcmp(p->input.stick, r->input.stick, sizeof p->input.stick) &&
	   !memcmp(&p->chords, &r->chords, sizeof p->chords) && !strcmp(p->sdl_pad.guid, r->sdl_pad.guid) &&
	   !strcmp(p->sdl_pad.name, r->sdl_pad.name) && p->sdl_pad.dpad == r->sdl_pad.dpad &&
	   p->sdl_pad.a == r->sdl_pad.a,
	   "r36h: the R36S's keys and codes but FN's, its sticks, chords and pad: the same pins");
	ck(dev_button_of(p, IN_VOLUP)->cap == DEV_CAP_PILL && dev_button_of(p, IN_VOLDN)->cap == DEV_CAP_PILL,
	   "r36h: VOL- and VOL+ two pills, not a rocker");
	for (j = 0; p->thermal_zones[j] && r->thermal_zones[j]; j++)
		if (strcmp(p->thermal_zones[j], r->thermal_zones[j])) break;
	ck(!p->thermal_zones[j] && !r->thermal_zones[j] && p->coreopts == r->coreopts &&
	   p->bluetooth == r->bluetooth && p->gpu_shaders == r->gpu_shaders && p->gpu_frames == r->gpu_frames &&
	   p->speaker_mono == r->speaker_mono && p->boost_vol_cells == r->boost_vol_cells &&
	   p->fn_switch == r->fn_switch && p->fn_switch_job == r->fn_switch_job &&
	   p->rumble == r->rumble && p->stick_gains == r->stick_gains &&
	   p->player2 == r->player2 && p->link_wifi == r->link_wifi && p->link_cable == r->link_cable &&
	   p->usb_shared_port == r->usb_shared_port && p->no_charge_limit == r->no_charge_limit &&
	   p->screen_colors == r->screen_colors && p->side_lights == r->side_lights && p->wifi == r->wifi &&
	   p->batt_empty_mv == r->batt_empty_mv,
	   "r36h: the R36S's chip, sound, power, light, USB and sensors: the same board");
	ck(p->card_slots == r->card_slots && p->slot2_name && r->slot2_name && !strcmp(p->slot2_name, r->slot2_name),
	   "r36h: the R36S's two card slots, TF1-OS and TF2-GAME, the second named as the R36S's: the same board");
}

/* The Powkiddy RGB20S: the R36S's board design in a case of its own with
 * another 640x480 panel and a rumble motor, which the R36S's image carries
 * (config/handhelds). Its profile is the R36S's but its names, FN's cap (a
 * crescent), its motor on GPIO0_B7, which is the R36S's OTG 5 V switch, so its
 * GPIO lines and that port's 5 V, and its 3D drawing. So a change to the
 * R36S's board is the RGB20S's too, or this says where they part. */
static void rgb20s(void)
{
	const device_profile *p = &device_profile_rgb20s, *r = &device_profile_r36s;
	bool keys = p->n_buttons == r->n_buttons && p->input.n_keys == r->input.n_keys;
	bool lines = p->n_gpio == r->n_gpio;
	int i, j;

	ck(!strcmp(p->id, "rgb20s") && !strcmp(p->name, "Powkiddy RGB20S") && !strcmp(p->short_name, "RGB20S"),
	   "rgb20s: its id and names");
	ck(!memcmp(&p->screen, &r->screen, sizeof p->screen),
	   "rgb20s: a 640x480 panel at 4:3, not turned, the R36S's 3.5 in of glass, so its screen");
	ck(p->model == &td_model_rgb20s && !p->model_borrowed && p->model->art == TD_ART_RGB20S,
	   "rgb20s: its own 3D drawing (rgb20s_model.c), not the R36S's");
	ck(!strcmp(p->kernel, r->kernel) &&
	   !strcmp(p->userdata, r->userdata) && !strcmp(p->boot_label, r->boot_label),
	   "rgb20s: the R36S's kernel, card folder and boot label: the R36S's image");
	for (i = 0; keys && i < p->n_buttons; i++)
		keys = p->buttons[i].id == r->buttons[i].id && !strcmp(p->buttons[i].label, r->buttons[i].label) &&
		       p->buttons[i].icon == r->buttons[i].icon &&
		       (p->buttons[i].cap == r->buttons[i].cap || p->buttons[i].id == IN_MENU);
	for (i = 0; keys && i < p->input.n_keys; i++)
		keys = !memcmp(&p->input.keys[i], &r->input.keys[i], sizeof p->input.keys[i]);
	ck(keys && !memcmp(p->input.stick, r->input.stick, sizeof p->input.stick) &&
	   !memcmp(&p->chords, &r->chords, sizeof p->chords) && !strcmp(p->sdl_pad.guid, r->sdl_pad.guid) &&
	   !strcmp(p->sdl_pad.name, r->sdl_pad.name) && p->sdl_pad.dpad == r->sdl_pad.dpad &&
	   p->sdl_pad.a == r->sdl_pad.a,
	   "rgb20s: the R36S's keys, codes, sticks, chords and pad: the same pins");
	ck(dev_button_of(p, IN_MENU) && dev_button_of(p, IN_MENU)->cap == DEV_CAP_CRESCENT &&
	   dev_button_of(r, IN_MENU)->cap == DEV_CAP_ROUND,
	   "rgb20s: FN a crescent on its case, the R36S's round");
	for (j = 0; p->thermal_zones[j] && r->thermal_zones[j]; j++)
		if (strcmp(p->thermal_zones[j], r->thermal_zones[j])) break;
	ck(!p->thermal_zones[j] && !r->thermal_zones[j] && p->coreopts == r->coreopts &&
	   p->bluetooth == r->bluetooth && p->gpu_shaders == r->gpu_shaders && p->gpu_frames == r->gpu_frames &&
	   p->speaker_mono == r->speaker_mono && p->boost_vol_cells == r->boost_vol_cells &&
	   p->fn_switch == r->fn_switch && p->fn_switch_job == r->fn_switch_job && p->stick_gains == r->stick_gains &&
	   p->player2 == r->player2 && p->link_wifi == r->link_wifi && p->link_cable == r->link_cable &&
	   p->usb_shared_port == r->usb_shared_port && !memcmp(&p->usb_port, &r->usb_port, sizeof p->usb_port) &&
	   p->no_charge_limit == r->no_charge_limit && p->screen_colors == r->screen_colors &&
	   p->side_lights == r->side_lights && p->wifi == r->wifi && p->batt_empty_mv == r->batt_empty_mv,
	   "rgb20s: the R36S's chip, sound, power, light, USB and sensors: the same board");
	ck(p->card_slots == r->card_slots && p->slot2_name && r->slot2_name && !strcmp(p->slot2_name, r->slot2_name),
	   "rgb20s: the R36S's two card slots, TF1-OS and TF2-GAME, the second named as the R36S's: the same board");
	/* Its own: the motor on GPIO0_B7, PWM0's pin, where the R36S has its
	 * OTG port's 5 V switch, so a fixed 5 V there (board-rgb20s.dts) */
	ck(p->rumble && !r->rumble, "rgb20s: a motor the R36S has not (its board's overlay gives PWM0 its line)");
	ck(!strcmp(r->usb_5v, "vcc_host") && !strcmp(p->usb_5v, "vbus_otg"),
	   "rgb20s: its OTG port's 5 V the fixed vbus_otg its board's overlay names, not the R36S's vcc_host");
	for (i = 0; lines && i < p->n_gpio; i++) {
		const dev_gpio *g = &p->gpio[i], *h = &r->gpio[i];

		if (g->number == 15)
			lines = h->number == 15 && !strcmp(h->name, "vcc_host") && strstr(g->name, "motor") &&
			        g->group == DEV_GPIO_POWER && g->key == IN_NONE;
		else
			lines = g->number == h->number && !strcmp(g->pin, h->pin) && !strcmp(g->name, h->name) &&
			        g->group == h->group && g->key == h->key;
	}
	ck(lines, "rgb20s: the R36S's GPIO lines, in its order, but GPIO0_B7: the motor's, not vcc_host");
}

/* Every handheld's drawing has a MENU key where its buttons have one, and
 * none where they have none (the R36H: no FN on its case), so nothing
 * draws a key the hand cannot find, or leaves one out */
static void menu_drawn(void)
{
	const device_profile *at;
	int i;

	for (i = 0; (at = plat_profile_at(i)); i++) {
		char what[96];

		if (!at->model || at->model_borrowed) continue;
		snprintf(what, sizeof what, "%s: a MENU key in its drawing as in its buttons", at->id);
		ck(!dev_button_of(at, IN_MENU) == !td_part_of(at->model, TD_MENU), what);
	}
}

/* The TrimUI Brick Pro (TG4040): the Brick's A133P on a board of its own,
 * which the Brick's image carries (config/handhelds). Its profile is the
 * Brick's but its names, its screen, its keys and sticks and its 3D drawing,
 * so a change to the Brick's chip or system is the Brick Pro's too, or this
 * says where they part. */
static void brickpro(void)
{
	const device_profile *p = &device_profile_brickpro, *r = &device_profile_brick;
	const dev_button *home = dev_button_of(p, IN_HOME), *l3 = dev_button_of(p, IN_L3), *r3 = dev_button_of(p, IN_R3);
	bool keys = true;
	int i, j;

	ck(!strcmp(p->id, "brickpro") && !strcmp(p->name, "TrimUI Brick Pro") && !strcmp(p->short_name, "Brick Pro"),
	   "brickpro: its id and names");
	ck(p->screen.panel_w == 1024 && p->screen.panel_h == 768 && p->screen.turn == 0 && p->screen.aspect_w == 4 &&
	   p->screen.aspect_h == 3 && near(p->screen.active_w_mm, 80.3f) && near(p->screen.active_h_mm, 60.2f) &&
	   !p->screen.still,
	   "brickpro: a 1024x768 panel, not turned, 3.95 in of glass at 4:3");
	ck(p->model == &td_model_brickpro && !p->model_borrowed && p->model->art == TD_ART_BRICKPRO,
	   "brickpro: its own 3D drawing (brickpro_model.c), not the Brick's");
	ck(!strcmp(p->kernel, r->kernel) &&
	   !strcmp(p->userdata, r->userdata) && !strcmp(p->boot_label, r->boot_label),
	   "brickpro: the Brick's kernel, card folder and boot label: the Brick's image");
	/* Every key the Brick prints, as it prints it, and three more */
	for (i = 0; i < r->n_buttons; i++) {
		const dev_button *b = dev_button_of(p, r->buttons[i].id);

		keys &= b && !strcmp(b->label, r->buttons[i].label) && b->cap == r->buttons[i].cap &&
		        b->icon == r->buttons[i].icon;
	}
	ck(keys && p->n_buttons == r->n_buttons + 3, "brickpro: the Brick's keys as it prints them, and three more");
	ck(home && !strcmp(home->label, "HOME") && home->cap == DEV_CAP_PILL && l3 && l3->cap == DEV_CAP_STICK &&
	   r3 && r3->cap == DEV_CAP_STICK, "brickpro: HOME a pill with its word, L3 and R3 the sticks");
	/* The Brick's codes, each the same button, and L3, R3 and HOME on codes
	 * the Brick never sends: one table for Diatom (BRICKPRO_KEYS) */
	keys = true;
	for (i = 0; i < r->input.n_keys; i++)
		keys &= dev_button_of_code(&p->input, r->input.keys[i].code) == r->input.keys[i].b;
	for (i = 0; i < p->input.n_keys; i++) {
		const in_button b = p->input.keys[i].b;

		if (b != IN_L3 && b != IN_R3 && b != IN_HOME) continue;
		for (j = 0; j < r->input.n_keys; j++) keys &= r->input.keys[j].code != p->input.keys[i].code;
		for (j = 0; j < device_profile_smartpro.input.n_keys; j++)
			keys &= device_profile_smartpro.input.keys[j].code != p->input.keys[i].code;
	}
	ck(keys && p->input.n_keys == r->input.n_keys + 3 && dev_code_of(&p->input, IN_HOME) == EVC_KEY_HOMEPAGE,
	   "brickpro: the Brick's codes, and L3, R3 and HOME (KEY_HOMEPAGE) on codes no Brick or Smart Pro sends");
	ck(p->input.stick[DEV_STICK_L].present && p->input.stick[DEV_STICK_L].axis_x == EVC_ABS_X &&
	   p->input.stick[DEV_STICK_R].present && p->input.stick[DEV_STICK_R].axis_x == EVC_ABS_RX &&
	   !memcmp(p->input.stick, device_profile_smartpro.input.stick, sizeof p->input.stick),
	   "brickpro: two sticks on the Smart Pro's axes, their dead middle the driver's");
	ck(p->sdl_pad.guid && !strcmp(p->sdl_pad.guid, r->sdl_pad.guid) && !strcmp(p->sdl_pad.name, r->sdl_pad.name) &&
	   p->sdl_pad.dpad == r->sdl_pad.dpad && p->sdl_pad.a == r->sdl_pad.a,
	   "brickpro: the Brick's pad to SDL (its new codes come after the Brick's)");
	ck(p->chords.bright == r->chords.bright && p->chords.menu_on_release == r->chords.menu_on_release &&
	   p->chords.lr2_taps == r->chords.lr2_taps && p->chords.home_chord == r->chords.home_chord &&
	   p->chords.battery_chord == r->chords.battery_chord && p->chords.stick_dpad && !r->chords.stick_dpad,
	   "brickpro: the Brick's chords, and its left stick moving as the d-pad");
	for (i = 0; p->thermal_zones[i] && r->thermal_zones[i]; i++)
		if (strcmp(p->thermal_zones[i], r->thermal_zones[i])) break;
	ck(!p->thermal_zones[i] && !r->thermal_zones[i] && p->coreopts == r->coreopts &&
	   p->bluetooth == r->bluetooth && p->gpu_shaders == r->gpu_shaders && p->gpu_frames == r->gpu_frames &&
	   p->speaker_mono == r->speaker_mono && p->boost_vol_cells == r->boost_vol_cells &&
	   p->fn_switch == r->fn_switch && p->fn_switch_job == r->fn_switch_job &&
	   p->rumble == r->rumble && p->player2 == r->player2 &&
	   p->link_wifi == r->link_wifi && p->link_cable == r->link_cable &&
	   p->usb_shared_port == r->usb_shared_port && p->no_charge_limit == r->no_charge_limit &&
	   p->screen_colors == r->screen_colors && p->side_lights == r->side_lights && p->wifi == r->wifi &&
	   p->batt_empty_mv == r->batt_empty_mv && p->rgb_lights == r->rgb_lights && p->light_zones == r->light_zones,
	   "brickpro: the Brick's chip, sound, FN switch, motor, power, lights (RGB, no zones), Wi-Fi and sensors");
	/* Its own: sticks that take gains (brick-pad's, kernel patch 0057) */
	ck(p->stick_gains && !r->stick_gains, "brickpro: its sticks take gains, the Brick has none");
	ck(p->card_slots == 1 && r->card_slots == 1 && !p->slot2_name,
	   "brickpro: one card slot, as the Brick: the eMMC is TrimUI's, never a card slot");
}

/* The BatleXP G350 (docs/devices/g350.md): RK3326, 640x480 landscape panel,
 * M (MENU) cap, PWM0 rumble, dual sticks, external charger IC (dc-charger)
 * with no charge limit, and single USB-C port in device mode */
static void g350(void)
{
	const device_profile *p = &device_profile_g350;
	const dev_button *menu = dev_button_of(p, IN_MENU);

	ck(!strcmp(p->id, "g350") && !strcmp(p->userdata, "g350") && !strcmp(p->boot_label, "G350BOOT"),
	   "g350: its id, folder and boot label");
	ck(p->screen.panel_w == 640 && p->screen.panel_h == 480 && p->screen.turn == 0,
	   "g350: a 640x480 panel, not turned");
	ck(near(p->screen.active_w_mm, 70.0f) && near(p->screen.active_h_mm, 52.5f), "g350: 3.5 in of glass at 4:3");
	ck(p->chords.bright == DEV_BRIGHT_MENU_VOL && p->chords.menu_on_release && !p->chords.lr2_taps &&
	   p->chords.home_chord && !p->chords.battery_chord && p->chords.stick_dpad,
	   "g350: brightness on M+VOL, M on release, Home, left stick as d-pad, L2/R2 plain keys");
	ck(p->side_lights == 0, "g350: no side LEDs, so MENU hides LED Lights");
	ck(menu && !strcmp(menu->label, "M") && menu->cap == DEV_CAP_ROUND && menu->icon == DEV_ICON_NONE,
	   "g350: MENU is the round key printed M");
	ck(!dev_button_of(p, IN_BRIGHTUP) && !dev_button_of(p, IN_BRIGHTDN), "g350: no brightness keys of its own");
	ck(p->model == &td_model_g350 && !p->model_borrowed && !p->bluetooth && p->rumble && p->speaker_mono &&
	   p->stick_gains && p->no_charge_limit && !p->player2 && !p->link_wifi && !p->link_cable &&
	   p->wifi == DEV_WIFI_NONE,
	   "g350: its own model, PWM0 rumble, stick gains, mono speaker, external charger IC (no charge limit), "
	   "no Bluetooth or Wi-Fi/host features in ROLE=device");
	{
		bool rumble = false, any = false;
		int i;

		for (i = 0; p->coreopts && p->coreopts[i].key; i++) {
			any = true;
			if (strstr(p->coreopts[i].key, "pak1") || strstr(p->coreopts[i].key, "rumble")) rumble = true;
		}
		ck(any && rumble, "g350: RK3326 core options with N64/PrBoom rumble enabled");
	}
	ck(p->batt_empty_mv == 0, "g350: no voltage rule until its cutoff is measured");
	ck(!strcmp(dev_menu_word(p), "M"), "g350: MENU key's word is M");
}

static void desktop(void)
{
	const device_profile *p = &device_profile_desktop, *b = &device_profile_brick;

	ck(!strcmp(p->id, "desktop") && !strcmp(p->userdata, "brick"),
	   "desktop: its id, and the Brick's folder the host has always used");
	{
		/* The Brick's chords but its LEDs': a host has no gauge, so its
		 * L2 and R2 stay plain keys and MENU has no LED Lights */
		dev_chords c = b->chords;

		c.lr2_taps = false;
		c.battery_chord = false;
		ck(!memcmp(&p->chords, &c, sizeof p->chords) && !p->chords.lr2_taps && !p->chords.battery_chord,
		   "desktop: the Brick's chords, but for the battery on its LEDs");
	}
	ck(p->model == &td_model_pixel2 && p->model_borrowed && p->bluetooth && p->gpu_shaders && p->gpu_frames &&
	   !p->speaker_mono && !p->player2 && !p->usb_shared_port && p->wifi == DEV_WIFI_BUILTIN,
	   "desktop: today's host answers (the Pixel 2's art, borrowed, shaders and GPU frames, the Brick's rest)");
	ck(p->batt_empty_mv == 0, "desktop: no empty voltage, the host's test level alone");
}

/* The constant questions the launcher asks the platform, answered from the
 * profile in force */
static void answers(void)
{
	char what[96];
	const device_profile *at;
	int i;

	/* every linked one: each handheld in config/handhelds, and the host */
	for (i = 0; (at = plat_profile_at(i)); i++) {
		const device_profile *p;

		ck(plat_profile_select(at->id), "a profile to answer from");
		p = plat_profile();
		snprintf(what, sizeof what, "%s: the platform answers from its profile", at->id);
		ck(plat_has_bluetooth() == p->bluetooth && plat_gpu_shaders() == p->gpu_shaders &&
		   plat_gpu_frames() == p->gpu_frames &&
		   plat_speaker_mono() == p->speaker_mono && plat_boost_vol_cells() == p->boost_vol_cells &&
		   plat_player2() == p->player2 &&
		   plat_link_wifi() == p->link_wifi && plat_link_cable() == p->link_cable &&
		   plat_has_fn_switch() == p->fn_switch && plat_fn_switch_job() == p->fn_switch_job &&
		   plat_brightness_on_volume() == (p->chords.bright == DEV_BRIGHT_MENU_VOL) &&
		   plat_battery_lights() == p->chords.battery_chord &&
		   plat_side_light_parts() == p->side_lights &&
		   plat_card_slots() == p->card_slots &&
		   !strcmp(plat_slot2_name(), p->slot2_name ? p->slot2_name : ""), what);
	}
	plat_profile_select("desktop");
}

/* The tutorial's handheld: each device's own beside its lessons, whatever
 * its chords; the desktop's borrowed one only with the Pixel 2's chords
 * (--fn-volume), not with the Brick's F1 and F2 it teaches */
static void tutorial(void)
{
	const device_profile *px = &device_profile_pixel2, *br = &device_profile_brick;
	const device_profile *dk = &device_profile_desktop;
	const dev_chords fn = dev_chords_fn_volume(dk->chords);

	ck(dev_tutorial_model(px, &px->chords) == &td_model_pixel2, "pixel2: the tutorial draws its model");
	ck(dev_tutorial_model(br, &br->chords) == &td_model_brick && dev_tutorial_model(br, &fn) == &td_model_brick,
	   "brick: the tutorial draws its own model, with its chords or the Pixel 2's");
	ck(!dev_tutorial_model(dk, &dk->chords), "desktop: none beside F1 and F2");
	ck(dev_tutorial_model(&device_profile_smartpro, &device_profile_smartpro.chords) == &td_model_smartpro,
	   "smartpro: the tutorial draws its own model, though its chords are the Pixel 2's");
	ck(dev_tutorial_model(dk, &fn) == &td_model_pixel2, "desktop: the Pixel 2's with --fn-volume");
}

/* Where a button is, for the design system: each model's places; none for
 * a key it has not */
static void places(void)
{
	const device_profile *px = &device_profile_pixel2, *br = &device_profile_brick;
	td_face f = TD_FACE_TOP;
	float x = 0.0f, z = 0.0f;

	ck(dev_button_place(px, IN_ACCEPT, &f, &x, &z) && f == TD_FACE_FRONT && x == 23.6f && z == -21.5f,
	   "pixel2: A on the front at (23.6, -21.5)");
	ck(dev_button_place(px, IN_MENU, &f, &x, &z) && f == TD_FACE_RIGHT && x == -1.54f && z == 17.13f,
	   "pixel2: MENU on the right side at (-1.54, 17.13)");
	ck(dev_button_place(px, IN_UP, &f, &x, &z) && f == TD_FACE_FRONT && x == -16.9f && z == -21.0f,
	   "pixel2: up is the d-pad's place");
	ck(dev_button_place(px, IN_L2, &f, &x, &z) && f == TD_FACE_TOP && x == -12.6f,
	   "pixel2: L2 on the top edge, left of the middle");
	f = TD_FACE_TOP; x = z = 7.0f;
	ck(!dev_button_place(px, IN_BRIGHTUP, &f, &x, &z) && f == TD_FACE_TOP && x == 7.0f && z == 7.0f,
	   "pixel2: no brightness key, and nothing set");
	ck(!dev_button_place(px, IN_NONE, &f, &x, &z) && !dev_button_place(px, IN_COUNT, &f, &x, &z),
	   "no place for no button");
	ck(dev_button_place(br, IN_ACCEPT, &f, &x, &z) && f == TD_FACE_FRONT && x == 27.3f && z == -17.15f,
	   "brick: A on the front at (27.3, -17.15)");
	ck(dev_button_place(br, IN_MENU, &f, &x, &z) && f == TD_FACE_FRONT && x == -10.5f && z == -46.45f,
	   "brick: MENU on the front, the bottom row's left");
	ck(dev_button_place(br, IN_BRIGHTUP, &f, &x, &z) && f == TD_FACE_FRONT && x == 5.0f,
	   "brick: brightness up is F2");
	ck(dev_button_place(br, IN_R1, &f, &x, &z) && f == TD_FACE_LEDGE && x == 27.85f,
	   "brick: R1 on the back ledge, right of the middle");
}

/* What the system has: the image's has line where it has one, whatever the
 * files say; the program's file on an image without one (none on the host) */
static void system_has(void)
{
	char dir[] = "/tmp/zyperos-sysfile-XXXXXX", path[64];
	FILE *f;

	if (!mkdtemp(dir)) { ck(0, "a scratch folder"); return; }
	snprintf(path, sizeof path, "%s/system", dir);
	setenv("ZYPEROS_SYSTEM_FILE", path, 1);
	if ((f = fopen(path, "w"))) {
		fputs("version 1.0.6\nupdate 1\ndevice pixel2\ntable mbr\npart-boot 1\nhas usbdrive hostapd\n", f);
		fclose(f);
	}
	ck(plat_system_has("usbdrive") && plat_system_has("hostapd"), "the image says usbdrive and hostapd: both");
	ck(!plat_system_has("teleporter") && !plat_system_has("") && !plat_system_has(NULL),
	   "and nothing it does not name");
	/* A usbdrive that holds a port that is a host by default after the
	 * launcher (File Transfer's Web Portal or Flash Drive, usb_xfer_ask): only where
	 * the image names it, never from usbdrive alone or from the files */
	ck(!plat_system_has("usbdrive-hold"), "an image whose usbdrive has another handheld's facts: a hold read");
	if ((f = fopen(path, "w"))) {
		fputs("version 1.1.1\nupdate 1\ndevice r36s\nhas usbdrive usbdrive-hold\n", f);
		fclose(f);
	}
	ck(plat_system_has("usbdrive") && plat_system_has("usbdrive-hold"), "usbdrive and its hold: not both read");
	if ((f = fopen(path, "w"))) { fputs("version 1.0.6\ndevice brick\nhas\n", f); fclose(f); }
	ck(!plat_system_has("usbdrive") && !plat_system_has("hostapd"), "an empty has line: none");
	if ((f = fopen(path, "w"))) { fputs("version 1.0.5\nupdate 1\ndevice pixel2\nhashes x\n", f); fclose(f); }
	ck(!plat_system_has("usbdrive"), "an image from before the line: the files, none here");
	ck(!plat_system_has("usbdrive-hold"), "an image from before the line: a hold read");
	unlink(path);
	ck(!plat_system_has("usbdrive"), "no system file: the files, none here");
	unsetenv("ZYPEROS_SYSTEM_FILE");
	rmdir(dir);
}

/* Whether `z` is the two zone types `a` and `b`, in that order, and no more */
static bool zones_are(const char *const *z, const char *a, const char *b)
{
	return z && z[0] && !strcmp(z[0], a) && z[1] && !strcmp(z[1], b) && !z[2];
}

/* One thermal zone under `root`, as the kernel shows it: its folder, its
 * type and, unless NULL, its temperature in mC. Each path made is kept in
 * `made`, so the scratch folder goes again in the reverse order. */
static char made[48][128];
static int nmade;

static void made_dir(const char *path)
{
	if (nmade < (int)(sizeof made / sizeof made[0]) && mkdir(path, 0700) == 0)
		snprintf(made[nmade++], sizeof made[0], "%s", path);
}

static void made_file(const char *path, const char *text)
{
	FILE *f = fopen(path, "w");

	if (!f) return;
	fputs(text, f);
	fclose(f);
	if (nmade < (int)(sizeof made / sizeof made[0]))
		snprintf(made[nmade++], sizeof made[0], "%s", path);
}

static void zone(const char *root, int i, const char *type, const char *temp)
{
	char path[128];

	snprintf(path, sizeof path, "%s/sys", root);
	made_dir(path);
	snprintf(path, sizeof path, "%s/sys/class", root);
	made_dir(path);
	snprintf(path, sizeof path, "%s/sys/class/thermal", root);
	made_dir(path);
	snprintf(path, sizeof path, "%s/sys/class/thermal/thermal_zone%d", root, i);
	made_dir(path);
	snprintf(path, sizeof path, "%s/sys/class/thermal/thermal_zone%d/type", root, i);
	made_file(path, type);
	if (!temp) return;
	snprintf(path, sizeof path, "%s/sys/class/thermal/thermal_zone%d/temp", root, i);
	made_file(path, temp);
}

/* The chip's temperature (src/thermal.h): the zones a profile names, found by
 * their type wherever the kernel numbered them, the hottest of them in whole
 * degrees; a zone of another type, or with no reading, left out; -1 for none */
static void thermal(void)
{
	static const char *const battery[] = { "battery", NULL };
	static const char *const unknown[] = { "tsadc", "cpu-thermal", NULL };
	static const char *const none[] = { NULL };
	const char *const *px = device_profile_pixel2.thermal_zones;
	const char *const *br = device_profile_brick.thermal_zones;
	char root[] = "/tmp/zyperos-thermal-XXXXXX", other[] = "/tmp/zyperos-thermal-XXXXXX";

	ck(zones_are(px, "soc-thermal", "gpu-thermal"),
	   "pixel2: its chip's zones, px30.dtsi's soc-thermal and gpu-thermal");
	ck(zones_are(br, "cpu_thermal_zone", "gpu_thermal_zone"),
	   "brick: its chip's zones, its device tree's cpu_thermal_zone and gpu_thermal_zone");
	ck(!device_profile_desktop.thermal_zones, "desktop: no zones, the computer's chip is not watched");
	if (!mkdtemp(root) || !mkdtemp(other)) { ck(0, "two scratch folders"); return; }

	/* Both devices' zones on one sysfs, numbered with a gap, a hotter zone
	 * of a type neither names among them */
	zone(root, 0, "soc-thermal\n", "61500\n");
	zone(root, 1, "gpu-thermal\n", "72900\n");
	zone(root, 2, "battery\n", "99000\n");
	zone(root, 4, "cpu_thermal_zone\n", "48000\n");
	zone(root, 5, "gpu_thermal_zone\n", "51999\n");
	zone(root, 6, "ddr_thermal_zone\n", "90000\n");
	ck(thermal_max_c(px, root) == 72, "pixel2: the hotter of its two zones, in whole degrees");
	ck(thermal_max_c(br, root) == 51, "brick: the hotter of its two, past a gap in the numbers, not the DDR's");
	ck(thermal_max_c(battery, root) == 99, "a zone by its type alone");
	ck(thermal_max_c(unknown, root) == -1, "types no zone has: -1");
	ck(thermal_max_c(none, root) == -1 && thermal_max_c(NULL, root) == -1, "no types: -1");

	/* A zone with no temperature, and one under 0 C, are no reading */
	zone(other, 0, "soc-thermal\n", NULL);
	zone(other, 1, "gpu-thermal\n", "40000\n");
	zone(other, 2, "cpu_thermal_zone\n", "-5000\n");
	ck(thermal_max_c(px, other) == 40, "pixel2: a zone with no reading left out");
	ck(thermal_max_c(br, other) == -1, "brick: one zone under 0 C and the other not there: -1");

	while (nmade > 0) remove(made[--nmade]);
	rmdir(other);
	rmdir(root);
	ck(thermal_max_c(px, root) == -1, "no thermal zones at all: -1");
}

/* Each device's build and card (src/device/build.h): its own id, the
 * shared aarch64 baseline, its Diatom port, its partitions and helpers */
/* The pad as SDL knows it, for your PICO-8's mapping line (src/p8pad.h):
 * each named one a GUID of 32 hex digits whose bus is the pad's and whose
 * second word is the name's checksum, and the d-pad after A to START (and
 * after MENU and the front keys, as SDL counts the Brick's pad); none where
 * the handheld plays no PICO-8 of the player's */
static bool hex_of(const char *s, size_t n)
{
	size_t i;

	if (!s || strlen(s) != n) return false;
	for (i = 0; i < n; i++)
		if (!strchr("0123456789abcdef", s[i])) return false;
	return true;
}

/* SDL's CRC-16 of a pad's name (its SDL_crc16: CRC-16/ARC), as its GUID
 * and a mapping line's crc: field carry it */
static unsigned sdl_crc16(const char *s)
{
	unsigned crc = 0;
	int k;

	for (; *s; s++) {
		crc ^= (unsigned char)*s;
		for (k = 0; k < 8; k++) crc = crc & 1 ? (crc >> 1) ^ 0xA001u : crc >> 1;
	}
	return crc & 0xFFFFu;
}

/* SDL's number for `code` on the pad of `in`: SDL counts a joystick's keys
 * from BTN_JOYSTICK up, in the order of their codes; the volume keys and
 * POWER, under it, are other input devices. -1 for a code the table lacks */
static int sdl_button_of(const dev_input *in, int code)
{
	int i, n = 0, has = 0;

	for (i = 0; i < in->n_keys; i++) {
		if (in->keys[i].code < 0x120) continue;
		if (in->keys[i].code < code) n++;
		if (in->keys[i].code == code) has = 1;
	}
	return has ? n : -1;
}

static void sdl_pads(void)
{
	const dev_sdl_pad *px = &device_profile_pixel2.sdl_pad, *br = &device_profile_brick.sdl_pad,
	                  *sp = &device_profile_smartpro.sdl_pad, *r3 = &device_profile_r36s.sdl_pad,
	                  *g3 = &device_profile_g350.sdl_pad;
	int i;

	/* Every handheld whose profile names its pad as SDL does; one that
	 * names none ({ NULL }, profile.h) names none of it, and PICO-8.sh
	 * leaves its joypad to SDL's own mapping (src/launch_screen.c) */
	for (i = 0; i < N_HANDHELDS; i++) {
		const device_profile *d = HANDHELDS[i].p;
		const dev_sdl_pad *p = &d->sdl_pad;
		const dev_input *in = &d->input;
		const char *tree = d->id;
		char what[200], crc[8];
		int j;

		if (!p->name && !p->guid && !p->crc) continue;
		/* SDL counts the codes the pad's device declares. A handheld that
		 * another's image carries, its pad that one's (the same GUID: the
		 * same tree's device), has that one's codes declared, a key its
		 * case lacks too (the R36H: BTN_MODE, the R36S's FN) */
		for (j = 0; HANDHELDS[i].b && strcmp(HANDHELDS[i].b->id, d->id) && j < N_HANDHELDS; j++)
			if (!strcmp(HANDHELDS[j].p->id, HANDHELDS[i].b->id) && p->guid && HANDHELDS[j].p->sdl_pad.guid &&
			    !strcmp(HANDHELDS[j].p->sdl_pad.guid, p->guid)) {
				in = &HANDHELDS[j].p->input;
				tree = HANDHELDS[j].p->id;
			}
		snprintf(what, sizeof what, "%s: its pad's GUID, 32 hex digits, its second word the name's checksum",
		         d->id);
		ck(hex_of(p->guid, 32) && hex_of(p->crc, 4) && p->name && *p->name &&
		   !strncmp(p->guid + 4, p->crc + 2, 2) && !strncmp(p->guid + 6, p->crc, 2), what);
		snprintf(crc, sizeof crc, "%04x", p->name ? sdl_crc16(p->name) : 0u);
		snprintf(what, sizeof what, "%s: its checksum is SDL's CRC-16 of the name", d->id);
		ck(p->crc && !strcmp(p->crc, crc), what);
		/* Where SDL puts the d-pad and the A cap, by the table's own codes */
		snprintf(what, sizeof what, "%s: its d-pad from b%d and its A cap b%d, as SDL counts the codes of %s's "
		         "tree", d->id, p->dpad, p->a, tree);
		ck(p->dpad == sdl_button_of(in, 0x220) && (p->a == 0 || p->a == 1) &&
		   p->a == sdl_button_of(in, dev_code_of(in, IN_ACCEPT)) &&
		   1 - p->a == sdl_button_of(in, dev_code_of(in, IN_BACK)), what);
	}
	ck(!strcmp(px->name, "gkd_pixel2_joypad") && px->dpad == 10 && !strncmp(px->guid, "1900", 4),
	   "pixel2: gkd_pixel2_joypad on the host bus, its d-pad from b10");
	ck(!strcmp(br->name, "Brick Gamepad") && br->dpad == 13 && !strncmp(br->guid, "1900", 4) &&
	   !strncmp(br->guid + 8, "427269636b2047616d6570", 22),
	   "brick: Brick Gamepad on the host bus, named in its GUID (no vendor), its d-pad from b13");
	ck(!strcmp(sp->name, "Smart Pro Gamepad") && sp->dpad == 11 && !strncmp(sp->guid, "0600", 4) &&
	   !strncmp(sp->guid + 8, "536d6172742050726f2047", 22),
	   "smartpro: sppad's Smart Pro Gamepad on the virtual bus, named in its GUID (no vendor), its d-pad from b11");
	ck(!strcmp(r3->name, "r36s_Gamepad") && r3->dpad == 13 && r3->a == 1 && !strncmp(r3->guid, "1900", 4) &&
	   !strncmp(r3->guid + 8, "0100000088110000880100", 22),
	   "r36s: r36s_Gamepad on the host bus, its tree's vendor 1, product 0x1188 and version 0x188, "
	   "its A cap b1 and its d-pad from b13");
	ck(!strcmp(g3->name, "retrogame_joypad") && g3->dpad == 13 && g3->a == 1 && !strncmp(g3->guid, "1900", 4) &&
	   !strncmp(g3->guid + 8, "4b48000001110000000100", 22),
	   "g350: retrogame_joypad on the host bus, vendor 0x484b, product 0x1101 and version 0x0100, "
	   "its A cap b1 and its d-pad from b13");
}

/* A panel's landscape size, "WxH", after what `want` holds, a space between */
static void demo_panel(char *want, size_t n, const device_profile *p)
{
	const bool side = p->screen.turn == 90 || p->screen.turn == 270;
	const size_t at = strlen(want);
	char size[24], *seen;

	snprintf(size, sizeof size, "%dx%d", side ? p->screen.panel_h : p->screen.panel_w,
	         side ? p->screen.panel_w : p->screen.panel_h);
	/* A panel once: a carried handheld on its image's panel (the R36H on
	 * the R36S's) needs no pictures of its own */
	for (seen = strstr(want, size); seen; seen = strstr(seen + 1, size))
		if ((seen == want || seen[-1] == ' ') && (seen[strlen(size)] == ' ' || !seen[strlen(size)]))
			return;
	snprintf(want + at, n - at, "%s%s", at ? " " : "", size);
}

static void builds(void)
{
	const dev_build *px = &device_build_pixel2, *br = &device_build_brick;

	ck(!strcmp(px->arch, "aarch64") && !strcmp(px->mcpu, "cortex-a53") && !strcmp(px->cpu, "cortex-a35"),
	   "pixel2: aarch64, built for the A53 baseline, an A35 inside");
	ck(!strcmp(br->arch, "aarch64") && !strcmp(br->mcpu, "cortex-a53") && !strcmp(br->cpu, "cortex-a53"),
	   "brick: aarch64, the same baseline, an A53 inside");
	ck(!strcmp(px->diatom_port, "pixel2") && !strcmp(br->diatom_port, "brick"), "each its own Diatom port");
	ck(!strcmp(px->table, "mbr") && px->part_boot == 1 && px->part_root_a == 2 && px->part_root_b == 4 &&
	   px->part_games == 3, "pixel2: MBR, boot 1, roots 2 and 4, games 3");
	ck(!strcmp(br->table, "gpt") && br->part_boot == 1 && br->part_root_a == 2 && br->part_root_b == 4 &&
	   br->part_games == 5, "brick: GPT, boot 1, roots 2 and 4 (the Pixel 2's numbers), state 3, games 5");
	ck(px->helpers == (DEV_HELPER_PORTKEYS | DEV_HELPER_ZYHOME | DEV_HELPER_UPDATE | DEV_HELPER_P2D |
	                   DEV_HELPER_PORTS | DEV_HELPER_P8FX),
	   "pixel2: portkeys, zyhome, System Update, Player 2, ports, your PICO-8's shader library");
	ck(br->helpers == (DEV_HELPER_PORTKEYS | DEV_HELPER_ZYHOME | DEV_HELPER_UPDATE | DEV_HELPER_BTPLAYER | DEV_HELPER_BTALSA |
	                   DEV_HELPER_P2D | DEV_HELPER_PORTS | DEV_HELPER_P8FX),
	   "brick: portkeys, zyhome, System Update, btplayer, Bluetooth sound, Player 2, ports, your PICO-8's shader library");
	/* Home is MENU+START where zyhome runs, and only there: the profile's
	 * chord and the build's helper say the same on every handheld */
	{
		int i;
		char what[160];

		for (i = 0; i < N_HANDHELDS; i++) {
			snprintf(what, sizeof what, "%s: Home's chord where its payload has zyhome, and only there",
			         HANDHELDS[i].p->id);
			ck(HANDHELDS[i].b &&
			   HANDHELDS[i].p->chords.home_chord == ((HANDHELDS[i].b->helpers & DEV_HELPER_ZYHOME) != 0), what);
		}
	}
	ck(!strcmp(px->backend, "pixel2") && !strcmp(br->backend, "brick"), "pixel2 and brick: each its own platform layer");

	/* The Smart Pro: the Brick's chip, platform layer, Diatom port and card
	 * layout, and sppad for its serial halves */
	const dev_build *sp = &device_build_smartpro;
	ck(!strcmp(sp->id, device_profile_smartpro.id), "smartpro: the build is its profile's device");
	ck(!strcmp(sp->arch, "aarch64") && !strcmp(sp->mcpu, "cortex-a53") && !strcmp(sp->cpu, "cortex-a53"),
	   "smartpro: aarch64, the A53 baseline, an A53 inside");
	ck(!strcmp(sp->backend, "brick") && !strcmp(sp->diatom_port, "brick"),
	   "smartpro: the Brick's platform layer and Diatom port");
	ck(!strcmp(sp->table, "gpt") && sp->part_boot == 1 && sp->part_root_a == 2 && sp->part_root_b == 4 &&
	   sp->part_games == 5, "smartpro: the Brick's card layout");
	ck(sp->helpers == (DEV_HELPER_PORTKEYS | DEV_HELPER_ZYHOME | DEV_HELPER_UPDATE | DEV_HELPER_BTPLAYER |
	                   DEV_HELPER_BTALSA | DEV_HELPER_SPPAD | DEV_HELPER_P2D | DEV_HELPER_PORTS | DEV_HELPER_P8FX),
	   "smartpro: the Brick's helpers (ports, PICO-8's library, Home, portkeys, Player 2's p2d), and sppad");

	/* A device's build is its profile's, and its card folder is its id:
	 * mk/cross.mk names the build's .userdata folder by it
	 * (ZYPEROS_DEVICE_ID) for a platform layer two devices share */
	{
		int i;
		char what[128];

		for (i = 0; i < N_HANDHELDS; i++) {
			const device_profile *d = HANDHELDS[i].p;

			const dev_build *b = HANDHELDS[i].b;
			bool carried = false;
			int j;

			if (b && b->id && strcmp(b->id, d->id)) {
				char at[40];

				snprintf(at, sizeof at, " %s ", d->id);
				for (j = 0; j < N_IMAGES; j++)
					if (IMAGES[j].b == b) carried = strstr(IMAGES[j].carried, at) != NULL;
				snprintf(what, sizeof what, "%s: no build of its own; its .userdata folder, %s, names the image "
				         "that carries it in config/handhelds", d->id, d->userdata ? d->userdata : "(none)");
				ck(carried && d->userdata && !strcmp(d->userdata, b->id), what);
				/* Its USB port's policy is its image's: the board's usbrole
				 * defaults (ROLE=) come with the image, so the launcher
				 * must know the port as the image's own handheld does
				 * (a host by default or a device first, src/usbport.h).
				 * The R36S Plus and the R36H once said nothing: a device
				 * first, on a port usbrole holds a host, so File Transfer
				 * never reached a computer over the cable */
				for (j = 0; j < N_HANDHELDS; j++) {
					const device_profile *o = HANDHELDS[j].p;

					if (strcmp(o->id, b->id)) continue;
					snprintf(what, sizeof what, "%s: the USB port's policy (usb_port) of %s, whose image "
					         "carries it", d->id, o->id);
					ck(d->usb_port.host_default == o->usb_port.host_default &&
					   d->usb_port.udc_peer == o->usb_port.udc_peer &&
					   d->usb_port.cable_hint == o->usb_port.cable_hint, what);
				}
				continue;
			}
			snprintf(what, sizeof what, "%s: its build is its profile's device, its .userdata folder its id",
			         d->id);
			ck(b && b->id && !strcmp(b->id, d->id) && d->userdata && !strcmp(d->userdata, d->id), what);
		}
	}
	{
		const dev_build *r = &device_build_r36s;

		ck(!strcmp(r->id, device_profile_r36s.id) && !strcmp(r->arch, "aarch64") &&
		   !strcmp(r->mcpu, "cortex-a53") && !strcmp(r->cpu, "cortex-a35") && !strcmp(r->backend, "r36s") &&
		   !strcmp(r->diatom_port, "r36s"),
		   "r36s: the Pixel 2's chip and baseline, its own platform layer and Diatom port");
		ck(!strcmp(r->table, px->table) && r->part_boot == px->part_boot && r->part_root_a == px->part_root_a &&
		   r->part_root_b == px->part_root_b && r->part_games == px->part_games, "r36s: the Pixel 2's card");
		ck(r->helpers == px->helpers,
		   "r36s: the Pixel 2's helpers: portkeys, zyhome, System Update, Player 2, ports, your PICO-8's "
		   "shader library");
	}
	{
		const dev_build *g = &device_build_g350;

		ck(!strcmp(g->id, device_profile_g350.id) && !strcmp(g->arch, "aarch64") &&
		   !strcmp(g->mcpu, "cortex-a53") && !strcmp(g->cpu, "cortex-a35") && !strcmp(g->backend, "g350") &&
		   !strcmp(g->diatom_port, "g350"),
		   "g350: the Pixel 2's chip and baseline, its own platform layer and Diatom port");
		ck(!strcmp(g->table, px->table) && g->part_boot == px->part_boot && g->part_root_a == px->part_root_a &&
		   g->part_root_b == px->part_root_b && g->part_games == px->part_games, "g350: the Pixel 2's card");
		ck(g->helpers == px->helpers,
		   "g350: the Pixel 2's helpers: portkeys, zyhome, System Update, Player 2, ports, your PICO-8's "
		   "shader library");
	}
	/* The Shader list's pictures each payload carries: the panel's
	 * landscape size, which the launcher reads them by (the Pixel 2 and
	 * the Smart Pro turned, the R36S and the G350 as they scan), then each panel of the
	 * handhelds its image carries (src/device/handhelds.h's ZY_CARRIED_BY:
	 * the R36S Plus's 720x720 on the R36S's), each panel once; the 1024x768
	 * ones where none is said, the Brick's */
	(void)br;
#define DEMO_PANEL(id) demo_panel(want, sizeof want, &device_profile_##id);
#define DEMO_ROW(id) { \
		char want[64] = "", what[160]; \
		DEMO_PANEL(id) ZY_CARRIED_BY_##id(DEMO_PANEL) \
		snprintf(what, sizeof what, "%s: the Shader list's pictures for its image's panels, %s", #id, want); \
		ck(device_build_##id.shaderdemo ? !strcmp(device_build_##id.shaderdemo, want) : \
		   !strcmp(want, "1024x768"), what); \
	}
	ZY_IMAGES(DEMO_ROW)
#undef DEMO_ROW
#undef DEMO_PANEL
}

/* A button as `p` prints it (src/ds/button.h): its glyph's shape, mark and
 * word */
static bool key_is(const device_profile *p, const char *name, ds_key_shape shape, ds_key_mark mark,
                   const char *text)
{
	ds_key k;

	ds_keys_set(p ? p->buttons : NULL, p ? p->n_buttons : 0);
	k = ds_key_of(name);
	ds_keys_set(NULL, 0);
	return k.shape == shape && k.mark == mark && !strcmp(k.text, text);
}

/* The buttons' look: the Pixel 2's as its keys are printed, the host's as
 * the Pixel 2's (its shots always showed them), the Brick's own */
static void menu_look(void)
{
	const device_profile *px = &device_profile_pixel2, *br = &device_profile_brick,
	                     *dt = &device_profile_desktop;

	ck(key_is(px, "MENU", DS_KEY_FACE, DS_KEY_MARK_DOTS, "MENU"), "pixel2: MENU is its three-dot key");
	ck(key_is(px, "SELECT", DS_KEY_FACE, DS_KEY_MARK_NONE, "SE") &&
	   key_is(px, "START", DS_KEY_FACE, DS_KEY_MARK_NONE, "ST"),
	   "pixel2: SELECT and START are round keys printed SE and ST (tools/build-pixel2-model.py)");
	ck(key_is(px, "A", DS_KEY_FACE, DS_KEY_MARK_NONE, "A") && key_is(px, "L1", DS_KEY_PILL, DS_KEY_MARK_NONE, "L1"),
	   "pixel2: A is a face, L1 a pill");
	ck(key_is(dt, "MENU", DS_KEY_FACE, DS_KEY_MARK_DOTS, "MENU") &&
	   key_is(dt, "SELECT", DS_KEY_FACE, DS_KEY_MARK_NONE, "SE") &&
	   key_is(dt, "START", DS_KEY_FACE, DS_KEY_MARK_NONE, "ST"),
	   "desktop: the Pixel 2's MENU, SELECT and START");
	ck(key_is(dt, "F1", DS_KEY_PILL, DS_KEY_MARK_NONE, "F1"), "desktop: the Brick's F1, a pill");
	ck(key_is(br, "MENU", DS_KEY_PILL, DS_KEY_MARK_NONE, "MENU"), "brick: MENU is the word on its key");
	ck(key_is(br, "SELECT", DS_KEY_FACE, DS_KEY_MARK_SQUARE, "SELECT"), "brick: SELECT is round, a square on it");
	ck(key_is(br, "START", DS_KEY_FACE, DS_KEY_MARK_PLAY, "START"), "brick: START is round, a play triangle on it");
	ck(key_is(br, "POWER", DS_KEY_PILL, DS_KEY_MARK_NONE, "POWER"), "brick: POWER's word in a pill");
	ck(key_is(br, "F2", DS_KEY_PILL, DS_KEY_MARK_NONE, "F2"), "brick: F2 a pill");
	ck(key_is(&device_profile_smartpro, "MENU", DS_KEY_PILL, DS_KEY_MARK_NONE, "MENU") &&
	   key_is(&device_profile_smartpro, "SELECT", DS_KEY_FACE, DS_KEY_MARK_SQUARE, "SELECT") &&
	   key_is(&device_profile_smartpro, "START", DS_KEY_FACE, DS_KEY_MARK_PLAY, "START") &&
	   key_is(&device_profile_smartpro, "A", DS_KEY_FACE, DS_KEY_MARK_NONE, "A"),
	   "smartpro: MENU its word in a pill, SELECT's square and START's triangle as the Brick's, A a face");
	ck(key_is(NULL, "MENU", DS_KEY_FACE, DS_KEY_MARK_DOTS, "MENU") &&
	   key_is(NULL, "SELECT", DS_KEY_PILL, DS_KEY_MARK_NONE, "SELECT") &&
	   key_is(NULL, "Y", DS_KEY_FACE, DS_KEY_MARK_NONE, "Y"), "no table: the glyphs the launcher always drew");
	ck(key_is(br, "< >", DS_KEY_DPAD_LR, DS_KEY_MARK_NONE, "< >") &&
	   key_is(px, "^ v", DS_KEY_DPAD_UD, DS_KEY_MARK_NONE, "^ v"), "the d-pad's hints are the d-pad");
	ck(key_is(br, "PIN", DS_KEY_PILL, DS_KEY_MARK_NONE, "PIN"), "a name no button has: a pill with its word");
	{
		/* A stick's cap, for the handhelds that have them (the Smart Pro's
		 * and the Brick Pro's L3 and R3), and a round key with a word */
		static const dev_button sticks[] = {
			{ IN_L1, "L3", DEV_CAP_STICK, DEV_ICON_NONE, 0 },
			{ IN_R1, "R3", DEV_CAP_ROUND, DEV_ICON_STICK, 0 },
			{ IN_START, "HOME", DEV_CAP_ROUND, DEV_ICON_NONE, 0 },
		};
		ds_key k;

		ds_keys_set(sticks, 3);
		k = ds_key_of("L1");
		ck(k.shape == DS_KEY_STICK && !strcmp(k.text, "L3"), "a stick's cap is the stick, its word on it");
		k = ds_key_of("R1");
		ck(k.shape == DS_KEY_STICK && !strcmp(k.text, "R3"), "a stick mark makes the stick too");
		k = ds_key_of("START");
		ck(k.shape == DS_KEY_PILL && !strcmp(k.text, "HOME"), "a round key with a word is a pill");
		ds_keys_set(NULL, 0);
	}
	ck(ds_key_id("F1") == IN_BRIGHTDN && ds_key_id("F2") == IN_BRIGHTUP && ds_key_id("PIN") == IN_NONE,
	   "the ids' names");
	/* A chord by what it does: each handheld's own buttons */
	ck(!strcmp(dev_role_keys(&device_profile_pixel2.chords, DEV_ROLE_BRIGHTNESS), "MENU+VOL") &&
	   !strcmp(dev_role_keys(&device_profile_brick.chords, DEV_ROLE_BRIGHTNESS), "F1/F2") &&
	   !strcmp(dev_role_keys(&device_profile_desktop.chords, DEV_ROLE_BRIGHTNESS), "F1/F2") &&
	   !strcmp(dev_role_keys(&device_profile_smartpro.chords, DEV_ROLE_BRIGHTNESS), "MENU+VOL"),
	   "brightness: MENU+VOL on the Pixel 2 and the Smart Pro, F1/F2 on the Brick and the host");
	ck(!strcmp(dev_role_keys(&device_profile_smartpro.chords, DEV_ROLE_HOME), "MENU+START"),
	   "smartpro: Home on MENU+START (zyhome in its payload)");
	ck(!strcmp(dev_role_keys(&device_profile_pixel2.chords, DEV_ROLE_HOME), "MENU+START") &&
	   !strcmp(dev_role_keys(&device_profile_brick.chords, DEV_ROLE_HOME), "MENU+START"),
	   "home: MENU+START on the Pixel 2 and the Brick");
	ck(!strcmp(dev_role_keys(&device_profile_brickpro.chords, DEV_ROLE_HOME), "HOME") &&
	   device_profile_brickpro.chords.home_chord, "brickpro: Home named by its HOME key, MENU+START still there");
	ck(!strcmp(dev_role_keys(&device_profile_pixel2.chords, DEV_ROLE_BATTERY), "L2+R2") &&
	   !strcmp(dev_role_keys(&device_profile_brick.chords, DEV_ROLE_BATTERY), "L2+R2") &&
	   !strcmp(dev_role_keys(&device_profile_smartpro.chords, DEV_ROLE_BATTERY), "L2+R2") &&
	   !dev_role_keys(&device_profile_desktop.chords, DEV_ROLE_BATTERY), "battery: L2+R2 where it has lights");
	ck(!dev_role_keys(NULL, DEV_ROLE_BRIGHTNESS), "no chords: no buttons");
	/* About's kernel thanks: ROCKNIX's on the Pixel 2 and on the host's shots,
	 * Allwinner's on the Brick, each named by its short name */
	ck(!strcmp(device_profile_pixel2.kernel, "ROCKNIX"), "pixel2: ROCKNIX's kernel");
	ck(!strcmp(device_profile_desktop.kernel, "ROCKNIX"), "desktop: the Pixel 2's kernel thanks");
	ck(!strcmp(device_profile_brick.kernel, "Allwinner"), "brick: Allwinner's kernel");
	ck(!strcmp(device_profile_smartpro.kernel, "Allwinner"), "smartpro: Allwinner's kernel");
	ck(!strcmp(device_profile_g350.kernel, "ROCKNIX") && !strcmp(device_profile_g350.short_name, "G350"),
	   "g350: ROCKNIX's kernel, \"The G350 kernel\"");
}

static void choosing(void)
{
	ck(plat_profile() == &device_profile_desktop, "the host starts as desktop");
	ck(plat_profile_select("pixel2") && plat_profile() == &device_profile_pixel2,
	   "--device pixel2 takes the Pixel 2's profile");
	ck(!plat_profile_select("gameboy") && plat_profile() == &device_profile_pixel2,
	   "an unknown id is refused and changes nothing");
	ck(plat_profile_select("brick") && plat_profile() == &device_profile_brick,
	   "--device brick takes the Brick's");
	ck(plat_profile_select("smartpro") && plat_profile() == &device_profile_smartpro,
	   "--device smartpro takes the Smart Pro's");
	ck(plat_profile_select("desktop") && plat_profile() == &device_profile_desktop, "and back");
	ck(!dev_button_of(plat_profile(), IN_NONE), "no button for IN_NONE");
	ck(!plat_system_has("teleporter") && !plat_system_has(NULL),
	   "a part the system cannot have is never had");
	{
		/* config/handhelds' ids in its order (src/device/handhelds.h), then
		 * the host's */
#define ZY_ID(id) #id ", "
		static const char want[] = ZY_HANDHELDS(ZY_ID) "desktop";
#undef ZY_ID
		char ids[sizeof want + 16];

		plat_profile_ids(ids, sizeof ids);
		ck(!strcmp(ids, want), "the linked ids, for --device's error");
		plat_profile_ids(ids, 9);
		ck(!strcmp(ids, "pixel2, "), "and cut to the room there is");
	}
}

/* The canvas (src/canvas.h): at least 1024 x 768, the panel's shape on the
 * 8-unit grid; a 4:3 handheld's up to 52.5 mm high is the 1024 x 768 every
 * screen was made in, a taller glass's taller at its shape */
static void canvas(void)
{
	static const struct { int aw, ah; float mm; int w, h; } shapes[] = {
		{ 4, 3, 0, 1024, 768 }, { 16, 9, 0, 1368, 768 }, { 3, 2, 0, 1152, 768 }, { 1, 1, 0, 1024, 1024 },
		{ 5, 3, 0, 1280, 768 }, { 16, 10, 0, 1232, 768 }, { 5, 4, 0, 1024, 816 }, { 0, 0, 0, 1024, 768 },
		{ 4, 0, 0, 1024, 768 }, { 1, 4, 0, 1024, CANVAS_H_MAX }, { 4, 1, 0, CANVAS_W_MAX, 768 },
		{ 4, 3, 52.5f, 1024, 768 }, { 16, 9, 61.8f, 1624, 912 }, { 1, 1, 71.8f, 1056, 1056 },
		{ 4, 3, 60.2f, 1184, 888 },
	};
	size_t i;
	char what[96];

	for (i = 0; i < sizeof shapes / sizeof shapes[0]; i++) {
		device_profile p = { 0 };

		p.screen.aspect_w = shapes[i].aw;
		p.screen.aspect_h = shapes[i].ah;
		p.screen.active_h_mm = shapes[i].mm;
		canvas_init(&p);
		snprintf(what, sizeof what, "canvas: %d:%d at %.1f mm is %dx%d units (got %dx%d)", shapes[i].aw,
		         shapes[i].ah, shapes[i].mm, shapes[i].w, shapes[i].h, canvas_w, canvas_h);
		ck(canvas_w == shapes[i].w && canvas_h == shapes[i].h && canvas_w % 8 == 0 && canvas_h % 8 == 0 &&
		   canvas_w_for(shapes[i].aw, shapes[i].ah, shapes[i].mm) == canvas_w, what);
	}
	/* The shapes a profile may have: what the canvas is made for, no more */
	{
		static const struct { int aw, ah; bool ok; } takes[] = {
			{ 4, 3, true }, { 16, 9, true }, { 3, 2, true }, { 1, 1, true }, { 2, 1, true },
			{ 16, 10, true }, { 5, 3, true }, { 5, 4, true }, { 21, 9, false }, { 3, 4, false }, { 0, 0, false },
			{ 4, 0, false }, { 0, 4, false },
		};

		for (i = 0; i < sizeof takes / sizeof takes[0]; i++) {
			snprintf(what, sizeof what, "canvas: a %d:%d panel is %s", takes[i].aw, takes[i].ah,
			         takes[i].ok ? "one it is made for" : "not one it is made for");
			ck(canvas_takes(takes[i].aw, takes[i].ah) == takes[i].ok, what);
		}
	}
	canvas_init(&device_profile_pixel2);
	ck(canvas_w == 1024 && canvas_h == 768 && !canvas_wide() && canvas_col_x() == 0 && canvas_row_y() == 0,
	   "canvas: the Pixel 2's is 1024 x 768, as it was");
	canvas_init(&device_profile_brick);
	ck(canvas_w == 1024 && canvas_h == 768 && !canvas_wide(), "canvas: the Brick's is 1024 x 768, as it was");
	canvas_init(&device_profile_r36s);
	ck(canvas_w == 1024 && canvas_h == 768, "canvas: the R36S's is 1024 x 768, as it was");
	canvas_init(&device_profile_desktop);
	ck(canvas_w == 1024 && canvas_h == 768, "canvas: the host's desktop is 1024 x 768");
	canvas_init(&device_profile_smartpro);
	ck(canvas_w == 1624 && canvas_h == 912 && canvas_wide() && canvas_col_x() == 300 && canvas_row_y() == 72,
	   "canvas: the Smart Pro's is 1624 x 912 (its 61.8 mm of glass), its 4:3 block at 300, 72");
	canvas_init(&device_profile_smartpros);
	ck(canvas_w == 1624 && canvas_h == 912, "canvas: the Smart Pro S's is the Smart Pro's, 1624 x 912");
	canvas_init(&device_profile_r36splus);
	ck(canvas_w == 1056 && canvas_h == 1056 && !canvas_wide() && canvas_col_x() == 16 && canvas_row_y() == 144,
	   "canvas: the R36S Plus's is 1056 x 1056 (its 71.8 mm of glass), its 4:3 block at 16, 144");
	canvas_init(&device_profile_brickpro);
	ck(canvas_w == 1184 && canvas_h == 888 && !canvas_wide() && canvas_col_x() == 80 && canvas_row_y() == 60,
	   "canvas: the Brick Pro's is 1184 x 888 (its 60.2 mm of glass), its 4:3 block at 80, 60");
	canvas_init(NULL);
	ck(canvas_w == 1024 && canvas_h == 768, "canvas: no profile is 4:3");
}

/* No handheld's interface physically smaller than on the smallest screen
 * ZyperOS ships: the millimetres of glass a canvas unit gets across (the
 * lit area's width, landscape, over the canvas's width src/canvas.h gives
 * that profile) at least the GKD Pixel 2's, 48.8 mm over 1024 units.
 * DESIGN.md gives every size in canvas units, so under it a handheld would
 * draw its text and keys smaller than on any handheld ZyperOS ships: a
 * handheld there needs a design decision first (docs/porting.md, Known
 * gaps), not a profile let through. Each handheld's figure is printed. */
static void size_floor(void)
{
	const float floor_mm = device_profile_pixel2.screen.active_w_mm;
	int floor_w, i;
	char what[400];

	canvas_init(&device_profile_pixel2);
	floor_w = canvas_w;
	ck(near(floor_mm, 48.8f) && floor_w == 1024,
	   "size: the floor is the Pixel 2's 48.8 mm of glass over its 1024 canvas units");
	printf("  size: mm of glass a canvas unit across, at least the Pixel 2's %.4f\n", floor_mm / floor_w);
	for (i = 0; i < N_HANDHELDS; i++) {
		const device_profile *d = HANDHELDS[i].p;
		double mm;

		canvas_init(d);
		mm = (double)d->screen.active_w_mm / canvas_w;
		printf("    %-10s %6.1f mm / %4d units = %.4f mm a unit (%3.0f%% of the floor)\n", d->id,
		       d->screen.active_w_mm, canvas_w, mm, 100.0 * mm * floor_w / floor_mm);
		snprintf(what, sizeof what,
		         "%s: %.4f mm of glass a canvas unit (%.1f mm over %d units), under the Pixel 2's %.4f: its text "
		         "and keys would be drawn smaller than on any handheld ZyperOS ships, which needs a design "
		         "decision first (docs/porting.md, Known gaps)",
		         d->id, mm, d->screen.active_w_mm, canvas_w, floor_mm / floor_w);
		/* across, not divided, so a handheld at the floor is at it */
		ck((double)d->screen.active_w_mm * floor_w >= (double)floor_mm * canvas_w, what);
	}
	canvas_init(NULL);
}

/* And no handheld's interface physically larger than on the R36S: the
 * millimetres of glass a canvas unit gets up (the lit height over the
 * canvas's height) at most CANVAS_H_UM over CANVAS_H, 52.5 mm over 768
 * units, which src/canvasfit.h keeps by giving a taller glass a taller
 * canvas. A larger unit showed a 4.96-inch Smart Pro's every letter 1.18
 * times the R36S's, and six rows of MENU > System. Each handheld's figure
 * is printed. */
static void size_ceiling(void)
{
	const double most = CANVAS_H_UM / 1000.0 / CANVAS_H;
	int i;
	char what[300];

	canvas_init(&device_profile_r36s);
	ck(near(device_profile_r36s.screen.active_h_mm, 52.5f) && canvas_h == 768 &&
	   CANVAS_H_UM == 52500,
	   "size: the ceiling is the R36S's 52.5 mm of glass over its 768 canvas units");
	printf("  size: mm of glass a canvas unit up, at most the R36S's %.5f\n", most);
	for (i = 0; i < N_HANDHELDS; i++) {
		const device_profile *d = HANDHELDS[i].p;
		double mm;

		canvas_init(d);
		mm = (double)d->screen.active_h_mm / canvas_h;
		printf("    %-10s %6.1f mm / %4d units = %.5f mm a unit (%3.0f%% of the ceiling)\n", d->id,
		       d->screen.active_h_mm, canvas_h, mm, 100.0 * mm / most);
		snprintf(what, sizeof what,
		         "%s: %.5f mm of glass a canvas unit (%.1f mm over %d units), over the R36S's %.5f: its text "
		         "and keys drawn larger than on the R36S, fewer rows (src/canvasfit.h)",
		         d->id, mm, d->screen.active_h_mm, canvas_h, most);
		/* up, not divided, so a handheld at the ceiling is at it */
		ck((double)d->screen.active_h_mm * 1000.0 * CANVAS_H <= (double)CANVAS_H_UM * canvas_h + 1e-6, what);
	}
	canvas_init(NULL);
}

/* Each handheld's own answers (docs/porting.md, step 2): a row for every
 * handheld in config/handhelds. A handheld with none fails here, never
 * passes unlooked at. */
static const struct { const char *id; void (*facts)(void); } FACTS[] = {
	{ "pixel2", pixel2 }, { "brick", brick }, { "smartpro", smartpro }, { "r36s", r36s }, { "g350", g350 },
	{ "smartpros", smartpros }, { "r36splus", r36splus }, { "r36h", r36h }, { "rgb20s", rgb20s }, { "brickpro", brickpro },
};

/* HANDHELDS' builds: the image's whose id is the handheld's, else the one
 * its card folder names; none found stays NULL and builds() fails it */
static void builds_of_each(void)
{
	int i, j;

	for (i = 0; i < N_HANDHELDS; i++) {
		const device_profile *d = HANDHELDS[i].p;

		for (j = 0; j < N_IMAGES; j++)
			if (IMAGES[j].b->id && !strcmp(IMAGES[j].b->id, d->id)) HANDHELDS[i].b = IMAGES[j].b;
		for (j = 0; !HANDHELDS[i].b && j < N_IMAGES; j++)
			if (d->userdata && IMAGES[j].b->id && !strcmp(IMAGES[j].b->id, d->userdata))
				HANDHELDS[i].b = IMAGES[j].b;
	}
}

static void answers_of_each(void)
{
	int i;
	size_t j;
	char what[200];

	for (i = 0; i < N_HANDHELDS; i++) {
		const char *id = HANDHELDS[i].p->id;
		bool found = false;

		for (j = 0; j < sizeof FACTS / sizeof FACTS[0]; j++)
			if (!strcmp(FACTS[j].id, id)) {
				found = true;
				FACTS[j].facts();
			}
		snprintf(what, sizeof what, "%s (config/handhelds) has no answers in tools/devices-check.c: give it its "
		         "function in FACTS (docs/porting.md, step 2)", id);
		ck(found, what);
	}
}

int main(void)
{
	{
		/* every linked profile whole: each handheld in config/handhelds,
		 * and the host's */
		const device_profile *at;
		int i, n = 0;

		for (i = 0; (at = plat_profile_at(i)); i++, n++) whole(at);
#define ZY_COUNT(id) + 1
		ck(n == 0 ZY_HANDHELDS(ZY_COUNT) + 1, "every handheld in config/handhelds is linked, and the host");
#undef ZY_COUNT
	}
	builds_of_each();
	answers_of_each();
	menu_drawn();
	desktop();
	answers();
	tutorial();
	places();
	system_has();
	thermal();
	sdl_pads();
	builds();
	menu_look();
	choosing();
	canvas();
	size_floor();
	size_ceiling();
	if (fails) {
		printf("devices: %d of %d checks failed\n", fails, checks);
		return 1;
	}
	printf("devices: %d checks passed\n", checks);
	return 0;
}
